// On/off slide switch. Off = deep sleep: no lights, sound, Bluetooth or USB serial.
// The 5 V rail stays live, so this is not a replacement for unplugging the power.
#pragma once

#include <stdint.h>

// Call first in setup(). Goes to sleep, and does not return, if the switch is off.
// Sliding the switch on wakes the chip, which then starts from setup() again.
void powerBegin();

bool powerSwitchedOff(uint32_t now);  // debounced; call often
