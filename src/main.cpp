// Chain test for soldering and mapping the 30 tie LEDs (GPIO4, RGB order).
//
// Auto mode (default):
//   Walk: LEDs light one by one. The current LED is bright white, earlier ones dim
//   green, and the index is printed over serial. If the chain stops at LED N, the
//   joint between N and N+1 (DOUT of N -> DIN of N+1) is the first suspect.
//   Then all LEDs show red, green and blue for 1 s each, and the walk restarts.
//
// Serial commands (type in the serial monitor and press Enter):
//   <number>  light only that LED (solo mode), e.g. "12"
//   a         back to auto mode
//
// The onboard LED blinks dim blue as a heartbeat, so you can see the firmware runs
// even if no chain LED lights.
#include <Arduino.h>
#include <FastLED.h>

#define DATA_PIN 4
#define NUM_LEDS 30
#define ONBOARD_DATA_PIN 21

// Lower than the 500 mA cap of the final build, because during soldering the LEDs
// are powered from USB through the board's 5V pin.
#define TEST_MAX_MA 300
#define BRIGHTNESS 60

#define WALK_STEP_MS 400
#define COLOUR_STEP_MS 1000

CRGB leds[NUM_LEDS];
CRGB onboardLed[1];

enum class Phase { Walk, Colours, Solo };
Phase phase = Phase::Walk;
int walkIndex = 0;
int colourIndex = 0;
int soloIndex = 0;
uint32_t lastStepMs = 0;

const CRGB TEST_COLOURS[] = {CRGB::Red, CRGB::Green, CRGB::Blue};
const char *TEST_COLOUR_NAMES[] = {"RED", "GREEN", "BLUE"};
const int NUM_TEST_COLOURS = 3;

void startWalk() {
  phase = Phase::Walk;
  walkIndex = 0;
  Serial.println("--- Walk: LEDs light one by one ---");
}

void showWalkStep() {
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  for (int i = 0; i < walkIndex; i++) {
    leds[i] = CRGB(0, 40, 0);  // dim green: already passed
  }
  leds[walkIndex] = CRGB::White;
  Serial.printf("LED %d\n", walkIndex);
}

void showColourStep() {
  fill_solid(leds, NUM_LEDS, TEST_COLOURS[colourIndex]);
  Serial.printf("All LEDs should be %s\n", TEST_COLOUR_NAMES[colourIndex]);
}

void showSolo() {
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  leds[soloIndex] = CRGB::White;
  Serial.printf("Solo: only LED %d is on. Type another number, or 'a' for auto.\n",
                soloIndex);
}

void handleSerial() {
  static char buf[8];
  static size_t len = 0;

  while (Serial.available()) {
    char ch = Serial.read();
    if (ch != '\n' && ch != '\r') {
      if (len < sizeof(buf) - 1) buf[len++] = ch;
      continue;
    }
    if (len == 0) continue;
    buf[len] = '\0';
    len = 0;

    if (buf[0] == 'a' || buf[0] == 'A') {
      startWalk();
      showWalkStep();
      lastStepMs = millis();
    } else if (isDigit(buf[0])) {
      int n = atoi(buf);
      if (n >= 0 && n < NUM_LEDS) {
        phase = Phase::Solo;
        soloIndex = n;
        showSolo();
      } else {
        Serial.printf("Index must be 0-%d\n", NUM_LEDS - 1);
      }
    } else {
      Serial.println("Unknown command. Type a number or 'a'.");
    }
  }
}

void updateAuto(uint32_t now) {
  if (phase == Phase::Walk) {
    if (now - lastStepMs < WALK_STEP_MS) return;
    lastStepMs = now;
    walkIndex++;
    if (walkIndex < NUM_LEDS) {
      showWalkStep();
    } else {
      phase = Phase::Colours;
      colourIndex = 0;
      showColourStep();
    }
  } else if (phase == Phase::Colours) {
    if (now - lastStepMs < COLOUR_STEP_MS) return;
    lastStepMs = now;
    colourIndex++;
    if (colourIndex < NUM_TEST_COLOURS) {
      showColourStep();
    } else {
      startWalk();
      showWalkStep();
    }
  }
}

void setup() {
  Serial.begin(115200);
  FastLED.addLeds<WS2812, DATA_PIN, RGB>(leds, NUM_LEDS);
  FastLED.addLeds<WS2812, ONBOARD_DATA_PIN, RGB>(onboardLed, 1);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, TEST_MAX_MA);
  FastLED.setBrightness(BRIGHTNESS);

  startWalk();
  showWalkStep();
  lastStepMs = millis();
}

void loop() {
  uint32_t now = millis();

  handleSerial();
  updateAuto(now);

  // Heartbeat: onboard LED dim blue for 100 ms every second.
  onboardLed[0] = (now % 1000 < 100) ? CRGB(0, 0, 80) : CRGB::Black;

  FastLED.show();
  delay(10);  // ~100 updates per second is plenty for a test
}
