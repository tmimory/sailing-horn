// Shared digital debouncing for all four inputs.
//
// One integrator per button over a periodic sample — deliberately not
// per-button sleep_ms(), which would stall sequence timing.
#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BTN_3MIN = 0,
    BTN_5MIN,
    BTN_HORN,
    BTN_STOP,
    BTN_COUNT,
} button_id_t;

void buttons_init(void);

// Sample and debounce every input. Call once per tick from the main loop.
void buttons_tick(void);

// Debounced level: true while the button is held down.
bool button_down(button_id_t id);

// Edges since the last call. Each edge is reported exactly once.
bool button_take_press(button_id_t id);
bool button_take_release(button_id_t id);

#endif  // BUTTONS_H
