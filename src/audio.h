// Melody player: synthesizes bell-like notes and sends them to the MAX98357A.
// It runs in its own task, so none of these functions block.
#pragma once

#include <stdint.h>

bool audioBegin();  // false if I2S or the task could not start

int audioSongCount();  // without the secret party song
int audioPartySong();  // its number, for audioPlay()
const char *audioSongName(int song);

void audioPlay(int song);  // starts from the beginning, replaces a playing song
void audioStop();          // short fade-out, also for sound effects
bool audioIsPlaying();     // songs only, not sound effects
int audioCurrentSong();    // -1 when no song is playing

// Short sound effects. They can sound on top of a song.
enum class Sound : uint8_t { Chime, Hello, Tick, TickHigh, Scan, Nice, Naughty, Count };
void audioSound(Sound sound);

void audioKey(int midi);  // one note played live, 72 (C5) to 88 (E6)

// Goes up by one when the last note of a song starts (not when a song is stopped).
uint32_t audioFinaleCount();

// The note that started most recently, for patterns that follow the music.
struct AudioNote {
  uint32_t number;  // changes with every new note
  uint8_t midi;     // 69 = A4 = 440 Hz
  uint16_t ms;      // length
};
AudioNote audioLatestNote();
uint32_t audioBeatCount();  // goes up by one on every beat of a song

void audioSetVolume(int percent);  // limited to 0..MAX_VOLUME_PERCENT
int audioVolume();

uint32_t audioFailedWrites();  // should stay 0
int audioPeakLoad();  // worst case so far, percent of the time there is. Keep well below 100
