// Light-up Christmas tie: songs, LED patterns, party tricks and the nose button.
//
// Nose button (GPIO12 to GND):
//   short press      play the next song, or stop if one is playing. Or naughty or nice, if
//                    that is chosen with "m1"
//   2 quick presses  naughty or nice
//   3 quick presses  countdown
//   5 quick presses  secret party mode
//   hold 1 s         next light pattern
//
// On/off switch (GPIO2 to GND): closed = off. The chip then sleeps and USB serial goes
// away, so slide it on before uploading.
//
// Commands, from the serial monitor (press Enter) or a Bluetooth UART app:
//   1, 2 ... play that song
//   n        same as a short button press
//   a        play all songs, one after the other: on/off, or "a1" = on, "a0" = off
//   p        party mode
//   j        naughty or nice. "j1" = nice, "j2" = naughty
//   r<0-2>   secretly decides the next "j": 0 = random, 1 = nice, 2 = naughty
//   d        countdown, then fireworks and a song. "d10" = then song 10
//   x        stop
//   k<72-88> play one note live (MIDI number, 72 = C5)
//   v<0-50>  volume in percent of full scale, e.g. "v20"
//   b<1-100> brightness in percent, e.g. "b24"
//   l        next light pattern, or "l2" for pattern 2
//   c<hex>   colour for the pattern "colour", e.g. "cff8000", and shows it
//   o        lights on/off, or "o1" = on, "o0" = off
//   m0, m1   a short press on the nose plays songs (0) or judges naughty or nice (1)
//   w        LED walk test on/off
//   f        test: the colours on all LEDs right now, in chain order
//   ?        show the songs and current settings
//   s        the same for the phone page (web/), in lines starting with "@". After this the
//            tie also sends "@state" and "@more" to the phone by itself when something changes.
//
// Volume, brightness, pattern, colour and the "m" setting are remembered in flash.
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
#include "settings.h"
#include "tricks.h"

constexpr int VOLUME_STEP = 5;
constexpr int SONG_AFTER_COUNTDOWN = 1;  // We Wish You a Merry Christmas, counted from 0

bool audioOk = false;
bool bleOk = false;
int lastSong = -1;        // not counting the party song
bool sendState = false;  // the phone page is connected and wants updates
bool autoPlay = false;   // play all songs, one after the other

// Prints to the serial monitor and to the phone.
void replyText(const char *text) {
  Serial.print(text);
  blePrint(text);
}

void reply(const char *format, ...) __attribute__((format(printf, 1, 2)));
void reply(const char *format, ...) {
  char text[256];
  va_list args;
  va_start(args, format);
  vsnprintf(text, sizeof(text), format, args);
  va_end(args);
  replyText(text);
}

void playSong(int song) {
  tricksStop();
  lastSong = song;
  audioPlay(song);
  reply("Playing: %s\n", audioSongName(song));
}

void startParty() {
  tricksStop();
  audioPlay(audioPartySong());
  reply("Party mode!\n");
}

void stopAll() {
  autoPlay = false;
  tricksStop();
  audioStop();
  reply("Stopped\n");
}

void judge(Verdict verdict) {
  autoPlay = false;
  tricksJudge(verdict);
  reply("Naughty or nice?\n");
}

void countDown(int song) {
  autoPlay = false;
  tricksCountdown(song);
  reply("Countdown, then %s\n", audioSongName(song));
}

void playNextOrStop() {
  if (audioIsPlaying() || tricksIsRunning()) {
    stopAll();
  } else {
    playSong((lastSong + 1) % audioSongCount());
  }
}

// A short press on the nose.
void nosePress() {
  if (!settingsNoseJudges()) {
    playNextOrStop();
  } else if (!tricksIsRunning()) {  // many people press more than once
    judge(Verdict::Random);
  }
}

void setAutoPlay(bool on) {
  autoPlay = on;
  reply("Play all: %s\n", on ? "on" : "off");
}

// Starts the next song a moment after the last one, so its finale can be seen.
void handleAutoPlay(uint32_t now) {
  constexpr uint32_t PAUSE_MS = 5000;
  static bool wasPlaying = false;
  static uint32_t endedMs = 0;
  const bool isPlaying = audioIsPlaying();
  if (wasPlaying && !isPlaying) endedMs = now;
  wasPlaying = isPlaying;
  if (!autoPlay || isPlaying || tricksIsRunning()) return;
  if (endedMs == 0 || now - endedMs >= PAUSE_MS) playSong((lastSong + 1) % audioSongCount());
}

void nextPattern() {
  tricksStop();
  ledsNextPattern();
  reply("Pattern: %s\n", ledsPatternName());
}

// "@state:song,volume,max volume,brightness,pattern,lights on". Song 0 = silent, and the
// party song is the one after the last normal song. Patterns count from 1.
void formatState(char *text, size_t size) {
  snprintf(text, size, "@state:%d,%d,%d,%d,%d,%d\n", audioCurrentSong() + 1, audioVolume(),
           MAX_VOLUME_PERCENT, ledsBrightness(), ledsPattern() + 1, ledsIsOn() ? 1 : 0);
}

// "@more:nose judges,next verdict,play all,colour,trick". A separate line, since older copies of
// the page only accept the six numbers above.
void formatMore(char *text, size_t size) {
  snprintf(text, size, "@more:%d,%d,%d,%06lx,%d\n", settingsNoseJudges() ? 1 : 0,
           (int)tricksNextVerdict(), autoPlay ? 1 : 0, (unsigned long)ledsColour(),
           (int)ledsTrick());
}

void sendPageInfo() {
  String songs, patterns;
  for (int i = 0; i < audioSongCount(); i++) songs += String(i ? "|" : "") + audioSongName(i);
  for (int i = 0; i < ledsPatternCount(); i++) {
    patterns += String(i ? "|" : "") + ledsPatternNameOf(i);
  }
  replyText(("@songs:" + songs + "\n").c_str());
  replyText(("@patterns:" + patterns + "\n").c_str());
  char state[48];
  formatState(state, sizeof(state));
  replyText(state);
  formatMore(state, sizeof(state));
  replyText(state);
  sendState = true;
}

// Keeps the page right when something changes by itself or with the nose button.
void sendStateChanges(uint32_t now) {
  constexpr uint32_t CHECK_MS = 100;
  static uint32_t lastCheckMs = 0;
  static char lastState[48] = "";
  static char lastMore[48] = "";
  if (!sendState || now - lastCheckMs < CHECK_MS) return;
  lastCheckMs = now;

  char state[48];
  formatState(state, sizeof(state));
  if (strcmp(state, lastState) != 0) {
    strlcpy(lastState, state, sizeof(lastState));
    blePrint(state);
  }
  formatMore(state, sizeof(state));
  if (strcmp(state, lastMore) != 0) {
    strlcpy(lastMore, state, sizeof(lastMore));
    blePrint(state);
  }
}

void printHelp() {
  reply("--- Christmas tie ---\n");
  for (int i = 0; i < audioSongCount(); i++) {
    reply("%d = %s\n", i + 1, audioSongName(i));
  }
  reply("n = next/stop, a = play all, p = party, x = stop, v<0-50> = volume\n");
  reply("j = naughty or nice, d = countdown, k<72-88> = play a note\n");
  reply("m0/m1 = nose plays songs/judges, c<rrggbb> = colour\n");
  reply("b<1-100> = brightness, l = next light pattern, l<1-%d> = that pattern\n",
        ledsPatternCount());
  reply("o = lights on/off, w = LED walk test, ? = this list\n");
  reply("Audio: %s, failed writes: %lu, peak load: %d %%, Bluetooth: %s\n",
        audioOk ? "OK" : "FAILED", (unsigned long)audioFailedWrites(), audioPeakLoad(),
        !bleOk ? "FAILED" : bleIsConnected() ? "connected" : "waiting");
  reply("Now: %s, volume %d %%, brightness %d %%, pattern %s, button %s\n",
        audioIsPlaying() ? audioSongName(audioCurrentSong()) : "silent", audioVolume(),
        ledsBrightness(), ledsPatternName(),
        digitalRead(BUTTON_PIN) == LOW ? "pressed" : "not pressed");
  reply("Free memory: %lu bytes, lowest so far: %lu\n", (unsigned long)ESP.getFreeHeap(),
        (unsigned long)ESP.getMinFreeHeap());
}

void printFrame() {
  Serial.print("@leds:");
  for (int i = 0; i < NUM_LEDS; i++) Serial.printf("%06lx", (unsigned long)ledsShown(i));
  Serial.println();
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
    case '4': stopAll(); break;
    case '5': setVolume(audioVolume() + VOLUME_STEP); break;
    case '6': setVolume(audioVolume() - VOLUME_STEP); break;
    case '7': setLights(!ledsIsOn()); break;
    case '8': startParty(); break;
  }
}

void setColour(const char *hex) {
  char *end = nullptr;
  const unsigned long rgb = strtoul(hex, &end, 16);
  if (end - hex != 6 || *end != '\0') {
    reply("Give a colour as six hex digits, e.g. cff8000\n");
    return;
  }
  ledsSetColour(rgb);
  for (int i = 0; i < ledsPatternCount(); i++) {
    if (strcmp(ledsPatternNameOf(i), "colour") == 0) ledsSetPattern(i);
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
      nosePress();
      break;
    case 'a':
      setAutoPlay(number < 0 ? !autoPlay : number > 0);
      break;
    case 'j':
      judge(number == 1 ? Verdict::Nice : number == 2 ? Verdict::Naughty : Verdict::Random);
      break;
    case 'r':
      if (number >= 0 && number <= 2) tricksSetNextVerdict((Verdict)number);
      break;  // no answer: it is a secret
    case 'd':
      countDown(number >= 1 && number <= audioSongCount() ? number - 1 : SONG_AFTER_COUNTDOWN);
      break;
    case 'k':
      if (number > 0) audioKey(number);
      break;
    case 'm':
      settingsSetNoseJudges(number > 0);
      reply("The nose %s\n", number > 0 ? "judges naughty or nice" : "plays songs");
      break;
    case 'c':
      setColour(cmd + 1);
      break;
    case 'p':
      startParty();
      break;
    case 'x':
      stopAll();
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
    case 'f':
      printFrame();
      break;
    case '?':
      printHelp();
      break;
    default:
      reply("Unknown command. Type ? for the list.\n");
  }
}

void handleSerial() {
  static char buf[16];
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
  constexpr uint32_t SAME_VISIT_MS = 60000;
  static bool wasConnected = false;
  static uint32_t lostMs = 0;
  const bool isConnected = bleIsConnected();
  if (isConnected != wasConnected) {
    Serial.printf("Phone %s\n", isConnected ? "connected" : "disconnected");
    // Not when the phone was only out of range for a moment.
    const bool isNew = lostMs == 0 || millis() - lostMs >= SAME_VISIT_MS;
    if (isConnected && isNew && !audioIsPlaying() && !tricksIsRunning()) tricksHello();
    if (!isConnected) lostMs = millis();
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
    const int count = presses;
    presses = 0;
    switch (count) {
      case 2:
        if (!tricksIsRunning()) judge(Verdict::Random);
        break;
      case 3: countDown(SONG_AFTER_COUNTDOWN); break;
      default: nosePress(); break;
    }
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
  settingsSave();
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
  settingsLoad();
  audioOk = audioBegin();
  bleOk = bleBegin();
  ledsSetHealthy(audioOk && bleOk);
  printHelp();
  tricksStartup();
}

void loop() {
  const uint32_t now = millis();

  if (powerSwitchedOff(now)) switchOff();
  handleSerial();
  handleBluetooth();
  handleButton(now);
  handleAutoPlay(now);
  tricksUpdate(now);
  settingsUpdate(now);
  sendStateChanges(now);
  ledsUpdate(now);
  delay(1);  // let other tasks on this core run
}
