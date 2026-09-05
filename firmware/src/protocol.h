// USB CDC request/response protocol. See protocol/PROTOCOL.md — that file and
// this one must change together.
#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

void protocol_init(void);

// Drains whatever the host has sent and answers any complete lines. Call from
// the main loop; never blocks.
void protocol_poll(uint64_t now_us);

#endif  // PROTOCOL_H
