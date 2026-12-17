#include "audio.h"

#include <Arduino.h>
#include <ESP_I2S.h>

#include <atomic>

#include "config.h"

namespace {

// ---------------------------------------------------------------------------
// Songs
// ---------------------------------------------------------------------------

// Note names as MIDI numbers (A4 = 69 = 440 Hz). FS = F sharp, EB/BB = E/B flat.
enum : uint8_t {
  D4 = 62, EB4 = 63, F4 = 65, G4 = 67, A4 = 69, B4 = 71,
  C5 = 72, D5 = 74, E5 = 76, F5 = 77, FS5 = 78, G5 = 79, A5 = 81, BB5 = 82, B5 = 83,
  C6 = 84, D6 = 86,
};

struct Note {
  uint8_t midi;
  uint8_t eighths;  // 2 = quarter note, 8 = whole note, 0 = together with the next note
};

struct Section {
  const Note *notes;
  int count;
};

struct Song {
  const char *name;
  int startTempo;  // quarter notes per minute, in the first section
  int endTempo;    // in the last section; changes step by step in between
  int transpose;  // semitones; the small speaker is weak below about 500 Hz
  const Section *sections;
  int sectionCount;
};

template <int N>
constexpr int lengthInEighths(const Note (&notes)[N]) {
  int sum = 0;
  for (const Note &note : notes) sum += note.eighths;
  return sum;
}

template <int N>
constexpr Section section(const Note (&notes)[N]) {
  return {notes, N};
}

// Jingle Bells (J. Pierpont, 1857), 4/4, one bar per group.
constexpr Note JINGLE_CHORUS[] = {
    {E5, 2}, {E5, 2}, {E5, 4},
    {E5, 2}, {E5, 2}, {E5, 4},
    {E5, 2}, {G5, 2}, {C5, 3}, {D5, 1},
    {E5, 8},
    {F5, 2}, {F5, 2}, {F5, 3}, {F5, 1},
    {F5, 2}, {E5, 2}, {E5, 2}, {E5, 1}, {E5, 1},
    {E5, 2}, {D5, 2}, {D5, 2}, {E5, 2},
    {D5, 4}, {G5, 4},

    {E5, 2}, {E5, 2}, {E5, 4},
    {E5, 2}, {E5, 2}, {E5, 4},
    {E5, 2}, {G5, 2}, {C5, 3}, {D5, 1},
    {E5, 8},
    {F5, 2}, {F5, 2}, {F5, 3}, {F5, 1},
    {F5, 2}, {E5, 2}, {E5, 2}, {E5, 1}, {E5, 1},
    {G5, 2}, {G5, 2}, {F5, 2}, {D5, 2},
    {C5, 8},
};

constexpr Note JINGLE_VERSE[] = {
    {G4, 2}, {E5, 2}, {D5, 2}, {C5, 2},
    {G4, 6}, {G4, 1}, {G4, 1},
    {G4, 2}, {E5, 2}, {D5, 2}, {C5, 2},
    {A4, 8},
    {A4, 2}, {F5, 2}, {E5, 2}, {D5, 2},
    {B4, 8},
    {G5, 2}, {G5, 2}, {F5, 2}, {D5, 2},
    {E5, 8},

    {G4, 2}, {E5, 2}, {D5, 2}, {C5, 2},
    {G4, 8},
    {G4, 2}, {E5, 2}, {D5, 2}, {C5, 2},
    {A4, 6}, {A4, 2},
    {A4, 2}, {F5, 2}, {E5, 2}, {D5, 2},
    {G5, 2}, {G5, 2}, {G5, 2}, {G5, 2},
    {A5, 2}, {G5, 2}, {F5, 2}, {D5, 2},
    {C5, 4}, {G5, 4},
};

// We Wish You a Merry Christmas (traditional), 3/4. Each part starts with a
// one-beat pickup and ends with a two-beat note.
constexpr Note WISH_VERSE[] = {
    {D5, 2},
    {G5, 2}, {G5, 1}, {A5, 1}, {G5, 1}, {FS5, 1},
    {E5, 2}, {E5, 2}, {E5, 2},
    {A5, 2}, {A5, 1}, {B5, 1}, {A5, 1}, {G5, 1},
    {FS5, 2}, {D5, 2}, {D5, 2},
    {B5, 2}, {B5, 1}, {C6, 1}, {B5, 1}, {A5, 1},
    {G5, 2}, {E5, 2}, {D5, 1}, {D5, 1},
    {E5, 2}, {A5, 2}, {FS5, 2},
    {G5, 4},
};

constexpr Note WISH_TIDINGS[] = {
    {D5, 2},
    {G5, 2}, {G5, 2}, {G5, 2},
    {FS5, 4}, {FS5, 2},
    {G5, 2}, {FS5, 2}, {E5, 2},
    {D5, 4}, {A5, 2},
    {B5, 2}, {A5, 2}, {G5, 2},
    {D6, 2}, {D5, 2}, {D5, 1}, {D5, 1},
    {E5, 2}, {A5, 2}, {FS5, 2},
    {G5, 4},
};

// Party mode: a short arrangement of Carol of the Bells (M. Leontovych, 1914), 3/4.
// The four-note bell figure, alone, over a falling bass, then higher up.
constexpr Note CAROL_BELLS[] = {
    {BB5, 2}, {A5, 1}, {BB5, 1}, {G5, 2},
    {BB5, 2}, {A5, 1}, {BB5, 1}, {G5, 2},
    {BB5, 2}, {A5, 1}, {BB5, 1}, {G5, 2},
    {BB5, 2}, {A5, 1}, {BB5, 1}, {G5, 2},
};

constexpr Note CAROL_BASS[] = {
    {G4, 0}, {BB5, 2}, {A5, 1}, {BB5, 1}, {G5, 2},
    {F4, 0}, {BB5, 2}, {A5, 1}, {BB5, 1}, {G5, 2},
    {EB4, 0}, {BB5, 2}, {A5, 1}, {BB5, 1}, {G5, 2},
    {D4, 0}, {BB5, 2}, {A5, 1}, {BB5, 1}, {G5, 2},
};

constexpr Note CAROL_HIGH[] = {
    {G4, 0}, {D6, 2}, {C6, 1}, {D6, 1}, {BB5, 2},
    {F4, 0}, {D6, 2}, {C6, 1}, {D6, 1}, {BB5, 2},
    {EB4, 0}, {D6, 2}, {C6, 1}, {D6, 1}, {BB5, 2},
    {D4, 0}, {D6, 2}, {C6, 1}, {D6, 1}, {BB5, 2},
};

constexpr Note CAROL_RUN[] = {
    {D5, 1}, {E5, 1}, {FS5, 1}, {G5, 1}, {A5, 1}, {BB5, 1},
    {A5, 4}, {FS5, 2},
    {D5, 1}, {E5, 1}, {FS5, 1}, {G5, 1}, {A5, 1}, {BB5, 1},
    {C6, 2}, {A5, 2}, {FS5, 2},
};

constexpr Note CAROL_END[] = {{G4, 0}, {D5, 0}, {G5, 6}};

// Catches a wrong note length at build time.
static_assert(lengthInEighths(JINGLE_CHORUS) == 16 * 8);
static_assert(lengthInEighths(JINGLE_VERSE) == 16 * 8);
static_assert(lengthInEighths(WISH_VERSE) == 8 * 6);
static_assert(lengthInEighths(WISH_TIDINGS) == 8 * 6);
static_assert(lengthInEighths(CAROL_BELLS) == 4 * 6);
static_assert(lengthInEighths(CAROL_BASS) == 4 * 6);
static_assert(lengthInEighths(CAROL_HIGH) == 4 * 6);
static_assert(lengthInEighths(CAROL_RUN) == 4 * 6);
static_assert(lengthInEighths(CAROL_END) == 6);

// The chorus comes first, so the song is recognised at once.
constexpr Section JINGLE_SECTIONS[] = {section(JINGLE_CHORUS), section(JINGLE_VERSE),
                                       section(JINGLE_CHORUS)};
constexpr Section WISH_SECTIONS[] = {section(WISH_VERSE), section(WISH_TIDINGS),
                                     section(WISH_VERSE)};

constexpr Section CAROL_SECTIONS[] = {
    section(CAROL_BELLS), section(CAROL_BASS), section(CAROL_HIGH), section(CAROL_RUN),
    section(CAROL_BASS),  section(CAROL_HIGH), section(CAROL_RUN),  section(CAROL_BASS),
    section(CAROL_HIGH),  section(CAROL_END)};

constexpr Song SONGS[] = {
    {"Jingle Bells", 200, 200, 5, JINGLE_SECTIONS, 3},
    {"We Wish You a Merry Christmas", 170, 170, 0, WISH_SECTIONS, 3},
    {"Carol of the Bells (party!)", 170, 300, 5, CAROL_SECTIONS, 10},
};
constexpr int NUM_SONGS = sizeof(SONGS) / sizeof(SONGS[0]);
constexpr int PARTY_SONG = NUM_SONGS - 1;  // keep it last

// ---------------------------------------------------------------------------
// Shared between the callers and the audio task
// ---------------------------------------------------------------------------

constexpr int CMD_NONE = -2;
constexpr int CMD_STOP = -1;  // 0 and up = play that song

std::atomic<int> command{CMD_NONE};
std::atomic<bool> playing{false};
std::atomic<int> currentSong{0};
std::atomic<uint32_t> finaleCount{0};
std::atomic<int> volumePercent{START_VOLUME_PERCENT};
std::atomic<uint32_t> failedWrites{0};
// Number (upper 16 bits), length and pitch in one value, so they always match.
std::atomic<uint32_t> latestNote{0};

I2SClass i2s;

// ---------------------------------------------------------------------------
// Synthesizer (only used by the audio task)
// ---------------------------------------------------------------------------

constexpr int FRAMES_PER_CHUNK = 128;  // about 3 ms
constexpr int NUM_VOICES = 6;          // notes that can ring at the same time
constexpr float DECAY_SECONDS = 0.35f;
constexpr float ATTACK_SECONDS = 0.002f;
constexpr float VOICE_LEVEL = 0.6f;  // leaves room for notes that overlap

constexpr int SINE_BITS = 11;
float sineTable[1 << SINE_BITS];

struct Voice {
  uint32_t phase = 0;  // a full turn is 2^32, so it wraps by itself
  uint32_t phaseStep = 0;
  float envelope = 0.0f;  // 1 at the start, then fades out
  float attack = 0.0f;    // rises 0 -> 1 quickly, avoids a click
};

Voice voices[NUM_VOICES];
int nextVoice = 0;

inline float sine(uint32_t phase) { return sineTable[phase >> (32 - SINE_BITS)]; }

void startNote(int midi, float loudness) {
  const float hz = 440.0f * powf(2.0f, (midi - 69) / 12.0f);
  Voice &v = voices[nextVoice];
  nextVoice = (nextVoice + 1) % NUM_VOICES;
  v.phase = 0;
  v.phaseStep = (uint32_t)(hz / SAMPLE_RATE * 4294967296.0f);
  v.envelope = loudness;
  v.attack = 0.0f;
}

// One sample of all ringing notes. The overtones fade faster than the base tone,
// which is what makes it sound like a bell.
float nextSample(float decayFactor, float attackStep) {
  float sum = 0.0f;
  for (Voice &v : voices) {
    if (v.envelope < 0.001f) continue;
    const float e = v.envelope;
    sum += v.attack * e *
           (0.65f * sine(v.phase) + 0.25f * e * sine(v.phase * 2) +
            0.10f * e * e * sine(v.phase * 4));
    v.phase += v.phaseStep;
    v.envelope *= decayFactor;
    if (v.attack < 1.0f) v.attack = min(1.0f, v.attack + attackStep);
  }
  // Quick passages can add up to more than full scale. Round off the peaks above 0.7
  // smoothly, since cutting them off sounds harsh.
  const float out = sum * VOICE_LEVEL;
  const float size = fabsf(out);
  if (size <= 0.7f) return out;
  const float over = (size - 0.7f) / 0.3f;
  return copysignf(0.7f + 0.3f * over / (1.0f + over), out);
}

// Steps through the notes of the current song.
struct Sequencer {
  const Song *song = nullptr;
  int sectionIndex = 0;
  int noteIndex = 0;
  uint32_t samplesLeft = 0;  // until the next note

  void start(const Song &newSong) {
    song = &newSong;
    sectionIndex = 0;
    noteIndex = 0;
    samplesLeft = 0;
  }

  // Call once per sample while a song is set.
  void tick() {
    if (samplesLeft > 0) {
      samplesLeft--;
      return;
    }
    if (noteIndex >= song->sections[sectionIndex].count) {
      noteIndex = 0;
      sectionIndex++;
    }
    if (sectionIndex >= song->sectionCount) {
      song = nullptr;  // finished; the last note keeps ringing out
      return;
    }
    const Section &part = song->sections[sectionIndex];
    // Quieter accompaniment notes that sound together with the next melody note.
    while (part.notes[noteIndex].eighths == 0) {
      startNote(part.notes[noteIndex++].midi + song->transpose, 0.5f);
    }
    const Note &note = part.notes[noteIndex++];
    if (sectionIndex == song->sectionCount - 1 && noteIndex == part.count) finaleCount++;
    const uint8_t midi = note.midi + song->transpose;
    startNote(midi, 1.0f);
    latestNote = (((latestNote >> 16) + 1) << 16) | (note.eighths << 8) | midi;
    const int tempo = song->startTempo + (song->endTempo - song->startTempo) *
                                             sectionIndex / (song->sectionCount - 1);
    samplesLeft = note.eighths * (SAMPLE_RATE * 30 / tempo) - 1;
  }
};

void audioTask(void *) {
  static int16_t samples[FRAMES_PER_CHUNK * 2];  // left, right, left, right, ...
  const float decayFactor = expf(-1.0f / (DECAY_SECONDS * SAMPLE_RATE));
  const float attackStep = 1.0f / (ATTACK_SECONDS * SAMPLE_RATE);
  Sequencer sequencer;
  bool stopping = false;
  float gain = 0.0f;  // follows the volume smoothly

  for (;;) {
    const int cmd = command.exchange(CMD_NONE);
    if (cmd == CMD_STOP) {
      sequencer.song = nullptr;
      stopping = true;
    } else if (cmd >= 0) {
      sequencer.start(SONGS[cmd]);
      stopping = false;
    }

    const float wantedGain = stopping ? 0.0f : volumePercent / 100.0f;
    for (int i = 0; i < FRAMES_PER_CHUNK; i++) {
      if (sequencer.song) sequencer.tick();
      gain += (wantedGain - gain) * 0.001f;  // about 25 ms
      const int16_t sample =
          (int16_t)(nextSample(decayFactor, attackStep) * gain * 32767.0f);
      // Same signal on both channels, so the amp's channel setting does not matter.
      samples[i * 2] = sample;
      samples[i * 2 + 1] = sample;
    }
    playing = sequencer.song != nullptr;

    // Waits until there is room, which also sets the pace of this task.
    if (i2s.write((const uint8_t *)samples, sizeof(samples)) != sizeof(samples)) {
      failedWrites++;
      vTaskDelay(1);  // do not hog the core if writing keeps failing
    }
  }
}

}  // namespace

bool audioBegin() {
  const int tableSize = 1 << SINE_BITS;
  for (int i = 0; i < tableSize; i++) sineTable[i] = sinf(TWO_PI * i / tableSize);

  i2s.setPins(I2S_BCLK_PIN, I2S_LRC_PIN, I2S_DOUT_PIN);
  if (!i2s.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT,
                 I2S_SLOT_MODE_STEREO)) {
    return false;
  }
  // Core 0, so it stays out of the way of loop() and the LEDs on core 1.
  return xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 5, nullptr, 0) ==
         pdPASS;
}

int audioSongCount() { return PARTY_SONG; }

int audioPartySong() { return PARTY_SONG; }

const char *audioSongName(int song) {
  return song >= 0 && song < NUM_SONGS ? SONGS[song].name : "?";
}

void audioPlay(int song) {
  if (song < 0 || song >= NUM_SONGS) return;
  currentSong = song;
  command = song;
}

void audioStop() { command = CMD_STOP; }

bool audioIsPlaying() {
  const int pending = command;  // not yet picked up by the task
  if (pending == CMD_STOP) return false;
  return pending >= 0 || playing;
}

int audioCurrentSong() { return audioIsPlaying() ? currentSong.load() : -1; }

uint32_t audioFinaleCount() { return finaleCount; }

AudioNote audioLatestNote() {
  const uint32_t packed = latestNote;
  return {packed >> 16, (uint8_t)packed, (uint8_t)(packed >> 8)};
}

void audioSetVolume(int percent) {
  volumePercent = constrain(percent, 0, MAX_VOLUME_PERCENT);
}

int audioVolume() { return volumePercent; }

uint32_t audioFailedWrites() { return failedWrites; }
