// Did the SP-808 take the byte? Its rounds: C0 = anything there? If A4 / A5 is not the one it took last: C1 = the byte, C2 = the byte inverted, and when they agree
// C3 = got it. If it is the one it took last: C3 at once. On a noisy bus every part can go missing and a question can look like another one.
// A round with all three parts read, then C3 = taken. C3 at once, two rounds in a row = the SP-808 believes that it has this one already. True when the byte was read
// before (only the 'got it' was lost): the next byte. Not true when it never was: both sides are out of step, so A4 / A5 changes and the same byte is offered again.
// (Taking the C3 at once for granted loses bytes, ignoring it stopped the line for ever: both happened.) No Arduino code: test/receipt_test.cpp
#pragma once
#include <stdint.h>
struct Receipt {
  uint8_t seq = 0, now = 0, ever = 0, twice = 0;     // now: parts read in this round, ever: of this byte
  __attribute__((always_inline)) void ask(uint32_t q) { if (q == 0) now = 0; else if (q < 3) twice = 0; }
  __attribute__((always_inline)) void read(uint32_t q) { now |= 1u << q; ever |= 1u << q; }
  __attribute__((always_inline)) bool got() {         // C3 came. true = on to the next byte
    bool yes = now == 7; if (!yes && now == 1 && ++twice > 1) { yes = (ever & 6) == 6; if (!yes) { seq ^= 1; ever = twice = 0; } }
    now = 0; if (yes) { seq ^= 1; ever = twice = 0; } return yes;
  }
};
