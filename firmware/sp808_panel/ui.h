// The touch pages: LIVE (what the old LCD shows), PADS, KEYS, TRACKS and ROSETTA. One finger at a time: the film can not tell two apart, the phone page can.
#pragma once
#include "draw.h"
#include "keys.h"
#include "shortcuts.h"
#include "walk.h"
namespace ui {
enum Page { LIVE, PADS, KEYS, TRACKS, ROSETTA, PAGES }; enum Kind : uint8_t { TAB, KEY, PAD, RUN, SHIFT, HOLD, LOOK, FILM, MORE };
struct Btn { int16_t x, y, w, h; const char* label; uint8_t code; Kind kind; };
constexpr int NAV = 196, MAXB = 40; static Btn btn[MAXB]; static int nb = 0, hit = -1, page = LIVE, sheet = 0; static bool shiftOn = false, holdOn = false, dirty = true; static uint16_t latched = 0; static uint32_t shown[MAXB];
static Keys keys; static Walk walk(keys); static void run(int i, uint32_t now) { const Shortcut& s = SHORTCUTS[i]; walk.run(s.key, s.shift, s.tile, s.tab, now); }
static Canvas* cv; static Draw<Canvas>* pic; static void (*send)(int x, int y, int w, int h); static void (*act)(Kind) = nullptr;
static void add(int x, int y, int w, int h, const char* l, uint8_t c, Kind k) { if (nb < MAXB) btn[nb++] = {int16_t(x), int16_t(y), int16_t(w), int16_t(h), l, c, k}; }
static void row(int y, int h, std::initializer_list<std::pair<const char*, int>> l, int x0 = 0, int w0 = 400) { int n = l.size(), i = 0; for (auto& p : l) { int a = x0 + w0 * i / n, b = x0 + w0 * (i + 1) / n; add(a + 2, y, b - a - 4, h, p.first, p.second, KEY); i++; } }
static const char* PADNAME[16] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};
static void build() {
  nb = 0; hit = -1; static const char* T[PAGES] = {"LIVE", "PADS", "KEYS", "TRACKS", "ROSETTA"}; for (int i = 0; i < PAGES; i++) add(i * 80 + 2, NAV, 76, 42, T[i], i, TAB);
  if (page == PADS) {
    for (int i = 0; i < 16; i++) add(i % 4 * 76 + 2, (3 - i / 4) * 48 + 2, 72, 44, PADNAME[i], 0x10 + i, PAD);
    add(308, 2, 90, 34, "HOLD", 0, HOLD); add(308, 40, 90, 34, "BANK", 0x20, KEY); add(308, 78, 90, 34, "CLIP", 0x21, KEY); add(308, 116, 90, 34, "STOP", 0x32, KEY); add(308, 154, 90, 34, "PLAY", 0x31, KEY);
  } else if (page == KEYS) {
    add(284, 2, 114, 31, "EXIT", 0xB0, KEY); add(284, 37, 114, 31, "ENTER", 0xB1, KEY);
    row(74, 36, {{"SONG", 0x80}, {"SYSTEM", 0x81}, {"SAMPLE", 0x82}, {"UP", 0x70}}, 0, 320); add(322, 74, 76, 36, "SHIFT", 0, SHIFT);
    row(114, 36, {{"UNDO", 0xF0}, {"MARK", 0x93}, {"LEFT", 0x72}, {"DOWN", 0x71}, {"RIGHT", 0x73}}); row(154, 36, {{"REGION", 0x92}, {"TRIM", 0x90}, {"LEVEL", 0x91}, {"INFO", 0xC0}, {"CLEAR", 0x44}});
  } else if (page == TRACKS) {
    static const char* A[4] = {"STATUS A", "STATUS B", "STATUS C", "STATUS D"}; static const char* E[4] = {"FX A", "FX B", "FX C", "FX D"}; static const char* L[4] = {"LOC 1", "LOC 2", "LOC 3", "LOC 4"};
    for (int i = 0; i < 4; i++) { add(i * 100 + 2, 2, 96, 48, A[i], 0x60 + i, KEY); add(i * 100 + 2, 54, 96, 40, E[i], 0x50 + i, KEY); add(i * 100 + 2, 98, 96, 36, L[i], 0x40 + i, KEY); }
    row(140, 50, {{"|<<", 0x35}, {"<<", 0x34}, {">>", 0x33}, {"STOP", 0x32}, {"PLAY", 0x31}, {"REC", 0x30}});
  } else if (page == ROSETTA) {
    for (int i = 0, k = 0; i < NSHORT; i++) if (SHORTCUTS[i].sheet == sheet) { add(k % 3 * 133 + 2, k / 3 * 48 + 2, 129, 44, SHORTCUTS[i].name, i, RUN); k++; }
    add(2, 148, 129, 42, "COLOURS", 0, LOOK); add(135, 148, 129, 42, "TOUCH SETUP", 0, FILM); add(268, 148, 129, 42, SHEETS[(sheet + 1) % NSHEET], 0, MORE);
  }
}
static bool lit(int i) {
  const Btn& b = btn[i]; switch (b.kind) { case TAB: return b.code == page; case SHIFT: return shiftOn; case HOLD: return holdOn; case KEY: case PAD: return keys.pressed(b.code); default: return i == hit; }
}
static void paint(int i, bool on) {
  const Btn& b = btn[i]; const Theme& t = *pic->t; uint32_t ink = b.kind == PAD ? pic->ink[(b.x + b.w / 2) * (DW - 1) / 304] : b.code == 0x30 && b.kind == KEY ? 0xE0342A : b.kind == MORE ? t.ink[t.n - 1] : t.hot;
  uint32_t face = on ? ink : t.key, top = mix(on ? 0xFFFFFF : t.label, face, on ? 90 : 50), word = on ? (b.kind == PAD ? t.back : t.hotInk) : t.n > 1 ? mix(0xFFFFFF, t.ink[t.n / 2], 150) : t.ink[0]; if (b.kind == PAD && !on) face = mix(ink, t.key, 34);
  cv->fillRect(b.x - 2, b.y - 2, b.w + 4, b.h + 4, c16(t.back)); cv->fillRoundRect(b.x, b.y, b.w, b.h, 6, c16(top)); cv->fillRoundRect(b.x, b.y + 1, b.w, b.h - 1, 6, c16(face));
  if (b.kind == PAD) cv->fillRoundRect(b.x + 8, b.y + b.h - 9, b.w - 16, 4, 2, c16(on ? t.back : ink));
  cv->setTextColor(c16(word)); cv->label(b.label, b.x + b.w / 2, b.y + b.h / 2 - (b.kind == PAD ? 3 : 0), b.w - 6);
  shown[i] = on; send(b.x - 2, b.y - 2, b.w + 4, b.h + 4);
}
static void go(int p) { page = p; build(); dirty = true; }
static void redraw() {
  dirty = false; build(); cv->fillScreen(c16(pic->t->back)); send(0, 0, 0, 0); for (int i = 0; i < nb; i++) paint(i, lit(i));
  if (page == LIVE) { pic->fr.all(); int y, h; pic->changed(y, h); } else if (page == KEYS) pic->mini(4, 4);
  send(0, 0, W, H);
}
// new bytes from the SP-808, and the buttons that went on or off
static void refresh() {
  if (dirty) { redraw(); return; }
  if (pic->fr.dirty()) {
    int y, h; if (page == LIVE) { if (pic->changed(y, h)) send(0, y, W, h); } else { bool d = pic->fr.hi >= 2; pic->fr.clean(); if (page == KEYS && d) { pic->mini(4, 4); send(4, 4, 276, 64); } } }
  for (int i = 0; i < nb; i++) if (shown[i] != lit(i)) paint(i, lit(i));
}
static int find(int x, int y) { for (int i = 0; i < nb; i++) if (x >= btn[i].x - 2 && x < btn[i].x + btn[i].w + 2 && y >= btn[i].y - 2 && y < btn[i].y + btn[i].h + 2) return i; return -1; }
static int zone = -1;                                 // LIVE: the edges of the picture are the arrow keys. Never ENTER: that could answer a question nobody read. Not on the LOOP page: DOWN clears all layers there, LEFT takes one away
static void pressPad(uint8_t c, uint32_t now) {
  uint16_t m = 1u << (c & 15); if (!holdOn) { keys.press(Keys::TOUCH, c, false, now); return; }
  if (latched & m) { latched &= ~m; keys.release(Keys::TOUCH, c); } else { latched |= m; keys.press(Keys::TOUCH, c, false, now); }
}
static void down(int x, int y, uint32_t now) {
  hit = find(x, y);
  if (hit < 0) { if (page == LIVE && y >= DY && y < DOTS && !walk.isLoop) { zone = x < 90 ? 0x72 : x > 310 ? 0x73 : y < DY + 64 ? 0x70 : 0x71; keys.press(Keys::TOUCH, zone, false, now); } return; }
  const Btn& b = btn[hit]; if (b.kind == PAD) pressPad(b.code, now); else if (b.kind == KEY) { keys.press(Keys::TOUCH, b.code, shiftOn, now); shiftOn = false; }
}
static void lift(int i) { if (i >= 0 && (btn[i].kind == KEY || (btn[i].kind == PAD && !holdOn))) keys.release(Keys::TOUCH, btn[i].code); }
static void move(int x, int y, uint32_t now) {        // slide from pad to pad; on other buttons, away from it = not this one
  int h = find(x, y); if (h == hit || hit < 0) return;
  if (btn[hit].kind == PAD) { if (h >= 0 && btn[h].kind == PAD) { lift(hit); hit = h; pressPad(btn[h].code, now); } } else if (btn[hit].kind != KEY) hit = -1;
}
static void up(uint32_t now) {
  if (zone >= 0) { keys.release(Keys::TOUCH, zone); zone = -1; }
  int i = hit; hit = -1; if (i < 0) return; const Btn b = btn[i]; lift(i);
  switch (b.kind) {
    case TAB: if (page != b.code) go(b.code); break;
    case RUN: run(b.code, now); go(LIVE); break;
    case SHIFT: shiftOn = !shiftOn; break;
    case HOLD: holdOn = !holdOn; if (!holdOn) { for (int k = 0; k < 16; k++) if (latched >> k & 1) keys.release(Keys::TOUCH, 0x10 + k); latched = 0; } break;
    case MORE: sheet = (sheet + 1) % NSHEET; go(ROSETTA); break;
    case LOOK: case FILM: if (act) act(b.kind); break;
    default: break;
  }
}
}
