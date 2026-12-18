// Light-up Christmas tie: songs, LED patterns and the nose button.
//
// Nose button (GPIO6 to GND):
//   short press  play the next song, or stop if one is playing
//   hold 1 s     next light pattern
//   5 quick presses  secret party mode
//
// On/off switch (GPIO2 to GND): closed = off. The chip then sleeps and USB serial goes
// away, so slide it on before uploading.
//
// Commands, from the serial monitor (press Enter) or a Bluetooth UART app:
//   1, 2     play that song
//   n        same as a short button press
//   p        party mode
//   x        stop
//   v<0-50>  volume in percent of full scale, e.g. "v20"
//   b<1-100> brightness in percent, e.g. "b24"
//   l        next light pattern, or "l2" for pattern 2
//   o        lights on/off, or "o1" = on, "o0" = off
//   w        LED walk test on/off
//   ?        show the songs and current settings
//   s        the same for the phone page (web/), in lines starting with "@". After this
//            the tie also sends "@state" to the phone by itself whenever something changes.
//
// Control pad in the Bluefruit Connect app:
//   1, 2 = songs, 3 = next pattern, 4 = stop, up/down = volume, left = lights on/off,
//   right = party mode
//
// Onboard LED heartbeat: blue = running, red = audio or Bluetooth failed to start.
//
// Older test sketches are in git, e.g. the LED chain test:
// git show c9e2ce8:src/main.cpp
#include <Arduino.h>

#include <stdarg.h>

#include "audio.h"
#include "config.h"
#include "leds.h"
#include "power.h"
#include "remote.h"

constexpr int VOLUME_STEP = 5;

bool audioOk = false;
bool bleOk = false;
int lastSong = -1;        // not counting the party song
bool sendState = false;  // the phone page is connected and wants updates

// Prints to the serial monitor and to the phone.
void reply(const char *format, ...) __attribute__((format(printf, 1, 2)));
void reply(const char *format, ...) {
  char text[256];
  va_list args;
  va_start(args, format);
  vsnprintf(text, sizeof(text), format, args);
  va_end(args);
  Serial.print(text);
  blePrint(text);
}

void playSong(int song) {
  lastSong = song;
  audioPlay(song);
  reply("Playing: %s\n", audioSongName(song));
}

void startParty() {
  audioPlay(audioPartySong());
  reply("Party mode!\n");
}

void playNextOrStop() {
  if (audioIsPlaying()) {
    audioStop();
    reply("Stopped\n");
  } else {
    playSong((lastSong + 1) % audioSongCount());
  }
}

void nextPattern() {
  ledsNextPattern();
  reply("Pattern: %s\n", ledsPatternName());
}

// "@state:song,volume,max volume,brightness,pattern,lights on". Song 0 = silent, and the
// party song is the one after the last normal song. Patterns count from 1.
void formatState(char *text, size_t size) {
  snprintf(text, size, "@state:%d,%d,%d,%d,%d,%d\n", audioCurrentSong() + 1, audioVolume(),
           MAX_VOLUME_PERCENT, ledsBrightness(), ledsPattern() + 1, ledsIsOn() ? 1 : 0);
}

void sendPageInfo() {
  String songs, patterns;
  for (int i = 0; i < audioSongCount(); i++) songs += String(i ? "|" : "") + audioSongName(i);
  for (int i = 0; i < ledsPatternCount(); i++) {
    patterns += String(i ? "|" : "") + ledsPatternNameOf(i);
  }
  reply("@songs:%s\n", songs.c_str());
  reply("@patterns:%s\n", patterns.c_str());
  char state[48];
  formatState(state, sizeof(state));
  reply("%s", state);
  sendState = true;
}

// Keeps the page right when something changes by itself or with the nose button.
void sendStateChanges(uint32_t now) {
  constexpr uint32_t CHECK_MS = 100;
  static uint32_t lastCheckMs = 0;
  static char lastState[48] = "";
  if (!sendState || now - lastCheckMs < CHECK_MS) return;
  lastCheckMs = now;

  char state[48];
  formatState(state, sizeof(state));
  if (strcmp(state, lastState) == 0) return;
  strlcpy(lastState, state, sizeof(lastState));
  blePrint(state);
}

void printHelp() {
  reply("--- Christmas tie ---\n");
  for (int i = 0; i < audioSongCount(); i++) {
    reply("%d = %s\n", i + 1, audioSongName(i));
  }
  reply("n = next/stop, p = party, x = stop, v<0-50> = volume\n");
  reply("b<1-100> = brightness, l = next light pattern, l<1-%d> = that pattern\n",
        ledsPatternCount());
  reply("o = lights on/off, w = LED walk test, ? = this list\n");
  reply("Audio: %s, failed writes: %lu, Bluetooth: %s\n", audioOk ? "OK" : "FAILED",
        (unsigned long)audioFailedWrites(),
        !bleOk ? "FAILED" : bleIsConnected() ? "connected" : "waiting");
  reply("Now: %s, volume %d %%, brightness %d %%, pattern %s, button %s\n",
        audioIsPlaying() ? audioSongName(audioCurrentSong()) : "silent", audioVolume(),
        ledsBrightness(), ledsPatternName(),
        digitalRead(BUTTON_PIN) == LOW ? "pressed" : "not pressed");
}

void setVolume(int percent) {
  audioSetVolume(percent);
  reply("Volume %d %%\n", audioVolume());
}

void setLights(bool on) {
  ledsSetOn(on);
  reply("Pattern: %s\n", ledsPatternName());
}

// Bluefruit Connect control pad. 1-4 are the numbered buttons, 5-8 the arrows.
void handlePadButton(char button) {
  switch (button) {
    case '1': playSong(0); break;
    case '2': playSong(1); break;
    case '3': nextPattern(); break;
    case '4': audioStop(); reply("Stopped\n"); break;
    case '5': setVolume(audioVolume() + VOLUME_STEP); break;
    case '6': setVolume(audioVolume() - VOLUME_STEP); break;
    case '7': setLights(!ledsIsOn()); break;
    case '8': startParty(); break;
  }
}

// The number after a one-letter command, or -1 if there is none.
int commandNumber(const char *cmd) {
  const char *arg = cmd + 1;
  while (*arg == ' ') arg++;
  return isDigit(*arg) ? atoi(arg) : -1;
}

void handleCommand(const char *cmd) {
  if (strncmp(cmd, "!B", 2) == 0) {
    if (strlen(cmd) >= 4 && cmd[3] == '1') handlePadButton(cmd[2]);  // 1 = pressed
    return;
  }

  if (isDigit(cmd[0])) {
    const int song = atoi(cmd) - 1;
    if (song >= 0 && song < audioSongCount()) {
      playSong(song);
    } else {
      reply("Songs are 1 to %d\n", audioSongCount());
    }
    return;
  }

  const int number = commandNumber(cmd);
  switch (tolower(cmd[0])) {
    case 'n':
      playNextOrStop();
      break;
    case 'p':
      startParty();
      break;
    case 'x':
      audioStop();
      reply("Stopped\n");
      break;
    case 'v':
      if (number < 0) {
        reply("Give a number from 0 to %d, e.g. v20\n", MAX_VOLUME_PERCENT);
      } else {
        setVolume(number);
      }
      break;
    case 'b':
      if (number < 1) {
        reply("Give a number from 1 to 100, e.g. b24\n");
      } else {
        ledsSetBrightness(number);
        reply("Brightness %d %%\n", ledsBrightness());
      }
      break;
    case 'l':
      if (number < 0) {
        nextPattern();
      } else if (number >= 1 && number <= ledsPatternCount()) {
        ledsSetPattern(number - 1);
        reply("Pattern: %s\n", ledsPatternName());
      } else {
        reply("Patterns are 1 to %d\n", ledsPatternCount());
      }
      break;
    case 'o':
      setLights(number < 0 ? !ledsIsOn() : number > 0);
      break;
    case 's':
      sendPageInfo();
      break;
    case 'w':
      ledsToggleWalk();
      reply("Pattern: %s\n", ledsPatternName());
      break;
    case '?':
      printHelp();
      break;
    default:
      reply("Unknown command. Type ? for the list.\n");
  }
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
    handleCommand(buf);
  }
}

void handleBluetooth() {
  static bool wasConnected = false;
  const bool isConnected = bleIsConnected();
  if (isConnected != wasConnected) {
    Serial.printf("Phone %s\n", isConnected ? "connected" : "disconnected");
  }
  wasConnected = isConnected;
  if (!isConnected) sendState = false;  // the next phone has to ask again

  char cmd[16];
  while (bleReadCommand(cmd, sizeof(cmd))) handleCommand(cmd);
}

// A hold acts after BUTTON_HOLD_MS, while still held. A short press has to wait
// BUTTON_SERIES_MS after release, to see if it is the start of five quick presses.
void handleButton(uint32_t now) {
  static bool lastRaw = false;
  static bool pressed = false;
  static bool holdDone = false;
  static uint32_t lastChangeMs = 0;
  static uint32_t pressedAtMs = 0;
  static uint32_t releasedAtMs = 0;
  static int presses = 0;

  const bool raw = digitalRead(BUTTON_PIN) == LOW;
  if (raw != lastRaw) {
    lastRaw = raw;
    lastChangeMs = now;
  }

  // Only trust a level that has been stable for a while.
  if (raw != pressed && now - lastChangeMs >= BUTTON_DEBOUNCE_MS) {
    pressed = raw;
    if (pressed) {
      pressedAtMs = now;
      holdDone = false;
    } else if (!holdDone) {
      releasedAtMs = now;
      presses++;
    }
  }

  if (pressed && !holdDone && now - pressedAtMs >= BUTTON_HOLD_MS) {
    holdDone = true;
    presses = 0;
    reply("Button: hold\n");
    nextPattern();
  }

  if (presses >= BUTTON_PARTY_PRESSES) {
    presses = 0;
    startParty();
  } else if (presses > 0 && !pressed && now - releasedAtMs >= BUTTON_SERIES_MS) {
    reply("Button: %d short press(es)\n", presses);
    presses = 0;
    playNextOrStop();
  }
}

// Restarts instead of sleeping right here: powerBegin() then sees that the switch is off
// and goes to sleep before audio, LEDs and Bluetooth are running.
void switchOff() {
  constexpr uint32_t FADE_MS = 200;
  Serial.println("Switched off");
  audioStop();
  ledsBlackout();
  delay(FADE_MS);  // the song fades out in its own task
  ESP.restart();
}

void setup() {
  powerBegin();  // does not return if the switch is off

  // Never wait for a PC that is not reading: the tie normally runs without one.
  Serial.setTxBufferSize(1024);
  Serial.setTxTimeoutMs(0);
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  ledsBegin();
  audioOk = audioBegin();
  bleOk = bleBegin();
  ledsSetHealthy(audioOk && bleOk);
  printHelp();
}

void loop() {
  const uint32_t now = millis();

  if (powerSwitchedOff(now)) switchOff();
  handleSerial();
  handleBluetooth();
  handleButton(now);
  sendStateChanges(now);
  ledsUpdate(now);
  delay(1);  // let other tasks on this core run
}
