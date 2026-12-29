// The two firmware-controlled sequence button LEDs.
//
// The hard-stop and horn buttons are lit from their own 5V rail and have no
// GPIO, so they do not appear here.
#ifndef LEDS_H
#define LEDS_H

#include <stdint.h>

void leds_init(void);
void leds_update(uint64_t now_us);

#endif  // LEDS_H
