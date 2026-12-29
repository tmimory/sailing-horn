// sailing-horn controller.
//
// A single 1 ms tick drives everything: sample and debounce inputs, act on
// button edges, retire finished sequences, then compute the horn and LED
// outputs. There are no sleeps in the control path — sequence timing is
// scheduled from absolute offsets against one start timestamp.
#include <stdio.h>

#include "buttons.h"
#include "config_store.h"
#include "horn.h"
#include "leds.h"
#include "pico/stdlib.h"
#include "protocol.h"
#include "sequence.h"

#define TICK_US 1000u

// If the loop is delayed past this many ticks (a flash write parks the core
// for a few milliseconds), resynchronise instead of trying to catch up with a
// burst of back-to-back ticks.
#define TICK_RESYNC_LIMIT 10

static void tick(uint64_t now_us) {
    buttons_tick();

    // Sequence buttons. Pressing one starts or restarts that sequence.
    if (button_take_press(BTN_5MIN)) sequence_start(SEQ_5MIN, now_us);
    if (button_take_press(BTN_3MIN)) sequence_start(SEQ_3MIN, now_us);

    horn_service_button(now_us);
    sequence_tick(now_us);

    // Single decision point for the relay; checks hard stop first.
    horn_update(now_us);
    leds_update(now_us);
}

int main(void) {
    stdio_init_all();  // USB CDC, per the CMake stdio settings

    // Outputs first, so the relay is driven low before anything else runs.
    horn_init();
    leds_init();
    buttons_init();
    sequence_init();
    config_store_init();
    protocol_init();

    uint64_t next_tick = time_us_64();
    for (;;) {
        uint64_t now = time_us_64();
        if (now >= next_tick) {
            next_tick += TICK_US;
            if (now > next_tick + (uint64_t)TICK_US * TICK_RESYNC_LIMIT) {
                next_tick = now + TICK_US;
            }
            tick(now);
        }
        protocol_poll(now);
    }
}
