#include "sequence.h"

#include "config_store.h"

typedef struct {
    bool running;
    seq_index_t which;
    uint64_t start_us;  // the single timestamp every offset is measured from
} sequence_state_t;

static sequence_state_t g_seq;

void sequence_init(void) { g_seq = (sequence_state_t){0}; }

void sequence_start(seq_index_t which, uint64_t now_us) {
    g_seq.running = true;
    g_seq.which = which;
    g_seq.start_us = now_us;
}

void sequence_abort(void) { g_seq.running = false; }

bool sequence_running(void) { return g_seq.running; }

seq_index_t sequence_current(void) { return g_seq.which; }

uint32_t sequence_elapsed_ms(uint64_t now_us) {
    if (!g_seq.running || now_us < g_seq.start_us) return 0;
    return (uint32_t)((now_us - g_seq.start_us) / 1000u);
}

static const seq_config_t *active_seq(void) {
    return &config_active()->seq[g_seq.which];
}

void sequence_tick(uint64_t now_us) {
    if (!g_seq.running) return;
    if (sequence_elapsed_ms(now_us) >= config_seq_duration_ms(active_seq())) {
        g_seq.running = false;
    }
}

bool sequence_horn_active(uint64_t now_us) {
    if (!g_seq.running) return false;

    const seq_config_t *seq = active_seq();
    uint32_t t = sequence_elapsed_ms(now_us);

    // The blast list is validated as sorted and non-overlapping, so the first
    // blast whose window contains t is the answer.
    for (uint32_t i = 0; i < seq->blast_count; i++) {
        const blast_t *b = &seq->blasts[i];
        if (t < b->at_ms) break;
        if (t < b->at_ms + b->len_ms) return true;
    }
    return false;
}

bool sequence_led_active(seq_index_t which, uint64_t now_us) {
    // Only the running sequence's LED is lit; the other is off.
    if (!g_seq.running || g_seq.which != which) return false;

    const seq_config_t *seq = active_seq();
    uint32_t t = sequence_elapsed_ms(now_us);

    switch (seq->led_pattern) {
        case LED_OFF:
            return false;
        case LED_SOLID:
            return true;
        case LED_PULSE: {
            // Same blink, but at double rate through the final minute, so the
            // panel reads as "about to start" from across the deck.
            uint32_t remaining = config_seq_duration_ms(seq) - t;
            uint32_t period = remaining <= 60000u ? seq->led_period_ms / 2 : seq->led_period_ms;
            if (period == 0) return true;
            return (t % period) < (period * seq->led_duty_pct) / 100u;
        }
        case LED_BLINK:
        default: {
            uint32_t period = seq->led_period_ms;
            if (period == 0) return true;
            return (t % period) < (period * seq->led_duty_pct) / 100u;
        }
    }
}
