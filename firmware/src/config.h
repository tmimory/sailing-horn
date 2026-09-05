// Configuration data model.
//
// Sequences are data, not control flow: a sequence is a list of
// (offset from start, blast length) pairs plus an LED pattern, interpreted by
// the generic runner in sequence.c. Adding or moving a blast never requires
// touching the runner.
#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>
#include <stdint.h>

#define CONFIG_SCHEMA_VERSION 1

#define SEQ_COUNT 2
#define SEQ_MAX_BLASTS 32
#define SEQ_NAME_MAX 24  // including the NUL

// Longest single blast we will accept, as a guard against a typo leaving the
// horn on for minutes.
#define BLAST_LEN_MS_MAX 30000u

typedef enum {
    SEQ_5MIN = 0,
    SEQ_3MIN = 1,
} seq_index_t;

typedef enum {
    LED_OFF = 0,
    LED_SOLID = 1,
    LED_BLINK = 2,
    LED_PULSE = 3,  // blink, at double rate during the final 60s
} led_pattern_t;

typedef struct {
    uint32_t at_ms;   // offset from the single sequence-start timestamp
    uint32_t len_ms;  // 1..BLAST_LEN_MS_MAX
} blast_t;

typedef struct {
    char name[SEQ_NAME_MAX];
    uint8_t led_pattern;   // led_pattern_t
    uint8_t led_duty_pct;  // 1..99, ignored for OFF/SOLID
    uint16_t _pad;
    uint32_t led_period_ms;
    uint32_t blast_count;
    blast_t blasts[SEQ_MAX_BLASTS];
} seq_config_t;

typedef enum {
    HORN_MODE_WHILE_HELD = 0,  // sounds for exactly as long as the button is held
    HORN_MODE_TOGGLE = 1,      // press to start, press again to stop
    HORN_MODE_FIXED = 2,       // press sounds one blast of fixed_ms
} horn_mode_t;

typedef struct {
    uint8_t mode;            // horn_mode_t
    uint8_t abort_sequence;  // 1 = pressing the horn button aborts a running sequence
    uint16_t _pad;
    uint32_t fixed_ms;       // blast length for HORN_MODE_FIXED
    uint32_t max_ms;         // safety cap on one manual blast; 0 = uncapped
} horn_button_config_t;

// The packed payload written to flash and covered by the stored CRC.
typedef struct {
    uint32_t schema_version;
    horn_button_config_t horn_button;
    seq_config_t seq[SEQ_COUNT];
} config_t;

// Built-in defaults, used when flash holds nothing usable. The device must
// always come up usable.
void config_load_defaults(config_t *cfg);

// Structural validation: schema version, enum ranges, blast counts, blast
// lengths, and that blasts are sorted by at_ms and do not overlap.
// Returns NULL if valid, else a short reason suitable for an ERR message.
const char *config_validate(const config_t *cfg);

// CRC-32 of the packed payload. Used by the protocol's commit/verify step and
// reported by CONFIG GET.
uint32_t config_crc(const config_t *cfg);

// Canonical ids used on the wire: "5min" / "3min".
const char *config_seq_id(seq_index_t i);
bool config_seq_from_id(const char *id, seq_index_t *out);

const char *config_led_pattern_name(uint8_t pattern);
bool config_led_pattern_from_name(const char *name, uint8_t *out);

const char *config_horn_mode_name(uint8_t mode);
bool config_horn_mode_from_name(const char *name, uint8_t *out);

// Total scheduled length of a sequence: the end of its last blast.
uint32_t config_seq_duration_ms(const seq_config_t *seq);

#endif  // CONFIG_H
