// LED map, groups and patterns for the 30 tie LEDs, plus the onboard status LED.
#pragma once

#include <stdint.h>

void ledsBegin();
void ledsUpdate(uint32_t now);  // call often; it limits its own frame rate

// The music pattern takes over when a song starts and hands back when it ends.
// Asking for the next pattern during a song leaves the music pattern early. The party
// song has its own lights, and every song that plays to the end gets a finale.
void ledsNextPattern();

// Pick a pattern directly, 0 to ledsPatternCount() - 1. Also leaves the music pattern.
int ledsPatternCount();
const char *ledsPatternNameOf(int index);
void ledsSetPattern(int index);
int ledsPattern();  // the chosen one, also while a song has taken over

void ledsSetOn(bool on);  // all tie LEDs on/off
bool ledsIsOn();
void ledsSetBrightness(int percent);  // limited to 1..100; the current cap still applies
int ledsBrightness();
void ledsSetColour(uint32_t rgb);     // 0xRRGGBB, for the pattern "colour"
uint32_t ledsColour();

// Short shows that take over from everything else, also when the lights are off. The sounds
// that go with them are started in tricks.cpp.
enum class Trick : uint8_t { None, Startup, Hello, Scan, Nice, Naughty, Countdown, Fireworks };
void ledsStartTrick(Trick trick, uint32_t durationMs);  // Trick::None ends one early
Trick ledsTrick();  // the one running now

void ledsToggleWalk();  // test: one LED at a time in chain order
uint32_t ledsShown(int led);     // 0xRRGGBB on one LED right now, before brightness
const char *ledsPatternName();  // what is showing right now

void ledsBlackout();  // everything dark at once, the onboard LED too

void ledsSetHealthy(bool healthy);  // onboard LED blinks blue, or red if false
