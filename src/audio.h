// Melody player: synthesizes bell-like notes and sends them to the MAX98357A.
// It runs in its own task, so none of these functions block.
#pragma once

#include <stdint.h>

bool audioBegin();  // false if I2S or the task could not start

int audioSongCount();  // without the secret party song
int audioPartySong();  // its number, for audioPlay()
const char *audioSongName(int song);

void audioPlay(int song);  // starts from the beginning, replaces a playing song
void audioStop();          // short fade-out
bool audioIsPlaying();
int audioCurrentSong();  // -1 when nothing is playing

// Goes up by one when the last note of a song starts (not when a song is stopped).
uint32_t audioFinaleCount();

// The note that started most recently, for patterns that follow the music.
struct AudioNote {
  uint32_t number;  // changes with every new note
  uint8_t midi;     // 69 = A4 = 440 Hz
  uint8_t eighths;  // length, 2 = quarter note
};
AudioNote audioLatestNote();

void audioSetVolume(int percent);  // limited to 0..MAX_VOLUME_PERCENT
int audioVolume();

uint32_t audioFailedWrites();  // should stay 0
