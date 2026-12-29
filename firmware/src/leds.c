#include "leds.h"

#include "board.h"
#include "buttons.h"
#include "hardware/gpio.h"
#include "horn.h"
#include "sequence.h"

static const uint32_t LED_PINS[] = {PIN_LED_3MIN, PIN_LED_5MIN, PIN_LED_HORN, PIN_LED_STOP};

void leds_init(void) {
    for (unsigned i = 0; i < sizeof(LED_PINS) / sizeof(LED_PINS[0]); i++) {
        gpio_init(LED_PINS[i]);
        gpio_set_dir(LED_PINS[i], GPIO_OUT);
        // The 4mA reset default is marginal for these lamps.
        gpio_set_drive_strength(LED_PINS[i], GPIO_DRIVE_STRENGTH_8MA);
        gpio_put(LED_PINS[i], false);
    }
}

void leds_update(uint64_t now_us) {
    // All active high. Called after horn_update(), so horn_is_on() is this
    // tick's relay state rather than the previous one's.
    gpio_put(PIN_LED_5MIN, sequence_led_active(SEQ_5MIN, now_us));
    gpio_put(PIN_LED_3MIN, sequence_led_active(SEQ_3MIN, now_us));

    // Follows the relay, so it also lights during a sequence's blasts.
    gpio_put(PIN_LED_HORN, horn_is_on());

    // Lit whenever hard stop has something to act on, and while it is held.
    // Never configurable, in keeping with the button itself.
    gpio_put(PIN_LED_STOP, sequence_running() || button_down(BTN_STOP));
}
