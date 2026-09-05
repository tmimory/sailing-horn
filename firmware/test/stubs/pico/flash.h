#pragma once
#include <stdint.h>
int flash_safe_execute(void (*func)(void *), void *param, uint32_t timeout_ms);
#define PICO_OK 0
