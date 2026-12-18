#include "tricks.h"

#include <Arduino.h>

#include "audio.h"
#include "leds.h"

namespace {

constexpr uint32_t SCAN_MS = 3400;  // the sound is 3 s, then a moment of silence
constexpr uint32_t VERDICT_MS = 5200;
constexpr uint32_t NICE_PERCENT = 60;
constexpr int COUNTDOWN_SECONDS = 10;
constexpr int HIGH_TICKS = 3;  // the last ones sound higher
constexpr uint32_t FIREWORKS_MS = 9000;

enum class Step { Idle, Scan, Verdict, Countdown };
Step step = Step::Idle;
uint32_t stepStartMs = 0;

bool nextIsNice = true;
Verdict nextVerdict = Verdict::Random;
int songAfterCountdown = 0;
int ticksDone = 0;

void startStep(Step newStep) {
  step = newStep;
  stepStartMs = millis();
}

}  // namespace

void tricksUpdate(uint32_t) {
  const uint32_t elapsed = millis() - stepStartMs;
  switch (step) {
    case Step::Scan:
      if (elapsed < SCAN_MS) break;
      startStep(Step::Verdict);
      ledsStartTrick(nextIsNice ? Trick::Nice : Trick::Naughty, VERDICT_MS);
      audioSound(nextIsNice ? Sound::Nice : Sound::Naughty);
      break;
    case Step::Verdict:
      if (elapsed >= VERDICT_MS) step = Step::Idle;
      break;
    case Step::Countdown:
      if (elapsed >= COUNTDOWN_SECONDS * 1000) {
        step = Step::Idle;
        ledsStartTrick(Trick::Fireworks, FIREWORKS_MS);
        audioPlay(songAfterCountdown);
      } else if (elapsed >= ticksDone * 1000u) {
        audioSound(ticksDone < COUNTDOWN_SECONDS - HIGH_TICKS ? Sound::Tick : Sound::TickHigh);
        ticksDone++;
      }
      break;
    case Step::Idle: break;
  }
}

void tricksStop() {
  step = Step::Idle;
  ledsStartTrick(Trick::None, 0);
}

bool tricksIsRunning() { return step != Step::Idle; }

void tricksStartup() {
  ledsStartTrick(Trick::Startup, 1700);
  audioSound(Sound::Chime);
}

void tricksHello() {
  ledsStartTrick(Trick::Hello, 900);
  audioSound(Sound::Hello);
}

void tricksJudge(Verdict verdict) {
  if (verdict == Verdict::Random) {
    verdict = nextVerdict;
    nextVerdict = Verdict::Random;
  }
  nextIsNice = verdict == Verdict::Random ? esp_random() % 100 < NICE_PERCENT
                                          : verdict == Verdict::Nice;
  audioStop();
  startStep(Step::Scan);
  ledsStartTrick(Trick::Scan, SCAN_MS);
  audioSound(Sound::Scan);
}

void tricksSetNextVerdict(Verdict verdict) { nextVerdict = verdict; }

Verdict tricksNextVerdict() { return nextVerdict; }

void tricksCountdown(int song) {
  songAfterCountdown = song;
  ticksDone = 0;
  audioStop();
  startStep(Step::Countdown);
  ledsStartTrick(Trick::Countdown, COUNTDOWN_SECONDS * 1000);
}
