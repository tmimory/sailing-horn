#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#define PICO_ERROR_TIMEOUT (-1)
#define PICO_OK 0
void stdio_init_all(void);
uint64_t time_us_64(void);
int getchar_timeout_us(uint32_t us);
