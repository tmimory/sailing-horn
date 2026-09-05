#pragma once
#include <stdint.h>
#include <stdbool.h>
#define GPIO_IN 0
#define GPIO_OUT 1
void gpio_init(uint32_t gpio);
void gpio_set_dir(uint32_t gpio, int out);
void gpio_pull_up(uint32_t gpio);
bool gpio_get(uint32_t gpio);
void gpio_put(uint32_t gpio, bool value);
