// The Roland's own mixer over MIDI: tracks A-D on channels 12-15, the master on 11. CC 7 level, 10 pan, 91 FX send, 92 AUX send.
// Over MIDI it never tells where its faders stand, so a value is UNKNOWN until it was moved here, or until an OS with live values (status.h) tells it: `real`. Only the newest value of each is sent, one at a time and only when nothing
// else waits, so a fader being dragged can not hold up the pads. No Arduino code: test/logic_test.cpp runs it on a PC.
#pragma once
#include <stdint.h>
struct Mixer {
  static constexpr int LINES = 5, KINDS = 4; static constexpr uint8_t UNKNOWN = 255; uint8_t v[LINES][KINDS]; uint32_t todo = 0, at = 0, moved[LINES][KINDS] = {}; int turn = 0; bool news = false;
  Mixer() { for (auto& l : v) for (auto& x : l) x = UNKNOWN; }
  static bool ok(int line, int kind) { return line >= 0 && line < LINES && kind >= 0 && kind < (line == 4 ? 2 : KINDS); }      // the master has level and balance
  void set(int line, int kind, int value) { if (!ok(line, kind) || value < 0 || value > 127 || v[line][kind] == value) return; v[line][kind] = value; todo |= 1u << (line * KINDS + kind); news = true; }
  void real(int line, int kind, uint8_t value, uint32_t now) { if (!ok(line, kind) || value > 127 || v[line][kind] == value || (todo >> (line * KINDS + kind) & 1) || (moved[line][kind] && now - moved[line][kind] < 600)) return; v[line][kind] = value; news = true; }      // not while it is being moved here
  bool next(uint32_t now, bool idle, uint8_t* b) {     // three bytes for the SP-808, in turn, so that one busy fader does not starve the others
    if (!todo || !idle || now - at < 12) return false;
    while (!(todo >> turn & 1)) turn = (turn + 1) % (LINES * KINDS);
    static const uint8_t CC[KINDS] = {7, 10, 91, 92}; int l = turn / KINDS, k = turn % KINDS; b[0] = 0xB0 | (l == 4 ? 10 : 11 + l); b[1] = CC[k]; b[2] = v[l][k]; todo &= ~(1u << turn); moved[l][k] = now ? now : 1; turn = (turn + 1) % (LINES * KINDS); at = now; return true;
  }
};
