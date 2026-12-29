// Generic sequence runner.
//
// Everything is scheduled from a single sequence-start timestamp using the
// absolute offsets in the configuration. Nothing accumulates sleeps, so blast
// duration and loop overhead cannot drift the schedule — in racing the signal
// times are authoritative.
#ifndef SEQUENCE_H
#define SEQUENCE_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"

void sequence_init(void);

// Starts (or restarts) a sequence, anchoring it to now_us.
void sequence_start(seq_index_t which, uint64_t now_us);

void sequence_abort(void);

bool sequence_running(void);
seq_index_t sequence_current(void);
uint32_t sequence_elapsed_ms(uint64_t now_us);

// Retires the sequence once its last blast has ended. Call once per tick.
void sequence_tick(uint64_t now_us);

// Whether the running sequence wants the horn on right now. This is an input
// to the horn decision, never a direct actuation — see horn.c.
bool sequence_horn_active(uint64_t now_us);

// Whether the given sequence's button LED should be lit right now.
bool sequence_led_active(seq_index_t which, uint64_t now_us);

#endif  // SEQUENCE_H
