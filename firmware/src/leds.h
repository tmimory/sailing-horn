// The four button LEDs.
//
// The sequence LEDs show their sequence's configured pattern. The horn and
// hard-stop LEDs are not configurable: the horn LED mirrors the relay, and the
// hard-stop LED is lit whenever there is something to stop.
#ifndef LEDS_H
#define LEDS_H

#include <stdint.h>

void leds_init(void);
void leds_update(uint64_t now_us);

#endif  // LEDS_H
