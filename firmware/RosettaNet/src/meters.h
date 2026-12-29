// The two boards find each other: the audio board calls out "S8HI" every 2 s, the screen board answers "S8SU" to it and gets the peaks 25 times a second for the next 6 s.
// UDP port 8810 on both. Peaks: "S8ME" + A left, A right, B left, B right, 0-127 (127 = full).
#pragma once
#ifndef METERS_TEST                                  // the PC test brings its own
#include <WiFi.h>
#include <WiFiUdp.h>
#endif
struct Meters {
  WiFiUDP u; bool open = false; IPAddress other; uint32_t heard = 0, said = 0; uint8_t level[4] = {}; bool news = false;
  bool there(uint32_t now) const { return heard && now - heard < 6000; }
  bool up(bool wifi) { if (!wifi) { if (open) { u.stop(); open = false; } } else if (!open) open = u.begin(8810); return open; }
  void say(IPAddress to, const char* what, const uint8_t* p = nullptr, int n = 0) { u.beginPacket(to, 8810); u.write((const uint8_t*)what, 4); if (n) u.write(p, n); u.endPacket(); }
  void screenSide(bool wifi, uint32_t now) {
    if (!up(wifi)) return;
    for (int n, k = 0; k < 8 && (n = u.parsePacket()) > 0; k++) { char b[16]; n = u.read(b, sizeof b);
      if (n == 4 && !memcmp(b, "S8HI", 4)) { other = u.remoteIP(); heard = now ? now : 1; say(other, "S8SU"); }
      else if (n == 8 && !memcmp(b, "S8ME", 4) && u.remoteIP() == other) { heard = now ? now : 1; if (memcmp(level, b + 4, 4)) { memcpy(level, b + 4, 4); news = true; } } }
    if (!there(now)) { if (level[0] | level[1] | level[2] | level[3]) { memset(level, 0, 4); news = true; } }
  }
  void audioSide(bool wifi, uint32_t now, volatile int32_t* peak) {      // peak: 20-bit, taken and set back
    if (!up(wifi)) return;
    for (int n, k = 0; k < 8 && (n = u.parsePacket()) > 0; k++) { char b[16]; n = u.read(b, sizeof b); if (n == 4 && !memcmp(b, "S8SU", 4)) { other = u.remoteIP(); heard = now ? now : 1; } }
    static uint32_t hi = 0; if (now - hi >= 2000) { hi = now; say(WiFi.broadcastIP(), "S8HI"); }
    if (now - said >= 40) { said = now; for (int i = 0; i < 4; i++) { int v = peak[i] >> 12; peak[i] = 0; level[i] = v > 127 ? 127 : v; } if (there(now)) say(other, "S8ME", level, 4); }
  }
};
