#include "buttons.h"

#include "board.h"
#include "hardware/gpio.h"

// At the 1 ms tick in main.c, an input must read the same way for this many
// consecutive samples before the debounced state follows it.
#define DEBOUNCE_TICKS 15

static const uint8_t BUTTON_PINS[BTN_COUNT] = {
    [BTN_3MIN] = PIN_BTN_3MIN,
    [BTN_5MIN] = PIN_BTN_5MIN,
    [BTN_HORN] = PIN_BTN_HORN,
    [BTN_STOP] = PIN_BTN_STOP,
};

typedef struct {
    bool stable;    // debounced level
    bool pressed;   // unconsumed press edge
    bool released;  // unconsumed release edge
    uint8_t count;  // consecutive samples disagreeing with `stable`
} button_state_t;

static button_state_t g_buttons[BTN_COUNT];

void buttons_init(void) {
    for (int i = 0; i < BTN_COUNT; i++) {
        gpio_init(BUTTON_PINS[i]);
        gpio_set_dir(BUTTON_PINS[i], GPIO_IN);
        gpio_pull_up(BUTTON_PINS[i]);
        g_buttons[i] = (button_state_t){0};
    }
}

void buttons_tick(void) {
    for (int i = 0; i < BTN_COUNT; i++) {
        // Active low: a press pulls the pin to ground.
        bool raw = !gpio_get(BUTTON_PINS[i]);
        button_state_t *b = &g_buttons[i];

        if (raw == b->stable) {
            b->count = 0;
            continue;
        }
        if (++b->count < DEBOUNCE_TICKS) continue;

        b->stable = raw;
        b->count = 0;
        if (raw) {
            b->pressed = true;
        } else {
            b->released = true;
        }
    }
}

bool button_down(button_id_t id) { return g_buttons[id].stable; }

bool button_take_press(button_id_t id) {
    bool edge = g_buttons[id].pressed;
    g_buttons[id].pressed = false;
    return edge;
}

bool button_take_release(button_id_t id) {
    bool edge = g_buttons[id].released;
    g_buttons[id].released = false;
    return edge;
}
