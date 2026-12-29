// PC test of the sound packing: writes packets and what is in them, test/pack_test.js unpacks them with the page's own code and compares.
// clang++ -O2 -std=c++17 pack_test.cpp -o pack_test && pack_test pack.dat [some.wav: 16 bit stereo] && node pack_test.js pack.dat
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../firmware/audio_tap/pack.h"
int main(int n, char** a) {
  if (n < 2) return 2;
  FILE* f = fopen(a[1], "wb"); srand(3); std::vector<int16_t> wav; if (n > 2) if (FILE* w = fopen(a[2], "rb")) { fseek(w, 44, SEEK_SET); int16_t v; while (fread(&v, 2, 1, w) == 1) wav.push_back(v); fclose(w); }
  const char* N[] = {"silence", "quiet noise", "mono drum on A", "loud chord", "full noise", "square, full scale", "single clicks", "the wav on A"}; int bad = 0;
  for (int kind = 0; kind < (wav.empty() ? 7 : 8); kind++) { size_t raw = 0, got = 0; int no = 0, count = kind == 7 ? wav.size() / 360 : 300; double env = 0;
    for (int k = 0; k < count; k++) { int16_t s[720] = {}; for (int i = 0; i < 180; i++) { double t = (k * 180 + i) / 44100.; if ((k * 180 + i) % 22050 == 0) env = 1; env *= .9997; auto r = [] { return rand() / (double)RAND_MAX * 2 - 1; };
        for (int c = 0; c < 4; c++) { double v = kind == 1 ? 3 * r() : kind == 2 ? (c < 2 ? env * 24000 * sin(377 * t) : 0) : kind == 3 ? 7000 * (sin(1382 * t) + sin((1741 + c) * t) + sin(2071 * t + c)) : kind == 4 ? 32767 * r() : kind == 5 ? ((k * 180 + i) / 50 & 1 ? 32767 : -32768) * (c & 1 ? -1. : 1.) : kind == 6 ? (rand() % 400 ? 0 : 32767 * r()) : 0;
          s[i * 4 + c] = kind == 7 ? (c < 2 ? wav[(k * 180 + i) * 2 + c] : 0) : v > 32767 ? 32767 : v < -32768 ? -32768 : (int)v; } }
      for (int m = 1; m < 4; m++) { uint8_t out[1441]; int b = Pack::packet(s, 180, m, out, 1440); if (m == 3) { raw += 1440; got += b ? b : 1440; no += !b; } if (!b) continue; uint16_t h[2] = {(uint16_t)m, (uint16_t)b}; fwrite(h, 2, 2, f); fwrite(out, 1, b, f); fwrite(s, 2, 720, f); } }
    printf("%-20s %5.1f %% of the plain size, %d of %d sent plain\n", N[kind], 100. * got / raw, no, count); }
  fclose(f); return bad;
}
