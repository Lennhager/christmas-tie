#include "power.h"

#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>

#include "config.h"

namespace {

constexpr gpio_num_t SWITCH_GPIO = (gpio_num_t)POWER_SWITCH_PIN;

// Held low during sleep. Floating, they could pick up noise that the LEDs or the amp
// take for data.
constexpr int QUIET_PINS[] = {LED_DATA_PIN, ONBOARD_LED_PIN, I2S_DOUT_PIN, I2S_BCLK_PIN,
                              I2S_LRC_PIN};

void sleepUntilSwitchedOn() {
  for (int pin : QUIET_PINS) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
    gpio_hold_en((gpio_num_t)pin);
  }
  // Normal pull-ups stop working in deep sleep, so use the one in the RTC part.
  rtc_gpio_init(SWITCH_GPIO);
  rtc_gpio_set_direction(SWITCH_GPIO, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pulldown_dis(SWITCH_GPIO);
  rtc_gpio_pullup_en(SWITCH_GPIO);
  esp_sleep_enable_ext0_wakeup(SWITCH_GPIO, 1);  // 1 = wake when high
  esp_deep_sleep_start();
}

}  // namespace

void powerBegin() {
  // Undo what the sleep set up, in case this is a wake-up.
  for (int pin : QUIET_PINS) gpio_hold_dis((gpio_num_t)pin);
  rtc_gpio_deinit(SWITCH_GPIO);

  pinMode(POWER_SWITCH_PIN, INPUT_PULLUP);
  delay(POWER_SWITCH_DEBOUNCE_MS);  // nothing else is running yet
  if (digitalRead(POWER_SWITCH_PIN) == LOW) sleepUntilSwitchedOn();
}

bool powerSwitchedOff(uint32_t now) {
  static uint32_t lastOnMs = 0;
  if (digitalRead(POWER_SWITCH_PIN) == HIGH) lastOnMs = now;
  return now - lastOnMs >= POWER_SWITCH_DEBOUNCE_MS;
}
