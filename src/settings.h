// Remembers volume, brightness, pattern, colour and the job of the nose button while the
// tie is switched off.
#pragma once

#include <stdint.h>

void settingsLoad();                // call after ledsBegin()
void settingsUpdate(uint32_t now);  // saves a few seconds after the last change
void settingsSave();                // saves right away, if something changed

// What a short press on the nose does: play songs, or judge naughty or nice.
bool settingsNoseJudges();
void settingsSetNoseJudges(bool judges);
