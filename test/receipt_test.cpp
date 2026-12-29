// The way back into the SP-808 on a noisy bus:  clang++ -std=c++17 -O1 receipt_test.cpp -o receipt_test && receipt_test
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../firmware/sp808_panel/receipt.h"
static double noise; static bool hit(double k = 1) { return rand() / (RAND_MAX + 1.0) < noise * k; }
struct Esp { Receipt r; std::vector<uint8_t> q; size_t n = 0;
  int ask(int c) {                                    // what the SP-808 reads, -1 = nothing sensible
    if (hit()) return -1; if (hit()) c ^= 1 << rand() % 2; if (n >= q.size()) return -1; r.ask(c); if (c == 3) { if (r.got()) n++; return -1; }
    if (hit()) return -1; r.read(c); int v = c == 0 ? 0xA4 | r.seq : c == 1 ? q[n] : q[n] ^ 255; if (hit()) v ^= 1 << rand() % 8; return hit() ? -1 : v; } };
struct Os { int last = 0; std::vector<uint8_t> in; void round(Esp& e) { int a = e.ask(0); if (a != 0xA4 && a != 0xA5) return; if (a != last) { int b = e.ask(1); if (b < 0) return; int c = e.ask(2); if (c < 0 || (c ^ 255) != b) return; in.push_back(b); last = a; } e.ask(3); } };
int main() {
  int bad = 0; for (double p : {0.0, .001, .005, .02, .05, .15}) for (int start = 0; start < 3; start++) {
    noise = p; srand(3); long lost = 0, twice = 0, rounds = 0, longest = 0, total = 0; bool stuck = false;
    for (int run = 0; run < 40 && !stuck; run++) { Esp e; Os o; o.last = start ? 0xA3 + start : 0; for (int i = 0; i < 1000; i++) e.q.push_back(i % 251); size_t was = 0; long since = 0;
      while (e.n < e.q.size()) { o.round(e); rounds++; if (e.n != was) { was = e.n; since = 0; } else if (++since > longest) { longest = since; if (since > 5000) { stuck = true; break; } } }
      size_t i = 0; total += 1000; for (size_t k = 0; k < o.in.size(); k++) { if (i && o.in[k] == (i - 1) % 251) { twice++; continue; } int d = 0; while (d < 9 && o.in[k] != (i + d) % 251) d++; if (d == 9) { lost++; continue; } lost += d; i += d + 1; } if (i < 1000) lost += 1000 - i; }
    printf("noise %4.1f %%  start %d  %s  lost %ld  twice %ld  of %ld, %.2f rounds a byte, longest wait %ld rounds\n", p * 100, start, stuck ? "STUCK" : "ok   ", lost, twice, total, (double)rounds / total, longest);
    if (stuck || (p == 0 && (lost || twice)) || (p <= .005 && lost + twice > total / 500)) bad++;
  }
  puts(bad ? "FAIL" : "ALL GOOD"); return bad;
}
