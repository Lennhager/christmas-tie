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

// "mix" goes through all the ones before "colour".
enum class Pattern {
  Twinkle, Snow, Wave, Calm, Sparkle, Candy, Chase, Rainbow, Aurora, Fire, Fireflies, Ripple,
  Fireworks, Colour, Mix, Count
};
constexpr const char *PATTERN_NAMES[] = {
    "twinkle", "snow", "wave", "calm", "sparkle", "candy", "chase", "rainbow", "aurora", "fire",
    "fireflies", "ripple", "fireworks", "colour", "mix"};
static_assert(sizeof(PATTERN_NAMES) / sizeof(PATTERN_NAMES[0]) == (size_t)Pattern::Count);
Pattern pattern = Pattern::Twinkle;
int brightness = START_BRIGHTNESS_PERCENT;
bool showMusic = false;
bool showWalk = false;
bool isOn = true;
uint32_t walkStartMs = 0;
CRGB chosenColour = CRGB(255, 60, 0);

Trick trick = Trick::None;
uint32_t trickStartMs = 0;
uint32_t trickMs = 0;

// How the lights follow a song. The next song gets the next one.
enum class MusicStyle { Notes, Rings, Beat, Meter, Count };
MusicStyle musicStyle = MusicStyle::Meter;
uint32_t lastKeyMs = 0;  // last note played live from the phone
bool hasPlayedKeys = false;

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

// 0 to 1 becomes 0 to 255.
uint8_t toLevel(float strength) { return (uint8_t)(constrain(strength, 0.0f, 1.0f) * 255.0f); }

// Distance on the real tie, where the LEDs cover an area that is taller than it is wide.
float distanceTo(int led, float x, float y) {
  constexpr float WIDTH = 0.6f;
  return hypotf((LED_MAP[led].x - x) * WIDTH, LED_MAP[led].y - y);
}

// 1 on the line, 0 at `width` away from it.
float closeness(float distance, float width) { return max(0.0f, 1.0f - fabsf(distance) / width); }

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

// Gold and white sparks over a faint warm glow.
void drawSparkle(uint32_t frameMs) {
  static float level[NUM_LEDS];
  static bool isGold[NUM_LEDS];
  const float fade = expf(-(float)frameMs / 380.0f);
  for (int i = 0; i < NUM_LEDS; i++) {
    level[i] *= fade;
    if (random16(2600) < frameMs) {  // about every 2.6 s per LED
      level[i] = 1.0f;
      isGold[i] = random8(3) > 0;
    }
    leds[i] = CRGB(34, 17, 4);
    nblend(leds[i], isGold[i] ? CRGB(255, 170, 60) : CRGB(CRGB::White), toLevel(level[i]));
  }
}

// Red and white stripes winding down, like a candy cane.
void drawCandy(uint32_t now) {
  for (int i = 0; i < NUM_LEDS; i++) {
    const uint8_t position = LED_MAP[i].y * 4 + LED_MAP[i].x * 2 - now / 12;
    const uint8_t wave = sin8(position);
    const uint8_t white = wave < 96 ? 0 : wave > 160 ? 255 : (wave - 96) * 4;
    leds[i] = blend(CRGB(255, 0, 0), CRGB(170, 155, 135), white);
  }
}

// Old-fashioned running lights: every third bulb is bright, and the bright ones move on.
void drawChase(uint32_t now) {
  constexpr uint32_t STEP_MS = 420;
  const int step = now / STEP_MS;
  const uint8_t progress = (now % STEP_MS) * 255 / STEP_MS;
  for (int i = 0; i < NUM_LEDS; i++) {
    const int phase = (i + step) % 3;
    const uint8_t level = phase == 0 ? 255 - progress : phase == 2 ? progress : 0;
    leds[i] = dimmed(bulbColour(LED_MAP[i].bulb), qadd8(22, level));
  }
}

// A colour wheel turning around the middle of the antlers.
void drawRainbow(uint32_t now) {
  for (int i = 0; i < NUM_LEDS; i++) {
    const float angle = atan2f(LED_MAP[i].y - 52.0f, (LED_MAP[i].x - 50.0f) * 0.6f);
    const uint8_t hue = (int)(angle * 256.0f / TWO_PI) + now / 14;
    leds[i] = CHSV(hue, 255, 230);
  }
}

// Northern lights: slow green and violet curtains.
void drawAurora(uint32_t now) {
  for (int i = 0; i < NUM_LEDS; i++) {
    const int x = LED_MAP[i].x, y = LED_MAP[i].y;
    const uint8_t light = inoise8(x * 5, y * 2, now / 9);
    const uint8_t tint = inoise8(x * 3 + 5000, y * 3, now / 17);
    const uint8_t level = map(constrain(light, 65, 150), 65, 150, 35, 255);
    const uint8_t hue = map(constrain(tint, 70, 185), 70, 185, 88, 200);
    leds[i] = LED_MAP[i].group == STAR ? CRGB(90, 110, 120) : CRGB(CHSV(hue, 225, level));
  }
}

// An open fire, hottest at the bottom.
void drawFire(uint32_t now) {
  for (int i = 0; i < NUM_LEDS; i++) {
    const int x = LED_MAP[i].x, y = LED_MAP[i].y;
    const uint8_t flame = inoise8(x * 9, y * 7 + now / 2, now / 5);
    const uint8_t cooling = (100 - y) * 115 / 100;
    leds[i] = HeatColor(qsub8(qadd8(flame, 55), cooling));
  }
}

// A few fireflies drift around in the dark.
void drawFireflies(uint32_t now, uint32_t frameMs) {
  struct Fly {
    float x, y, angle;
    uint32_t startMs;
    uint16_t lifeMs;
  };
  constexpr float SPEED = 11.0f;  // map units per second
  static Fly flies[6];

  fill_solid(leds, NUM_LEDS, CRGB(0, 3, 7));
  for (Fly &f : flies) {
    uint32_t age = now - f.startMs;
    if (age >= f.lifeMs) {
      f = {(float)random8(101), (float)random8(101), random8() / 40.0f, now,
           random16(1800, 4200)};
      age = 0;
    }
    f.angle += (random8() - 127.5f) * frameMs * 0.00004f;
    f.x += cosf(f.angle) * SPEED * frameMs / 1000.0f;
    f.y += sinf(f.angle) * SPEED * frameMs / 1000.0f;
    const float glow = sinf(PI * age / f.lifeMs);
    for (int i = 0; i < NUM_LEDS; i++) {
      const float near = closeness(distanceTo(i, f.x, f.y), 15.0f);
      nblend(leds[i], CRGB(190, 255, 20), toLevel(near * glow * glow));
    }
  }
}

// Coloured rings spread out, like drops falling on water.
void drawRipple(uint32_t now) {
  constexpr int32_t LIFE_MS = 2600;
  struct Drop {
    uint32_t startMs;
    uint8_t x, y, hue;
  };
  static Drop drops[3];
  static uint8_t hue = 0;

  fill_solid(leds, NUM_LEDS, CRGB(0, 2, 12));
  for (Drop &d : drops) {
    const int32_t age = now - d.startMs;
    if (age >= LIFE_MS || age < -LIFE_MS) {
      hue += random8(50, 110);
      d = {now + random16(1400), random8(101), random8(101), hue};
      continue;
    }
    if (age < 0) continue;
    const float life = (float)age / LIFE_MS;
    for (int i = 0; i < NUM_LEDS; i++) {
      const float edge = distanceTo(i, d.x, d.y) - life * 115.0f;
      leds[i] += dimmed(CHSV(d.hue, 240, 255), toLevel(closeness(edge, 16.0f) * (1.0f - life)));
    }
  }
}

// Rockets rise and burst.
void drawFireworks(uint32_t now) {
  constexpr int32_t RISE_MS = 700;
  constexpr int32_t BURST_MS = 1300;
  struct Rocket {
    uint32_t startMs;
    uint8_t x, topY, hue;
  };
  static Rocket rockets[3];

  fill_solid(leds, NUM_LEDS, CRGB(0, 0, 6));
  for (Rocket &rocket : rockets) {
    const int32_t age = now - rocket.startMs;
    if (age >= RISE_MS + BURST_MS || age < -5000) {
      rocket = {now + random16(1000), random8(15, 86), random8(8, 55), random8()};
      continue;
    }
    if (age < 0) continue;
    if (age < RISE_MS) {
      const float left = 1.0f - (float)age / RISE_MS;  // slows down on the way up
      const float y = rocket.topY + (108.0f - rocket.topY) * left * left;
      for (int i = 0; i < NUM_LEDS; i++) {
        nblend(leds[i], CRGB(255, 180, 80),
               toLevel(closeness(distanceTo(i, rocket.x, y), 13.0f)));
      }
      continue;
    }
    const float left = 1.0f - (float)(age - RISE_MS) / BURST_MS;
    const float radius = 52.0f * (1.0f - left * left);
    for (int i = 0; i < NUM_LEDS; i++) {
      const float distance = distanceTo(i, rocket.x, rocket.topY);
      const CRGB colour = CHSV(rocket.hue + (int)(distance * 0.8f), 225, 255);
      leds[i] += dimmed(colour, toLevel(closeness(distance - radius, 17.0f) * left));
      const bool glitters = distance < radius && random8() < 26.0f * left;
      if (glitters) leds[i] = CRGB(255, 220, 160);
    }
  }
}

// One colour, chosen on the phone, with a slow shimmer.
void drawColour(uint32_t now) {
  for (int i = 0; i < NUM_LEDS; i++) {
    leds[i] = dimmed(chosenColour, 165 + scale8(sin8(now / 14 + i * 37), 90));
  }
}

// ---------------------------------------------------------------------------
// Lights that follow a song
// ---------------------------------------------------------------------------

constexpr int LOWEST_MIDI = 72;  // range of the songs after transposing
constexpr int HIGHEST_MIDI = 86;
constexpr uint16_t LONG_NOTE_MS = 600;

// True once per note, with the note itself.
bool newNote(AudioNote &note) {
  note = audioLatestNote();
  if (note.number == lastNoteNumber) return false;
  lastNoteNumber = note.number;
  return true;
}

// Each note sends a ring of its own colour out from the star.
void drawMusicRings(uint32_t now) {
  constexpr uint32_t LIFE_MS = 1100;
  struct Ring {
    uint32_t startMs;
    uint8_t hue;
  };
  static Ring rings[6];
  static int next = 0;

  AudioNote note;
  if (newNote(note)) {
    rings[next] = {now, (uint8_t)(note.midi * 21)};  // an octave is a full colour circle
    next = (next + 1) % 6;
  }
  fill_solid(leds, NUM_LEDS, CRGB(0, 0, 14));
  for (const Ring &ring : rings) {
    const uint32_t age = now - ring.startMs;
    if (age >= LIFE_MS) continue;
    const float life = (float)age / LIFE_MS;
    for (int i = 0; i < NUM_LEDS; i++) {
      const float edge = distanceTo(i, LED_MAP[0].x, LED_MAP[0].y) - life * 125.0f;
      leds[i] += dimmed(CHSV(ring.hue, 245, 255),
                        toLevel(closeness(edge, 19.0f) * (1.15f - life)));
    }
  }
}

// The antlers take turns on the beat, red and green, with white sparks on the notes.
void drawMusicBeat(uint32_t frameMs) {
  constexpr int SPARKS = 2;
  static uint32_t lastBeat = 0;
  static float pulse = 0.0f;

  const uint32_t beat = audioBeatCount();
  pulse = beat != lastBeat ? 1.0f : pulse * expf(-(float)frameMs / 260.0f);
  lastBeat = beat;

  const float fade = expf(-(float)frameMs / 150.0f);
  for (float &level : musicLevel) level *= fade;
  AudioNote note;
  if (newNote(note)) {
    for (int n = 0; n < SPARKS; n++) musicLevel[random8(NUM_LEDS)] = 1.0f;
  }

  const Group turn = beat % 2 == 0 ? ANTLER_L : ANTLER_R;
  for (int i = 0; i < NUM_LEDS; i++) {
    const Group group = LED_MAP[i].group;
    const CRGB colour = bulbColour(group == STAR ? WHITE : group == ANTLER_L ? RED : GREEN);
    const bool isActive = group == STAR || group == turn;
    leds[i] = dimmed(colour, isActive ? 45 + (uint8_t)(pulse * 210.0f) : 28);
    nblend(leds[i], CRGB(CRGB::White), toLevel(musicLevel[i]));
  }
}

// Like the level meter on a stereo, but for pitch: green at the bottom, red at the top.
void drawMusicMeter(uint32_t frameMs) {
  static float height = 0.0f;
  static float starLevel = 0.0f;

  height = max(0.0f, height - frameMs * 0.085f);
  starLevel *= expf(-(float)frameMs / 400.0f);
  AudioNote note;
  if (newNote(note)) {
    const int midi = constrain((int)note.midi, LOWEST_MIDI, HIGHEST_MIDI);
    height = max(height, (float)map(midi, LOWEST_MIDI, HIGHEST_MIDI, 38, 102));
    if (note.ms >= LONG_NOTE_MS) starLevel = 1.0f;
  }
  for (int i = 0; i < NUM_LEDS; i++) {
    if (LED_MAP[i].group == STAR) {
      leds[i] = dimmed(bulbColour(WHITE), 40 + (uint8_t)(starLevel * 215.0f));
      continue;
    }
    const int fromBottom = 100 - LED_MAP[i].y;
    const float lit = constrain((height - fromBottom) / 12.0f + 0.5f, 0.0f, 1.0f);
    leds[i] = CHSV(96 - fromBottom * 96 / 100, 255, 20 + (uint8_t)(lit * 235.0f));
  }
}

// Each note lights the bulbs at its height (low notes low, high notes high), and
// they fade until the next one. The star lights up on long notes.
void drawMusicNotes(uint32_t frameMs) {
  constexpr int LOWEST_Y = 90;
  constexpr int HIGHEST_Y = 15;
  constexpr int BAND = 18;

  const float fade = expf(-(float)frameMs / 250.0f);
  for (float &level : musicLevel) level *= fade;

  AudioNote note;
  if (newNote(note)) {
    const int midi = constrain((int)note.midi, LOWEST_MIDI, HIGHEST_MIDI);
    const int noteY = map(midi, LOWEST_MIDI, HIGHEST_MIDI, LOWEST_Y, HIGHEST_Y);
    for (int i = 0; i < NUM_LEDS; i++) {
      const bool hit = LED_MAP[i].group == STAR ? note.ms >= LONG_NOTE_MS
                                                : abs(LED_MAP[i].y - noteY) <= BAND;
      if (hit) musicLevel[i] = 1.0f;
    }
  }

  for (int i = 0; i < NUM_LEDS; i++) {
    const uint8_t level = 20 + (uint8_t)(musicLevel[i] * 235.0f);  // never fully dark
    leds[i] = dimmed(bulbColour(LED_MAP[i].bulb), level);
  }
}

void drawMusic(uint32_t now, uint32_t frameMs) {
  switch (musicStyle) {
    case MusicStyle::Rings: drawMusicRings(now); break;
    case MusicStyle::Beat: drawMusicBeat(frameMs); break;
    case MusicStyle::Meter: drawMusicMeter(frameMs); break;
    default: drawMusicNotes(frameMs); break;
  }
}

// Party: a fast rainbow, with white sparks on every note. Only a few LEDs flash at a
// time on purpose: the whole tie strobing could be unpleasant or trigger seizures.
void drawParty(uint32_t now, uint32_t frameMs) {
  constexpr int SPARKS = 5;
  const float fade = expf(-(float)frameMs / 120.0f);
  for (float &level : musicLevel) level *= fade;

  AudioNote note;
  if (newNote(note)) {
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

// ---------------------------------------------------------------------------
// Tricks. `elapsed` runs from 0 to `duration`, in milliseconds.
// ---------------------------------------------------------------------------

// Golden light pours down from the star.
void drawStartup(uint32_t elapsed, uint32_t duration) {
  const float front = elapsed * 165.0f / duration;
  for (int i = 0; i < NUM_LEDS; i++) {
    const float behind = front - LED_MAP[i].y;
    leds[i] = CRGB::Black;
    if (behind < 0.0f) continue;
    const float cooled = min(1.0f, behind / 35.0f);
    leds[i] = dimmed(blend(CRGB(CRGB::White), CRGB(255, 140, 30), toLevel(cooled)),
                     255 - (uint8_t)(cooled * 150.0f));
  }
}

// A blue wave from the bottom up.
void drawHello(uint32_t elapsed, uint32_t duration) {
  const float y = 120.0f - elapsed * 150.0f / duration;
  for (int i = 0; i < NUM_LEDS; i++) {
    leds[i] = dimmed(CRGB(0, 110, 255), toLevel(closeness(LED_MAP[i].y - y, 28.0f)));
  }
}

// A beam sweeps up and down, faster and faster, red and green in turn. Then a moment of
// darkness with only the star left.
void drawScan(uint32_t elapsed, uint32_t duration, uint32_t frameMs) {
  constexpr uint32_t SUSPENSE_MS = 400;
  const float fade = expf(-(float)frameMs / 110.0f);
  for (float &level : musicLevel) level *= fade;

  const float seconds = elapsed / 1000.0f;
  const float sweeps = 0.9f * seconds + 0.28f * seconds * seconds;  // up and down = 1
  const float y = 50.0f - 50.0f * cosf(TWO_PI * sweeps);
  const bool isOver = elapsed + SUSPENSE_MS >= duration;
  const CRGB colour = (int)(sweeps * 2.0f) % 2 == 0 ? CRGB(255, 20, 0) : CRGB(20, 255, 0);
  for (int i = 0; i < NUM_LEDS; i++) {
    if (!isOver) musicLevel[i] = max(musicLevel[i], closeness(LED_MAP[i].y - y, 17.0f));
    leds[i] = dimmed(colour, toLevel(musicLevel[i]));
  }
  if (isOver) leds[0] = CRGB(200, 170, 120);
}

// Green rises from the bottom, then gold sparks and a golden star.
void drawNice(uint32_t elapsed, uint32_t duration, uint32_t frameMs) {
  constexpr uint32_t RISE_MS = 600;
  constexpr uint32_t FADE_OUT_MS = 700;
  const float fade = expf(-(float)frameMs / 260.0f);
  const float front = elapsed * 115.0f / RISE_MS;
  const uint32_t left = duration - elapsed;
  const uint8_t strength = left < FADE_OUT_MS ? left * 255 / FADE_OUT_MS : 255;

  for (int i = 0; i < NUM_LEDS; i++) {
    musicLevel[i] *= fade;
    if (elapsed > RISE_MS && random16(700) < frameMs) musicLevel[i] = 1.0f;
    const bool isReached = 100 - LED_MAP[i].y <= front;
    leds[i] = isReached ? CRGB(0, 150 + scale8(sin8(elapsed / 5 + i * 40), 70), 15) : CRGB(0, 0, 0);
    if (LED_MAP[i].group == STAR && isReached) leds[i] = CRGB(255, 190, 40);
    nblend(leds[i], CRGB(255, 200, 90), toLevel(musicLevel[i]));
    leds[i].nscale8(strength);
  }
}

// Three slow red pulses, then the glow dies like a piece of coal.
void drawNaughty(uint32_t elapsed, uint32_t duration) {
  constexpr uint32_t PULSE_MS = 1100;  // slow on purpose, fast red flashing is unpleasant
  constexpr uint32_t PULSES_MS = 3 * PULSE_MS;
  for (int i = 0; i < NUM_LEDS; i++) {
    if (elapsed < PULSES_MS) {
      const float pulse = 0.5f - 0.5f * cosf(TWO_PI * elapsed / PULSE_MS);
      leds[i] = CRGB(30 + (uint8_t)(pulse * 225.0f), 0, 0);
    } else {
      const float left = (float)(duration - elapsed) / (duration - PULSES_MS);
      const uint8_t flicker = inoise8(i * 900, elapsed);
      leds[i] = dimmed(CRGB(150, 22, 0), toLevel(left * flicker / 190.0f));
    }
  }
}

// The lights go out from the bottom up, from green to red, with a pulse every second.
// The star is the last one.
void drawCountdown(uint32_t elapsed, uint32_t duration) {
  const uint32_t left = duration - elapsed;
  const int lit = (left * NUM_LEDS + duration - 1) / duration;
  const uint8_t hue = left * 96 / duration;
  const uint8_t level = 255 - min<uint32_t>(elapsed % 1000, 800) * 170 / 800;
  for (int i = 0; i < NUM_LEDS; i++) {
    leds[i] = i < lit ? CRGB(CHSV(hue, 255, level)) : CRGB(0, 0, 0);
  }
  if (lit > 0) leds[0] = dimmed(CRGB(255, 220, 170), level);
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
    if (showMusic) {
      showFinale = false;  // a new song cuts the old finale short
      musicStyle = (MusicStyle)(((int)musicStyle + 1) % (int)MusicStyle::Count);
    }
  }
  lastSong = song;

  // Notes without a song are played live on the phone.
  static uint32_t lastNote = 0;
  const uint32_t note = audioLatestNote().number;
  if (note != lastNote && song < 0) {
    lastKeyMs = now;
    hasPlayedKeys = true;
  }
  lastNote = note;

  const uint32_t finale = audioFinaleCount();
  if (finale != lastFinale) {
    showFinale = true;
    finaleStartMs = now;
  }
  lastFinale = finale;
}

// ---------------------------------------------------------------------------
// Scenes: what is showing right now. When it changes, the old picture fades into the new.
// ---------------------------------------------------------------------------

enum Scene {
  SCENE_OFF, SCENE_WALK, SCENE_FINALE, SCENE_PARTY, SCENE_MUSIC, SCENE_KEYS,
  SCENE_TRICK = 100,    // + Trick
  SCENE_PATTERN = 200,  // + Pattern
};

int currentScene(uint32_t now) {
  constexpr uint32_t KEYS_MS = 2500;
  constexpr uint32_t MIX_EACH_MS = 20000;

  if (showWalk) return SCENE_WALK;
  if (trick != Trick::None) return SCENE_TRICK + (int)trick;
  if (!isOn) return SCENE_OFF;
  if (showFinale) return SCENE_FINALE;
  if (showMusic) return audioCurrentSong() == audioPartySong() ? SCENE_PARTY : SCENE_MUSIC;
  if (hasPlayedKeys && now - lastKeyMs < KEYS_MS) return SCENE_KEYS;
  if (pattern == Pattern::Mix) {
    return SCENE_PATTERN + (now / MIX_EACH_MS) % (int)Pattern::Colour;
  }
  return SCENE_PATTERN + (int)pattern;
}

uint32_t fadeTime(int scene) {
  if (scene >= SCENE_PATTERN) return 800;
  if (scene >= SCENE_TRICK) return 120;
  switch (scene) {
    case SCENE_WALK: return 0;
    case SCENE_OFF: return 500;
    default: return 200;
  }
}

void drawPattern(Pattern which, uint32_t now, uint32_t frameMs) {
  switch (which) {
    case Pattern::Snow: drawSnow(frameMs); break;
    case Pattern::Wave: drawWave(now); break;
    case Pattern::Calm: drawCalm(now); break;
    case Pattern::Sparkle: drawSparkle(frameMs); break;
    case Pattern::Candy: drawCandy(now); break;
    case Pattern::Chase: drawChase(now); break;
    case Pattern::Rainbow: drawRainbow(now); break;
    case Pattern::Aurora: drawAurora(now); break;
    case Pattern::Fire: drawFire(now); break;
    case Pattern::Fireflies: drawFireflies(now, frameMs); break;
    case Pattern::Ripple: drawRipple(now); break;
    case Pattern::Fireworks: drawFireworks(now); break;
    case Pattern::Colour: drawColour(now); break;
    default: drawTwinkle(now); break;
  }
}

void drawTrick(uint32_t now, uint32_t frameMs) {
  const uint32_t elapsed = max<int32_t>(0, now - trickStartMs);
  switch (trick) {
    case Trick::Startup: drawStartup(elapsed, trickMs); break;
    case Trick::Hello: drawHello(elapsed, trickMs); break;
    case Trick::Scan: drawScan(elapsed, trickMs, frameMs); break;
    case Trick::Nice: drawNice(elapsed, trickMs, frameMs); break;
    case Trick::Naughty: drawNaughty(elapsed, trickMs); break;
    case Trick::Countdown: drawCountdown(elapsed, trickMs); break;
    case Trick::Fireworks: drawFireworks(now); break;
    case Trick::None: break;
  }
}

void drawScene(int scene, uint32_t now, uint32_t frameMs) {
  if (scene >= SCENE_PATTERN) return drawPattern((Pattern)(scene - SCENE_PATTERN), now, frameMs);
  if (scene >= SCENE_TRICK) return drawTrick(now, frameMs);
  switch (scene) {
    case SCENE_WALK: drawWalk(now); break;
    case SCENE_FINALE: drawFinale(now, frameMs); break;
    case SCENE_PARTY: drawParty(now, frameMs); break;
    case SCENE_MUSIC: drawMusic(now, frameMs); break;
    case SCENE_KEYS: drawMusicNotes(frameMs); break;
    default: fill_solid(leds, NUM_LEDS, CRGB::Black); break;
  }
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

  // `now` can be slightly older than a trick that has just been started.
  const int32_t trickElapsed = now - trickStartMs;
  if (trick != Trick::None && trickElapsed >= (int32_t)trickMs) trick = Trick::None;

  static CRGB oldPicture[NUM_LEDS];
  static int lastScene = SCENE_OFF;
  static uint32_t fadeStartMs = 0;
  const int scene = currentScene(now);
  if (scene != lastScene) {
    memcpy(oldPicture, leds, sizeof(leds));
    fadeStartMs = now;
    lastScene = scene;
  }
  drawScene(scene, now, frameMs);
  const uint32_t fadeMs = fadeTime(scene);
  const uint32_t fading = now - fadeStartMs;
  if (fading < fadeMs) {
    const uint8_t amount = fading * 255 / fadeMs;
    for (int i = 0; i < NUM_LEDS; i++) leds[i] = blend(oldPicture[i], leds[i], amount);
  }

  const CRGB heartbeat = isHealthy ? CRGB(0, 0, 80) : CRGB(80, 0, 0);
  onboardLed[0] = (now % 1000 < 100) ? heartbeat : CRGB(CRGB::Black);
  FastLED.show();
}

void ledsStartTrick(Trick newTrick, uint32_t durationMs) {
  showWalk = false;
  trick = newTrick;
  trickStartMs = millis();
  trickMs = durationMs;
  for (float &level : musicLevel) level = 0.0f;
}

Trick ledsTrick() { return trick; }

void ledsSetColour(uint32_t rgb) { chosenColour = CRGB(rgb); }

uint32_t ledsColour() {
  return ((uint32_t)chosenColour.r << 16) | (chosenColour.g << 8) | chosenColour.b;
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

uint32_t ledsShown(int led) {
  return ((uint32_t)leds[led].r << 16) | (leds[led].g << 8) | leds[led].b;
}

const char *ledsPatternName() {
  if (showWalk) return "walk test";
  if (trick != Trick::None) return "trick";
  if (!isOn) return "off";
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
