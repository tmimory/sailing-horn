// Pin map for the sailing-horn controller. See CLAUDE.md for the wiring table.
#ifndef BOARD_H
#define BOARD_H

// Sequence button LEDs. Active high: drive high to illuminate.
#define PIN_LED_3MIN 2   // physical pin 4
#define PIN_LED_5MIN 4   // physical pin 6

// Button inputs. Active low with an internal pull-up: a press reads 0.
// An open or broken wire therefore reads as *not pressed* — see the hard-stop
// caveat in CLAUDE.md.
#define PIN_BTN_3MIN 6   // physical pin 9
#define PIN_BTN_5MIN 8   // physical pin 11
#define PIN_BTN_HORN 10  // physical pin 14
#define PIN_BTN_STOP 12  // physical pin 16

// Horn relay. Active high: high = horn sounding.
#define PIN_HORN_RELAY 20  // physical pin 26

// The hard-stop and horn-while-held buttons are lit from their own 5V rail.
// There is no GPIO for their illumination and firmware cannot control it.

#endif  // BOARD_H
