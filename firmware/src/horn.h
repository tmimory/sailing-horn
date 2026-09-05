// The one place the horn relay is driven.
//
// Every horn decision routes through horn_update(), which checks hard stop
// first. No other module touches PIN_HORN_RELAY, so no future code path can
// sound the horn around hard stop.
#ifndef HORN_H
#define HORN_H

#include <stdbool.h>
#include <stdint.h>

void horn_init(void);

// Applies the horn button according to its configured behavior. Call once per
// tick, before horn_update().
void horn_service_button(uint64_t now_us);

// Requests a manual blast from a source other than the button (the RUN/STOP
// protocol commands). Subject to the same precedence as everything else.
void horn_request_manual(bool on, uint64_t now_us);

// Computes the relay state and drives the pin. Call once per tick, last.
void horn_update(uint64_t now_us);

bool horn_is_on(void);

#endif  // HORN_H
