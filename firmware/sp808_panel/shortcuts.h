// The ROSETTA page and the phone's shortcuts, in sheets of nine. key: a button that goes there from anywhere (tile = -2: from the home menu), tile: a place in the home menu (home.h), tab: a line of
// the menu that ENTER opens on that page. walk.h finds the way.
#pragma once
#include <stdint.h>
struct Shortcut { uint8_t sheet; const char* name; const char* what; uint8_t key; bool shift; int8_t tile, tab; };
static const char* const SHEETS[] = {"PAGES", "SYNTH", "EFFECTS", "MIXER", "ROLAND"}; constexpr int NSHEET = 5;
static const Shortcut SHORTCUTS[] = {
  {0, "HOME", "The home menu. A playing loop plays on", 0, false, -1, -1},
  {0, "MPC", "Pads and sampling", 0, false, 0, -1},
  {0, "LOOPER", "Four layers", 0x80, false, -1, -1},
  {0, "KEYS", "Play a sample on a keyboard", 0x81, false, -1, -1},
  {0, "S-EDIT", "The sound of KEYS: loop, reverse, release", 0, false, 3, -1},
  {0, "DDS-DSP", "The synthesizer", 0, false, 4, -1},
  {0, "ROUTING", "Mixer and effect sends", 0, false, 5, -1},
  {0, "MFX", "Three effects in a chain", 0, false, 7, -1},
  {0, "SYSTEM", "Roland's own system menu", 0x81, true, -1, -1},
  {1, "OSC", "Oscillators: sample, saw, square, triangle", 0, false, 4, 0},
  {1, "ATTACK", "Sample attack in front of the synth", 0, false, 4, 1},
  {1, "ENVELOPE", "Attack, decay, sustain, release, filter", 0, false, 4, 2},
  {1, "MODULATE", "Modulation", 0, false, 4, 3},
  {1, "ARP", "Arpeggiator", 0, false, 4, 4},
  {1, "VOICES", "Voice mode: poly, mono", 0, false, 4, 5},
  {2, "FX CHAIN", "Engine on, and where the slots sit", 0, false, 7, 0},
  {2, "SLOT 1", "First effect", 0, false, 7, 1},
  {2, "SLOT 2", "Second effect", 0, false, 7, 2},
  {2, "SLOT 3", "Third effect", 0, false, 7, 3},
  {2, "CONTROL", "What the knobs, faders and D-Beam move", 0, false, 7, 4},
  {2, "NARRATOR", "Voice cleaner: gate, limiter, EQ", 0, false, 7, 5},
  {2, "VOCODER", "Vocoder", 0, false, 7, 6},
  {2, "BANDS", "The vocoder's bands", 0, false, 7, 7},
  {3, "QUICK SET", "Routing presets", 0, false, 5, 0},
  {3, "LEVELS", "Track levels", 0, false, 5, 1},
  {3, "PAN", "Track panning", 0, false, 5, 2},
  {3, "FX SENDS", "How much goes to the effects", 0, false, 5, 3},
  {3, "AUX SENDS", "How much goes to AUX", 0, false, 5, 4},
  {3, "LAB", "Tests, light show, disk", 0, false, 6, -1},
  {4, "SAVE SONG", "Roland's save menu. Nothing is safe before it", 0xB1, true, -2, -1},
  {4, "PLAY LIST", "The song's phrases", 0x92, false, -2, -1},
  {4, "SAMPLE SET", "Loop mode, loop point, pad play", 0x90, false, -2, -1},
  {4, "STRETCH", "Time stretch", 0x90, true, -2, -1},
  {4, "PITCH", "Change the pitch of a sample", 0x91, true, -2, -1},
  {4, "FX INFO", "The loaded effect", 0xC0, false, -2, -1},
  {4, "MIXER", "Master, effects and AUX", 0xF3, true, -2, -1},
  {4, "D BEAM", "D Beam setup", 0xD0, true, -2, -1},
  {4, "STATUS", "Song and disk information", 0xF2, true, -2, -1},
};
constexpr int NSHORT = sizeof SHORTCUTS / sizeof *SHORTCUTS;
