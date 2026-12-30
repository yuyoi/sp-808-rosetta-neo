#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../firmware/audio_tap/bits3.h"
static int bad = 0; static void ok(bool b, const char* s) { printf("%s %s\n", b ? "ok  " : "FAIL", s); bad += !b; }
int main() {
  srand(1); std::vector<int16_t> in; std::vector<uint8_t> raw; const int N = 3000;
  for (int i = 0; i < N; i++) { int32_t v[6]; for (int c = 0; c < 6; c++) { v[c] = (rand() << 5 ^ rand()) << 12 >> 12; in.push_back(v[c] >> 4); }
    for (int k = 0; k < 64; k++) { uint8_t b = k < 32 ? 8 : 0; for (int l = 0; l < 3; l++) b |= (v[l * 2 + (k >= 32)] >> (31 - k % 32) & 1) << l; raw.push_back(b); } }
  auto run = [&](std::vector<uint8_t> r, uint32_t* slips) { static Bits3 d; d = Bits3(); std::vector<int16_t> o; size_t i = 0; while (i < r.size()) { int n = 1 + rand() % 2880; if (n > (int)(r.size() - i)) n = r.size() - i; int16_t t[6 * 70]; int g = d.feed(&r[i], n, t); o.insert(o.end(), t, t + g * 6); i += n; } *slips = d.slips; return o; };
  uint32_t s; auto o = run(raw, &s); size_t skip = in.size() - o.size();      // the last frame waits for one more byte, the first needs an edge before it
  bool same = false; for (size_t a = 0; a <= 12 && !same; a += 6) same = o.size() > in.size() - 13 && std::vector<int16_t>(in.begin() + a, in.begin() + a + (o.size() > in.size() - a ? in.size() - a : o.size())) == std::vector<int16_t>(o.begin(), o.begin() + (o.size() > in.size() - a ? in.size() - a : o.size()));
  ok(same && !s, "six channels come out as they went in");
  auto cut = std::vector<uint8_t>(raw.begin() + 37, raw.end()); o = run(cut, &s); ok(!s && std::vector<int16_t>(in.begin() + 6, in.begin() + 6 + o.size()) == o, "started in the middle of a frame");
  auto hole = raw; hole.erase(hole.begin() + 64 * 1000 + 10, hole.begin() + 64 * 1000 + 31); o = run(hole, &s); std::vector<int16_t> tail(in.end() - 600 - 6, in.end() - 6), got(o.end() - 600, o.end()); ok(s == 1 && tail == got, "21 clocks missing: one slip, then right again");
  o = run(std::vector<uint8_t>(5000, 8), &s); ok(o.empty(), "no clock on LRCK: nothing comes out");
  puts(bad ? "FAILED" : "ALL OK"); return bad;
}
