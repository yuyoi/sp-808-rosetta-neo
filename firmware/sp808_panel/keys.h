// Buttons of the SP-808 pressed from the touch screen, from phones and from shortcuts at the same time. No Arduino code: test/logic_test.cpp runs it on a PC.
// The rules: a tap is never lost, however short; every press gets its release; a key two people hold goes up when the last one lets go; a phone that
// disappears lets go of everything. The OS scans its buttons, so a press lasts at least DOWN ms and the next one waits UP ms.
#pragma once
#include <stdint.h>
#include <string.h>
struct Keys {
  static constexpr uint32_t DOWN = 45, UP = 30;
  static constexpr int TOUCH = 0, PHONE = 1, WALK = 15;                       // who: 0 = the screen, 1-14 = phones, 15 = shortcuts (walk.h)
  bool (*out)(const uint8_t* b, int n) = nullptr;                              // false = no room now: tried again
  uint16_t held[256] = {}; uint8_t owed[256] = {}; bool down[256] = {}, shift[256] = {}, asShift[256] = {}; uint32_t at[256] = {}, sent = 0;
  uint32_t hands = 0;                                                          // presses by people: ends a shortcut

  void press(int who, uint8_t c, bool sh, uint32_t now) {
    if (who != WALK) hands++;
    if (held[c] >> who & 1) return;
    if (!held[c] && owed[c] < 3) { if (!owed[c] && !down[c] && now - at[c] > 0x7FFFFFFF) at[c] = now - UP; owed[c]++; asShift[c] = sh; }
    held[c] |= 1u << who;
  }
  void release(int who, uint8_t c) { held[c] &= ~(1u << who); }
  void drop(int who) { for (int c = 0; c < 256; c++) held[c] &= ~(1u << who); }
  void all() { memset(held, 0, sizeof held); memset(owed, 0, sizeof owed); hands++; }
  bool pressed(uint8_t c) const { return held[c] || down[c]; }
  bool put(uint8_t c, bool d, bool sh) { uint8_t b[3] = {uint8_t((d ? 0x90 : 0x80) | (c < 128 ? 15 : 14)), uint8_t(c & 127), uint8_t(d ? (sh ? 100 : 32) : 0)}; return out(b, 3); }
  void tick(uint32_t now) {
    for (int c = 0; c < 256; c++) {
      if (!down[c] && owed[c]) { if (now - at[c] >= UP || !at[c]) if (put(c, true, asShift[c])) { down[c] = true; shift[c] = asShift[c]; owed[c]--; at[c] = now ? now : 1; sent++; } }
      else if (down[c] && (!held[c] || owed[c]) && now - at[c] >= DOWN && put(c, false, false)) { down[c] = false; at[c] = now ? now : 1; }
    }
  }
};
