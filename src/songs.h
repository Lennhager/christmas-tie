// The songs as note lists. Only included by audio.cpp.
//
// All of them are out of copyright. Where a source is given, the notes were checked against
// it.
#pragma once

#include <stdint.h>

namespace {

// Note names as MIDI numbers (A4 = 69 = 440 Hz). FS = F sharp, EB/BB = E/B flat.
enum : uint8_t {
  PAUSE = 0,
  C4 = 60, D4 = 62, EB4 = 63, E4 = 64, F4 = 65, FS4 = 66, G4 = 67, A4 = 69, BB4 = 70, B4 = 71,
  C5 = 72, CS5 = 73, D5 = 74, EB5 = 75, E5 = 76, F5 = 77, FS5 = 78, G5 = 79, GS5 = 80, A5 = 81,
  BB5 = 82, B5 = 83, C6 = 84, D6 = 86, E6 = 88, F6 = 89, G6 = 91, C7 = 96,
};

// Lengths are in units. Two units are one quarter note at the song's tempo. In songs with
// sixteenth notes all lengths are doubled, since a unit is the shortest there is.
struct Note {
  uint8_t midi;
  uint8_t units;  // 0 = together with the next note
};

// Roots of the chords. The octave is chosen by the player.
enum : uint8_t { pC = 0, pD = 2, pEB = 3, pE = 4, pF = 5, pG = 7, pA = 9, pBB = 10, pB = 11,
                 NO_CHORD = 255 };
struct Chord {
  uint8_t root;
  uint8_t third;  // semitones above the root: 4 = major, 3 = minor
  uint8_t units;
};
constexpr Chord maj(uint8_t root, uint8_t units) { return {root, 4, units}; }
constexpr Chord mnr(uint8_t root, uint8_t units) { return {root, 3, units}; }
// First in a section: notes before the first full bar (a pickup).
constexpr Chord pickup(uint8_t units) { return {NO_CHORD, 0, units}; }

struct Section {
  const Note *notes;
  int count;
  const Chord *chords;  // nullptr = melody only
  int chordCount;
};

enum class Backing : uint8_t {
  None,
  OomPah,    // bass note on the first beat, chord on the others
  Arpeggio,  // one chord note per beat
};
enum class Timbre : uint8_t { Bell, Pluck, Tick, Horn };

struct Song {
  const char *name;
  int startTempo;  // quarter notes per minute, in the first section
  int endTempo;    // in the last section; changes step by step in between
  int transpose;   // semitones; the small speaker is weak below about 500 Hz
  const Section *sections;
  int sectionCount;
  uint8_t beatUnits;    // units per beat
  uint8_t beatsPerBar;
  Backing backing;
  bool sleighBells;
  float swing = 0.5f;  // share of a pair of units that goes to the first one
  Timbre timbre = Timbre::Bell;
};

template <int N>
constexpr int lengthInUnits(const Note (&notes)[N]) {
  int sum = 0;
  for (const Note &note : notes) sum += note.units;
  return sum;
}

template <int N>
constexpr int lengthInUnits(const Chord (&chords)[N]) {
  int sum = 0;
  for (const Chord &chord : chords) sum += chord.units;
  return sum;
}

template <int N>
constexpr Section section(const Note (&notes)[N]) {
  return {notes, N, nullptr, 0};
}

template <int N, int M>
constexpr Section section(const Note (&notes)[N], const Chord (&chords)[M]) {
  return {notes, N, chords, M};
}

// ---------------------------------------------------------------------------
// Jingle Bells (J. Pierpont, 1857), 4/4, one bar per group.
// ---------------------------------------------------------------------------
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
constexpr Chord JINGLE_CHORUS_CHORDS[] = {
    maj(pC, 8), maj(pC, 8), maj(pC, 8), maj(pC, 8), maj(pF, 8), maj(pC, 8), maj(pD, 8), maj(pG, 8),
    maj(pC, 8), maj(pC, 8), maj(pC, 8), maj(pC, 8), maj(pF, 8), maj(pC, 8), maj(pG, 8), maj(pC, 8),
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
constexpr Chord JINGLE_VERSE_CHORDS[] = {
    maj(pC, 8), maj(pC, 8), maj(pC, 8), maj(pF, 8), maj(pF, 8), maj(pG, 8), maj(pG, 8), maj(pC, 8),
    maj(pC, 8), maj(pC, 8), maj(pC, 8), maj(pF, 8), maj(pF, 8), maj(pG, 8), maj(pG, 8),
    maj(pC, 4), maj(pG, 4),
};

// ---------------------------------------------------------------------------
// We Wish You a Merry Christmas (traditional), 3/4. Each part starts with a one-beat pickup
// and ends with a two-beat note.
// ---------------------------------------------------------------------------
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
constexpr Chord WISH_VERSE_CHORDS[] = {
    pickup(2), maj(pG, 6), maj(pC, 6), maj(pA, 6), maj(pD, 6), maj(pB, 6), mnr(pE, 6),
    maj(pC, 2), maj(pD, 4), maj(pG, 4),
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
constexpr Chord WISH_TIDINGS_CHORDS[] = {
    pickup(2), maj(pG, 6), maj(pD, 6), maj(pA, 6), maj(pD, 6), maj(pG, 6), maj(pG, 6),
    maj(pC, 2), maj(pD, 4), maj(pG, 4),
};

// ---------------------------------------------------------------------------
// Deck the Halls (Welsh, 16th century), 4/4.
// ---------------------------------------------------------------------------
constexpr Note DECK[] = {
    {G5, 3}, {F5, 1}, {E5, 2}, {D5, 2},
    {C5, 2}, {D5, 2}, {E5, 2}, {C5, 2},
    {D5, 1}, {E5, 1}, {F5, 1}, {D5, 1}, {E5, 3}, {D5, 1},
    {C5, 2}, {B4, 2}, {C5, 4},

    {G5, 3}, {F5, 1}, {E5, 2}, {D5, 2},
    {C5, 2}, {D5, 2}, {E5, 2}, {C5, 2},
    {D5, 1}, {E5, 1}, {F5, 1}, {D5, 1}, {E5, 3}, {D5, 1},
    {C5, 2}, {B4, 2}, {C5, 4},

    {D5, 3}, {E5, 1}, {F5, 2}, {D5, 2},
    {E5, 3}, {F5, 1}, {G5, 2}, {D5, 2},
    {E5, 1}, {FS5, 1}, {G5, 2}, {A5, 1}, {B5, 1}, {C6, 2},
    {B5, 2}, {A5, 2}, {G5, 4},

    {G5, 3}, {F5, 1}, {E5, 2}, {D5, 2},
    {C5, 2}, {D5, 2}, {E5, 2}, {C5, 2},
    {A5, 1}, {A5, 1}, {A5, 1}, {A5, 1}, {G5, 3}, {F5, 1},
    {E5, 2}, {D5, 2}, {C5, 4},
};
constexpr Chord DECK_CHORDS[] = {
    maj(pC, 8), maj(pC, 8), maj(pG, 4), maj(pC, 4), maj(pG, 4), maj(pC, 4),
    maj(pC, 8), maj(pC, 8), maj(pG, 4), maj(pC, 4), maj(pG, 4), maj(pC, 4),
    maj(pG, 8), maj(pC, 4), maj(pG, 4), maj(pC, 4), maj(pF, 4), maj(pD, 4), maj(pG, 4),
    maj(pC, 8), maj(pC, 8), maj(pF, 4), maj(pC, 4), maj(pG, 4), maj(pC, 4),
};

// ---------------------------------------------------------------------------
// Joy to the World (L. Mason, 1839), 2/4, lengths doubled.
// Source: en.wikipedia.org/wiki/Joy_to_the_World
// ---------------------------------------------------------------------------
constexpr Note JOY[] = {
    {D5, 4}, {CS5, 3}, {B4, 1},
    {A4, 6}, {G4, 2},
    {FS4, 4}, {E4, 4},
    {D4, 6}, {A4, 2},
    {B4, 6}, {B4, 2},
    {CS5, 6}, {CS5, 2},
    {D5, 14}, {D5, 2},
    {D5, 2}, {CS5, 2}, {B4, 2}, {A4, 2},
    {A4, 3}, {G4, 1}, {FS4, 2}, {D5, 2},
    {D5, 2}, {CS5, 2}, {B4, 2}, {A4, 2},
    {A4, 3}, {G4, 1}, {FS4, 2}, {FS4, 2},
    {FS4, 2}, {FS4, 2}, {FS4, 2}, {FS4, 1}, {G4, 1},
    {A4, 6}, {G4, 1}, {FS4, 1},
    {E4, 2}, {E4, 2}, {E4, 2}, {E4, 1}, {FS4, 1},
    {G4, 6}, {FS4, 1}, {E4, 1},
    {FS4, 2}, {D5, 4}, {B4, 2},
    {A4, 3}, {G4, 1}, {FS4, 2}, {G4, 2},
    {FS4, 4}, {E4, 4},
    {D4, 8},
};
constexpr Chord JOY_CHORDS[] = {
    maj(pD, 8), maj(pD, 8), maj(pA, 8), maj(pD, 8), maj(pG, 8), maj(pA, 8), maj(pD, 8), maj(pD, 8),
    maj(pD, 8), maj(pD, 8), maj(pD, 8), maj(pD, 8), maj(pD, 8), maj(pD, 8), maj(pA, 8), maj(pA, 8),
    maj(pD, 8), maj(pD, 8), maj(pA, 8), maj(pD, 8),
};

// ---------------------------------------------------------------------------
// Silent Night (F. X. Gruber, 1818), 6/8, lengths doubled.
// Source: en.wikipedia.org/wiki/Silent_Night, with today's "all is calm" and "sleep in".
// ---------------------------------------------------------------------------
constexpr Note SILENT[] = {
    {G5, 3}, {A5, 1}, {G5, 2}, {E5, 6},
    {G5, 3}, {A5, 1}, {G5, 2}, {E5, 6},
    {D6, 4}, {D6, 2}, {B5, 6},
    {C6, 4}, {C6, 2}, {G5, 6},
    {A5, 4}, {A5, 2}, {C6, 3}, {B5, 1}, {A5, 2},
    {G5, 3}, {A5, 1}, {G5, 2}, {E5, 6},
    {A5, 4}, {A5, 2}, {C6, 3}, {B5, 1}, {A5, 2},
    {G5, 3}, {A5, 1}, {G5, 2}, {E5, 6},
    {D6, 4}, {D6, 2}, {F6, 3}, {D6, 1}, {B5, 2},
    {C6, 6}, {E6, 6},
    {C6, 3}, {G5, 1}, {E5, 2}, {G5, 3}, {F5, 1}, {D5, 2},
    {C5, 12},
};
constexpr Chord SILENT_CHORDS[] = {
    maj(pC, 12), maj(pC, 12), maj(pG, 12), maj(pC, 12), maj(pF, 12), maj(pC, 12),
    maj(pF, 12), maj(pC, 12), maj(pG, 12), maj(pC, 12), maj(pC, 6), maj(pG, 6), maj(pC, 12),
};

// ---------------------------------------------------------------------------
// O Christmas Tree (O Tannenbaum, traditional), 3/4, lengths doubled.
// Source: en.wikipedia.org/wiki/O_Tannenbaum
// ---------------------------------------------------------------------------
constexpr Note TREE_A[] = {
    {D4, 2},
    {G4, 3}, {G4, 1}, {G4, 4}, {A4, 4},
    {B4, 3}, {B4, 1}, {B4, 6}, {B4, 2},
    {A4, 2}, {B4, 2}, {C5, 4}, {FS4, 4},
    {A4, 4}, {G4, 4}, {PAUSE, 2},
};
constexpr Chord TREE_A_CHORDS[] = {
    pickup(2), maj(pG, 8), maj(pD, 4), maj(pG, 12), mnr(pA, 8), maj(pD, 4), maj(pD, 4), maj(pG, 6),
};
constexpr Note TREE_B[] = {
    {D5, 2},
    {D5, 2}, {B4, 2}, {E5, 6}, {D5, 2},
    {D5, 2}, {C5, 2}, {C5, 6}, {C5, 2},
    {C5, 2}, {A4, 2}, {D5, 6}, {C5, 2},
    {C5, 2}, {B4, 2}, {B4, 4}, {PAUSE, 2},
};
constexpr Chord TREE_B_CHORDS[] = {
    pickup(2), maj(pG, 4), maj(pC, 8), maj(pD, 12), maj(pD, 12), maj(pG, 10),
};

// ---------------------------------------------------------------------------
// Nu är det jul igen (traditional polska), 3/4.
// Source: folkwiki.se/Musik/1010 (its closest relative), in the usual sung rhythm.
// ---------------------------------------------------------------------------
constexpr Note JUL_A[] = {
    {D5, 1}, {CS5, 1}, {D5, 1}, {A4, 1}, {FS4, 1}, {A4, 1},
    {D5, 1}, {CS5, 1}, {D5, 1}, {A4, 1}, {FS4, 1}, {A4, 1},
    {D5, 1}, {CS5, 1}, {D5, 1}, {E5, 1}, {FS5, 1}, {G5, 1},
    {B5, 1}, {A5, 1}, {A5, 4},
};
constexpr Chord JUL_A_CHORDS[] = {maj(pD, 6), maj(pD, 6), maj(pD, 6), maj(pA, 6)};
constexpr Note JUL_B[] = {
    {A5, 1}, {A5, 1}, {B5, 1}, {A5, 1}, {G5, 1}, {G5, 1},
    {G5, 1}, {G5, 1}, {A5, 1}, {G5, 1}, {FS5, 1}, {FS5, 1},
    {FS5, 1}, {FS5, 1}, {G5, 1}, {FS5, 1}, {E5, 1}, {D5, 1},
    {CS5, 1}, {E5, 1}, {D5, 4},
};
constexpr Chord JUL_B_CHORDS[] = {
    maj(pD, 4), maj(pG, 2), maj(pA, 4), maj(pD, 2), maj(pD, 4), maj(pA, 2), maj(pA, 2), maj(pD, 4),
};

// ---------------------------------------------------------------------------
// Hej tomtegubbar (traditional, printed 1815), 3/4.
// Source: pvv.ntnu.no/~raaness/musikk/drikkeviser (hej_tomtegubber.pdf)
// ---------------------------------------------------------------------------
constexpr Note TOMTE_A[] = {
    {C5, 2}, {G4, 1}, {A4, 1}, {G4, 1}, {F4, 1},
    {E4, 1}, {F4, 1}, {G4, 2}, {C5, 1}, {C5, 1},
    {B4, 1}, {C5, 1}, {D5, 2}, {C5, 1}, {B4, 1},
    {C5, 2}, {C5, 2}, {PAUSE, 2},
};
constexpr Note TOMTE_A2[] = {  // the same, with the pickup to the middle part
    {C5, 2}, {G4, 1}, {A4, 1}, {G4, 1}, {F4, 1},
    {E4, 1}, {F4, 1}, {G4, 2}, {C5, 1}, {C5, 1},
    {B4, 1}, {C5, 1}, {D5, 2}, {C5, 1}, {B4, 1},
    {C5, 2}, {C5, 2}, {PAUSE, 1}, {B4, 1},
};
constexpr Chord TOMTE_A_CHORDS[] = {maj(pC, 6), maj(pC, 6), maj(pG, 6), maj(pC, 6)};
constexpr Note TOMTE_B[] = {
    {C5, 1}, {E5, 1}, {D5, 3}, {B4, 1},
    {C5, 1}, {E5, 1}, {D5, 3}, {B4, 1},
    {C5, 1}, {E5, 1}, {D5, 2}, {D5, 1}, {C5, 1},
    {B4, 1}, {A4, 1}, {G4, 2}, {PAUSE, 2},
};
constexpr Chord TOMTE_B_CHORDS[] = {maj(pC, 2), maj(pG, 4), maj(pC, 2), maj(pG, 4),
                                    maj(pC, 2), maj(pG, 4), maj(pD, 2), maj(pG, 4)};

// ---------------------------------------------------------------------------
// Sankta Lucia (Neapolitan, T. Cottrau, 1849), 3/4.
// Source: it.wikipedia.org/wiki/Santa_Lucia_(brano_musicale)
// ---------------------------------------------------------------------------
constexpr Note LUCIA_A[] = {
    {F4, 2}, {F4, 3}, {BB4, 1},
    {BB4, 1}, {A4, 1}, {A4, 4},
    {EB4, 2}, {EB4, 3}, {G4, 1},
    {G4, 1}, {F4, 1}, {F4, 4},
    {D4, 2}, {G4, 3}, {F4, 1},
    {F4, 1}, {E4, 1}, {EB4, 4},
    {EB4, 2}, {D4, 2}, {C4, 2},
    {G4, 2}, {F4, 4},
};
constexpr Chord LUCIA_A_CHORDS[] = {maj(pBB, 6), maj(pF, 6), maj(pF, 6), maj(pBB, 6),
                                    maj(pG, 6),  mnr(pC, 6), maj(pF, 6), maj(pBB, 6)};
constexpr Note LUCIA_B[] = {
    {D5, 2}, {C5, 2}, {BB4, 2},
    {A4, 1}, {G4, 1}, {C5, 4},
    {C5, 2}, {BB4, 2}, {G4, 2},
    {E4, 1}, {F4, 1}, {BB4, 4},
    {D5, 1}, {BB4, 1}, {BB4, 1}, {F4, 1}, {F4, 1}, {D4, 1},
    {EB4, 1}, {C5, 1}, {C5, 4},
    {C5, 2}, {G4, 3}, {A4, 1},
    {C5, 2}, {BB4, 4},
};
constexpr Note LUCIA_B2[] = {  // second ending
    {D5, 2}, {C5, 2}, {BB4, 2},
    {A4, 1}, {G4, 1}, {C5, 4},
    {C5, 2}, {BB4, 2}, {G4, 2},
    {E4, 1}, {F4, 1}, {BB4, 4},
    {D5, 1}, {BB4, 1}, {BB4, 1}, {F4, 1}, {F4, 1}, {D4, 1},
    {EB4, 1}, {C5, 1}, {C5, 4},
    {C5, 2}, {D5, 3}, {C5, 1},
    {C5, 2}, {BB4, 4},
};
constexpr Chord LUCIA_B_CHORDS[] = {maj(pBB, 6), maj(pF, 6), maj(pF, 6), maj(pBB, 6),
                                    maj(pBB, 6), mnr(pC, 6), maj(pF, 6), maj(pBB, 6)};

// ---------------------------------------------------------------------------
// Auld Lang Syne (Scottish, traditional), 4/4.
// Source: en.wikipedia.org/wiki/Auld_Lang_Syne
// ---------------------------------------------------------------------------
constexpr Note AULD[] = {
    {C4, 2},
    {F4, 3}, {F4, 1}, {F4, 2}, {A4, 2},
    {G4, 3}, {F4, 1}, {G4, 2}, {A4, 2},
    {F4, 3}, {F4, 1}, {A4, 2}, {C5, 2},
    {D5, 6}, {D5, 2},
    {C5, 3}, {A4, 1}, {A4, 2}, {F4, 2},
    {G4, 3}, {F4, 1}, {G4, 2}, {A4, 2},
    {F4, 3}, {D4, 1}, {D4, 2}, {C4, 2},
    {F4, 6}, {D5, 2},
    {C5, 3}, {A4, 1}, {A4, 2}, {F4, 2},
    {G4, 3}, {F4, 1}, {G4, 2}, {D5, 2},
    {C5, 3}, {A4, 1}, {A4, 2}, {C5, 2},
    {D5, 6}, {D5, 2},
    {C5, 3}, {A4, 1}, {A4, 2}, {F4, 2},
    {G4, 3}, {F4, 1}, {G4, 2}, {A4, 2},
    {F4, 3}, {D4, 1}, {D4, 2}, {C4, 2},
    {F4, 6},
};
constexpr Chord AULD_CHORDS[] = {
    pickup(2), maj(pF, 8), maj(pC, 8), maj(pF, 8), maj(pBB, 8), maj(pF, 8), maj(pC, 8),
    maj(pBB, 4), maj(pC, 4), maj(pF, 8), maj(pF, 8), maj(pC, 8), maj(pF, 8), maj(pBB, 8),
    maj(pF, 8), maj(pC, 8), maj(pBB, 4), maj(pC, 4), maj(pF, 6),
};

// ---------------------------------------------------------------------------
// Party mode: a short arrangement of Carol of the Bells (M. Leontovych, 1914), 3/4.
// The four-note bell figure, alone, over a falling bass, then higher up.
// ---------------------------------------------------------------------------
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

// ---------------------------------------------------------------------------
// Sound effects, in the order of Sound in audio.h
// ---------------------------------------------------------------------------
constexpr Note CHIME_NOTES[] = {{C6, 1}, {E6, 1}, {G6, 1}, {C7, 4}};
constexpr Note HELLO_NOTES[] = {{G5, 1}, {C6, 3}};
constexpr Note TICK_NOTES[] = {{C6, 1}};
constexpr Note TICK_HIGH_NOTES[] = {{G6, 1}};
constexpr Note SCAN_NOTES[] = {  // 24 units at tempo 240 = 3 seconds
    {C5, 1}, {FS5, 1}, {C5, 1}, {FS5, 1}, {CS5, 1}, {G5, 1}, {CS5, 1}, {G5, 1},
    {D5, 1}, {GS5, 1}, {D5, 1}, {GS5, 1}, {EB5, 1}, {A5, 1}, {EB5, 1}, {A5, 1},
    {E5, 1}, {BB5, 1}, {E5, 1}, {BB5, 1}, {F5, 1}, {B5, 1}, {F5, 1}, {B5, 1},
};
constexpr Note NICE_NOTES[] = {{G5, 1}, {C6, 1}, {E6, 1}, {G6, 2}, {E6, 1}, {C6, 0}, {E6, 0}, {G6, 6}};
constexpr Note NAUGHTY_NOTES[] = {{D5, 3}, {CS5, 3}, {C5, 3}, {B4, 9}};

// ---------------------------------------------------------------------------
// Catches a wrong note length at build time: whole bars, and chords as long as the melody.
// ---------------------------------------------------------------------------
static_assert(lengthInUnits(JINGLE_CHORUS) == 16 * 8);
static_assert(lengthInUnits(JINGLE_CHORUS_CHORDS) == 16 * 8);
static_assert(lengthInUnits(JINGLE_VERSE) == 16 * 8);
static_assert(lengthInUnits(JINGLE_VERSE_CHORDS) == 16 * 8);
static_assert(lengthInUnits(WISH_VERSE) == 8 * 6);
static_assert(lengthInUnits(WISH_VERSE_CHORDS) == 8 * 6);
static_assert(lengthInUnits(WISH_TIDINGS) == 8 * 6);
static_assert(lengthInUnits(WISH_TIDINGS_CHORDS) == 8 * 6);
static_assert(lengthInUnits(DECK) == 16 * 8);
static_assert(lengthInUnits(DECK_CHORDS) == 16 * 8);
static_assert(lengthInUnits(JOY) == 20 * 8);
static_assert(lengthInUnits(JOY_CHORDS) == 20 * 8);
static_assert(lengthInUnits(SILENT) == 12 * 12);
static_assert(lengthInUnits(SILENT_CHORDS) == 12 * 12);
static_assert(lengthInUnits(TREE_A) == 4 * 12);
static_assert(lengthInUnits(TREE_A_CHORDS) == 4 * 12);
static_assert(lengthInUnits(TREE_B) == 4 * 12);
static_assert(lengthInUnits(TREE_B_CHORDS) == 4 * 12);
static_assert(lengthInUnits(JUL_A) == 4 * 6);
static_assert(lengthInUnits(JUL_A_CHORDS) == 4 * 6);
static_assert(lengthInUnits(JUL_B) == 4 * 6);
static_assert(lengthInUnits(JUL_B_CHORDS) == 4 * 6);
static_assert(lengthInUnits(TOMTE_A) == 4 * 6);
static_assert(lengthInUnits(TOMTE_A2) == 4 * 6);
static_assert(lengthInUnits(TOMTE_A_CHORDS) == 4 * 6);
static_assert(lengthInUnits(TOMTE_B) == 4 * 6);
static_assert(lengthInUnits(TOMTE_B_CHORDS) == 4 * 6);
static_assert(lengthInUnits(LUCIA_A) == 8 * 6);
static_assert(lengthInUnits(LUCIA_A_CHORDS) == 8 * 6);
static_assert(lengthInUnits(LUCIA_B) == 8 * 6);
static_assert(lengthInUnits(LUCIA_B2) == 8 * 6);
static_assert(lengthInUnits(LUCIA_B_CHORDS) == 8 * 6);
static_assert(lengthInUnits(AULD) == 16 * 8);
static_assert(lengthInUnits(AULD_CHORDS) == 16 * 8);
static_assert(lengthInUnits(CAROL_BELLS) == 4 * 6);
static_assert(lengthInUnits(CAROL_BASS) == 4 * 6);
static_assert(lengthInUnits(CAROL_HIGH) == 4 * 6);
static_assert(lengthInUnits(CAROL_RUN) == 4 * 6);
static_assert(lengthInUnits(CAROL_END) == 6);

// ---------------------------------------------------------------------------
// The programme
// ---------------------------------------------------------------------------

// The chorus comes first, so the song is recognised at once.
constexpr Section JINGLE_SECTIONS[] = {section(JINGLE_CHORUS, JINGLE_CHORUS_CHORDS),
                                       section(JINGLE_VERSE, JINGLE_VERSE_CHORDS),
                                       section(JINGLE_CHORUS, JINGLE_CHORUS_CHORDS)};
constexpr Section WISH_SECTIONS[] = {section(WISH_VERSE, WISH_VERSE_CHORDS),
                                     section(WISH_TIDINGS, WISH_TIDINGS_CHORDS),
                                     section(WISH_VERSE, WISH_VERSE_CHORDS)};
constexpr Section DECK_SECTIONS[] = {section(DECK, DECK_CHORDS), section(DECK, DECK_CHORDS)};
constexpr Section JOY_SECTIONS[] = {section(JOY, JOY_CHORDS), section(JOY, JOY_CHORDS)};
constexpr Section SILENT_SECTIONS[] = {section(SILENT, SILENT_CHORDS)};
constexpr Section TREE_SECTIONS[] = {
    section(TREE_A, TREE_A_CHORDS), section(TREE_A, TREE_A_CHORDS), section(TREE_B, TREE_B_CHORDS),
    section(TREE_A, TREE_A_CHORDS)};
// Danced around the tree, faster and faster.
constexpr Section JUL_SECTIONS[] = {
    section(JUL_A, JUL_A_CHORDS), section(JUL_A, JUL_A_CHORDS), section(JUL_B, JUL_B_CHORDS),
    section(JUL_B, JUL_B_CHORDS), section(JUL_A, JUL_A_CHORDS), section(JUL_A, JUL_A_CHORDS),
    section(JUL_B, JUL_B_CHORDS), section(JUL_B, JUL_B_CHORDS)};
constexpr Section TOMTE_SECTIONS[] = {
    section(TOMTE_A, TOMTE_A_CHORDS),  section(TOMTE_A2, TOMTE_A_CHORDS),
    section(TOMTE_B, TOMTE_B_CHORDS),  section(TOMTE_A, TOMTE_A_CHORDS),
    section(TOMTE_A, TOMTE_A_CHORDS),  section(TOMTE_A2, TOMTE_A_CHORDS),
    section(TOMTE_B, TOMTE_B_CHORDS),  section(TOMTE_A, TOMTE_A_CHORDS)};
constexpr Section LUCIA_SECTIONS[] = {section(LUCIA_A, LUCIA_A_CHORDS),
                                      section(LUCIA_B, LUCIA_B_CHORDS),
                                      section(LUCIA_B2, LUCIA_B_CHORDS)};
constexpr Section AULD_SECTIONS[] = {section(AULD, AULD_CHORDS)};
constexpr Section CAROL_SECTIONS[] = {
    section(CAROL_BELLS), section(CAROL_BASS), section(CAROL_HIGH), section(CAROL_RUN),
    section(CAROL_BASS),  section(CAROL_HIGH), section(CAROL_RUN),  section(CAROL_BASS),
    section(CAROL_HIGH),  section(CAROL_END)};

constexpr Song SONGS[] = {
    {"Jingle Bells", 200, 200, 5, JINGLE_SECTIONS, 3, 2, 4, Backing::OomPah, true},
    {"We Wish You a Merry Christmas", 170, 170, 0, WISH_SECTIONS, 3, 2, 3, Backing::OomPah, true},
    {"Deck the Halls", 180, 200, 3, DECK_SECTIONS, 2, 2, 4, Backing::OomPah, true},
    {"Joy to the World", 200, 210, 10, JOY_SECTIONS, 2, 4, 2, Backing::OomPah, true},
    {"Silent Night", 126, 126, 0, SILENT_SECTIONS, 1, 2, 6, Backing::Arpeggio, false},
    {"O Christmas Tree", 190, 190, 10, TREE_SECTIONS, 4, 4, 3, Backing::OomPah, false},
    {"Nu är det jul igen", 150, 230, 5, JUL_SECTIONS, 8, 2, 3, Backing::OomPah, true, 0.58f},
    {"Hej tomtegubbar", 135, 170, 8, TOMTE_SECTIONS, 8, 2, 3, Backing::OomPah, true, 0.66f},
    {"Sankta Lucia", 112, 112, 12, LUCIA_SECTIONS, 3, 2, 3, Backing::OomPah, false},
    {"Auld Lang Syne", 108, 108, 12, AULD_SECTIONS, 1, 2, 4, Backing::Arpeggio, false},
    {"Carol of the Bells (party!)", 170, 300, 5, CAROL_SECTIONS, 10, 2, 3, Backing::None, true},
};
constexpr int NUM_SONGS = sizeof(SONGS) / sizeof(SONGS[0]);
constexpr int PARTY_SONG = NUM_SONGS - 1;  // keep it last

constexpr Section CHIME[] = {section(CHIME_NOTES)};
constexpr Section HELLO[] = {section(HELLO_NOTES)};
constexpr Section TICK[] = {section(TICK_NOTES)};
constexpr Section TICK_HIGH[] = {section(TICK_HIGH_NOTES)};
constexpr Section SCAN[] = {section(SCAN_NOTES)};
constexpr Section NICE[] = {section(NICE_NOTES)};
constexpr Section NAUGHTY[] = {section(NAUGHTY_NOTES)};

constexpr Song SOUNDS[] = {
    {"chime", 260, 260, 0, CHIME, 1, 1, 4, Backing::None, true},
    {"hello", 220, 220, 0, HELLO, 1, 1, 4, Backing::None, false},
    {"tick", 240, 240, 0, TICK, 1, 1, 4, Backing::None, false, 0.5f, Timbre::Tick},
    {"tick high", 240, 240, 0, TICK_HIGH, 1, 1, 4, Backing::None, false, 0.5f, Timbre::Tick},
    {"scan", 240, 240, 0, SCAN, 1, 2, 4, Backing::None, false, 0.5f, Timbre::Pluck},
    {"nice", 260, 260, 0, NICE, 1, 1, 4, Backing::None, true},
    {"naughty", 150, 150, 0, NAUGHTY, 1, 3, 4, Backing::None, false, 0.5f, Timbre::Horn},
};

}  // namespace
