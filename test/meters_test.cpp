// Do the two boards keep seeing each other? A PC test of RosettaNet/src/meters.h with a small stand-in for the network, several rounds in every ms.
// clang++ -std=c++17 -O1 meters_test.cpp -o meters_test && meters_test
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#define METERS_TEST
struct IPAddress { uint32_t v = 0; bool operator==(const IPAddress& o) const { return v == o.v; } };
struct Air { IPAddress from, to; std::string b; }; static std::deque<Air> air[3]; static uint32_t lossy = 0, sentAll = 0;
struct WiFiUDP {
  int me = 0; Air in; IPAddress to; std::string o;
  bool begin(int) { return true; } void stop() {} IPAddress remoteIP() { return in.from; }
  int parsePacket() { if (air[me].empty()) return 0; in = air[me].front(); air[me].pop_front(); return (int)in.b.size(); }
  int read(char* p, int n) { int k = (int)in.b.size() < n ? (int)in.b.size() : n; memcpy(p, in.b.data(), k); return k; }
  void beginPacket(IPAddress t, int) { to = t; o.clear(); } void write(const uint8_t* p, int n) { o.append((const char*)p, n); }
  void endPacket() { sentAll++; if (lossy && sentAll % lossy == 0) return; for (int i = 1; i < 3; i++) if (i != me && (to.v == 255 || to.v == (uint32_t)i)) air[i].push_back({{(uint32_t)me}, to, o}); }
};
struct { IPAddress broadcastIP() { return {255}; } } WiFi;
#include "../firmware/RosettaNet/src/meters.h"
#include "../firmware/RosettaNet/src/owed.h"
int main() {
  int bad = 0;
  for (uint32_t loss : {0u, 4u}) for (uint32_t t0 : {0u, 1000u, 0xFFFFF000u}) {
    Meters scr, aud; scr.u.me = 1; aud.u.me = 2; lossy = loss; air[1].clear(); air[2].clear(); volatile int32_t peak[4] = {1 << 18, 0, 0, 0}; int flips = 0, away = 0; bool was = false;
    for (uint32_t k = 0; k < 20000; k++) for (int r = 0; r < 3; r++) {
      uint32_t now = t0 + k; aud.audioSide(true, now, peak); scr.screenSide(true, now); bool is = scr.there(now); if (is != was) { flips++; was = is; } if (k > 9000 && !is) away++; }
    for (uint32_t k = 20000; k < 27000; k++) scr.screenSide(true, t0 + k);                // the audio board is switched off
    bool gone = !scr.there(t0 + 27000); bool good = flips == 1 && !away && gone; bad += !good;
    printf("%s  1 packet in %u lost, clock from %08X: seen and lost %d times (should be 1), away %d, noticed when it left: %s\n", good ? "ok  " : "FAIL", loss, t0, flips, away, gone ? "yes" : "no");
  }
  { Owed<std::string> o; for (const char* s : {"audio 1", "cut done", "sp 1", "audio ", "audio 2", "cut failed"}) o.add(s);          // text for a phone that is behind
    bool good = o.n == 3 && o.line[0] == "sp 1" && o.line[1] == "audio 2" && o.line[2] == "cut failed"; o.drop(0); good &= o.n == 2 && o.line[0] == "audio 2" && o.line[1] == "cut failed";
    for (int i = 0; i < 40; i++) o.add("k" + std::to_string(i) + " x"); good &= o.n == 8 && o.line[7] == "k39 x" && o.line[0] == "k32 x"; o.clear(); good &= !o.n; bad += !good;
    printf("%s  text for a phone that is behind: in order, the newest of each kind, never more than 8\n", good ? "ok  " : "FAIL"); }
  puts(bad ? "FAIL" : "ALL GOOD"); return bad != 0;
}
