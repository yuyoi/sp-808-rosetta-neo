// osupdate.h for test/osupdate_test.py. Lines in: "S <8 bytes hex> t" = a snapshot, "N idle t" = anything to send? -> the frame in hex or "-", "Q" = stop, "T" -> step why at resent text
#include <cstdio>
#include <cstring>
#include <vector>
#include "../firmware/sp808_panel/osupdate.h"
int main(int c, char** v) {
  std::vector<uint8_t> f; FILE* h = fopen(v[1], "rb"); for (int b; (b = fgetc(h)) >= 0;) f.push_back(b); fclose(h); static OsUpdate u; bool ok = u.open(f.data(), f.size()); printf("%d %d\n", ok, u.n); fflush(stdout); if (!ok) return 0;
  std::vector<uint8_t> x = f; x[u.from[2]] = 1; static OsUpdate w; printf("%d %d %d\n", w.open(x.data(), x.size()), w.open(f.data(), f.size() - 1), w.open(f.data(), 20)); fflush(stdout);
  char l[200]; while (fgets(l, 200, stdin)) { unsigned a[8], t; int i;
    if (l[0] == 'S') { uint8_t s[8]; sscanf(l + 2, "%2x%2x%2x%2x%2x%2x%2x%2x %u", a, a + 1, a + 2, a + 3, a + 4, a + 5, a + 6, a + 7, &t); for (i = 0; i < 8; i++) s[i] = a[i]; u.heard(s, t); continue; }
    if (l[0] == 'Q') { u.stop(); continue; }
    if (l[0] == 'G') { sscanf(l + 2, "%u", &t); u.start(t); continue; }
    if (l[0] == 'N') { sscanf(l + 2, "%d %u", &i, &t); const uint8_t* p; size_t n; if (u.next(t, i, p, n)) { for (size_t k = 0; k < n; k++) printf("%02X", p[k]); puts(""); } else puts("-"); }
    if (l[0] == 'T') printf("%d %d %d %d %08X %u %s\n", u.step, u.why, u.at, u.resent, u.whole ? (unsigned)u.crc : 0, (unsigned)u.made, u.text());
    fflush(stdout); }
}
