#ifndef CRC32_H
#define CRC32_H

#include <stddef.h>
#include <stdint.h>

// CRC-32 (IEEE 802.3): reflected, init 0xFFFFFFFF, final xor 0xFFFFFFFF.
// Table-less; this runs over a few hundred bytes at most.
uint32_t crc32(const void *data, size_t len);

#endif  // CRC32_H
