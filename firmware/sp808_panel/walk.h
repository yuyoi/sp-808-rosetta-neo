// The shortcuts: one tap = the way through the Rosetta menus to a page. Never blind: every step looks at the picture that comes back, so a press the OS missed is
// pressed again, and it stops when the menu is not where it should be. Any other key ends it. No Arduino code: test/logic_test.cpp runs it on a PC.
#pragma once
#include "frame.h"
#include "home.h"
#include "keys.h"
struct Walk {
  enum Op : uint8_t { TAP, TOHOME, TOTILE, OPEN, FIRST, EXPECT }; struct Step { Op op; uint8_t arg; bool shift; uint8_t times; };
  static constexpr uint32_t CALM = 70;                                       // ms without a change = the picture is finished (a page arrives in 2-4 parts)
  Keys& k; Step list[8]; int n = 0, pos = 0, tries = 0, still = 0, left = 0; uint32_t runs = 0; bool isDown = false, isLoop = false, failed = false; uint8_t code = 0; int tile = -1; uint32_t view = 0, before = 0, seen = 0, at = 0, hands = 0;
  Walk(Keys& keys) : k(keys) {}
  static uint32_t hash(const Frame& f) { uint32_t h = 0x811C9DC5; for (int r = 2; r < Frame::ROWS; r++) for (int c = 0; c < Frame::COLS; c++) h = (h ^ (f.cell[r][c] & 63)) * 0x01000193; return h; }
  static bool loopPage(const Frame& f) {                                     // its four labels L1-L4, on an empty or a filled box
    static const uint8_t G[4][5] = {{0x42, 0x46, 0x42, 0x42, 0x77}, {0x46, 0x41, 0x42, 0x44, 0x77}, {0x46, 0x41, 0x42, 0x41, 0x76}, {0x45, 0x45, 0x47, 0x41, 0x71}};
    for (int i = 0; i < 4; i++) { int same = 0; for (int y = 0; y < 5; y++) for (int x = 0; x < 7; x++) same += f.dot(16 + 32 * i + x, 17 + y) == (G[i][y] >> (6 - x) & 1); if (same != 35 && same != 0) return false; }
    return true;
  }
  void look(const Frame& f, uint32_t now) { uint32_t h = hash(f); if (h == view) return; int t = -1; for (int i = 0; i < HOME_TILES; i++) if (HOME[i] == h) t = i; look(h, t, loopPage(f), now); }
  void look(uint32_t h, int t, bool loop, uint32_t now) { if (h == view) return; view = h; tile = t; isLoop = loop; seen = now; }
  bool busy() const { return n; }
  void stop(bool bad = false) { k.drop(Keys::WALK); n = 0; isDown = false; failed = bad; }
  // key: this button, from anywhere. Or tile: this one of the home menu, and in it this tab of its ENTER menu (-1 = the page as it opens)
  void run(int key, bool shift, int toTile, int tab, uint32_t now) {
    stop(); runs++; hands = k.hands; int i = 0; at = now;
    if (key) list[i++] = {TAP, uint8_t(key), shift, 1}; else list[i++] = {TOHOME, 0, false, 1};
    if (toTile >= 0) { list[i++] = {TOTILE, uint8_t(toTile), false, 1}; list[i++] = {OPEN, 0xB1, false, 1}; }
    if (tab >= 0) { list[i++] = {EXPECT, 0xB1, false, 1}; list[i++] = {FIRST, 0x70, false, 1}; if (tab) list[i++] = {EXPECT, 0x71, false, uint8_t(tab)}; list[i++] = {EXPECT, 0xB1, false, 1}; }
    n = i; pos = 0; begin();
  }
  void begin() { tries = still = 0; left = list[pos].times; }
  void next() { if (++pos >= n) n = 0; else begin(); }
  void push(uint8_t c, bool sh, uint32_t now, int most) { if (++tries > most) { stop(true); return; } before = view; code = c; at = now; isDown = true; k.press(Keys::WALK, c, sh, now); }
  void tick(uint32_t now) {
    if (!n) return;
    if (k.hands != hands) { stop(); return; }                                 // a real finger: it knows better
    if (isDown) { if (now - at >= Keys::DOWN + 10) { k.release(Keys::WALK, code); isDown = false; } return; }
    uint32_t since = now - at; bool calm = now - seen >= CALM, answer = tries && view != before && calm; const Step& s = list[pos];
    switch (s.op) {
      case TAP: if (!tries || (view == before && since > 450 && tries < 3)) push(s.arg, s.shift, now, 3); else if (answer || since > 450) next(); break;      // no change: missed, or it was there already
      case TOHOME:                                                            // EXIT on the LOOP page stops a playing loop. SAMPLE leaves it and the loop plays on
        if (tile >= 0) next(); else if (!tries || (answer && since > 150) || since > 700) push(isLoop ? 0x82 : 0xB0, false, now, 8); break;
      case TOTILE:
        if (tile == s.arg) next(); else if (tile < 0 ? since > 1500 : false) stop(true); else if (tile >= 0 && (!tries || view != before || since > 400)) push(tile < s.arg ? 0x73 : 0x72, false, now, 30); break;
      case OPEN: if (tries && tile < 0 && calm) next(); else if (!tries || (tile >= 0 && since > 600)) push(s.arg, false, now, 4); break;
      case FIRST: if (!tries || answer) { still = 0; push(s.arg, false, now, 24); } else if (since > 250) { if (++still > 2) next(); else push(s.arg, false, now, 24); } break;      // up, until nothing moved three times
      case EXPECT: if (answer) { tries = 0; before = view; if (!--left) { next(); break; } } if (!tries || since > 500) push(s.arg, false, now, 4); break;
    }
  }
};
