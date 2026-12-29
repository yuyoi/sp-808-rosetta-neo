// PC test of the button and touch logic:  clang++ -std=c++17 -O1 logic_test.cpp -o logic_test && logic_test
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../firmware/sp808_panel/keys.h"
#include "../firmware/sp808_panel/mixer.h"
#include "../firmware/sp808_panel/status.h"
#include "../firmware/sp808_panel/finger.h"
#include "../firmware/sp808_panel/walk.h"
#include "../firmware/sp808_panel/shortcuts.h"
#include <algorithm>
struct Ev { uint32_t t; uint8_t code; bool down, shift; }; static std::vector<Ev> log_; static uint32_t now_ = 1000; static bool full = false; static int bad = 0;
static bool out(const uint8_t* b, int n) { if (full) return false; if (n != 3) bad++; log_.push_back({now_, uint8_t(b[1] | ((b[0] & 15) == 14 ? 128 : 0)), (b[0] & 0xF0) == 0x90, b[2] >= 64}); return true; }
static void ok(bool c, const char* what) { printf("%s  %s\n", c ? "ok  " : "FAIL", what); if (!c) bad++; }
static int count(uint8_t c, bool d) { int n = 0; for (auto& e : log_) n += e.code == c && e.down == d; return n; }
static bool paired() { bool d[256] = {}; uint32_t t[256] = {}; for (auto& e : log_) { if (d[e.code] == e.down) return false; if (t[e.code] && e.t - t[e.code] < (e.down ? Keys::UP : Keys::DOWN)) return false; d[e.code] = e.down; t[e.code] = e.t; } for (bool b : d) if (b) return false; return true; }
// the menus as build_v10.py has them: page 0 home, 1 + tile, 20 Roland's system menu
struct Rosetta {
  int page = 0, tile = 0, tab = 0, row = 0, miss = 0, slow = 0, records = 0; uint32_t moved = 0; bool menu = false, playing = false; uint32_t busy = 0, part[4] = {}, val[4] = {}; int parts = 0;
  int tabs() const { return page == 5 ? 6 : page == 6 ? 5 : page == 8 ? 8 : page == 7 ? 7 : 1; }
  uint32_t real() const { return page == 0 ? HOME[tile] : 1000 + page * 100 + menu * 50 + row * 3 + tab * 17 + playing + (page == 2 && playing ? moved * 7919 : 0); }
  void draw(uint32_t now, bool at_once = false) { parts = at_once ? 1 : 3; uint32_t t = now + (at_once ? 0 : 15 + rand() % 40 + (rand() % 100 < slow ? 200 + rand() % 800 : 0)); for (int i = 0; i < parts; i++) { part[i] = t; val[i] = i == parts - 1 ? 0 : rand() | 1u << 31; t += 16 + rand() % 20; } busy = t; }
  void show(Walk& w, uint32_t now) { if (page == 2 && playing && now % 90 == 0 && now > busy) { moved++; w.look(real(), -1, true, false, now); }
    for (int i = 0; i < parts; i++) if (part[i] == now || (parts == 1 && part[i])) { uint32_t v = val[i] ? val[i] : real(); w.look(v, page == 0 && !val[i] ? tile : -1, page == 2, page >= 4 && page <= 8, now); part[i] = 0; } }
  void key(uint8_t c, bool sh, uint32_t now) {
    if (rand() % 100 < miss) return; int p = page, t = tile, r = row, a = tab; bool m = menu;
    if (c == 0x80) page = 2; else if (page == 0 && ((sh && c != 0x81) || c == 0x92 || c == 0x90 || c == 0xC0)) page = 100 + c + sh * 256; else if (c == 0x81) page = sh ? 20 : 3; else if (c == 0x82) { if (page == 1) records++; page = 1; } else if (page == 1 && c == 0xB1) records++;
    else if (page == 0) { if (c == 0x72 && tile) tile--; if (c == 0x73 && tile < 8) tile++; if (c == 0xB1) { page = tile == 8 ? 20 : tile + 1; menu = false; row = tab = std::min(tab, tabs() - 1); } }
    else if (page == 100 + 0x92 && c == 0xB0) {}                       // the PLAY LIST does not listen to EXIT
    else if (page == 2 && c == 0xB0 && playing) playing = false;
    else if (c == 0xB0) { if (page >= 5 && page <= 8 && !menu) { menu = true; row = tab; } else { tile = page > 8 ? 0 : page - 1; page = 0; menu = false; } }
    else if (page >= 5 && page <= 8) { if (c == 0xB1) { if (menu) tab = row; else row = tab; menu = !menu; } if (menu && c == 0x70 && row) row--; if (menu && c == 0x71 && row < tabs() - 1) row++; }
    if (p != page || t != tile || r != row || a != tab || m != menu) draw(now);
  }
};
int main() {
  static Keys k; k.out = out; auto go = [&](int ms) { while (ms--) { k.tick(++now_); k.tick(now_); k.tick(now_); } };      // the board comes round several times in one ms
  k.press(0, 0x10, false, now_); k.release(0, 0x10); go(200); ok(count(0x10, true) == 1 && paired(), "a tap shorter than one round arrives, with its release");
  log_.clear(); for (int i = 0; i < 3; i++) { k.press(0, 0x11, false, now_); go(2); k.release(0, 0x11); go(2); } go(400); ok(count(0x11, true) == 3 && paired(), "three very quick taps = three presses");
  log_.clear(); k.press(0, 0x12, false, now_); go(100); k.press(1, 0x12, false, now_); go(50); k.release(0, 0x12); go(200); bool still = count(0x12, false) == 0; k.release(1, 0x12); go(100); ok(still && count(0x12, true) == 1 && paired(), "two hold one pad: up when the last lets go");
  log_.clear(); k.press(2, 0xB1, true, now_); k.press(2, 0x20, false, now_); go(100); k.drop(2); go(100); ok(paired() && log_[0].shift != log_[1].shift, "a phone disappears: everything goes up. SHIFT kept per key");
  log_.clear(); full = true; k.press(0, 0x13, false, now_); go(100); k.release(0, 0x13); go(100); full = false; go(200); ok(count(0x13, true) == 1 && paired(), "no room for a while: sent later, not lost");
  // shortcuts against a made-up Rosetta that misses presses, answers late and draws in parts
  int right = 0, runs = 0, stopped = 0, wild = 0, rare = 0, taken = 0, gaveUp = 0; uint32_t longest = 0, sum = 0; srand(5);
  for (int round = 0; round < 3000; round++) {
    static Rosetta r; r = Rosetta(); r.miss = round % 5 * 3; r.slow = round % 3 ? 0 : 20; int from = rand() % 7; r.page = from == 0 ? 0 : from == 1 ? 2 : from == 2 ? 20 : 1 + rand() % 8; r.tile = rand() % 9; r.playing = r.page == 2; r.menu = r.page >= 5 && rand() % 2; r.row = r.tab = rand() % r.tabs(); if (round % 9 == 4) { from = 9; r.page = 100 + 0x92; r.playing = r.menu = false; }
    Walk w(k); log_.clear(); size_t read = 0; k.all(); go(200); log_.clear(); r.draw(now_, true); const Shortcut& c = SHORTCUTS[rand() % NSHORT]; uint32_t t0 = now_ + 300;
    for (int ms = 0; ms < 15000; ms++) {
      now_++; r.show(w, now_); if (ms == 300) w.run(c.key, c.shift, c.tile, c.tab, now_); if (ms >= 300) { w.tick(now_); if (!w.busy() && ms > 300) break; } k.tick(now_);
      for (; read < log_.size(); read++) if (log_[read].down) r.key(log_[read].code, log_[read].shift, now_);
    }
    for (int i = 0; i < 400; i++) { r.show(w, ++now_); k.tick(now_); }
    int want = c.tile == -2 ? 100 + c.key + c.shift * 256 : c.key == 0x80 ? 2 : c.key ? (c.shift ? 20 : 3) : c.tile < 0 ? 0 : c.tile + 1; bool there = r.page == want && (c.tab < 0 || (r.tab == c.tab && !r.menu));
    runs++; right += there; taken += r.records; gaveUp += w.failed; if (!there && !w.failed) wild += r.miss <= 6, rare += r.miss > 6; if (r.playing != (from == 1)) stopped += from == 1; if (there) { longest = std::max(longest, now_ - 400 - t0); sum += now_ - 400 - t0; }
  }
  printf("      %d of %d arrived, %d gave up and said so, middle %d ms, longest %u ms\n", right, runs, gaveUp, int(sum / (right ? right : 1)), longest);
  ok(right > runs * 95 / 100, "shortcuts arrive, although up to 1 of 8 presses is missed"); ok(wild + rare < runs / 100, "never the wrong page without saying so (answers up to 1 s late)"); printf("      %d wrong\n", wild + rare); ok(!stopped, "a playing loop is never stopped"); ok(!taken, "never records over a pad"); printf("      recorded by accident: %d\n", taken);
  { Rosetta r; r.page = 1; r.draw(now_, true); Walk w(k); k.all(); go(200); log_.clear(); for (int i = 0; i < 300; i++) r.show(w, ++now_); w.run(0, false, 4, 2, now_); for (int i = 0; i < 20; i++) { r.show(w, ++now_); w.tick(now_); k.tick(now_); }
    k.press(0, 0x10, false, now_); k.release(0, 0x10); for (int i = 0; i < 2000; i++) { r.show(w, ++now_); w.tick(now_); k.tick(now_); } ok(!w.busy() && count(0xB1, true) == 0 && count(0x10, true) == 1 && paired(), "a finger ends the shortcut, nothing stays down"); }
  log_.clear(); srand(7); std::vector<std::pair<int, int>> h; for (int i = 0; i < 60000; i++) { if (rand() % 40 == 0) { int w = rand() % 6, c = rand() % 24; if (rand() % 2) { k.press(w, c, rand() % 2, now_); } else k.release(w, c); } if (rand() % 900 == 0) k.drop(rand() % 6); full = rand() % 5 == 0; k.tick(++now_); } full = false; k.all(); go(500); printf("      %zu events\n", log_.size()); ok(paired(), "60 s of six people hammering: every press has its release, none too short"); ok(log_.size() > 200, "and it was a real hammering");
  now_ = 0xFFFFFFF0; log_.clear(); k.press(0, 0x14, false, now_); go(100); k.release(0, 0x14); go(100); ok(count(0x14, true) == 1 && count(0x14, false) == 1, "the clock wraps after 49 days");
  // touch: a turned, mirrored film
  auto film = [](float x, float y, float& rx, float& ry) { rx = 3600 - y * 13; ry = 420 + x * 7.7f + y * .3f; }; float r[4][2], g[4][2] = {{30, 30}, {370, 30}, {370, 210}, {30, 210}}; Cal c;
  for (int i = 0; i < 4; i++) film(g[i][0] + rand() % 5 - 2, g[i][1] + rand() % 5 - 2, r[i][0], r[i][1]);
  ok(c.fit(r, g, 4), "calibration takes four taps"); float worst = 0; for (int x = 0; x < 400; x += 20) for (int y = 0; y < 240; y += 20) { float a, b, X, Y; film(x, y, a, b); c.map(a, b, X, Y); worst = fmaxf(worst, hypotf(X - x, Y - y)); } ok(worst < 6, "and is right everywhere"); printf("      worst %.1f dots\n", worst);
  float same[4][2] = {{9, 9}, {9, 9}, {9, 9}, {9, 9}}; Cal c2; ok(!c2.fit(same, g, 4), "no film: calibration refused"); r[2][0] += 900; ok(!c2.fit(r, g, 4), "one tap beside the cross: refused");
  Finger f; int d = 0, u = 0; float dx = 0; for (int t = 0; t < 40; t++) { bool p = t > 5 && t < 30; float x = 2000 + rand() % 21 - 10, y = 1000 + rand() % 21 - 10; if (t == 6 || t == 29) x = 200; if (t == 18) p = false; auto e = f.feed(p, x, y); if (e == Finger::DOWN) { d++; dx = f.x; } u += e == Finger::UP; } ok(d == 1 && u == 1 && fabsf(dx - 2000) < 30, "a bouncing touch = one press, in the right place"); ok(fabsf(f.x - 2000) < 40, "the wild last reading does not move it");
  { Status t; uint8_t want[68]; for (auto& x : want) x = rand(); for (int i = 0; i < 8; i++) want[S_SNAP + i] = 0; int wrong = 0; bool early = t.on();
    for (int pic = 0; pic < 400; pic++) for (int r = 0; r < 34; r++) { int h = pic & 1, i = r + 34 * h; bool lost = rand() % 20 == 0; if (!lost) t.write(false, 0x40 | h << 5 | want[i] >> 4); if (rand() % 20) t.write(false, 0x50 | h << 5 | (want[i] & 15)); t.write(false, 0x20); t.write(false, 0x80 | r); for (int k = 0; k < 23; k++) t.write(true, rand());
      if (pic > 40) wrong += t.v[i] != want[i]; }
    Status u; for (int r = 0; r < 340; r++) { u.write(false, 0x20); u.write(false, 0x80 | r % 34); } ok(!early && t.on() && !wrong && !u.on() && !u.count, "live values: right although halves get lost, and off with an older OS"); }
  for (double rate : {44100.0, 30870.0, 32000.0, 22400.0, 48510.0}) {                        // the loop clock with the length in units: any speed
    LoopClock c; uint32_t len = 3717, units = uint32_t(len * rate / 16000), t = 9000; int worst = 0; double pos = 0;
    for (int i = 0; i < 2000; i++, t += 80, pos += 80) { c.feed(true, len, uint32_t(fmod(pos, len) * rate / 16000), t, units); if (i > 5) { int d = abs(c.off(uint32_t(fmod(pos, len)), c.now(t))); if (d > worst) worst = d; } }
    char n[60]; snprintf(n, sizeof n, "loop clock at %.0f Hz: %d ms off at most", rate, worst); ok(c.ok && worst < 6, n); }
  { LoopClock c; uint32_t len = 3717, t = 5000; int worst = 0, wild = 0; double pos = 0; auto units = [](double ms) { return uint32_t(ms * 2.75625); };      // the loop clock: late, torn and standing still
    for (int i = 0; i < 3000; i++, t += 80, pos += 80) { uint32_t late = rand() % 6, r = units(fmod(pos + len - late, len)); if (rand() % 25 == 0) { r ^= 0x100; wild++; } bool away = i > 1000 && i < 1700; static uint32_t stuck; if (!away) stuck = r; c.feed(true, len, stuck, t);
      if (i > 20) { int d = c.ok ? abs(c.off(c.now(t), uint32_t(fmod(pos, len)))) : 9999; if (d > worst) worst = d; } }
    c.feed(false, len, 0, t); ok(worst < 60 && wild > 50 && !c.ok, "loop clock: right, with torn values and a minute away on another screen"); printf("      %d ms off at most, %d torn values\n", worst, wild); }
  { Status s; s.got[0] = s.got[1] = ~0ull; auto k = [&](int st, int n, int page, int scr, int op) { s.v[S_STATE] = st; s.v[S_LOOPS] = n; s.v[S_PAGE] = page; s.v[S_SCREEN] = scr; s.v[S_MUTE] = 0; return loopKey(&s, op); }; bool safe = true;
    for (int st = 0; st < 6; st++) for (int n = 0; n < 5; n++) for (int page = 0; page < 9; page++) for (int scr : {5, 9, 0x22, 0x23}) for (int op = 0; op < L_OPS; op++) { uint8_t c = k(st, n, page, scr, op); bool here = page == 2 && (scr == 5 || (scr == 0x22 && (st == 1 || st == 4))); if (c && !here) safe = false; if (c == 0x71 && st != 5) safe = false; if (c == 0x22 && n == 4 && st != 1) safe = false; }
    ok(safe && k(0, 0, 2, 5, L_REC) == 0x22 && k(1, 0, 2, 0x22, L_REC) == 0x22 && k(3, 2, 2, 5, 1) == 0x61 && !k(3, 2, 2, 5, 2) && k(5, 2, 2, 5, L_CLEAR) == 0x71 && !loopKey(nullptr, L_REC), "looper: records and clears only on its own page"); s.v[S_MUTE] = 0xFF; ok(!s.onLooper(), "looper: nothing with an OS before v2.12"); }
  { Mixer m; uint8_t b[3]; int sent = 0, others = 0; uint32_t t = 1000; m.set(4, 2, 5); m.set(5, 0, 5); m.set(0, 0, 200); ok(!m.next(t, true, b), "mixer: nothing that does not exist is sent");
    for (int k = 0; k < 2000; k++) { t++; m.set(0, 0, k & 127); if (k == 1000) for (int l = 1; l < 5; l++) m.set(l, 1, 10 * l); if (m.next(t, k % 3 == 0, b)) { sent++; if (b[1] == 10) { int l = b[0] == 0xBA ? 4 : (b[0] & 15) - 11; others += b[2] == 10 * l; } } }
    for (int k = 0; k < 40; k++) if (m.next(++t, true, b)) sent++;
    ok(sent < 180 && others == 4, "mixer: a fader dragged for 2 s sends calmly, and the others get through"); m.real(1, 0, 33, t); m.real(0, 0, 9, t); bool held = m.v[1][0] == 33 && m.v[0][0] == (1999 & 127); m.real(0, 0, 9, t + 700); ok(held && m.v[0][0] == 9 && !m.todo, "mixer: a real fader is shown, but not while it is moved here"); ok(b[0] == 0xBB && b[1] == 7 && b[2] == (1999 & 127), "mixer: the last value is the one that stays"); }
  Finger q; int n = 0; for (int t = 0; t < 2000; t++) n += q.feed(rand() % 3 == 0, rand() % 4096, rand() % 4096) != Finger::NONE; ok(n < 6, "noise without a screen gives no touches"); printf("      %d events in 2000 readings\n%s\n", n, bad ? "FAIL" : "ALL GOOD"); return bad != 0;
}
