// Persistence for the configuration, in a reserved flash sector.
//
// The stored record is versioned and CRC-checked. When it is absent, corrupt,
// or written by a newer schema version, the firmware falls back to built-in
// defaults so the device always comes up usable.
#ifndef CONFIG_STORE_H
#define CONFIG_STORE_H

#include <stdbool.h>

#include "config.h"

typedef enum {
    CONFIG_SOURCE_FLASH = 0,
    CONFIG_SOURCE_DEFAULTS = 1,
} config_source_t;

// Reads the reserved sector into the active configuration, falling back to
// defaults. Call once at startup, before anything reads config_active().
void config_store_init(void);

const config_t *config_active(void);
config_source_t config_active_source(void);

// Erase, program, read back, and re-verify the reserved sector, then swap the
// active configuration. Returns NULL on success, else a short failure reason.
//
// The read-back is the point: a configuration only becomes active after it has
// been proven to be intact in flash, so a half-written sector is never left
// running the horn.
const char *config_store_commit(const config_t *cfg);

#endif  // CONFIG_STORE_H
