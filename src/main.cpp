// LED test: a moving rainbow along the whole chain.
#include <Arduino.h>
#include <FastLED.h>

#define DATA_PIN 4
#define NUM_LEDS 25

CRGB leds[NUM_LEDS];

void setup() {
  Serial.begin(115200);
  FastLED.addLeds<WS2812, DATA_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, 500);
  FastLED.setBrightness(60);
}

void loop() {
  static uint8_t hue = 0;
  fill_rainbow(leds, NUM_LEDS, hue++, 10);
  FastLED.show();
  delay(20);
}
