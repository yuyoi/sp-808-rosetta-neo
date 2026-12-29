// Keeps update frames for the SP-808 (F0 7D 08 10 ..) out of raw MIDI. No Arduino code: test/rawgate_test.cpp
#pragma once
#include <stdint.h>
struct RawGate {
  int at = 0; bool eat = false;                      // at = how much of the header went out, eat = inside a frame that was cut off
  // what goes out for b: a byte, or -1 = nothing
  int look(uint8_t b) const { if (b >= 0xF8) return b; if (eat && (b < 0x80 || b == 0xF7)) return -1; return at == 3 && b == 0x10 ? 0xF7 : b; }
  void sent(uint8_t b) { static const uint8_t H[] = {0xF0, 0x7D, 8}; if (b >= 0xF8) return; if (at == 3 && b == 0x10) { at = 0; eat = true; return; } eat = false; at = b == 0xF0 ? 1 : at && at < 3 && b == H[at] ? at + 1 : 0; }
};
