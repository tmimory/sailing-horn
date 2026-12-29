#include "config.h"

#include <string.h>

#include "crc32.h"

// ---------------------------------------------------------------------------
// Built-in defaults
//
// The 3-minute schedule follows the requested warning/preparatory/one-minute
// signals, then a 30/20/10-second countdown and individual final-five signals.
// The 5-minute button uses the requested 4:10 countdown, then a long start horn.
// These schedules are data; changing them does not require changing the runner.
// ---------------------------------------------------------------------------

#define SECONDS(n) ((uint32_t)(n) * 1000u)
#define MINUTES(n) SECONDS((n) * 60)

static const blast_t DEFAULT_5MIN_BLASTS[] = {
    // Waits are measured between group starts, not after the last blast.
    // Short blasts start 1 s apart; long blasts start 2 s apart.
    {SECONDS(0), 250},        // five short sounds
    {SECONDS(1), 250},
    {SECONDS(2), 250},
    {SECONDS(3), 250},
    {SECONDS(4), 250},
    {SECONDS(60), 1000},      // 1 minute later: three long sounds
    {SECONDS(62), 1000},
    {SECONDS(64), 1000},
    {SECONDS(120), 1000},     // 1 minute later: two long sounds
    {SECONDS(122), 1000},
    {SECONDS(150), 1000},     // 30 seconds later: one long, one short
    {SECONDS(152), 250},
    {SECONDS(180), 1000},     // 30 seconds later: one long sound
    {SECONDS(210), 250},      // 30 seconds later: three short sounds
    {SECONDS(211), 250},
    {SECONDS(212), 250},
    {SECONDS(230), 250},      // 20 seconds later: two short sounds
    {SECONDS(231), 250},
    {SECONDS(240), 250},      // 10 seconds later: one short sound
    {SECONDS(245), 250},      // 5 seconds later: final five, one per second
    {SECONDS(246), 250},
    {SECONDS(247), 250},
    {SECONDS(248), 250},
    {SECONDS(249), 250},      // one second before start
    {SECONDS(250), 1000},     // start: one long sound
};

static const blast_t DEFAULT_3MIN_BLASTS[] = {
    {MINUTES(0), SECONDS(1)},  // warning signal
    {MINUTES(1), SECONDS(1)},  // preparatory signal
    {MINUTES(2), SECONDS(3)},  // one-minute signal (one long sound)
    // Short blasts last 500 ms, with starts one second apart within a group.
    {SECONDS(150), 500},      // 30 seconds remaining: three short sounds
    {SECONDS(151), 500},
    {SECONDS(152), 500},
    {SECONDS(160), 500},      // 20 seconds remaining: two short sounds
    {SECONDS(161), 500},
    {SECONDS(170), 500},      // 10 seconds remaining: one short sound
    {SECONDS(175), 500},      // final five seconds: one short sound each
    {SECONDS(176), 500},
    {SECONDS(177), 500},
    {SECONDS(178), 500},
    {SECONDS(179), 500},
    {MINUTES(3), SECONDS(1)},  // start
};

static void seq_init(seq_config_t *seq, const char *name, const blast_t *blasts,
                     uint32_t count, uint8_t pattern, uint32_t period_ms, uint8_t duty_pct) {
    memset(seq, 0, sizeof(*seq));
    strncpy(seq->name, name, SEQ_NAME_MAX - 1);
    seq->led_pattern = pattern;
    seq->led_period_ms = period_ms;
    seq->led_duty_pct = duty_pct;
    seq->blast_count = count;
    memcpy(seq->blasts, blasts, count * sizeof(blast_t));
}

void config_load_defaults(config_t *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->schema_version = CONFIG_SCHEMA_VERSION;

    cfg->horn_button.mode = HORN_MODE_WHILE_HELD;
    cfg->horn_button.abort_sequence = 1;
    cfg->horn_button.fixed_ms = SECONDS(1);
    cfg->horn_button.max_ms = 0;

    seq_init(&cfg->seq[SEQ_5MIN], "5 Minute", DEFAULT_5MIN_BLASTS,
             (uint32_t)(sizeof(DEFAULT_5MIN_BLASTS) / sizeof(blast_t)), LED_PULSE, 1000, 50);
    seq_init(&cfg->seq[SEQ_3MIN], "3 Minute", DEFAULT_3MIN_BLASTS,
             (uint32_t)(sizeof(DEFAULT_3MIN_BLASTS) / sizeof(blast_t)), LED_PULSE, 1000, 50);
}

// ---------------------------------------------------------------------------
// Validation
// ---------------------------------------------------------------------------

static const char *validate_seq(const seq_config_t *seq) {
    if (seq->blast_count > SEQ_MAX_BLASTS) return "blast count";
    if (seq->led_pattern > LED_PULSE) return "led pattern";
    if (seq->led_pattern == LED_BLINK || seq->led_pattern == LED_PULSE) {
        if (seq->led_period_ms < 50 || seq->led_period_ms > 10000) return "led period";
        if (seq->led_duty_pct < 1 || seq->led_duty_pct > 99) return "led duty";
    }
    if (seq->name[SEQ_NAME_MAX - 1] != '\0') return "name not terminated";

    uint32_t prev_end = 0;
    for (uint32_t i = 0; i < seq->blast_count; i++) {
        const blast_t *b = &seq->blasts[i];
        if (b->len_ms == 0 || b->len_ms > BLAST_LEN_MS_MAX) return "blast length";
        // Sorted and non-overlapping. Both matter: the runner scans the list
        // linearly and an overlap would make "is the horn on" ambiguous.
        if (i > 0 && b->at_ms < prev_end) return "blasts overlap or unsorted";
        if (b->at_ms > b->at_ms + b->len_ms) return "blast overflows";
        prev_end = b->at_ms + b->len_ms;
    }
    return NULL;
}

const char *config_validate(const config_t *cfg) {
    if (cfg->schema_version != CONFIG_SCHEMA_VERSION) return "schema version";
    if (cfg->horn_button.mode > HORN_MODE_FIXED) return "horn mode";
    if (cfg->horn_button.abort_sequence > 1) return "horn abort flag";
    if (cfg->horn_button.mode == HORN_MODE_FIXED) {
        if (cfg->horn_button.fixed_ms == 0 || cfg->horn_button.fixed_ms > BLAST_LEN_MS_MAX) {
            return "horn fixed_ms";
        }
    }
    if (cfg->horn_button.max_ms > BLAST_LEN_MS_MAX) return "horn max_ms";

    for (int i = 0; i < SEQ_COUNT; i++) {
        const char *err = validate_seq(&cfg->seq[i]);
        if (err) return err;
    }
    return NULL;
}

uint32_t config_crc(const config_t *cfg) { return crc32(cfg, sizeof(*cfg)); }

uint32_t config_seq_duration_ms(const seq_config_t *seq) {
    if (seq->blast_count == 0) return 0;
    const blast_t *last = &seq->blasts[seq->blast_count - 1];
    return last->at_ms + last->len_ms;
}

// ---------------------------------------------------------------------------
// Wire names
// ---------------------------------------------------------------------------

const char *config_seq_id(seq_index_t i) { return i == SEQ_5MIN ? "5min" : "3min"; }

bool config_seq_from_id(const char *id, seq_index_t *out) {
    if (strcmp(id, "5min") == 0) {
        *out = SEQ_5MIN;
        return true;
    }
    if (strcmp(id, "3min") == 0) {
        *out = SEQ_3MIN;
        return true;
    }
    return false;
}

static const char *const LED_NAMES[] = {"off", "solid", "blink", "pulse"};
static const char *const HORN_MODE_NAMES[] = {"while_held", "toggle", "fixed"};

static bool name_to_index(const char *const *names, int count, const char *name, uint8_t *out) {
    for (int i = 0; i < count; i++) {
        if (strcmp(names[i], name) == 0) {
            *out = (uint8_t)i;
            return true;
        }
    }
    return false;
}

const char *config_led_pattern_name(uint8_t pattern) {
    return pattern <= LED_PULSE ? LED_NAMES[pattern] : "off";
}

bool config_led_pattern_from_name(const char *name, uint8_t *out) {
    return name_to_index(LED_NAMES, 4, name, out);
}

const char *config_horn_mode_name(uint8_t mode) {
    return mode <= HORN_MODE_FIXED ? HORN_MODE_NAMES[mode] : "while_held";
}

bool config_horn_mode_from_name(const char *name, uint8_t *out) {
    return name_to_index(HORN_MODE_NAMES, 3, name, out);
}
