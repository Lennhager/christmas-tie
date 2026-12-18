#include "settings.h"

#include <Arduino.h>
#include <Preferences.h>

#include "audio.h"
#include "config.h"
#include "leds.h"

namespace {

constexpr const char *SPACE = "tie";
constexpr const char *KEY = "settings";
constexpr uint8_t VERSION = 1;  // raise it when Settings changes: old data is then ignored

struct Settings {
  uint8_t version;
  uint8_t volume;
  uint8_t brightness;
  uint8_t pattern;
  uint8_t noseJudges;
  uint8_t unused[3];
  uint32_t colour;
};

Settings saved = {};
bool noseJudges = false;

Settings current() {
  return {VERSION, (uint8_t)audioVolume(), (uint8_t)ledsBrightness(), (uint8_t)ledsPattern(),
          noseJudges, {0, 0, 0}, ledsColour()};
}

bool isSame(const Settings &a, const Settings &b) { return memcmp(&a, &b, sizeof(a)) == 0; }

}  // namespace

void settingsLoad() {
  Preferences flash;
  Settings loaded = {};
  size_t size = 0;
  if (flash.begin(SPACE, false)) {
    if (flash.isKey(KEY)) size = flash.getBytes(KEY, &loaded, sizeof(loaded));
    flash.end();
  }
  if (size == sizeof(loaded) && loaded.version == VERSION) {
    audioSetVolume(loaded.volume);
    // Never so dark that the tie seems broken after switching it on.
    ledsSetBrightness(max<int>(loaded.brightness, MIN_START_BRIGHTNESS_PERCENT));
    ledsSetPattern(loaded.pattern);
    ledsSetColour(loaded.colour);
    noseJudges = loaded.noseJudges;
  }
  saved = current();
}

void settingsSave() {
  const Settings now = current();
  if (isSame(now, saved)) return;
  Preferences flash;
  if (!flash.begin(SPACE, false)) return;
  if (flash.putBytes(KEY, &now, sizeof(now)) == sizeof(now)) saved = now;
  flash.end();
}

void settingsUpdate(uint32_t now) {
  constexpr uint32_t CHECK_MS = 500;
  constexpr uint32_t WAIT_MS = 4000;
  static uint32_t lastCheckMs = 0;
  static uint32_t lastChangeMs = 0;
  static Settings last = {};

  if (now - lastCheckMs < CHECK_MS) return;
  lastCheckMs = now;
  const Settings latest = current();
  if (!isSame(latest, last)) {
    last = latest;
    lastChangeMs = now;
  }
  // Writing to flash pauses the program for a moment, which could be heard in a song.
  if (now - lastChangeMs >= WAIT_MS && !audioIsPlaying()) settingsSave();
}

bool settingsNoseJudges() { return noseJudges; }

void settingsSetNoseJudges(bool judges) { noseJudges = judges; }
