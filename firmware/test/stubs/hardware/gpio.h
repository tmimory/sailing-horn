#pragma once
#include <stdint.h>
#include <stdbool.h>
#define GPIO_IN 0
#define GPIO_OUT 1
enum gpio_drive_strength {
    GPIO_DRIVE_STRENGTH_2MA = 0,
    GPIO_DRIVE_STRENGTH_4MA = 1,
    GPIO_DRIVE_STRENGTH_8MA = 2,
    GPIO_DRIVE_STRENGTH_12MA = 3,
};
void gpio_init(uint32_t gpio);
void gpio_set_dir(uint32_t gpio, int out);
void gpio_set_drive_strength(uint32_t gpio, enum gpio_drive_strength drive);
void gpio_pull_up(uint32_t gpio);
bool gpio_get(uint32_t gpio);
void gpio_put(uint32_t gpio, bool value);
