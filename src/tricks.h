// Party tricks: short light shows with matching sounds.
#pragma once

#include <stdint.h>

void tricksUpdate(uint32_t now);  // call often
void tricksStop();                // does not stop a sound that is already playing
bool tricksIsRunning();

void tricksStartup();  // when the tie is switched on
void tricksHello();    // when a phone connects

// Naughty or nice: the lights scan whoever pressed the nose, then the verdict comes.
enum class Verdict : uint8_t { Random, Nice, Naughty };
void tricksJudge(Verdict verdict = Verdict::Random);
// Secretly decides the next random verdict. Goes back to Random once it has been used.
void tricksSetNextVerdict(Verdict verdict);
Verdict tricksNextVerdict();

void tricksCountdown(int song);  // ten seconds, then fireworks and this song
