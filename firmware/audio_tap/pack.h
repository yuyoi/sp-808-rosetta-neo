// Lossless packing of one packet of sound (Rice coding, as in FLAC but much smaller). Silence takes 1 byte a channel, a mono pair hardly more than one channel.
// Every packet stands alone: a lost one does not hurt the next. No Arduino code: test/pack_test.cpp runs it on a PC, page.h has the same in JavaScript.
// One channel = 1 byte: FF = silent, else bits 0-4 = k, bits 5-6 = order (0-2). Then `order` first values of 18 bits, then the rests: q ones, a zero, k bits; 24 ones = 20 bits plain.
// A pair is stored as left and (left - right).
#pragma once
#include <stdint.h>
#include <string.h>
struct Pack {
  uint8_t* p; uint8_t* end; uint32_t acc = 0; int n = 0; bool full = false;
  void put(uint32_t v, int bits) { while (bits > 0) { int take = bits < 8 - n ? bits : 8 - n; acc = acc << take | (v >> (bits - take) & ((1u << take) - 1)); n += take; bits -= take; if (n == 8) { if (p < end) *p++ = acc; else full = true; n = 0; acc = 0; } } }
  void flush() { if (n) put(0, 8 - n); }
  static uint32_t zig(int32_t v) { return (uint32_t)(v << 1) ^ (uint32_t)(v >> 31); }
  void channel(const int32_t* s, int len) {
    uint64_t sum[3] = {}; uint32_t any = 0;
    for (int i = 0; i < len; i++) any |= s[i];
    if (!any) { if (p < end) *p++ = 0xFF; else full = true; return; }
    for (int i = 2; i < len; i++) { sum[0] += zig(s[i]); sum[1] += zig(s[i] - s[i - 1]); sum[2] += zig(s[i] - 2 * s[i - 1] + s[i - 2]); }
    int o = sum[1] <= sum[0] ? 1 : 0; if (sum[2] < sum[o]) o = 2;
    int k = 0; while (k < 18 && ((uint64_t)len << k) < sum[o]) k++; if (k) k--;            // about log2 of the middle rest
    if (p < end) *p++ = k | o << 5; else full = true;
    for (int i = 0; i < o; i++) put((uint32_t)s[i] & 0x3FFFF, 18);
    for (int i = o; i < len; i++) { uint32_t z = zig(o == 0 ? s[i] : o == 1 ? s[i] - s[i - 1] : s[i] - 2 * s[i - 1] + s[i - 2]), q = z >> k; if (q < 24) { put(0xFFFFFFFE, q + 1); put(z & ((1u << k) - 1), k); } else { put(0xFFFFFF, 24); put(z, 20); } }
    flush();
  }
  // s: frames x 4 values (A left, A right, B left, B right), pairs: 1 = A, 2 = B, 3 = both. Returns the bytes used, 0 = it does not fit
  static int packet(const int16_t* s, int frames, int pairs, uint8_t* out, int room) {
    Pack a; a.p = out; a.end = out + room; int32_t c[256]; if (frames > 256) return 0;
    for (int m = 0; m < 2; m++) if (pairs >> m & 1) for (int side = 0; side < 2; side++) { for (int i = 0; i < frames; i++) { int l = s[i * 4 + m * 2]; c[i] = side ? l - s[i * 4 + m * 2 + 1] : l; } a.channel(c, frames); }
    return a.full ? 0 : a.p - out;
  }
};
