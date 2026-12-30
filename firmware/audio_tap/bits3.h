// Three stereo pairs out of one byte per bit clock: bit 0 = EDA0 (A), 1 = EDA1 (B), 2 = EDA2 (C), 3 = ELRCK. 64 clocks a frame, LRCK high = left, first bit first,
// 20 bits right justified in 32; the top 16 are kept. No Arduino code: test/bits3_test.cpp runs it on a PC.
#pragma once
#include <stdint.h>
#include <string.h>
struct Bits3 {
  static constexpr int F = 64, MOST = 4096;
  alignas(4) uint8_t lin[F * 2 + MOST]; int have = 0; bool locked = false; uint32_t slips = 0;      // slips = lost the start of the frame and found it again
  static bool lr(uint8_t b) { return b & 8; }
  static bool right(const uint8_t* b) { return lr(b[0]) && lr(b[15]) && lr(b[31]) && !lr(b[32]) && !lr(b[47]) && !lr(b[63]); }
  static inline uint32_t nib(uint32_t w, int line) { return ((w >> line & 0x01010101u) * 0x08040201u) >> 24; }      // four clocks of one line -> 4 bits
  static void frame(const uint8_t* b, int16_t* o) {
    for (int side = 0; side < 2; side++) { uint32_t w[4]; memcpy(w, b + side * 32 + 12, 16); for (int l = 0; l < 3; l++) o[l * 2 + side] = (int16_t)(nib(w[0], l) << 12 | nib(w[1], l) << 8 | nib(w[2], l) << 4 | nib(w[3], l)); }
  }
  // n bytes in (up to MOST), out gets 6 values a frame (AL AR BL BR CL CR). Returns the frames
  int feed(const uint8_t* p, int n, int16_t* out) {
    memcpy(lin + have, p, n); have += n; int at = 0, got = 0;
    while (have - at >= F + 1) {
      if (locked) { if (right(lin + at)) { frame(lin + at, out + got * 6); got++; at += F; continue; } locked = false; slips++; }
      if (!lr(lin[at]) && lr(lin[at + 1])) { if (have - at < F + 1) break; if (right(lin + at + 1)) { locked = true; at++; continue; } }
      at++;
    }
    have -= at; memmove(lin, lin + at, have); return got;
  }
};
