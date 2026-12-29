#include "config_store.h"

#include <string.h>

#include "crc32.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pico/flash.h"

#define CONFIG_MAGIC 0x4E524F48u  // "HORN" little-endian

typedef struct {
    uint32_t magic;
    uint32_t schema_version;
    uint32_t payload_len;
    uint32_t crc;  // over the payload bytes that follow
} config_header_t;

typedef struct {
    config_header_t header;
    config_t payload;
} config_record_t;

_Static_assert(sizeof(config_record_t) <= FLASH_SECTOR_SIZE,
               "configuration record must fit in one flash sector");

// The last sector of flash. Reserved for configuration and never linked into
// the program image.
#define CONFIG_FLASH_OFFSET (PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)
#define CONFIG_FLASH_ADDR ((const uint8_t *)(XIP_BASE + CONFIG_FLASH_OFFSET))

static config_t g_active;
static config_source_t g_source = CONFIG_SOURCE_DEFAULTS;

// Arguments for the flash-safe callback below.
typedef struct {
    const uint8_t *page_buf;
} flash_write_ctx_t;

// Runs with interrupts disabled and the other core parked. Nothing here may
// touch XIP-resident code or data.
static void flash_write_callback(void *param) {
    const flash_write_ctx_t *ctx = (const flash_write_ctx_t *)param;
    flash_range_erase(CONFIG_FLASH_OFFSET, FLASH_SECTOR_SIZE);
    flash_range_program(CONFIG_FLASH_OFFSET, ctx->page_buf, FLASH_SECTOR_SIZE);
}

static bool read_stored(config_t *out) {
    config_header_t header;
    memcpy(&header, CONFIG_FLASH_ADDR, sizeof(header));

    if (header.magic != CONFIG_MAGIC) return false;
    if (header.payload_len != sizeof(config_t)) return false;
    // A record written by a newer schema is intentionally treated as unusable
    // rather than guessed at.
    if (header.schema_version != CONFIG_SCHEMA_VERSION) return false;

    config_t payload;
    memcpy(&payload, CONFIG_FLASH_ADDR + sizeof(config_header_t), sizeof(payload));
    if (crc32(&payload, sizeof(payload)) != header.crc) return false;
    if (config_validate(&payload) != NULL) return false;

    *out = payload;
    return true;
}

void config_store_init(void) {
    if (read_stored(&g_active)) {
        g_source = CONFIG_SOURCE_FLASH;
    } else {
        config_load_defaults(&g_active);
        g_source = CONFIG_SOURCE_DEFAULTS;
    }
}

const config_t *config_active(void) { return &g_active; }

config_source_t config_active_source(void) { return g_source; }

const char *config_store_commit(const config_t *cfg) {
    const char *err = config_validate(cfg);
    if (err) return err;

    // Build the whole sector in RAM. flash_range_program writes whole pages,
    // and the erased remainder stays 0xFF.
    static uint8_t sector[FLASH_SECTOR_SIZE];
    memset(sector, 0xFF, sizeof(sector));

    config_record_t *record = (config_record_t *)sector;
    record->header.magic = CONFIG_MAGIC;
    record->header.schema_version = CONFIG_SCHEMA_VERSION;
    record->header.payload_len = sizeof(config_t);
    record->header.crc = crc32(cfg, sizeof(*cfg));
    record->payload = *cfg;

    flash_write_ctx_t ctx = {.page_buf = sector};
    int rc = flash_safe_execute(flash_write_callback, &ctx, UINT32_MAX);
    if (rc != PICO_OK) return "flash write";

    // Read back and re-verify before letting this configuration run anything.
    config_t verified;
    if (!read_stored(&verified)) return "verify";
    if (memcmp(&verified, cfg, sizeof(config_t)) != 0) return "verify";

    g_active = verified;
    g_source = CONFIG_SOURCE_FLASH;
    return NULL;
}
