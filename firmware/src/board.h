// Pin map for the sailing-horn controller. See CLAUDE.md for the wiring table.
#ifndef BOARD_H
#define BOARD_H

// Button LEDs. Active high: drive high to illuminate. All four are driven at
// 8mA rather than the 4mA reset default, to cover a ~5-10mA lamp.
#define PIN_LED_3MIN 2   // physical pin 4
#define PIN_LED_HORN 3   // physical pin 5
#define PIN_LED_5MIN 4   // physical pin 6
#define PIN_LED_STOP 5   // physical pin 7

// Button inputs. Active low with an internal pull-up: a press reads 0.
// An open or broken wire therefore reads as *not pressed* — see the hard-stop
// caveat in CLAUDE.md.
#define PIN_BTN_3MIN 6   // physical pin 9
#define PIN_BTN_5MIN 8   // physical pin 11
#define PIN_BTN_HORN 10  // physical pin 14
#define PIN_BTN_STOP 12  // physical pin 16

// Horn relay. Active high: high = horn sounding.
#define PIN_HORN_RELAY 20  // physical pin 26

#endif  // BOARD_H
