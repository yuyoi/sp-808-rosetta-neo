// Draws the SP-808's picture on a 400 x 240 canvas: the number line on top (58 lines), the 138 x 32 dots below (396 x 128, edges blended). The rest is ui.h.
// Also used by the PC test.
#pragma once
#include "frame.h"
// ink = the colours of everything Roland draws, from left to right (n of them). tag = Rosetta's own three colours
struct Theme { const char* name; uint32_t back, off, label, num, key, hot, hotInk; uint8_t n; uint32_t ink[6], tag[3]; };
static const Theme THEMES[] = {
  {"NEO", 0x07030F, 0x150C26, 0x9C82D6, 0x5CFF9A, 0x1C1033, 0x7A3CFF, 0xFFFFFF, 4, {0x9A5CFF, 0xC79BFF, 0x7FA6FF, 0x5CFFD6}, {0x5CFF9A, 0xFFB347, 0xFF5C8A}},
  {"ROLAND ORANGE", 0x0A0502, 0x1C1008, 0xB07A48, 0xFF7A1A, 0x24140A, 0xFF7A1A, 0x140800, 1, {0xFFC27A}, {0xFF7A1A, 0x6BD6FF, 0xFF4A4A}},
  {"ICE", 0x020810, 0x0A1826, 0x6A9CC4, 0xFFFFFF, 0x0C1E30, 0x1677C9, 0xFFFFFF, 1, {0x86D3FF}, {0xFFFFFF, 0xFFD166, 0xFF6B81}},
  {"OLD LCD", 0xB9C95A, 0xAFBF52, 0x4B5818, 0x1B2408, 0xA3B24A, 0x1B2408, 0xB9C95A, 1, {0x1B2408}, {0x1B2408, 0x1B2408, 0x1B2408}},
  {"RAINBOW", 0x080C10, 0x101820, 0x9FB0BC, 0xFFFFFF, 0x18222C, 0xFF3B6B, 0xFFFFFF, 6, {0xFF4A4A, 0xFFD93B, 0x4DFF6A, 0x3BE8FF, 0x7C7CFF, 0xFF5CF4}, {0xFFFFFF, 0xFFB347, 0xFF5C8A}},
  {"SUNSET", 0x0D0428, 0x1B0C3C, 0xB08AD0, 0xFFD24A, 0x2A1250, 0xE0407F, 0xFFFFFF, 3, {0xFFD24A, 0xFF7F50, 0xFF4F9A}, {0x7DE3F4, 0xFFD24A, 0xFF5C8A}},
  {"GREEN", 0x020A03, 0x081407, 0x4FB463, 0x3DFF5A, 0x0E2212, 0x17803A, 0xEFFFF0, 1, {0x3DFF5A}, {0xD8FF5C, 0xFFB347, 0xFF5C5C}},
  {"STEEL", 0x0B0E10, 0x171B1E, 0x8D979E, 0xFFFFFF, 0x20262A, 0xC2410C, 0xFFFFFF, 3, {0xA9B2B8, 0xFFFFFF, 0xA9B2B8}, {0xFF8A4A, 0x6BD6FF, 0xFF4A4A}}};
constexpr int NTHEMES = sizeof(THEMES) / sizeof(*THEMES), W = 400, H = 240, DX = 2, DW = 396, NH = 58, DY = 60, ZY = 4, DOTS = DY + 32 * ZY;
static inline uint16_t c16(uint32_t c) { return (c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x1F); }
static inline uint16_t raw16(uint32_t c) { uint16_t v = c16(c); return v << 8 | v >> 8; }
static inline uint32_t mix(uint32_t a, uint32_t b, int k) {      // k = 0..256: how much of a
  uint32_t r = 0; for (int s = 0; s < 24; s += 8) r |= (((a >> s & 255) * k + (b >> s & 255) * (256 - k)) >> 8) << s; return r;
}
static inline char digitChar(uint8_t s) {            // the seven segments as a letter, for the small line of text
  static const uint8_t k[] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F, 0x40, 0x27}; static const char c[] = "0123456789-7";
  for (unsigned i = 0; i < sizeof k; i++) if ((s & 0x7F) == k[i]) return c[i];
  return ' ';
}
template <class C> struct Draw {
  C& cv; Frame& fr; const Theme* t = nullptr; uint8_t dotOf[DW]; uint16_t part[DW]; uint32_t ink[DW];     // column -> its left dot, how much of it that dot fills, its colour
  Draw(C& c, Frame& f) : cv(c), fr(f) {
    for (int x = 0; x < DW; x++) { dotOf[x] = x * Frame::W / DW; int left = (dotOf[x] + 1) * DW - x * Frame::W; part[x] = left >= Frame::W ? 256 : left * 256 / Frame::W; }
    use(THEMES[0]);
  }
  void use(const Theme& n) {
    t = &n; for (int x = 0; x < DW; x++) { if (n.n < 2) { ink[x] = n.ink[0]; continue; } int p = x * (n.n - 1) * 256 / (DW - 1), i = p >> 8; ink[x] = i >= n.n - 1 ? n.ink[n.n - 1] : mix(n.ink[i + 1], n.ink[i], p & 255); }
  }
  uint32_t dotColour(int x, int d, int y) { uint8_t g = fr.tag(d, y); return fr.dot(d, y) ? g ? t->tag[g - 1] : ink[x] : t->back; }
  void seg(int x, int y, int w, int h, int k, uint8_t s, bool dot) {
    int m = h / 2; auto c = [&](int b) { return c16(s >> b & 1 ? t->num : t->off); };
    cv.fillRect(x + k, y, w - 2 * k, k, c(0));          cv.fillRect(x + w - k, y + k, k, m - k, c(1));
    cv.fillRect(x + w - k, y + m, k, h - m - k, c(2));  cv.fillRect(x + k, y + h - k, w - 2 * k, k, c(3));
    cv.fillRect(x, y + m, k, h - m - k, c(4));          cv.fillRect(x, y + k, k, m - k, c(5));
    cv.fillRect(x + k, y + m - k / 2, w - 2 * k, k, c(6));
    if (dot) cv.fillRect(x + w + 1, y + h - k, k, k, c(7));
  }
  void group(int x, int from, int n, const char* label) {
    cv.setTextColor(c16(t->label)); cv.drawString(label, x, 3);
    for (int i = 0; i < n; i++) seg(x + i * 17, 21, 12, 24, 3, fr.digit(from + i), fr.digit(from + i) & 0x80);
  }
  void numbers() {
    cv.fillRect(0, 0, W, NH, c16(t->back));
    for (int i = 0; i < 12; i++) seg(4 + i * 22, 6, 16, 38, 4, fr.digit(i), fr.digit(i) & 0x80);
    group(274, 12, 4, "BPM"); group(362, 23, 2, "BANK"); char s[24] = "SONG xx   xx kHz"; s[5] = digitChar(fr.digit(20)); s[6] = digitChar(fr.digit(21)); s[10] = digitChar(fr.digit(17)); s[11] = digitChar(fr.digit(18));
    cv.setTextColor(c16(t->label)); cv.small(s, 4, 49);
  }
  void dots(int lo, int hi) {                        // LCD rows, 0-31
    uint16_t* p = cv.pixels(); uint16_t back = raw16(t->back);
    for (int y = lo; y <= hi; y++) {
      uint16_t* l = p + (DY + y * ZY) * W; for (int x = 0; x < W; x++) l[x] = back;
      for (int x = 0; x < DW; x++) {
        int d = dotOf[x]; uint32_t a = dotColour(x, d, y);
        if (part[x] < 256) { uint32_t b = dotColour(x, d + 1, y); if (a != b) a = mix(a, b, part[x]); }
        l[DX + x] = raw16(a);
      }
      for (int k = 1; k < ZY; k++) memcpy(l + k * W, l, W * 2);
    }
  }
  void mini(int x0, int y0) {                        // the dots twice as big (276 x 64), above the button pages
    uint16_t* p = cv.pixels(); for (int y = 0; y < 32; y++) { uint16_t* l = p + (y0 + y * 2) * W + x0; for (int d = 0; d < Frame::W; d++) l[d * 2] = l[d * 2 + 1] = raw16(dotColour(d * (DW - 1) / (Frame::W - 1), d, y)); memcpy(l + W, l, Frame::W * 4); }
  }
  // draws what changed; tells which lines of the canvas to send
  bool changed(int& y, int& h) {
    int lo = fr.lo, hi = fr.hi; fr.clean(); if (hi < lo) return false;
    if (lo < 2) numbers();
    if (hi >= 2) dots(lo < 2 ? 0 : lo - 2, hi - 2);
    y = lo < 2 ? 0 : DY + (lo - 2) * ZY; h = (hi < 2 ? NH : DY + (hi - 1) * ZY) - y; return true;
  }
};
