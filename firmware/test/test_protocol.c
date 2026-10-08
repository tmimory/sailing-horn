/* Drives the real protocol.c against host stubs for everything hardware. */
#include <string.h>
#include <assert.h>

#include "protocol.c"

/* --- feed the parser from a string --------------------------------------- */
static const char *g_input;
static size_t g_pos;

int getchar_timeout_us(uint32_t us) {
    (void)us;
    if (g_input[g_pos] == '\0') return PICO_ERROR_TIMEOUT;
    return (unsigned char)g_input[g_pos++];
}

/* --- stubs for the rest of the firmware ---------------------------------- */
static config_t g_fake_active;
static config_t g_committed;
static bool g_commit_called;

const config_t *config_active(void) { return &g_fake_active; }
config_source_t config_active_source(void) { return CONFIG_SOURCE_FLASH; }
const char *config_store_commit(const config_t *cfg) {
    g_committed = *cfg;
    g_commit_called = true;
    return NULL;
}
void config_store_init(void) {}

bool sequence_running(void) { return false; }
seq_index_t sequence_current(void) { return SEQ_5MIN; }
uint32_t sequence_elapsed_ms(uint64_t n) { (void)n; return 0; }
void sequence_start(seq_index_t w, uint64_t n) { (void)w; (void)n; }
void sequence_abort(void) {}

bool horn_is_on(void) { return false; }
void horn_request_manual(bool on, uint64_t n) { (void)on; (void)n; }
bool button_down(button_id_t id) { (void)id; return false; }

void pico_get_unique_board_id(pico_unique_board_id_t *id) { memset(id, 0xAB, sizeof(*id)); }

/* --- tests ---------------------------------------------------------------- */
static void feed(const char *input) {
    g_input = input;
    g_pos = 0;
    while (g_input[g_pos] != '\0') protocol_poll(0);
}

int main(void) {
    config_load_defaults(&g_fake_active);
    protocol_init();

    /* A quoted value containing a space must survive tokenising. */
    char line[] = "CONFIG SEQ 5min name=\"5 Minute\" led=pulse,1000,50";
    char *cursor = line;
    assert(strcmp(next_token(&cursor), "CONFIG") == 0);
    assert(strcmp(next_token(&cursor), "SEQ") == 0);
    assert(strcmp(next_token(&cursor), "5min") == 0);
    assert(strcmp(next_token(&cursor), "name=5 Minute") == 0);
    assert(strcmp(next_token(&cursor), "led=pulse,1000,50") == 0);
    assert(next_token(&cursor) == NULL);
    printf("tokenizer: ok\n");

    /* Replay exactly what CONFIG GET emits for the defaults, and confirm the
       device reassembles a byte-identical config. */
    feed(
        "CONFIG BEGIN\n"
        "CONFIG SCHEMA 1\n"
        "CONFIG HORN mode=while_held abort=1 fixed_ms=1000 max_ms=0\n"
        "CONFIG SEQ 5min name=\"5 Minute\" led=pulse,1000,50\n"
        "CONFIG BLAST 5min 0 250\n"
        "CONFIG BLAST 5min 1000 250\n"
        "CONFIG BLAST 5min 2000 250\n"
        "CONFIG BLAST 5min 3000 250\n"
        "CONFIG BLAST 5min 4000 250\n"
        "CONFIG BLAST 5min 60000 1000\n"
        "CONFIG BLAST 5min 62000 1000\n"
        "CONFIG BLAST 5min 64000 1000\n"
        "CONFIG BLAST 5min 120000 1000\n"
        "CONFIG BLAST 5min 122000 1000\n"
        "CONFIG BLAST 5min 150000 1000\n"
        "CONFIG BLAST 5min 152000 250\n"
        "CONFIG BLAST 5min 180000 1000\n"
        "CONFIG BLAST 5min 210000 250\n"
        "CONFIG BLAST 5min 211000 250\n"
        "CONFIG BLAST 5min 212000 250\n"
        "CONFIG BLAST 5min 230000 250\n"
        "CONFIG BLAST 5min 231000 250\n"
        "CONFIG BLAST 5min 240000 250\n"
        "CONFIG BLAST 5min 245000 250\n"
        "CONFIG BLAST 5min 246000 250\n"
        "CONFIG BLAST 5min 247000 250\n"
        "CONFIG BLAST 5min 248000 250\n"
        "CONFIG BLAST 5min 249000 250\n"
        "CONFIG BLAST 5min 250000 1000\n"
        "CONFIG SEQ 3min name=\"3 Minute\" led=pulse,1000,50\n"
        "CONFIG BLAST 3min 0 1000\n"
        "CONFIG BLAST 3min 60000 1000\n"
        "CONFIG BLAST 3min 120000 3000\n"
        "CONFIG BLAST 3min 150000 500\n"
        "CONFIG BLAST 3min 151000 500\n"
        "CONFIG BLAST 3min 152000 500\n"
        "CONFIG BLAST 3min 160000 500\n"
        "CONFIG BLAST 3min 161000 500\n"
        "CONFIG BLAST 3min 170000 500\n"
        "CONFIG BLAST 3min 175000 500\n"
        "CONFIG BLAST 3min 176000 500\n"
        "CONFIG BLAST 3min 177000 500\n"
        "CONFIG BLAST 3min 178000 500\n"
        "CONFIG BLAST 3min 179000 500\n"
        "CONFIG BLAST 3min 180000 1000\n"
        "CONFIG COMMIT 80F31572\n");

    assert(g_commit_called);
    assert(memcmp(&g_committed, &g_fake_active, sizeof(config_t)) == 0);
    printf("round trip: committed image is byte-identical to the defaults\n");

    /* A wrong CRC must be rejected and must not commit. */
    g_commit_called = false;
    feed("CONFIG BEGIN\nCONFIG COMMIT DEADBEEF\n");
    assert(!g_commit_called);
    printf("crc mismatch: rejected, nothing committed\n");

    /* Overlapping blasts must be refused by validation. */
    g_commit_called = false;
    feed(
        "CONFIG BEGIN\n"
        "CONFIG SEQ 5min name=\"x\" led=blink,1000,50\n"
        "CONFIG BLAST 5min 0 5000\n"
        "CONFIG BLAST 5min 1000 1000\n"
        "CONFIG COMMIT 00000000\n");
    assert(!g_commit_called);
    printf("overlap: rejected, nothing committed\n");

    printf("\nall protocol tests passed\n");
    return 0;
}
