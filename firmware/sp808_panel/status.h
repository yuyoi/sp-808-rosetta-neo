// Live values out of the SP-808's memory (os_patch.py, `stat`, from "COLOUR 2" on). In front of every picture line come two commands no LCD knows: 40h + high half,
// 50h + low half, or 60h / 70h in every second picture. Which value it is depends on the row that follows. An OS without them: `on` stays false.
// The numbers below are the places in os_patch.STATUS. No Arduino code: test/logic_test.cpp runs it on a PC.
#pragma once
#include <stdint.h>
enum StatusAt : uint8_t { S_TEMPO = 0, S_BANK = 2, S_SCREEN = 3, S_PAGE = 4, S_TILE = 5, S_TRANSPORT = 6, S_MUTE = 7, S_STATE = 8, S_LOOPS = 9, S_METER = 10, S_LEN = 18, S_FADER = 20, S_LEVEL = 24, S_MAIN = 28, S_PAN = 29, S_BALANCE = 33, S_FX = 42, S_AUX = 46, S_LAMP = 50, S_UNITS = 56, S_CLOCK = 64, S_POS = 65, S_SNAP = 34, S_COUNT = 68 };
// Where the loops are, in ms. The OS moves its position only on its own page: on Roland's screens the bytes stand still and this runs on by itself. The position comes in three
// pieces, so one that does not fit to the time that passed is only believed when the next one says the same.
struct LoopClock {
  bool ok = false, maybe = false; uint32_t len = 0, raw = ~0u, base = 0, at = 0, cand = 0, candAt = 0;
  uint32_t now(uint32_t t) const { return ok && len ? (base + (t - at)) % len : 0; }
  uint16_t part(uint32_t t) const { return ok && len ? uint64_t(now(t)) * 65536 / len : 0; }
  int off(uint32_t a, uint32_t b) const { int d = (int)(a % len) - (int)(b % len), l = len; return d > l / 2 ? d - l : d < -l / 2 ? d + l : d; }
  // units: the loop's length as the position counts it (patch COLOUR 5, right at any speed and with VARI). 0 = an older patch: 44.1 kHz without VARI
  void feed(bool runs, uint32_t ms, uint32_t r, uint32_t t, uint32_t units = 0) {
    if (!runs || !ms) { ok = maybe = false; raw = ~0u; return; }
    if (ms != len) { ok = maybe = false; len = ms; raw = ~0u; } if (r == raw) return;
    raw = r; bool fits = units > len && units < len * 4; uint32_t p = fits ? uint64_t(r) * len / units : uint64_t(r) * 4000 / 11025; if (p >= len + 6) return; p %= len;
    int d = ok ? off(p, now(t)) : 9999; if (d > -50 && d < 50) { base = (now(t) + len + d / 4) % len; at = t; maybe = false; return; }
    if (maybe) { d = off(p, cand + (t - candAt)); if (d > -50 && d < 50) { ok = true; base = p; at = t; maybe = false; return; } } maybe = true; cand = p; candAt = t;
  }
};
struct Status {
  LoopClock loop; int posRow = 0, snapRow = 0; uint8_t snap[8] = {};            // snap: where the main program was (os_patch, `snap`), complete when snapRow is 8
  uint8_t v[S_COUNT] = {}; uint64_t got[2] = {}; uint32_t count = 0; int hi = -1, lo = -1, half = 0;
  bool on() const { return (got[0] & got[1] & ((1ull << 34) - 1)) == (1ull << 34) - 1; }      // every value has been here once
  void gap() { hi = lo = -1; }
  void write(bool data, uint8_t c) {
    if (data) return;
    if ((c & 0xD0) == 0x40) { hi = c & 15; half = c >> 5 & 1; lo = -1; }
    else if ((c & 0xD0) == 0x50) { if (hi >= 0 && half == (c >> 5 & 1)) lo = c & 15; else gap(); }
    else if ((c & 0xC0) == 0x80) { int r = c & 63; if (hi >= 0 && lo >= 0 && r < 34) { int i = r + 34 * half; if (i >= S_SNAP && i < S_SNAP + 8) { int k = i - S_SNAP; snap[k] = hi << 4 | lo; snapRow = k == 0 ? 1 : snapRow == k ? k + 1 : 0; } else v[i] = hi << 4 | lo; got[half] |= 1ull << r; count++;
      posRow = i == S_POS ? 1 : posRow && i == S_POS + posRow ? posRow + 1 : 0; } else posRow = 0; gap(); }
  }
  // after every write, with the time: the three pieces of the position only count when they came one after the other
  void tick(uint32_t t) { if (posRow == 3) { posRow = 0; if (on()) loop.feed(v[S_CLOCK] & 1, v[S_LEN] << 8 | v[S_LEN + 1], v[S_POS] << 16 | v[S_POS + 1] << 8 | v[S_POS + 2], t, v[S_UNITS] << 16 | v[S_UNITS + 2] << 8 | v[S_UNITS + 4]); } }
  // the looper: loop n is 0 empty, 1 recording, 2 being saved, 3 playing, 4 muted, 5 stopped
  int loopIs(int n) const { int s = v[S_STATE], c = v[S_LOOPS]; return n < c ? (s == 5 ? 5 : v[S_MUTE] >> n & 1 ? 4 : 3) : n > c ? 0 : s == 1 || s == 4 ? 1 : s == 2 ? 2 : 0; }
  bool looper() const { return v[S_MUTE] != 0xFF; }                                            // v2.12 or newer: its keys are there
  bool onLooper() const { return looper() && v[S_PAGE] == 2 && (v[S_SCREEN] == 5 || (v[S_SCREEN] == 0x22 && (v[S_STATE] == 1 || v[S_STATE] == 4))); }
  void clear() { got[0] = got[1] = 0; gap(); posRow = 0; loop = LoopClock(); }
  uint16_t pads() const { return v[S_LAMP] << 8 | v[S_LAMP + 1]; }                              // lamps of pads 1-16, bit 0 = pad 1
};
// What a tap on the LOOPER page may do. Only what is safe right now, everything else gives 0: nothing. 0-3 mute, 4 record, 5 play, 6 stop, 7 undo, 8 clear
enum LoopOp : uint8_t { L_MUTE = 0, L_REC = 4, L_PLAY, L_STOP, L_UNDO, L_CLEAR, L_OPS };
static inline uint8_t loopKey(const Status* s, int op) {
  if (!s || !s->on() || !s->onLooper()) return 0; int st = s->v[S_STATE], n = s->v[S_LOOPS]; bool take = st == 1 || st == 4;
  if (op < 4) return op < n && !take && st != 2 ? 0x60 + op : 0;
  switch (op) { case L_REC: return st == 1 || (n < 4 && st != 2 && st != 4) ? 0x22 : 0; case L_PLAY: return n && !take && st != 2 ? 0x31 : 0; case L_STOP: return st && st != 2 && st != 5 ? 0x32 : 0;
    case L_UNDO: return n && (st == 3 || st == 5) ? 0x72 : 0; case L_CLEAR: return n && st == 5 ? 0x71 : 0; } return 0;
}
