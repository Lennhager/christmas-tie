// Onboard LED test (Waveshare ESP32-S3-Zero, WS2812 on GPIO21).
// Shows red, green, blue and white for 1 s each and prints the expected colour,
// so a wrong colour order is easy to spot.
#include <Arduino.h>
#include <FastLED.h>

#define DATA_PIN 21
#define NUM_LEDS 1

CRGB leds[NUM_LEDS];

struct TestColour {
  CRGB colour;
  const char *name;
};

const TestColour TEST_COLOURS[] = {
    {CRGB::Red, "RED"},
    {CRGB::Green, "GREEN"},
    {CRGB::Blue, "BLUE"},
    {CRGB::White, "WHITE"},
};
const size_t NUM_TEST_COLOURS = sizeof(TEST_COLOURS) / sizeof(TEST_COLOURS[0]);

void setup() {
  Serial.begin(115200);
  // The S3-Zero's onboard LED is RGB (tested 2026-12-14), unlike most WS2812s.
  FastLED.addLeds<WS2812, DATA_PIN, RGB>(leds, NUM_LEDS);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, 500);
  FastLED.setBrightness(60);
}

void loop() {
  static size_t step = 0;
  const TestColour &c = TEST_COLOURS[step];

  leds[0] = c.colour;
  FastLED.show();
  Serial.printf("LED should be %s\n", c.name);

  step = (step + 1) % NUM_TEST_COLOURS;
  delay(1000);
}
