#include "leds.h"

#include "board.h"
#include "hardware/gpio.h"
#include "sequence.h"

void leds_init(void) {
    gpio_init(PIN_LED_3MIN);
    gpio_set_dir(PIN_LED_3MIN, GPIO_OUT);
    gpio_put(PIN_LED_3MIN, false);

    gpio_init(PIN_LED_5MIN);
    gpio_set_dir(PIN_LED_5MIN, GPIO_OUT);
    gpio_put(PIN_LED_5MIN, false);
}

void leds_update(uint64_t now_us) {
    // Active high. The running sequence shows its pattern; the other is off,
    // which sequence_led_active() already encodes.
    gpio_put(PIN_LED_5MIN, sequence_led_active(SEQ_5MIN, now_us));
    gpio_put(PIN_LED_3MIN, sequence_led_active(SEQ_3MIN, now_us));
}
