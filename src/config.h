// Pins, limits and defaults. The wiring is described in CLAUDE.md.
#pragma once

// --- LEDs ---
#define LED_DATA_PIN 4
#define ONBOARD_LED_PIN 21
#define NUM_LEDS 30
#define START_BRIGHTNESS_PERCENT 24
#define MIN_START_BRIGHTNESS_PERCENT 8  // for a remembered brightness
// 300 mA while powered from a PC USB port. Final build on battery: 500 mA.
#define LED_MAX_MA 300

// --- Audio (MAX98357A) ---
#define I2S_DOUT_PIN 7
#define I2S_BCLK_PIN 8
#define I2S_LRC_PIN 9
// The amp only accepts 8, 16, 32, 44.1, 48, 88.2 and 96 kHz (not 22.05 or 24).
#define SAMPLE_RATE 44100
// Full scale is about 1.6 W into 8 ohm, too much for the 1 W speaker.
#define MAX_VOLUME_PERCENT 50
#define START_VOLUME_PERCENT 20

// --- Bluetooth ---
#define BLE_NAME "Christmas tie"

// --- On/off switch (to GND, closed = LOW = off) ---
// This way round a broken switch wire leaves the tie on.
#define POWER_SWITCH_PIN 2
#define POWER_SWITCH_DEBOUNCE_MS 50

// --- Nose button (to GND, pressed = LOW) ---
#define BUTTON_PIN 12
#define BUTTON_DEBOUNCE_MS 30
#define BUTTON_HOLD_MS 1000
// Presses closer together than this are counted as one series.
#define BUTTON_SERIES_MS 350
#define BUTTON_PARTY_PRESSES 5
