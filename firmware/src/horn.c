#include "horn.h"

#include "board.h"
#include "buttons.h"
#include "config_store.h"
#include "hardware/gpio.h"
#include "sequence.h"

// Manual horn request, from the horn button or the RUN protocol command.
static bool g_manual_on;
static uint64_t g_manual_started_us;

static bool g_relay_on;

void horn_init(void) {
    gpio_init(PIN_HORN_RELAY);
    gpio_set_dir(PIN_HORN_RELAY, GPIO_OUT);
    gpio_put(PIN_HORN_RELAY, false);  // active high: start silent
    g_manual_on = false;
    g_relay_on = false;
}

void horn_request_manual(bool on, uint64_t now_us) {
    if (on && !g_manual_on) g_manual_started_us = now_us;
    g_manual_on = on;
}

void horn_service_button(uint64_t now_us) {
    const horn_button_config_t *cfg = &config_active()->horn_button;

    bool pressed = button_take_press(BTN_HORN);
    bool released = button_take_release(BTN_HORN);

    if (pressed && cfg->abort_sequence) {
        sequence_abort();
    }

    switch (cfg->mode) {
        case HORN_MODE_TOGGLE:
            if (pressed) horn_request_manual(!g_manual_on, now_us);
            break;

        case HORN_MODE_FIXED:
            if (pressed) horn_request_manual(true, now_us);
            if (g_manual_on && now_us - g_manual_started_us >= (uint64_t)cfg->fixed_ms * 1000u) {
                g_manual_on = false;
            }
            break;

        case HORN_MODE_WHILE_HELD:
        default:
            // Track the debounced level rather than the edges, so a missed edge
            // cannot leave the horn latched on.
            (void)pressed;
            (void)released;
            horn_request_manual(button_down(BTN_HORN), now_us);
            break;
    }

    // Safety cap on a single manual blast, if one is configured.
    if (g_manual_on && cfg->max_ms > 0 &&
        now_us - g_manual_started_us >= (uint64_t)cfg->max_ms * 1000u) {
        g_manual_on = false;
    }
}

void horn_update(uint64_t now_us) {
    bool on;

    // Hard stop is checked first and is never configurable. While it is held,
    // it also tears down everything that could re-assert the horn on the next
    // tick.
    if (button_down(BTN_STOP)) {
        sequence_abort();
        g_manual_on = false;
        on = false;
    } else if (g_manual_on) {
        on = true;
    } else {
        on = sequence_horn_active(now_us);
    }

    g_relay_on = on;
    gpio_put(PIN_HORN_RELAY, on);
}

bool horn_is_on(void) { return g_relay_on; }
