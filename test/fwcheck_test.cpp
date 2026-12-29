// PC test of the update check with the real built files: fwcheck_test sp808_panel.ino.bin audio_tap.ino.bin sp808_panel.ino.merged.bin sp808_panel.ino.bootloader.bin
#include <cstdio>
#include <vector>
#include "../firmware/RosettaNet/src/fwcheck.h"
static std::vector<uint8_t> rd(const char* f) { std::vector<uint8_t> v; if (FILE* h = fopen(f, "rb")) { uint8_t b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, h)) > 0) v.insert(v.end(), b, b + n); fclose(h); } return v; }
static bool takes(const char* mark, const std::vector<uint8_t>& v, size_t step) {
  if (!FwCheck::isApp(v.data(), v.size() < step ? v.size() : step)) return false;
  FwCheck c(mark); for (size_t i = 0; i < v.size(); i += step) c.feed(&v[i], v.size() - i < step ? v.size() - i : step); return c.found;
}
int main(int n, char** a) {
  if (n < 5) return 2;
  const char *P = "<<sp808_panel>>", *A = "<<audio_tap>>"; auto p = rd(a[1]), t = rd(a[2]), m = rd(a[3]), b = rd(a[4]); int bad = 0;
  if (p.empty() || t.empty() || m.empty() || b.empty()) { puts("a file is missing"); return 2; }
  auto is = [&](const char* what, bool got, bool want) { printf("%-44s %s\n", what, got == want ? "ok" : "WRONG"); bad += got != want; };
  for (size_t s : {1436, 1000, 37}) { is("screen program on the screen ESP", takes(P, p, s), true); is("audio program on the audio ESP", takes(A, t, s), true);
    is("audio program on the screen ESP", takes(P, t, s), false); is("screen program on the audio ESP", takes(A, p, s), false); }
  is("full 16 MB dump", takes(P, m, 1436), false); is("bootloader", takes(P, b, 1436), false);
  FwCheck c("<<ab>>"); c.feed((const uint8_t*)"x<<<a", 5); c.feed((const uint8_t*)"b>>", 3); is("name after an extra <, split in two", c.found, true);
  puts(bad ? "FAILED" : "ALL GOOD"); return bad != 0;
}
