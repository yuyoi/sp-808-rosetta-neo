// The touch pages: LIVE (what the old LCD shows), PADS, KEYS, TRACKS, LOOP (the looper of v2.12), MIX (the Roland's own mixer) and ROSETTA. One finger at a time: the film can not tell two apart, the phone page can.
#pragma once
#include "draw.h"
#include "keys.h"
#include "mixer.h"
#include "shortcuts.h"
#include "status.h"
#include "walk.h"
namespace ui {
enum Page { LIVE, PADS, KEYS, TRACKS, LOOP, MIX, ROSETTA, PAGES }; enum Kind : uint8_t { TAB, WHICH, KEY, PAD, RUN, SHIFT, HOLD, LOOK, FILM, MORE, CARD, LOOPER, GO };
struct Btn { int16_t x, y, w, h; const char* label; uint8_t code; Kind kind; };
constexpr int NAV = 196, MAXB = 40; static Btn btn[MAXB]; static int nb = 0, hit = -1, page = LIVE, sheet = 0; static bool shiftOn = false, holdOn = false, dirty = true; static uint16_t latched = 0; static uint32_t shown[MAXB];
static Keys keys; static Walk walk(keys); static void run(int i, uint32_t now) { const Shortcut& s = SHORTCUTS[i]; walk.run(s.key, s.shift, s.tile, s.tab, now); }
static Canvas* cv; static Draw<Canvas>* pic; static void (*send)(int x, int y, int w, int h); static void (*act)(Kind) = nullptr;
static Mixer* desk; static bool (*ears)() = nullptr; static const Status* live = nullptr; static uint8_t meter[4] = {}, bar[8] = {}, faderShown[5]; static int which = 0, grip = -1;      // meter: 0-127 from the audio board. which: level, pan, FX or AUX send
static int barShown = -1; static bool looperShown = false; static uint32_t sureUntil = 0, clockNow = 0;      // LOOP: CLEAR asks once more
static bool looperOpen() { return live && live->onLooper(); }
static void add(int x, int y, int w, int h, const char* l, uint8_t c, Kind k) { if (nb < MAXB) btn[nb++] = {int16_t(x), int16_t(y), int16_t(w), int16_t(h), l, c, k}; }
static void row(int y, int h, std::initializer_list<std::pair<const char*, int>> l, int x0 = 0, int w0 = 400) { int n = l.size(), i = 0; for (auto& p : l) { int a = x0 + w0 * i / n, b = x0 + w0 * (i + 1) / n; add(a + 2, y, b - a - 4, h, p.first, p.second, KEY); i++; } }
static const char* PADNAME[16] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};
static void build() {
  nb = 0; hit = -1; static const char* T[PAGES] = {"LIVE", "PADS", "KEYS", "TRACKS", "LOOP", "MIX", "ROSETTA"}; static const int16_t X[PAGES + 1] = {0, 50, 104, 156, 222, 276, 320, 400}; for (int i = 0; i < PAGES; i++) add(X[i] + 2, NAV, X[i + 1] - X[i] - 4, 42, T[i], i, TAB);
  if (page == PADS) {
    for (int i = 0; i < 16; i++) add(i % 4 * 76 + 2, (3 - i / 4) * 48 + 2, 72, 44, PADNAME[i], 0x10 + i, PAD);
    add(308, 2, 90, 34, "HOLD", 0, HOLD); add(308, 40, 90, 34, "BANK", 0x20, KEY); add(308, 78, 90, 34, "CLIP", 0x21, KEY); add(308, 116, 90, 34, "STOP", 0x32, KEY); add(308, 154, 90, 34, "PLAY", 0x31, KEY);
  } else if (page == KEYS) {
    add(284, 2, 114, 31, "EXIT", 0xB0, KEY); add(284, 37, 114, 31, "ENTER", 0xB1, KEY);
    row(74, 36, {{"SONG", 0x80}, {"SYSTEM", 0x81}, {"SAMPLE", 0x82}, {"UP", 0x70}}, 0, 320); add(322, 74, 76, 36, "SHIFT", 0, SHIFT);
    row(114, 36, {{"UNDO", 0xF0}, {"MARK", 0x93}, {"LEFT", 0x72}, {"DOWN", 0x71}, {"RIGHT", 0x73}}); row(154, 36, {{"REGION", 0x92}, {"TRIM", 0x90}, {"LEVEL", 0x91}, {"INFO", 0xC0}, {"CLEAR", 0x44}});
  } else if (page == TRACKS) {
    static const char* A[4] = {"STATUS A", "STATUS B", "STATUS C", "STATUS D"}; static const char* E[4] = {"FX A", "FX B", "FX C", "FX D"}; static const char* L[4] = {"LOC 1", "LOC 2", "LOC 3", "LOC 4"};
    for (int i = 0; i < 4; i++) { add(i * 100 + 2, 2, 96, 42, A[i], 0x60 + i, KEY); add(i * 100 + 2, 64, 96, 36, E[i], 0x50 + i, KEY); add(i * 100 + 2, 104, 96, 34, L[i], 0x40 + i, KEY); }
    row(142, 48, {{"|<<", 0x35}, {"<<", 0x34}, {">>", 0x33}, {"STOP", 0x32}, {"PLAY", 0x31}, {"REC", 0x30}});
  } else if (page == LOOP) {
    looperShown = looperOpen(); barShown = -1; if (!looperShown) { add(100, 104, 200, 60, "OPEN THE LOOPER", 0, GO); return; }
    static const char* N[4] = {"1", "2", "3", "4"}; for (int i = 0; i < 4; i++) add(i * 100 + 2, 2, 96, 84, N[i], i, CARD);
    add(2, 112, 156, 78, "", L_REC, LOOPER); add(162, 112, 76, 78, "PLAY", L_PLAY, LOOPER); add(242, 112, 76, 78, "STOP", L_STOP, LOOPER); add(322, 112, 76, 37, "UNDO", L_UNDO, LOOPER); add(322, 153, 76, 37, "CLEAR", L_CLEAR, LOOPER);
  } else if (page == MIX) {
    static const char* K[4] = {"LEVEL", "PAN", "FX SEND", "AUX SEND"}; for (int i = 0; i < 4; i++) add(2, 2 + i * 48, 90, 44, K[i], i, WHICH);
  } else if (page == ROSETTA) {
    for (int i = 0, k = 0; i < NSHORT; i++) if (SHORTCUTS[i].sheet == sheet) { add(k % 3 * 133 + 2, k / 3 * 48 + 2, 129, 44, SHORTCUTS[i].name, i, RUN); k++; }
    add(2, 148, 129, 42, "COLOURS", 0, LOOK); add(135, 148, 129, 42, "TOUCH SETUP", 0, FILM); add(268, 148, 129, 42, SHEETS[(sheet + 1) % NSHEET], 0, MORE);
  }
}
static int lit(int i) {                              // 1 = pressed here, 2 = the pad's own lamp is on
  const Btn& b = btn[i]; switch (b.kind) { case TAB: return b.code == page; case WHICH: return b.code == which; case SHIFT: return shiftOn; case HOLD: return holdOn; case PAD: return keys.pressed(b.code) ? 1 : live && live->pads() >> (b.code & 15) & 1 ? 2 : 0; case KEY: return keys.pressed(b.code); case CARD: return live ? live->loopIs(b.code) * 2 + 2 : 0; case LOOPER: { bool sure = b.code == L_CLEAR && (int32_t)(sureUntil - clockNow) > 0; return (loopKey(live, b.code) ? 2 : 0) | (i == hit || sure ? 1 : 0) | (live ? live->v[S_STATE] << 4 | live->v[S_LOOPS] << 8 : 0); } default: return i == hit; }
}
static const char* recWord() { int s = live ? live->v[S_STATE] : 0, n = live ? live->v[S_LOOPS] : 0; return s == 1 ? "CLOSE LOOP" : s == 2 ? "SAVING" : s == 4 ? "OVERDUB..." : n > 3 ? "4 LOOPS, FULL" : !n ? "RECORD" : s == 5 ? "PLAY + RECORD" : "OVERDUB"; }
static void card(int i, int state) {                  // one loop: its number, what it does, and lit while it sounds
  static const char* S[6] = {"EMPTY", "RECORDING", "SAVING", "PLAYING", "MUTED", "STOPPED"}; const Btn& b = btn[i]; const Theme& t = *pic->t; int k = state / 2 - 1; if (k < 0) k = 0;
  uint32_t ink = pic->ink[(b.x + b.w / 2) * (DW - 1) / 400], red = 0xE0342A, face = k == 1 ? red : k == 3 ? ink : k >= 4 ? mix(ink, t.key, 60) : t.key, word = k == 1 ? 0xFFFFFF : k == 3 ? t.back : k ? ink : t.label;
  cv->fillRect(b.x - 2, b.y - 2, b.w + 4, b.h + 4, c16(t.back)); cv->fillRoundRect(b.x, b.y, b.w, b.h, 8, c16(face)); cv->setTextColor(c16(word)); cv->big(b.label, b.x + b.w / 2, b.y + 30); cv->label(S[k], b.x + b.w / 2, b.y + 66, b.w - 8);
  shown[i] = state; send(b.x - 2, b.y - 2, b.w + 4, b.h + 4);
}
static void round(bool all) {                         // where the loops are
  const Theme& t = *pic->t; int w = live && live->loop.ok ? live->loop.part(clockNow) * 396 / 65536 : 0; if (w == barShown && !all) return; barShown = w;
  cv->fillRect(2, 92, 396, 12, c16(t.key)); for (int k = 0; k < w; k += 4) cv->fillRect(2 + k, 92, 4, 12, c16(pic->ink[k * (DW - 1) / 400])); for (int k = 1; k < 4; k++) cv->fillRect(2 + k * 99, 92, 1, 12, c16(t.back)); if (!all) send(0, 90, W, 16);
}
static void paint(int i, int state) {
  if (btn[i].kind == CARD) { card(i, state); return; }
  bool on = btn[i].kind == LOOPER ? state & 1 : state == 1, off = btn[i].kind == LOOPER && !(state & 2);
  const Btn& b = btn[i]; const char* say = b.kind != LOOPER ? b.label : b.code == L_REC ? recWord() : b.code == L_CLEAR && on && !off ? "SURE?" : b.label; const Theme& t = *pic->t; uint32_t ink = b.kind == PAD ? pic->ink[(b.x + b.w / 2) * (DW - 1) / 304] : (b.code == 0x30 && b.kind == KEY) || (b.kind == LOOPER && (b.code == L_REC || b.code == L_CLEAR)) ? 0xE0342A : b.kind == MORE ? t.ink[t.n - 1] : t.hot;
  uint32_t face = on ? ink : t.key, top = mix(on ? 0xFFFFFF : t.label, face, on ? 90 : 50), word = on ? (b.kind == PAD ? t.back : t.hotInk) : t.n > 1 ? ::mix(0xFFFFFF, t.ink[t.n / 2], 150) : t.ink[0]; if (b.kind == PAD && !on) face = mix(ink, t.key, state == 2 ? 120 : 34); if (b.kind == LOOPER && b.code == L_REC && !on && !off) face = mix(ink, t.key, 110); if (off && !on) word = mix(t.label, t.key, 90);
  cv->fillRect(b.x - 2, b.y - 2, b.w + 4, b.h + 4, c16(t.back)); cv->fillRoundRect(b.x, b.y, b.w, b.h, 6, c16(top)); cv->fillRoundRect(b.x, b.y + 1, b.w, b.h - 1, 6, c16(face));
  if (b.kind == PAD) cv->fillRoundRect(b.x + 8, b.y + b.h - 9, b.w - 16, 4, 2, c16(on ? t.back : ink));
  cv->setTextColor(c16(word)); cv->label(say, b.x + b.w / 2, b.y + b.h / 2 - (b.kind == PAD ? 3 : 0), b.w - 6);
  shown[i] = state; send(b.x - 2, b.y - 2, b.w + 4, b.h + 4);
}
// ---- MIX: five faders. A dash = not moved here yet, the SP-808 does not tell where it stands. Pan and balance fill from the middle
constexpr int FX0 = 98, FW = 61, FT = 24, FB = 170;
static void fader(int i) {
  const Theme& t = *pic->t; static const char* N[5] = {"A", "B", "C", "D", "MAIN"}; int x = FX0 + i * FW; if (!Mixer::ok(i, which)) { cv->fillRect(x, 0, FW, 194, c16(t.back)); faderShown[i] = 0; send(x, 0, FW, 194); return; }
  uint8_t v = desk->v[i][which]; uint32_t ink = pic->ink[(x + FW / 2) * (DW - 1) / 400]; int h = FB - FT; cv->fillRect(x, 0, FW, 194, c16(t.back)); cv->setTextColor(c16(t.label)); cv->label(N[i], x + FW / 2, 12, FW - 6);
  cv->fillRoundRect(x + 8, FT, FW - 16, h, 6, c16(t.key)); if (which == 1) cv->fillRect(x + 12, FT + h / 2, FW - 24, 1, c16(t.label));
  if (v != Mixer::UNKNOWN) { int y = FB - 6 - v * (h - 12) / 127, z = which == 1 ? FT + h / 2 : FB - 6, a = y < z ? y : z, b = y < z ? z : y; cv->fillRect(x + 12, a, FW - 24, b - a + 1, c16(::mix(ink, t.key, 110))); cv->fillRoundRect(x + 5, y - 4, FW - 10, 9, 3, c16(ink)); }
  char s[8]; if (v == Mixer::UNKNOWN) strcpy(s, "-"); else if (which != 1) snprintf(s, sizeof s, "%d", v); else if (v == 64) strcpy(s, "C"); else snprintf(s, sizeof s, "%c%d", v < 64 ? 'L' : 'R', abs(v - 64));
  cv->setTextColor(c16(t.num)); cv->label(s, x + FW / 2, 183, FW - 6); faderShown[i] = v; send(x, 0, FW, 194);
}
static void grab(int y) { int v = (FB - 6 - y) * 127 / (FB - FT - 12); v = v < 0 ? 0 : v > 127 ? 127 : v; if (which == 1 && abs(v - 64) < 5) v = 64; desk->set(grip, which, v); }
// ---- TRACKS: what comes out of the outputs A and B, 42 dB from end to end. Falls slowly, so that a short hit can be seen
static int long_(uint8_t v) { return v ? int(138 * (20 * log10f(v / 127.f) + 45) / 45) : 0; }
static void meters(bool all) {
  const Theme& t = *pic->t; bool any = all;
  if (live) {                                         // the four tracks, as the SP-808's own meter page has them
    for (int i = 0; i < 8; i++) { uint8_t v = live->v[S_METER + i], f = bar[i] - (bar[i] + 11) / 12, n = v > f ? v : f; if (n == bar[i] && !all) continue; bar[i] = n; any = true;
      int x = (i >> 1) * 100 + 6, y = 50 + (i & 1) * 6, w = n * 88 / 127; cv->fillRect(x, y, 88, 4, c16(t.key)); for (int k = 0; k < w; k += 4) cv->fillRect(x + k, y, 3, 4, c16(k > 80 ? 0xFF3B30 : pic->ink[(x + k) * (DW - 1) / 400])); }
    if (any) send(0, 48, W, 14);
    return;
  }
  if (!ears || !ears()) return;
  for (int i = 0; i < 4; i++) { uint8_t v = meter[i], f = bar[i] - (bar[i] + 11) / 12, n = v > f ? v : f; if (n == bar[i] && !all) continue; bar[i] = n; any = true;
    int x = (i >> 1) * 200 + 56, y = 50 + (i & 1) * 6, w = long_(n); cv->fillRect(x, y, 138, 4, c16(t.key)); for (int k = 0; k < w; k += 6) cv->fillRect(x + k, y, 5, 4, c16(k > 126 ? 0xFF3B30 : pic->ink[(x + k) * (DW - 1) / 400])); }
  if (all) { cv->setTextColor(c16(t.label)); cv->small("OUT A", 14, 51); cv->small("OUT B", 214, 51); }
  if (any) send(0, 48, W, 14);
}
static void go(int p) { page = p; build(); dirty = true; }
static void redraw() {
  dirty = false; build(); cv->fillScreen(c16(pic->t->back)); send(0, 0, 0, 0); for (int i = 0; i < nb; i++) paint(i, lit(i));
  if (page == LIVE) { pic->fr.all(); int y, h; pic->changed(y, h); } else if (page == KEYS) pic->mini(4, 4); else if (page == MIX) for (int i = 0; i < 5; i++) fader(i); else if (page == TRACKS) meters(true); else if (page == LOOP) { if (looperShown) round(true); else { cv->setTextColor(c16(pic->t->label)); cv->label(live && live->looper() ? "Record, mute and stack four loops" : "This page needs Rosetta v2.12 or newer", 200, 60, 380); } }
  send(0, 0, W, H);
}
// new bytes from the SP-808, and the buttons that went on or off
static void refresh() {
  if (page == LOOP && looperShown != looperOpen()) dirty = true;
  if (dirty) { redraw(); return; }
  if (pic->fr.dirty()) {
    int y, h; if (page == LIVE) { if (pic->changed(y, h)) send(0, y, W, h); } else { bool d = pic->fr.hi >= 2; pic->fr.clean(); if (page == KEYS && d) { pic->mini(4, 4); send(4, 4, 276, 64); } } }
  if (page == TRACKS) meters(false); else if (page == LOOP) { if (looperShown) round(false); } else if (page == MIX) for (int i = 0; i < 5; i++) if (Mixer::ok(i, which) && faderShown[i] != desk->v[i][which]) fader(i);
  for (int i = 0; i < nb; i++) if (shown[i] != lit(i)) paint(i, lit(i));
}
static int find(int x, int y) { for (int i = 0; i < nb; i++) if (x >= btn[i].x - 2 && x < btn[i].x + btn[i].w + 2 && y >= btn[i].y - 2 && y < btn[i].y + btn[i].h + 2) return i; return -1; }
static int zone = -1;                                 // LIVE: the edges of the picture are the arrow keys. Never ENTER: that could answer a question nobody read. Not on the LOOP page: DOWN clears all layers there, LEFT takes one away
static void pressPad(uint8_t c, uint32_t now) {
  uint16_t m = 1u << (c & 15); if (!holdOn) { keys.press(Keys::TOUCH, c, false, now); return; }
  if (latched & m) { latched &= ~m; keys.release(Keys::TOUCH, c); } else { latched |= m; keys.press(Keys::TOUCH, c, false, now); }
}
// a tap on the LOOPER page, from here or a phone. Only what is safe at this moment is passed on. CLEAR wants two taps
static bool loopTap(int who, int op, uint32_t now) { uint8_t c = loopKey(live, op); if (!c) return false; keys.press(who, c, false, now); keys.release(who, c); return true; }
static void down(int x, int y, uint32_t now) {
  hit = find(x, y); if (page == MIX && hit < 0 && x >= FX0 && y < 194) { grip = (x - FX0) / FW; if (grip < 5 && Mixer::ok(grip, which)) grab(y); else grip = -1; return; }
  if (hit < 0) { if (page == LIVE && y >= DY && y < DOTS && !walk.isLoop && !looperOpen()) { zone = x < 90 ? 0x72 : x > 310 ? 0x73 : y < DY + 64 ? 0x70 : 0x71; keys.press(Keys::TOUCH, zone, false, now); } return; }
  const Btn& b = btn[hit]; if (b.kind == LOOPER && b.code == L_CLEAR) { if ((int32_t)(sureUntil - now) > 0) { loopTap(Keys::TOUCH, L_CLEAR, now); sureUntil = now; } else if (loopKey(live, L_CLEAR)) sureUntil = now + 2500; } else if (b.kind == CARD || b.kind == LOOPER) loopTap(Keys::TOUCH, b.code, now);
  if (b.kind == PAD) pressPad(b.code, now); else if (b.kind == KEY) { keys.press(Keys::TOUCH, b.code, shiftOn, now); shiftOn = false; }
}
static void lift(int i) { if (i >= 0 && (btn[i].kind == KEY || (btn[i].kind == PAD && !holdOn))) keys.release(Keys::TOUCH, btn[i].code); }
static void move(int x, int y, uint32_t now) {        // slide from pad to pad; on other buttons, away from it = not this one
  if (grip >= 0) { grab(y); return; }
  int h = find(x, y); if (h == hit || hit < 0) return;
  if (btn[hit].kind == PAD) { if (h >= 0 && btn[h].kind == PAD) { lift(hit); hit = h; pressPad(btn[h].code, now); } } else if (btn[hit].kind != KEY) hit = -1;
}
static void up(uint32_t now) {
  if (grip >= 0) { grip = -1; return; }
  if (zone >= 0) { keys.release(Keys::TOUCH, zone); zone = -1; }
  int i = hit; hit = -1; if (i < 0) return; const Btn b = btn[i]; lift(i);
  switch (b.kind) {
    case TAB: if (page != b.code) go(b.code); break;
    case WHICH: if (which != b.code) { which = b.code; dirty = true; } break;
    case RUN: run(b.code, now); go(LIVE); break;
    case GO: for (int k = 0; k < NSHORT; k++) if (SHORTCUTS[k].key == 0x80) run(k, now); if (!live || !live->looper()) go(LIVE); break;
    case SHIFT: shiftOn = !shiftOn; break;
    case HOLD: holdOn = !holdOn; if (!holdOn) { for (int k = 0; k < 16; k++) if (latched >> k & 1) keys.release(Keys::TOUCH, 0x10 + k); latched = 0; } break;
    case MORE: sheet = (sheet + 1) % NSHEET; go(ROSETTA); break;
    case LOOK: case FILM: if (act) act(b.kind); break;
    default: break;
  }
}
}
