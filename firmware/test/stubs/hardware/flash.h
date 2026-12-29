#pragma once
#include <stdint.h>
#include <stddef.h>
#define FLASH_SECTOR_SIZE 4096u
#define XIP_BASE 0x10000000u
#define PICO_FLASH_SIZE_BYTES (4u * 1024u * 1024u)
void flash_range_erase(uint32_t offset, size_t count);
void flash_range_program(uint32_t offset, const uint8_t *data, size_t count);
