#include "protocol.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config_store.h"
#include "buttons.h"
#include "horn.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "sequence.h"

#define FW_VERSION "0.1.0"
#define PROTO_VERSION 1
#define LINE_MAX 160

// ---------------------------------------------------------------------------
// Line assembly
// ---------------------------------------------------------------------------

static char g_line[LINE_MAX];
static size_t g_len;
static bool g_overflow;

// ---------------------------------------------------------------------------
// Staging buffer for CONFIG writes. A write only becomes active on a
// successful CONFIG COMMIT.
// ---------------------------------------------------------------------------

static bool g_staged;
static config_t g_stage;
static seq_index_t g_stage_seq;  // sequence most recently named by CONFIG SEQ
static bool g_stage_seq_valid;

static void reply_ok(void) { printf("OK\n"); }

static void reply_err(const char *code, const char *msg) { printf("ERR %s %s\n", code, msg); }

// ---------------------------------------------------------------------------
// Tokenising
// ---------------------------------------------------------------------------

// Returns the next whitespace-delimited token, or NULL.
//
// Double quotes suppress the delimiter and are stripped from the result, so
// `name="5 Minute"` is one token whose value contains a space. The quotes are
// handled anywhere in the token, not only at its start, because that is the
// form CONFIG GET emits and a GET must be replayable as a write.
//
// Unquoting happens in place. `out` never runs ahead of `p`, so the rewrite
// only ever touches bytes this token has already consumed.
static char *next_token(char **cursor) {
    char *p = *cursor;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '\0') {
        *cursor = p;
        return NULL;
    }

    char *start = p;
    char *out = p;
    bool in_quotes = false;
    while (*p != '\0' && (in_quotes || (*p != ' ' && *p != '\t'))) {
        if (*p == '"') {
            in_quotes = !in_quotes;
            p++;
            continue;
        }
        *out++ = *p++;
    }
    if (*p != '\0') p++;  // step over the delimiter
    *out = '\0';
    *cursor = p;
    return start;
}

// Splits "key=value" in place. Returns false if there is no '='.
static bool split_kv(char *token, char **key, char **value) {
    char *eq = strchr(token, '=');
    if (!eq) return false;
    *eq = '\0';
    *key = token;
    *value = eq + 1;
    return true;
}

static bool parse_u32(const char *s, uint32_t *out) {
    if (*s == '\0') return false;
    char *end;
    unsigned long v = strtoul(s, &end, 10);
    if (*end != '\0' || v > 0xFFFFFFFFul) return false;
    *out = (uint32_t)v;
    return true;
}

static bool parse_hex32(const char *s, uint32_t *out) {
    if (*s == '\0') return false;
    char *end;
    unsigned long v = strtoul(s, &end, 16);
    if (*end != '\0') return false;
    *out = (uint32_t)v;
    return true;
}

static void lowercase(char *s) {
    for (; *s; s++) {
        if (*s >= 'A' && *s <= 'Z') *s += 32;
    }
}

// ---------------------------------------------------------------------------
// IDENT / STATUS
// ---------------------------------------------------------------------------

static void cmd_ident(void) {
    pico_unique_board_id_t board_id;
    pico_get_unique_board_id(&board_id);

    printf("+ device=sailing-horn\n");
    printf("+ fw=%s\n", FW_VERSION);
    printf("+ proto=%d\n", PROTO_VERSION);
    printf("+ schema=%d\n", CONFIG_SCHEMA_VERSION);
    printf("+ id=");
    for (size_t i = 0; i < PICO_UNIQUE_BOARD_ID_SIZE_BYTES; i++) {
        printf("%02X", board_id.id[i]);
    }
    printf("\n");
    printf("+ source=%s\n",
           config_active_source() == CONFIG_SOURCE_FLASH ? "flash" : "defaults");
    reply_ok();
}

static void cmd_status(uint64_t now_us) {
    printf("+ horn=%d\n", horn_is_on() ? 1 : 0);
    printf("+ stop=%d\n", button_down(BTN_STOP) ? 1 : 0);
    if (sequence_running()) {
        printf("+ sequence=%s elapsed_ms=%lu\n", config_seq_id(sequence_current()),
               (unsigned long)sequence_elapsed_ms(now_us));
    } else {
        printf("+ sequence=none\n");
    }
    reply_ok();
}

// ---------------------------------------------------------------------------
// CONFIG GET
// ---------------------------------------------------------------------------

// Emits the active configuration in exactly the syntax the write commands
// accept, so a GET can be replayed verbatim as a write.
static void cmd_config_get(void) {
    const config_t *cfg = config_active();

    printf("+ schema %lu\n", (unsigned long)cfg->schema_version);
    printf("+ horn mode=%s abort=%d fixed_ms=%lu max_ms=%lu\n",
           config_horn_mode_name(cfg->horn_button.mode), cfg->horn_button.abort_sequence ? 1 : 0,
           (unsigned long)cfg->horn_button.fixed_ms, (unsigned long)cfg->horn_button.max_ms);

    for (int i = 0; i < SEQ_COUNT; i++) {
        const seq_config_t *seq = &cfg->seq[i];
        printf("+ seq %s name=\"%s\" led=%s,%lu,%u\n", config_seq_id((seq_index_t)i), seq->name,
               config_led_pattern_name(seq->led_pattern), (unsigned long)seq->led_period_ms,
               (unsigned)seq->led_duty_pct);
        for (uint32_t b = 0; b < seq->blast_count; b++) {
            printf("+ blast %s %lu %lu\n", config_seq_id((seq_index_t)i),
                   (unsigned long)seq->blasts[b].at_ms, (unsigned long)seq->blasts[b].len_ms);
        }
    }
    printf("OK crc=%08lX\n", (unsigned long)config_crc(cfg));
}

// ---------------------------------------------------------------------------
// CONFIG writes
// ---------------------------------------------------------------------------

static void stage_discard(void) {
    g_staged = false;
    g_stage_seq_valid = false;
}

// Clears a sequence's blast list. The whole array is zeroed, not just the
// count: the CRC covers the entire packed struct, so leftover bytes past
// blast_count would make the committed image depend on what happened to be
// there before, and the host could not predict the CRC it has to send.
static void stage_clear_blasts(seq_config_t *seq) {
    memset(seq->blasts, 0, sizeof(seq->blasts));
    seq->blast_count = 0;
}

static void cmd_config_begin(void) {
    // Seed from defaults so a write only has to send what it wants to change.
    config_load_defaults(&g_stage);
    // BEGIN clears every blast list: a write is a full replacement of whatever
    // sequences it names, never a merge into the previous blast times.
    for (int i = 0; i < SEQ_COUNT; i++) stage_clear_blasts(&g_stage.seq[i]);
    g_staged = true;
    g_stage_seq_valid = false;
    reply_ok();
}

static void cmd_config_schema(char *cursor) {
    char *tok = next_token(&cursor);
    uint32_t version;
    if (!tok || !parse_u32(tok, &version)) {
        reply_err("syntax", "expected a schema version");
        return;
    }
    if (version != CONFIG_SCHEMA_VERSION) {
        stage_discard();
        reply_err("schema", "unsupported schema version");
        return;
    }
    g_stage.schema_version = version;
    reply_ok();
}

static void cmd_config_horn(char *cursor) {
    horn_button_config_t horn = g_stage.horn_button;

    char *tok;
    while ((tok = next_token(&cursor)) != NULL) {
        char *key, *value;
        if (!split_kv(tok, &key, &value)) {
            reply_err("syntax", "expected key=value");
            return;
        }
        lowercase(key);

        if (strcmp(key, "mode") == 0) {
            lowercase(value);
            if (!config_horn_mode_from_name(value, &horn.mode)) {
                reply_err("range", "unknown horn mode");
                return;
            }
        } else if (strcmp(key, "abort") == 0) {
            uint32_t v;
            if (!parse_u32(value, &v) || v > 1) {
                reply_err("range", "abort must be 0 or 1");
                return;
            }
            horn.abort_sequence = (uint8_t)v;
        } else if (strcmp(key, "fixed_ms") == 0) {
            if (!parse_u32(value, &horn.fixed_ms)) {
                reply_err("syntax", "fixed_ms");
                return;
            }
        } else if (strcmp(key, "max_ms") == 0) {
            if (!parse_u32(value, &horn.max_ms)) {
                reply_err("syntax", "max_ms");
                return;
            }
        } else {
            reply_err("syntax", "unknown horn field");
            return;
        }
    }

    g_stage.horn_button = horn;
    reply_ok();
}

static bool parse_led_spec(char *spec, seq_config_t *seq) {
    // "<pattern>,<period_ms>,<duty_pct>"
    char *comma1 = strchr(spec, ',');
    if (!comma1) return false;
    *comma1 = '\0';
    char *comma2 = strchr(comma1 + 1, ',');
    if (!comma2) return false;
    *comma2 = '\0';

    lowercase(spec);
    if (!config_led_pattern_from_name(spec, &seq->led_pattern)) return false;

    uint32_t period, duty;
    if (!parse_u32(comma1 + 1, &period)) return false;
    if (!parse_u32(comma2 + 1, &duty) || duty > 100) return false;

    seq->led_period_ms = period;
    seq->led_duty_pct = (uint8_t)duty;
    return true;
}

static void cmd_config_seq(char *cursor) {
    char *id = next_token(&cursor);
    seq_index_t which;
    if (!id || !config_seq_from_id(id, &which)) {
        reply_err("syntax", "expected 5min or 3min");
        return;
    }

    seq_config_t *seq = &g_stage.seq[which];
    // Naming a sequence resets its blast list; CONFIG BLAST then appends.
    stage_clear_blasts(seq);

    char *tok;
    while ((tok = next_token(&cursor)) != NULL) {
        char *key, *value;
        if (!split_kv(tok, &key, &value)) {
            reply_err("syntax", "expected key=value");
            return;
        }
        lowercase(key);

        if (strcmp(key, "name") == 0) {
            memset(seq->name, 0, SEQ_NAME_MAX);
            strncpy(seq->name, value, SEQ_NAME_MAX - 1);
        } else if (strcmp(key, "led") == 0) {
            if (!parse_led_spec(value, seq)) {
                reply_err("syntax", "led spec");
                return;
            }
        } else {
            reply_err("syntax", "unknown seq field");
            return;
        }
    }

    g_stage_seq = which;
    g_stage_seq_valid = true;
    reply_ok();
}

static void cmd_config_blast(char *cursor) {
    char *id = next_token(&cursor);
    seq_index_t which;
    if (!id || !config_seq_from_id(id, &which)) {
        reply_err("syntax", "expected 5min or 3min");
        return;
    }
    if (!g_stage_seq_valid || g_stage_seq != which) {
        reply_err("syntax", "blast before its seq record");
        return;
    }

    char *at_tok = next_token(&cursor);
    char *len_tok = next_token(&cursor);
    uint32_t at_ms, len_ms;
    if (!at_tok || !len_tok || !parse_u32(at_tok, &at_ms) || !parse_u32(len_tok, &len_ms)) {
        reply_err("syntax", "expected at_ms and len_ms");
        return;
    }

    seq_config_t *seq = &g_stage.seq[which];
    if (seq->blast_count >= SEQ_MAX_BLASTS) {
        reply_err("full", "too many blasts");
        return;
    }

    seq->blasts[seq->blast_count].at_ms = at_ms;
    seq->blasts[seq->blast_count].len_ms = len_ms;
    seq->blast_count++;
    reply_ok();
}

static void cmd_config_commit(char *cursor) {
    char *tok = next_token(&cursor);
    uint32_t expected;
    if (!tok || !parse_hex32(tok, &expected)) {
        reply_err("syntax", "expected a CRC");
        return;
    }

    const char *err = config_validate(&g_stage);
    if (err) {
        stage_discard();
        reply_err("range", err);
        return;
    }

    uint32_t actual = config_crc(&g_stage);
    if (actual != expected) {
        stage_discard();
        printf("ERR crc staged image is %08lX\n", (unsigned long)actual);
        return;
    }

    err = config_store_commit(&g_stage);
    if (err) {
        stage_discard();
        reply_err("verify", err);
        return;
    }

    stage_discard();
    printf("OK crc=%08lX\n", (unsigned long)actual);
}

static void cmd_config(char *cursor) {
    char *sub = next_token(&cursor);
    if (!sub) {
        reply_err("syntax", "expected a CONFIG subcommand");
        return;
    }
    lowercase(sub);

    if (strcmp(sub, "get") == 0) {
        cmd_config_get();
        return;
    }

    // Everything below writes. Refuse while a sequence is running rather than
    // swapping the schedule out from under the runner.
    if (sequence_running()) {
        reply_err("busy", "a sequence is running");
        return;
    }

    if (strcmp(sub, "begin") == 0) {
        cmd_config_begin();
        return;
    }
    if (strcmp(sub, "abort") == 0) {
        stage_discard();
        reply_ok();
        return;
    }
    if (strcmp(sub, "defaults") == 0) {
        config_load_defaults(&g_stage);
        g_staged = true;
        g_stage_seq_valid = false;
        printf("OK crc=%08lX\n", (unsigned long)config_crc(&g_stage));
        return;
    }

    if (!g_staged) {
        reply_err("nostage", "send CONFIG BEGIN first");
        return;
    }

    if (strcmp(sub, "schema") == 0) {
        cmd_config_schema(cursor);
    } else if (strcmp(sub, "horn") == 0) {
        cmd_config_horn(cursor);
    } else if (strcmp(sub, "seq") == 0) {
        cmd_config_seq(cursor);
    } else if (strcmp(sub, "blast") == 0) {
        cmd_config_blast(cursor);
    } else if (strcmp(sub, "commit") == 0) {
        cmd_config_commit(cursor);
    } else {
        reply_err("unknown", "unknown CONFIG subcommand");
    }
}

// ---------------------------------------------------------------------------
// RUN / STOP
// ---------------------------------------------------------------------------

static void cmd_run(char *cursor, uint64_t now_us) {
    char *id = next_token(&cursor);
    seq_index_t which;
    if (!id || !config_seq_from_id(id, &which)) {
        reply_err("syntax", "expected 5min or 3min");
        return;
    }
    // Hard stop still wins: horn_update() re-checks it every tick and will
    // abort this immediately if the button is held.
    sequence_start(which, now_us);
    reply_ok();
}

// ---------------------------------------------------------------------------
// Dispatch
// ---------------------------------------------------------------------------

static void handle_line(char *line, uint64_t now_us) {
    char *cursor = line;
    char *cmd = next_token(&cursor);
    if (!cmd) {
        // Empty line: the host's resynchronisation point.
        reply_ok();
        return;
    }
    lowercase(cmd);

    if (strcmp(cmd, "ident") == 0) {
        cmd_ident();
    } else if (strcmp(cmd, "status") == 0) {
        cmd_status(now_us);
    } else if (strcmp(cmd, "config") == 0) {
        cmd_config(cursor);
    } else if (strcmp(cmd, "run") == 0) {
        cmd_run(cursor, now_us);
    } else if (strcmp(cmd, "stop") == 0) {
        sequence_abort();
        horn_request_manual(false, now_us);
        reply_ok();
    } else {
        reply_err("unknown", "unknown command");
    }
}

void protocol_init(void) {
    g_len = 0;
    g_overflow = false;
    stage_discard();
}

void protocol_poll(uint64_t now_us) {
    for (;;) {
        int c = getchar_timeout_us(0);
        if (c == PICO_ERROR_TIMEOUT) return;

        if (c == '\r') continue;

        if (c != '\n') {
            if (g_len + 1 >= LINE_MAX) {
                g_overflow = true;  // keep draining until the terminator
            } else {
                g_line[g_len++] = (char)c;
            }
            continue;
        }

        g_line[g_len] = '\0';
        if (g_overflow) {
            reply_err("toolong", "line exceeded the limit");
        } else {
            handle_line(g_line, now_us);
        }
        g_len = 0;
        g_overflow = false;

        // One line per poll, so a host that floods the port cannot starve the
        // tick loop that runs the sequence timing.
        return;
    }
}
