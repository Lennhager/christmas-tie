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
void ledsToggleWalk();  // test: one LED at a time in chain order
const char *ledsPatternName();  // what is showing right now

void ledsBlackout();  // everything dark at once, the onboard LED too

void ledsSetHealthy(bool healthy);  // onboard LED blinks blue, or red if false
