#include "leds.h"

#include <Arduino.h>
#include <FastLED.h>

#include "audio.h"
#include "config.h"

namespace {

// ---------------------------------------------------------------------------
// LED map
// ---------------------------------------------------------------------------

enum Group : uint8_t { STAR, ANTLER_L, ANTLER_R };
enum Bulb : uint8_t { WHITE, RED, GREEN, YELLOW, BLUE };

struct LedInfo {
  uint8_t x;  // 0 = leftmost, 100 = rightmost, tie seen from the front
  uint8_t y;  // 0 = star, 100 = lowest
  Group group;
  Bulb bulb;
};

// In chain order. Positions come from the walk test video. The antlers are split at
// x = 50. The colours just alternate: the LEDs cover the printed bulbs, so there is
// nothing to match.
const LedInfo LED_MAP[] = {
    {59, 0, STAR, WHITE},        // 0
    {40, 10, ANTLER_L, RED},     // 1
    {74, 16, ANTLER_R, GREEN},   // 2
    {89, 20, ANTLER_R, YELLOW},  // 3
    {29, 22, ANTLER_L, BLUE},    // 4
    {87, 28, ANTLER_R, RED},     // 5
    {47, 29, ANTLER_L, GREEN},   // 6
    {15, 34, ANTLER_L, YELLOW},  // 7
    {73, 36, ANTLER_R, BLUE},    // 8
    {28, 40, ANTLER_L, RED},     // 9
    {10, 47, ANTLER_L, GREEN},   // 10
    {42, 47, ANTLER_L, YELLOW},  // 11
    {68, 46, ANTLER_R, BLUE},    // 12
    {100, 54, ANTLER_R, RED},    // 13
    {41, 54, ANTLER_L, GREEN},   // 14
    {16, 59, ANTLER_L, YELLOW},  // 15
    {35, 65, ANTLER_L, BLUE},    // 16
    {59, 62, ANTLER_R, RED},     // 17
    {94, 64, ANTLER_R, GREEN},   // 18
    {77, 68, ANTLER_R, YELLOW},  // 19
    {34, 73, ANTLER_L, BLUE},    // 20
    {6, 80, ANTLER_L, RED},      // 21
    {0, 88, ANTLER_L, GREEN},    // 22
    {33, 90, ANTLER_L, YELLOW},  // 23
    {61, 85, ANTLER_R, BLUE},    // 24
    {70, 80, ANTLER_R, RED},     // 25
    {94, 82, ANTLER_R, GREEN},   // 26
    {87, 90, ANTLER_R, YELLOW},  // 27
    {71, 97, ANTLER_R, BLUE},    // 28
    {33, 100, ANTLER_L, RED},    // 29
};
static_assert(sizeof(LED_MAP) / sizeof(LED_MAP[0]) == NUM_LEDS);

CRGB bulbColour(Bulb bulb) {
  switch (bulb) {
    case RED: return CRGB(255, 0, 0);
    case GREEN: return CRGB(0, 255, 0);
    case YELLOW: return CRGB(255, 150, 0);
    case BLUE: return CRGB(0, 0, 255);
    case WHITE: break;
  }
  return CRGB(255, 200, 130);  // warm white
}

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

constexpr uint32_t FRAME_MS = 16;  // about 60 frames per second
constexpr uint32_t WALK_STEP_MS = 400;

CRGB leds[NUM_LEDS];
CRGB onboardLed[1];
bool isHealthy = true;

enum class Pattern { Twinkle, Snow, Wave, Calm, Count };
constexpr const char *PATTERN_NAMES[] = {"twinkle", "snow", "wave", "calm"};
static_assert(sizeof(PATTERN_NAMES) / sizeof(PATTERN_NAMES[0]) == (size_t)Pattern::Count);
Pattern pattern = Pattern::Twinkle;
int brightness = START_BRIGHTNESS_PERCENT;
bool showMusic = false;
bool showWalk = false;
bool isOn = true;
uint32_t walkStartMs = 0;

// Brightness of each LED in the music pattern, 0 to 1.
float musicLevel[NUM_LEDS];
uint32_t lastNoteNumber = 0;

constexpr uint32_t FINALE_MS = 4500;
bool showFinale = false;
uint32_t finaleStartMs = 0;

// ---------------------------------------------------------------------------
// Patterns: each one fills the whole chain
// ---------------------------------------------------------------------------

CRGB dimmed(CRGB colour, uint8_t level) { return colour.nscale8_video(level); }

// Now and then a white streak runs from the star down one antler. Drawn on top of the
// twinkling.
void addShootingStar(uint32_t now) {
  constexpr int RUN_MS = 900;
  constexpr int TAIL = 40;
  static uint32_t startMs = 5000;  // the first one comes 5 s after power on
  static Group side = ANTLER_L;

  int32_t elapsed = now - startMs;
  if (elapsed < 0) return;
  if (elapsed > RUN_MS) {
    startMs = now + random16(6000, 14000);
    side = random8(2) ? ANTLER_L : ANTLER_R;
    return;
  }
  const int head = elapsed * (100 + TAIL) / RUN_MS;
  for (int i = 0; i < NUM_LEDS; i++) {
    if (LED_MAP[i].group != side && LED_MAP[i].group != STAR) continue;
    const int behind = head - LED_MAP[i].y;
    if (behind < 0 || behind >= TAIL) continue;
    nblend(leds[i], CRGB(CRGB::White), 255 - behind * 255 / TAIL);
  }
}

// Every bulb fades in and out at its own pace, in a new random colour each time. The
// star sparkles now and then.
void drawTwinkle(uint32_t now) {
  struct Twinkle {
    uint32_t startMs;
    uint16_t periodMs;
    uint8_t hue;
  };
  static Twinkle twinkles[NUM_LEDS];
  static uint8_t sparkle = 0;
  static uint32_t nextSparkleMs = 0;

  if ((int32_t)(now - nextSparkleMs) >= 0) {
    sparkle = 255;
    nextSparkleMs = now + random16(300, 1500);
  }
  sparkle = scale8(sparkle, 225);

  for (int i = 0; i < NUM_LEDS; i++) {
    if (LED_MAP[i].group == STAR) {
      leds[i] = dimmed(bulbColour(WHITE), qadd8(60, sparkle));
      continue;
    }
    Twinkle &t = twinkles[i];
    const uint32_t elapsed = now - t.startMs;
    if (elapsed >= t.periodMs) {  // faded out: start again in another colour
      // Long overdue means the pattern was just switched on. Then start at a random
      // point in the fade, so the bulbs do not all blink together.
      const bool justSwitchedOn = elapsed >= 2u * t.periodMs;
      t.periodMs = random16(2000, 4500);
      t.startMs = justSwitchedOn ? now - random16(t.periodMs) : now;
      t.hue += random8(40, 216);  // always clearly different from the last one
    }
    const uint8_t wave = sin8((now - t.startMs) * 256 / t.periodMs + 192);  // dark at 0
    leds[i] = dimmed(CHSV(t.hue, 255, 255), scale8(wave, wave));
  }
  addShootingStar(now);
}

// White and icy blue flakes drift down over a faint blue glow.
void drawSnow(uint32_t frameMs) {
  struct Flake {
    float x, y, speed;  // speed in map units per second
    bool icy;
  };
  constexpr int NUM_FLAKES = 7;
  constexpr float RADIUS = 17.0f;  // about the distance between LEDs
  static Flake flakes[NUM_FLAKES];
  static bool started = false;

  for (Flake &f : flakes) {
    f.y += f.speed * frameMs / 1000.0f;
    if (!started || f.y > 100.0f + RADIUS) {
      f.x = random8(101);
      f.y = started ? -RADIUS : (float)random8(101);
      f.speed = random8(22, 42);
      f.icy = random8(2);
    }
  }
  started = true;

  for (int i = 0; i < NUM_LEDS; i++) {
    leds[i] = LED_MAP[i].group == STAR ? CRGB(70, 90, 110) : CRGB(0, 6, 24);
    for (const Flake &f : flakes) {
      const float distance = hypotf(LED_MAP[i].x - f.x, LED_MAP[i].y - f.y);
      if (distance >= RADIUS) continue;
      const CRGB colour = f.icy ? CRGB(60, 140, 255) : CRGB(220, 230, 255);
      nblend(leds[i], colour, (uint8_t)(255.0f * (1.0f - distance / RADIUS)));
    }
  }
}

// Bands of colour running from the star down.
void drawWave(uint32_t now) {
  static const CRGBPalette16 palette(bulbColour(RED), bulbColour(YELLOW),
                                     bulbColour(GREEN), bulbColour(BLUE));
  for (int i = 0; i < NUM_LEDS; i++) {
    const uint8_t position = LED_MAP[i].y * 2 - now / 12;  // wraps every 3 s
    leds[i] = ColorFromPalette(palette, position);
  }
}

// Steady warm glow with a slowly pulsing star.
void drawCalm(uint32_t) {
  for (int i = 0; i < NUM_LEDS; i++) {
    const uint8_t level = LED_MAP[i].group == STAR ? beatsin8(20, 60, 255) : 110;
    leds[i] = dimmed(CRGB(255, 140, 45), level);
  }
}

// Each note lights the bulbs at its height (low notes low, high notes high), and
// they fade until the next one. The star lights up on long notes.
void drawMusic(uint32_t frameMs) {
  constexpr int LOWEST_MIDI = 72;   // range of the songs after transposing
  constexpr int HIGHEST_MIDI = 86;
  constexpr int LOWEST_Y = 90;
  constexpr int HIGHEST_Y = 15;
  constexpr int BAND = 18;
  constexpr int LONG_NOTE_EIGHTHS = 4;

  const float fade = expf(-(float)frameMs / 250.0f);
  for (float &level : musicLevel) level *= fade;

  const AudioNote note = audioLatestNote();
  if (note.number != lastNoteNumber) {
    lastNoteNumber = note.number;
    const int midi = constrain((int)note.midi, LOWEST_MIDI, HIGHEST_MIDI);
    const int noteY = map(midi, LOWEST_MIDI, HIGHEST_MIDI, LOWEST_Y, HIGHEST_Y);
    for (int i = 0; i < NUM_LEDS; i++) {
      const bool hit = LED_MAP[i].group == STAR ? note.eighths >= LONG_NOTE_EIGHTHS
                                                : abs(LED_MAP[i].y - noteY) <= BAND;
      if (hit) musicLevel[i] = 1.0f;
    }
  }

  for (int i = 0; i < NUM_LEDS; i++) {
    const uint8_t level = 20 + (uint8_t)(musicLevel[i] * 235.0f);  // never fully dark
    leds[i] = dimmed(bulbColour(LED_MAP[i].bulb), level);
  }
}

// Party: a fast rainbow, with white sparks on every note. Only a few LEDs flash at a
// time on purpose: the whole tie strobing could be unpleasant or trigger seizures.
void drawParty(uint32_t now, uint32_t frameMs) {
  constexpr int SPARKS = 5;
  const float fade = expf(-(float)frameMs / 120.0f);
  for (float &level : musicLevel) level *= fade;

  const AudioNote note = audioLatestNote();
  if (note.number != lastNoteNumber) {
    lastNoteNumber = note.number;
    for (int n = 0; n < SPARKS; n++) musicLevel[random8(NUM_LEDS)] = 1.0f;
  }

  for (int i = 0; i < NUM_LEDS; i++) {
    const uint8_t hue = LED_MAP[i].y * 2 + LED_MAP[i].x - now / 4;
    leds[i] = CHSV(hue, 255, 170);
    nblend(leds[i], CRGB(CRGB::White), (uint8_t)(musicLevel[i] * 255.0f));
  }
}

// End of a song: light bursts down from the star, then sparkles that die out.
void drawFinale(uint32_t now, uint32_t frameMs) {
  constexpr uint32_t BURST_MS = 700;
  static CRGB colours[NUM_LEDS];
  static int lastFront = 0;

  const uint32_t elapsed = now - finaleStartMs;
  if (elapsed >= FINALE_MS) {
    showFinale = false;
    return;
  }

  const float fade = expf(-(float)frameMs / 220.0f);
  for (float &level : musicLevel) level *= fade;

  if (elapsed < BURST_MS) {
    const int front = elapsed * 110 / BURST_MS;
    if (front < lastFront) lastFront = 0;  // a new finale
    for (int i = 0; i < NUM_LEDS; i++) {
      if (LED_MAP[i].y < lastFront || LED_MAP[i].y > front) continue;
      musicLevel[i] = 1.0f;
      colours[i] = CRGB(255, 210, 140);
    }
    lastFront = front;
  } else {
    lastFront = 0;
    // Fewer and fewer new sparkles, none in the last half second.
    const int timeLeft = (int)(FINALE_MS - 500) - (int)elapsed;
    const uint8_t chance = timeLeft > 0 ? 1 + timeLeft * 12 / (int)FINALE_MS : 0;
    for (int i = 0; i < NUM_LEDS; i++) {
      if (random8() >= chance) continue;
      musicLevel[i] = 1.0f;
      colours[i] = random8(3) == 0 ? CRGB(CRGB::White) : CRGB(CHSV(random8(), 255, 255));
    }
  }

  for (int i = 0; i < NUM_LEDS; i++) {
    leds[i] = dimmed(colours[i], (uint8_t)(musicLevel[i] * 255.0f));
  }
}

// Test: current LED white, earlier ones dim green, in chain order.
void drawWalk(uint32_t now) {
  const int current = ((now - walkStartMs) / WALK_STEP_MS) % NUM_LEDS;
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  for (int i = 0; i < current; i++) leds[i] = CRGB(0, 40, 0);
  leds[current] = CRGB::White;
}

// Switches the music pattern on when a song starts and off when it ends, and starts the
// finale on the last note.
void followMusic(uint32_t now) {
  static int lastSong = -1;
  static uint32_t lastFinale = 0;

  const int song = audioCurrentSong();
  if (song != lastSong) {
    showMusic = song >= 0;
    if (showMusic) showFinale = false;  // a new song cuts the old finale short
  }
  lastSong = song;

  const uint32_t finale = audioFinaleCount();
  if (finale != lastFinale) {
    showFinale = true;
    finaleStartMs = now;
  }
  lastFinale = finale;
}

}  // namespace

void ledsBegin() {
  FastLED.addLeds<WS2812, LED_DATA_PIN, RGB>(leds, NUM_LEDS);
  FastLED.addLeds<WS2812, ONBOARD_LED_PIN, RGB>(onboardLed, 1);
  FastLED.setMaxPowerInVoltsAndMilliamps(5, LED_MAX_MA);
  ledsSetBrightness(START_BRIGHTNESS_PERCENT);
}

void ledsUpdate(uint32_t now) {
  static uint32_t lastFrameMs = 0;
  const uint32_t frameMs = now - lastFrameMs;
  if (frameMs < FRAME_MS) return;
  lastFrameMs = now;

  followMusic(now);

  if (!isOn) {
    fill_solid(leds, NUM_LEDS, CRGB::Black);
  } else if (showWalk) {
    drawWalk(now);
  } else if (showFinale) {
    drawFinale(now, frameMs);
  } else if (showMusic && audioCurrentSong() == audioPartySong()) {
    drawParty(now, frameMs);
  } else if (showMusic) {
    drawMusic(frameMs);
  } else {
    switch (pattern) {
      case Pattern::Snow: drawSnow(frameMs); break;
      case Pattern::Wave: drawWave(now); break;
      case Pattern::Calm: drawCalm(now); break;
      default: drawTwinkle(now); break;
    }
  }

  const CRGB heartbeat = isHealthy ? CRGB(0, 0, 80) : CRGB(80, 0, 0);
  onboardLed[0] = (now % 1000 < 100) ? heartbeat : CRGB(CRGB::Black);
  FastLED.show();
}

void ledsNextPattern() {
  if (showWalk) {
    showWalk = false;
  } else if (showFinale || showMusic) {
    showFinale = false;
    showMusic = false;
  } else {
    pattern = (Pattern)(((int)pattern + 1) % (int)Pattern::Count);
  }
}

int ledsPatternCount() { return (int)Pattern::Count; }

const char *ledsPatternNameOf(int index) { return PATTERN_NAMES[index]; }

void ledsSetPattern(int index) {
  if (index < 0 || index >= ledsPatternCount()) return;
  showWalk = false;
  showFinale = false;
  showMusic = false;
  pattern = (Pattern)index;
}

int ledsPattern() { return (int)pattern; }

void ledsSetOn(bool on) { isOn = on; }

bool ledsIsOn() { return isOn; }

void ledsSetBrightness(int percent) {
  brightness = constrain(percent, 1, 100);
  FastLED.setBrightness(brightness * 255 / 100);
}

int ledsBrightness() { return brightness; }

void ledsToggleWalk() {
  showWalk = !showWalk;
  walkStartMs = millis();
}

const char *ledsPatternName() {
  if (!isOn) return "off";
  if (showWalk) return "walk test";
  if (showFinale) return "finale";
  if (showMusic) return audioCurrentSong() == audioPartySong() ? "party" : "music";
  return PATTERN_NAMES[(int)pattern];
}

void ledsBlackout() {
  fill_solid(leds, NUM_LEDS, CRGB::Black);
  onboardLed[0] = CRGB::Black;
  FastLED.show();
}

void ledsSetHealthy(bool healthy) { isHealthy = healthy; }
