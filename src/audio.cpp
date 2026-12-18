#include "audio.h"

#include <Arduino.h>
#include <ESP_I2S.h>

#include <atomic>

#include "config.h"
#include "songs.h"

namespace {

static_assert(sizeof(SOUNDS) / sizeof(SOUNDS[0]) == (size_t)Sound::Count);

// ---------------------------------------------------------------------------
// Shared between the callers and the audio task
// ---------------------------------------------------------------------------

constexpr int CMD_NONE = -2;
constexpr int CMD_STOP = -1;  // 0 and up = play that song

std::atomic<int> command{CMD_NONE};
std::atomic<bool> playing{false};
std::atomic<int> currentSong{0};
std::atomic<uint32_t> finaleCount{0};
std::atomic<uint32_t> beatCount{0};
std::atomic<int> volumePercent{START_VOLUME_PERCENT};
std::atomic<uint32_t> failedWrites{0};
std::atomic<int> peakLoad{0};
// Number (upper 16 bits), length in 16 ms steps and pitch in one value, so they always match.
std::atomic<uint32_t> latestNote{0};

// Sound effects and live notes wait here for the audio task.
struct Extra {
  bool isKey;     // a live note, otherwise a sound effect
  uint8_t value;  // MIDI number or Sound
};
QueueHandle_t extras = nullptr;

I2SClass i2s;

// ---------------------------------------------------------------------------
// Synthesizer (only used by the audio task)
// ---------------------------------------------------------------------------

constexpr int FRAMES_PER_CHUNK = 128;  // about 3 ms
constexpr int NUM_VOICES = 14;         // notes that can ring at the same time
constexpr float VOICE_LEVEL = 0.6f;    // leaves room for notes that overlap
constexpr float SILENCE = 0.001f;

constexpr int SINE_BITS = 11;
float sineTable[1 << SINE_BITS];

inline float sine(uint32_t phase) { return sineTable[phase >> (32 - SINE_BITS)]; }

// How much is left after each sample, when a sound fades to 37 % in this time.
float decayPerSample(float seconds) { return expf(-1.0f / (seconds * SAMPLE_RATE)); }

struct Voice {
  uint32_t phase = 0;  // a full turn is 2^32, so it wraps by itself
  uint32_t phaseStep = 0;
  float envelope = 0.0f;  // the loudness at the start, then fades out
  float decay = 0.0f;
  float attack = 0.0f;  // rises 0 -> 1 quickly, avoids a click
  float attackStep = 0.0f;
  uint32_t holdSamples = 0;  // before it starts to fade
  Timbre timbre = Timbre::Bell;
};

Voice voices[NUM_VOICES];
float vibrato = 0.0f;  // -1 to 1, for the horn

void startNote(int midi, float loudness, Timbre timbre, uint32_t samples = 0) {
  // Replace the quietest one. Cutting off a loud note would click.
  Voice *v = &voices[0];
  for (Voice &other : voices) {
    if (other.envelope < v->envelope) v = &other;
  }
  const float hz = 440.0f * powf(2.0f, (midi - 69) / 12.0f);
  v->phase = 0;
  v->phaseStep = (uint32_t)(hz / SAMPLE_RATE * 4294967296.0f);
  v->envelope = loudness;
  v->attack = 0.0f;
  v->attackStep = 1.0f / (0.002f * SAMPLE_RATE);
  v->holdSamples = 0;
  v->timbre = timbre;
  switch (timbre) {
    case Timbre::Bell: v->decay = decayPerSample(0.35f); break;
    case Timbre::Pluck: v->decay = decayPerSample(0.22f); break;
    case Timbre::Tick: v->decay = decayPerSample(0.025f); break;
    case Timbre::Horn:
      v->decay = decayPerSample(0.05f);
      v->attackStep = 1.0f / (0.04f * SAMPLE_RATE);
      v->holdSamples = samples * 8 / 10;
      break;
  }
}

// Sleigh bells: a burst of noise through two resonating filters.
struct SleighBells {
  struct Resonator {
    float feedback1 = 0.0f, feedback2 = 0.0f, y1 = 0.0f, y2 = 0.0f;
    void tune(float hz, float r) {
      feedback1 = 2.0f * r * cosf(TWO_PI * hz / SAMPLE_RATE);
      feedback2 = -r * r;
    }
    float next(float in) {
      const float y = in + feedback1 * y1 + feedback2 * y2;
      y2 = y1;
      y1 = y;
      return y;
    }
  };
  Resonator low, high;
  float envelope = 0.0f;
  float decay = 0.0f;
  uint32_t random = 0x1234567;

  void begin() {
    low.tune(6300.0f, 0.97f);
    high.tune(9200.0f, 0.97f);
    decay = decayPerSample(0.045f);
  }

  void hit(float loudness) { envelope = max(envelope, loudness); }

  float next() {
    if (envelope < SILENCE) return 0.0f;
    random ^= random << 13;
    random ^= random >> 17;
    random ^= random << 5;
    const float noise = (int32_t)random * (1.0f / 2147483648.0f);
    const float out = (low.next(noise) + high.next(noise)) * envelope * 0.035f;
    envelope *= decay;
    return out;
  }
};
SleighBells sleighBells;

// One sample of everything that sounds.
float nextSample() {
  float sum = 0.0f;
  for (Voice &v : voices) {
    if (v.envelope < SILENCE) continue;
    const float e = v.envelope;
    const uint32_t p = v.phase;
    float wave = 0.0f;
    uint32_t step = v.phaseStep;
    switch (v.timbre) {
      case Timbre::Bell:
        // The overtones fade faster than the base tone, which makes it sound like a bell.
        wave = 0.65f * sine(p) + 0.25f * e * sine(p * 2) + 0.10f * e * e * sine(p * 4);
        break;
      case Timbre::Pluck:  // clear overtones, so the small speaker can carry low notes
        wave = 0.55f * sine(p) + 0.30f * sine(p * 2) + 0.15f * sine(p * 3);
        break;
      case Timbre::Tick: wave = 0.7f * sine(p) + 0.3f * sine(p * 3); break;
      case Timbre::Horn:
        wave = 0.36f * sine(p) + 0.26f * sine(p * 2) + 0.18f * sine(p * 3) +
               0.12f * sine(p * 4) + 0.08f * sine(p * 5);
        step += (int32_t)(v.phaseStep * 0.012f * vibrato);
        break;
    }
    sum += v.attack * e * wave;
    v.phase += step;
    if (v.holdSamples > 0) {
      v.holdSamples--;
    } else {
      v.envelope *= v.decay;
    }
    if (v.attack < 1.0f) v.attack = min(1.0f, v.attack + v.attackStep);
  }
  // Quick passages can add up to more than full scale. Round off the peaks above 0.7
  // smoothly, since cutting them off sounds harsh.
  const float out = sum * VOICE_LEVEL + sleighBells.next();
  const float size = fabsf(out);
  if (size <= 0.7f) return out;
  const float over = (size - 0.7f) / 0.3f;
  return copysignf(0.7f + 0.3f * over / (1.0f + over), out);
}

void publishNote(int midi, uint32_t ms) {
  const uint32_t length = min<uint32_t>(ms / 16, 255);
  latestNote = (((latestNote >> 16) + 1) << 16) | (length << 8) | (uint8_t)midi;
}

// Moves a note by whole octaves, into the octave that starts at `lowest`.
int foldInto(int midi, int lowest) { return lowest + ((midi - lowest) % 12 + 12) % 12; }

// Steps through a song: melody, backing chords and sleigh bells, one unit at a time.
struct Sequencer {
  const Song *song = nullptr;
  bool isEffect = false;  // sound effects do not control the lights

  void start(const Song &newSong) {
    song = &newSong;
    sectionIndex = 0;
    beginSection();
  }

  // Call once per sample.
  void tick() {
    if (song == nullptr) return;
    if (samplesLeft > 0) {
      samplesLeft--;
      return;
    }
    if (noteUnits == 0 && noteIndex >= song->sections[sectionIndex].count) {
      sectionIndex++;
      if (sectionIndex >= song->sectionCount) {
        song = nullptr;  // finished; the last note keeps ringing out
        return;
      }
      beginSection();
    }

    const int steps = max(1, song->sectionCount - 1);
    const int tempo = song->startTempo + (song->endTempo - song->startTempo) * sectionIndex / steps;
    const uint32_t samplesPerPair = SAMPLE_RATE * 60 / tempo;
    const Section &part = song->sections[sectionIndex];
    if (noteUnits == 0) playMelody(part, samplesPerPair / 2);
    if (part.chords != nullptr) playChord(part);
    playBeat();

    // With swing, the first unit of each pair is longer than the second.
    const bool isSecond = unit & 1;
    const float share = isSecond ? 1.0f - song->swing : song->swing;
    samplesLeft = (uint32_t)(samplesPerPair * share) - 1;
    noteUnits--;
    unit++;
  }

 private:
  int sectionIndex = 0;
  int noteIndex = 0;
  int noteUnits = 0;  // left of the current note
  int chordIndex = 0;
  int chordUnits = 0;     // left of the current chord
  int chordPosition = 0;  // units since the chord started
  int unit = 0;           // 0 = start of the first full bar
  uint32_t samplesLeft = 0;

  void beginSection() {
    const Section &part = song->sections[sectionIndex];
    noteIndex = noteUnits = 0;
    chordIndex = chordUnits = chordPosition = 0;
    const bool hasPickup = part.chords != nullptr && part.chords[0].root == NO_CHORD;
    unit = hasPickup ? -part.chords[0].units : 0;
    samplesLeft = 0;
  }

  void playMelody(const Section &part, uint32_t samplesPerUnit) {
    // Quieter accompaniment notes that sound together with the next melody note.
    while (part.notes[noteIndex].units == 0) {
      startNote(part.notes[noteIndex++].midi + song->transpose, 0.5f, song->timbre);
    }
    const Note &note = part.notes[noteIndex++];
    noteUnits = note.units;
    if (note.midi == PAUSE) return;

    const uint32_t samples = note.units * samplesPerUnit;
    startNote(note.midi + song->transpose, 1.0f, song->timbre, samples);
    if (isEffect) return;
    publishNote(note.midi + song->transpose, samples / (SAMPLE_RATE / 1000));
    if (sectionIndex == song->sectionCount - 1 && onlyPausesLeft(part)) finaleCount++;
  }

  bool onlyPausesLeft(const Section &part) const {
    for (int i = noteIndex; i < part.count; i++) {
      if (part.notes[i].midi != PAUSE) return false;
    }
    return true;
  }

  void playChord(const Section &part) {
    if (chordUnits == 0) {
      if (chordIndex >= part.chordCount) return;
      chordUnits = part.chords[chordIndex++].units;
      chordPosition = 0;
    }
    const Chord &chord = part.chords[chordIndex - 1];
    if (chord.root != NO_CHORD && chordPosition % song->beatUnits == 0) {
      playBacking(chord, chordPosition / song->beatUnits);
    }
    chordPosition++;
    chordUnits--;
  }

  void playBacking(const Chord &chord, int beat) {
    const int root = chord.root + song->transpose;
    const int bass = foldInto(root, 60);
    if (song->backing == Backing::Arpeggio) {
      const int tones[] = {bass, bass + chord.third, bass + 7, bass + 12, bass + 7,
                           bass + chord.third};
      startNote(tones[beat % 6], 0.17f, Timbre::Pluck);
    } else if (song->backing == Backing::OomPah) {
      const int beatInBar = beat % song->beatsPerBar;
      if (beatInBar == 0) {
        startNote(bass, 0.24f, Timbre::Pluck);
      } else if (beatInBar == 2 && song->beatsPerBar == 4) {
        startNote(foldInto(root + 7, 60), 0.22f, Timbre::Pluck);
      } else {
        startNote(foldInto(root + chord.third, 66), 0.12f, Timbre::Pluck);
        startNote(foldInto(root + 7, 66), 0.12f, Timbre::Pluck);
      }
    }
  }

  void playBeat() {
    const bool onBeat = unit % song->beatUnits == 0;
    if (onBeat && !isEffect) beatCount++;
    if (!song->sleighBells) return;
    if (onBeat) {
      const bool isFirst = unit % (song->beatUnits * song->beatsPerBar) == 0;
      sleighBells.hit(isFirst ? 1.0f : 0.7f);
    } else if (unit % song->beatUnits == song->beatUnits / 2) {
      sleighBells.hit(0.35f);
    }
  }
};

void audioTask(void *) {
  static int16_t samples[FRAMES_PER_CHUNK * 2];  // left, right, left, right, ...
  constexpr uint32_t CHUNK_US = FRAMES_PER_CHUNK * 1000000LL / SAMPLE_RATE;
  static Sequencer music;
  static Sequencer effect;
  effect.isEffect = true;
  sleighBells.begin();
  bool stopping = false;
  float gain = 0.0f;  // follows the volume smoothly

  for (;;) {
    const uint32_t startUs = micros();
    // Before taking the command, or audioIsPlaying() would be false for a moment in between.
    if (command >= 0) playing = true;
    const int cmd = command.exchange(CMD_NONE);
    if (cmd == CMD_STOP) {
      music.song = nullptr;
      effect.song = nullptr;
      stopping = true;
    } else if (cmd >= 0) {
      music.start(SONGS[cmd]);
      stopping = false;
    }
    Extra extra;
    while (xQueueReceive(extras, &extra, 0) == pdTRUE) {
      stopping = false;
      if (extra.isKey) {
        startNote(extra.value, 0.9f, Timbre::Bell);
        publishNote(extra.value, 300);
      } else {
        effect.start(SOUNDS[extra.value]);
      }
    }

    static uint32_t vibratoPhase = 0;
    vibratoPhase += (uint32_t)(5.5f * FRAMES_PER_CHUNK / SAMPLE_RATE * 4294967296.0f);  // 5.5 Hz
    vibrato = sine(vibratoPhase);

    const float wantedGain = stopping ? 0.0f : volumePercent / 100.0f;
    for (int i = 0; i < FRAMES_PER_CHUNK; i++) {
      music.tick();
      effect.tick();
      gain += (wantedGain - gain) * 0.001f;  // about 25 ms
      const int16_t sample = (int16_t)(nextSample() * gain * 32767.0f);
      // Same signal on both channels, so the amp's channel setting does not matter.
      samples[i * 2] = sample;
      samples[i * 2 + 1] = sample;
    }
    playing = music.song != nullptr;
    if (stopping && gain < SILENCE) {  // faded out: nothing may ring on into the next song
      for (Voice &v : voices) v.envelope = 0.0f;
    }
    const int load = (micros() - startUs) * 100 / CHUNK_US;
    if (load > peakLoad) peakLoad = load;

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

  extras = xQueueCreate(16, sizeof(Extra));
  if (extras == nullptr) return false;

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

void audioSound(Sound sound) {
  const Extra extra = {false, (uint8_t)sound};
  if (extras != nullptr && sound < Sound::Count) xQueueSend(extras, &extra, 0);
}

void audioKey(int midi) {
  const Extra extra = {true, (uint8_t)constrain(midi, 72, 88)};
  if (extras != nullptr) xQueueSend(extras, &extra, 0);
}

uint32_t audioFinaleCount() { return finaleCount; }

AudioNote audioLatestNote() {
  const uint32_t packed = latestNote;
  return {packed >> 16, (uint8_t)packed, (uint16_t)(((packed >> 8) & 0xFF) * 16)};
}

uint32_t audioBeatCount() { return beatCount; }

void audioSetVolume(int percent) {
  volumePercent = constrain(percent, 0, MAX_VOLUME_PERCENT);
}

int audioVolume() { return volumePercent; }

uint32_t audioFailedWrites() { return failedWrites; }

int audioPeakLoad() { return peakLoad; }
