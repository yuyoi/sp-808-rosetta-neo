// SP-808ExC NEO: the colour touch screen for the Roland SP-808 / SP-808EX. An ESP32-S3 on the 50-pin option plug gets the same picture as the old LCD
// (which stays connected: the SP-808 waits for it at power-on), draws it in colour, and presses buttons back over the same wires.
// Screen: 3.0", 400 x 240 (R61509V), with touch. Phones: http://sp808-screen.local
// BOOT button: next theme. Held for 1 s: wire test. USB serial: "F" + 782 bytes = show this picture (bench test without the SP-808), "T" theme, "R" turn / mirror the picture, "W" wire test, "?" numbers, "home<TAB>name<TAB>password" house Wi-Fi (then updates: http://sp808-screen.local).
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "screen.h"
#include "draw.h"
#include "tap.h"
#include "touch.h"
#include "page.h"
#include "mixer.h"
#include "status.h"
#include "osupdate.h"
#include <meters.h>
#include <phones.h>
#include <Preferences.h>
#include <RosettaNet.h>
#include <WiFiUdp.h>

struct Canvas : LGFX_Sprite {                         // only the memory and the letters
  uint16_t* pixels() { return (uint16_t*)getBuffer(); }
  void small(const char* s, int x, int y) { setFont(&fonts::Font0); drawString(s, x, y); setFont(&fonts::Font2); }
  void label(const char* s, int x, int y, int w) {    // in the middle, smaller when it does not fit
    setTextDatum(textdatum_t::middle_center); setFont(&fonts::FreeSansBold9pt7b); int n = textWidth(s); if (n > w) { setTextSize(.8f); n = textWidth(s); } if (n > w) setTextSize(.8f * w / n);
    drawString(s, x, y); setTextSize(1); setTextDatum(textdatum_t::top_left); setFont(&fonts::Font2);
  }
  void big(const char* s, int x, int y) { setTextDatum(textdatum_t::middle_center); setFont(&fonts::FreeSansBold18pt7b); drawString(s, x, y); setTextDatum(textdatum_t::top_left); setFont(&fonts::Font2); }
};
#include "ui.h"
// `in` is written by its own task as the bytes arrive, `fr` is the copy that gets drawn: a slow page or a missing screen can not lose picture bytes any more
static Screen tft; static Canvas cv; static Frame in, fr; static Draw<Canvas> pic(cv, fr); static Preferences pref; static SemaphoreHandle_t inLock; static volatile uint32_t lastByte = 0;
static uint32_t fed = 0, drawn = 1; static bool test = false, glass = false; static uint8_t theme = 0, sp = 0; static Phones ws(81); static Mixer mixer; static Meters meters; static Status stIn, st;      // glass: a screen answers. sp: 0 = no SP-808, 1 = there, 2 = its OS takes no buttons

static void showPart(int x, int y, int w, int h) {
  drawn++; if (!glass || w <= 0) return;
  x = max(x, 0); y = max(y, 0); tft.push((const uint8_t*)cv.getBuffer(), x, y, min(w, W - x), min(h, H - y));
}
static void show(int y, int h) { showPart(0, y, W, h); }
static void letters() { cv.setTextSize(1); cv.setFont(&fonts::Font2); cv.setTextDatum(textdatum_t::top_left); }
static void redraw() { pic.use(THEMES[theme]); ui::dirty = true; }
// the last 256 snapshots of the SP-808's main program, for /diag
static struct Snap { uint32_t t; uint8_t b[8]; } snaps[256]; static volatile uint32_t snapped = 0;
static OsUpdate osu;                                 // a new OS for the SP-808 itself, over Wi-Fi
static void feeder(void*) {                          // core 0, above loop()
  bool data, gap; uint8_t d;
  for (;;) {
    if (tap::tail != tap::head) { xSemaphoreTake(inLock, portMAX_DELAY); while (tap::next(data, d, gap)) { if (gap) { in.gap(); stIn.gap(); } in.write(data, d); stIn.write(data, d); stIn.tick(millis()); if (stIn.snapRow == 8) { stIn.snapRow = 0; Snap& s = snaps[snapped & 255]; s.t = millis(); memcpy(s.b, stIn.snap, 8); snapped = snapped + 1; } } lastByte = millis() | 1; xSemaphoreGive(inLock); }
    vTaskDelay(2);
  }
}
static bool fetchFrame() {                           // the newest picture into fr. true = something changed
  xSemaphoreTake(inLock, portMAX_DELAY); bool news = in.dirty();
  if (news) { memcpy(fr.cell, in.cell, sizeof fr.cell); if (in.lo < fr.lo) fr.lo = in.lo; if (in.hi > fr.hi) fr.hi = in.hi; in.clean(); }
  xSemaphoreGive(inLock); return news;
}
static void drawTest() {                             // each line must have been both high and low
  cv.fillScreen(0); cv.setFont(&fonts::Font0); cv.setTextSize(2); cv.setTextColor(0xFFFF); cv.drawString("WIRE TEST", 8, 6);
  uint32_t o = tap::ones, z = tap::zeros;
  for (int i = 0; i < 11; i++) {
    bool hi = o >> TAP[i].gpio & 1, lo = z >> TAP[i].gpio & 1; bool need = i < 6 || i == 9;     // DB6, DB7 may rest, WR and CS are low in every sample
    uint16_t c = hi && lo ? 0x07E0 : i == 8 ? (tap::writes ? 0x07E0 : 0xF800) : i == 10 ? (lo && !hi ? 0x07E0 : 0xF800) : need ? 0xF800 : 0xFFE0;
    cv.setTextColor(c); cv.drawString(TAP[i].name, 8 + (i % 6) * 64, 34 + (i / 6) * 24);
  }
  cv.setTextSize(1); cv.setTextColor(0xFFFF);
  cv.drawString(String("writes ") + tap::writes + "  pictures " + in.frames + "  lost " + tap::lost + "  other chip " + tap::foreign, 8, 96);
  cv.drawString(String("shortest pulse: ") + (tap::shortest == 0xFFFFFFFF ? String("-") : String(tap::shortest * 1000 / ESP.getCpuFreqMHz())) + " ns (150 or more is good)", 8, 112);
  cv.drawString("green = moves, yellow = has not moved yet, red = no contact", 8, 126); show(0, H);
}
static void crown(int x, int y, int k) {             // 15 x 9 blocks of k dots, in the theme's colours
  static const char* C[9] = {"o......o......o", "#.....###.....#", "##....###....##", "###..#####..###", "###############", "###############", "###############", "...............", "###############"};
  for (int r = 0; r < 9; r++) for (int c = 0; c < 15; c++) if (C[r][c] != '.') cv.fillRect(x + c * k, y + r * k, k, k, c16(C[r][c] == 'o' ? pic.t->num : pic.ink[c * (DW - 1) / 14]));
}
static void drawWait() {
  const Theme& t = *pic.t; cv.fillScreen(c16(t.back)); crown(155, 34, 6); cv.setTextColor(c16(t.ink[0])); cv.big("SP-808ExC NEO", 200, 124);
  cv.setTextColor(c16(t.label)); cv.label("waiting for the SP-808", 200, 158, 380); for (int i = 0; i < 3; i++) cv.fillRect(176 + i * 18, 214, 12, 6, c16(0xFF0000 >> i * 8)); show(0, H);      // red, green, blue: are the colours right?
}
static void drawUpdate(int kb) {                     // called from the web page's upload, kb = -1: failed, go on
  static int shown = -1; tap::hold = kb >= 0;
  if (kb < 0) { shown = -1; redraw(); return; }
  if (kb && kb - shown < 32) return;
  shown = kb; cv.fillScreen(c16(0x07030F)); cv.setFont(&fonts::Font0); cv.setTextSize(3); cv.setTextColor(c16(0xC79BFF)); cv.drawString("UPDATING", 8, 30);
  cv.setTextSize(2); cv.setTextColor(c16(0x5CFF9A)); cv.drawString(String(kb) + " KB, leave the power on", 8, 76); show(0, H);
}
static void setTheme(int n) { theme = n % NTHEMES; pref.putUChar("theme", theme); redraw(); ws.tell("theme " + String(theme)); }
static void nextTheme() { setTheme(theme + 1); }
static void numbers() {
  Serial.printf("writes %u pictures %u lost %u other %u shortest %u theme %s heap %u\n", (unsigned)tap::writes, (unsigned)in.frames, (unsigned)tap::lost,
    (unsigned)tap::foreign, (unsigned)tap::shortest, THEMES[theme].name, (unsigned)ESP.getFreeHeap());
}
// the settings are read back: a screen that did not take them stays white
static int revived = 0;
// the longest one round of loop() ever took, and which part of it
static uint32_t jams = 0, worst[6] = {}; static const char* const PART[6] = {"web", "phones", "keys", "find screen", "picture out", "draw"};
struct Clock { int i; uint32_t t = micros(); Clock(int k) : i(k) {} ~Clock() { uint32_t d = (micros() - t) / 1000; if (d > worst[i]) worst[i] = d; } };
static bool screenOk() { return tft.bus.read(0x400) == 0x6200 && tft.bus.read(0x007) == 0x0100 && tft.bus.read(0x100) == 0x0330; }
static bool startScreen(int tries = 5) { glass = false; for (int i = 0; i < tries && !glass; i++) { tft.bus.begin(); tft.init(); glass = screenOk(); } return glass; }
// is the screen still set up, and did the pixels arrive? Reads both back without changing the picture
static void check() {
  auto& b = tft.bus; bool vup = !(tft.way & 1), hup = (tft.way & 1) != (tft.way >> 1 & 1); Serial.printf("up %u s, revived %d, restart reason %d, pace %d, chip %04X", (unsigned)(millis() / 1000), revived, (int)esp_reset_reason(), b.pace, b.read(0));
  for (int r : {0x400, 0x001, 0x003, 0x007, 0x010, 0x100, 0x101, 0x102, 0x103, 0x280}) Serial.printf("  %03X=%04X", r, b.read(r));
  const uint8_t* c = (const uint8_t*)cv.getBuffer(); int bad = 0; tft.reg(0x210, 0); tft.reg(0x211, 239); tft.reg(0x212, 0); tft.reg(0x213, 399); Serial.print("\npixels wanted/read:");
  for (int i = 0; i < 400; i++) { int x = esp_random() % W, y = esp_random() % H; tft.reg(0x200, hup ? y : H - 1 - y); tft.reg(0x201, vup ? x : W - 1 - x); uint16_t g = b.read(0x202, 1), w = c[(y * W + x) * 2] << 8 | c[(y * W + x) * 2 + 1];
    if (g != w) bad++; if (i < 8) Serial.printf(" %04X/%04X", w, g); }
  Serial.printf("  wrong %d of 400\n", bad);
}
// how fast and how hard can the cable be driven? Writes numbers to two picture-window registers, reads them back slowly and counts the wrong ones
static void pace() {
  auto& b = tft.bus; int was = b.pace, wp = b.push; bool ws = b.step;
  for (bool st : {false, true}) for (int d = 0; d < 4; d++) {
    b.step = st; b.push = d; Serial.printf("step %d push %d wrong of 200:", st, d);
    for (int n : {0, 1, 2, 4, 8, 20}) {
      b.pace = n; b.begin(); for (int i = 0; i < 4; i++) tft.reg(0, 0); int bad = 0;
      for (int i = 0; i < 100; i++) { uint16_t v = esp_random() & 0x1FF, w = esp_random() & 0xFF; tft.reg(0x213, v); tft.reg(0x211, w); bad += b.read(0x213) != v; bad += b.read(0x211) != w; }
      Serial.printf("  pace %d: %d", n, bad);
    }
    Serial.println();
  }
  b.pace = was; b.push = wp; b.step = ws; b.begin(); tft.init(); Serial.printf("chip %04X", b.read(0)); for (int r : {0x400, 0x008, 0x010, 0x100, 0x102, 0x103, 0x007}) Serial.printf("  %03X=%04X", r, b.read(r));
  redraw(); Serial.println("\ndone");
}
static void serial() {
  if (!Serial.available()) return;
  switch (Serial.read()) {
    case 'F': { uint8_t b[Frame::ROWS * Frame::COLS]; if (Serial.readBytes(b, sizeof b) != sizeof b) { Serial.println("short"); break; }
      xSemaphoreTake(inLock, portMAX_DELAY); for (int r = 0; r < Frame::ROWS; r++) { in.write(false, 0x20); in.write(false, 0x80 | r); for (int c = 0; c < Frame::COLS; c++) in.write(true, b[r * Frame::COLS + c]); } xSemaphoreGive(inLock);
      fed = millis() | 1; Serial.println("ok"); break; }
    case 'T': nextTheme(); numbers(); break;
    case 'R': tft.way = (tft.way + 1) & 3; pref.putUChar("way", tft.way); touch::load(tft.way); if (fed) redraw(); else drawWait(); break;
    case 'W': test = !test; redraw(); break;
    case '?': numbers(); break;
    case 'P': pace(); break;
    case 'D': check(); break;
    case 'V': { int v = Serial.parseInt(); tft.bus.pace = v % 100; tft.bus.push = v / 100; startScreen(); if (fed) redraw(); else drawWait(); check(); break; }
    case 'h': rnet::line("h" + Serial.readStringUntil('\n')); break;
  }
}
// http://sp808-screen.local/status: the same as the wire test, readable while the board sits in the SP-808. /status?clear=1 starts the count again.
// /frame: the picture as it came in, 34 rows of 23 bytes. Read only
static void webPages() {
  rnet::http.on("/status", HTTP_GET, [] {
    uint32_t o = tap::ones, z = tap::zeros; String t = String("up ") + millis() / 1000 + " s, restart reason " + (int)esp_reset_reason() + ", screen " + (screenOk() ? "ok" : "not found") + ", looked for it " + revived + " times, free memory " + ESP.getFreeHeap() + ", least so far " + ESP.getMinFreeHeap() + ", Wi-Fi " + WiFi.RSSI() + " dBm, audio board " + (meters.there(millis()) ? meters.other.toString() : String("not heard")) + "\n";
    t += String("writes ") + tap::writes + "  for the screen " + (tap::writes - tap::foreign) + "  other chips " + tap::foreign + "  pictures " + in.frames + "  lost " + tap::lost + "  shortest pulse " + (tap::shortest == 0xFFFFFFFF ? String("-") : String(tap::shortest * 1000 / ESP.getCpuFreqMHz())) + " ns  read after " + tap::took * 1000 / ESP.getCpuFreqMHz() + " ns at most, too late " + tap::late + "\nlines " + in.lines + "  with a wrong number of bytes " + in.odd + "\n";
    t += String("questions ") + tap::asked + "  answers read " + tap::answered + "  MIDI bytes taken " + tap::taken + "  waiting " + (tap::outHead - tap::outTail) + "  jams " + jams + "  RD now " + digitalRead(PIN_RD) + "\n";
    t += String("live values ") + (ui::live ? "yes: screen " + String(st.v[S_SCREEN], HEX) + " page " + st.v[S_PAGE] + " tempo " + (st.v[S_TEMPO] << 8 | st.v[S_TEMPO + 1]) / 100.f + " bank " + (st.v[S_BANK] + 1) + " faders " + st.v[S_FADER] + " " + st.v[S_FADER + 1] + " " + st.v[S_FADER + 2] + " " + st.v[S_FADER + 3] + " pads " + String(st.pads(), HEX) + "\nlooper: state " + st.v[S_STATE] + " loops " + st.v[S_LOOPS] + " muted " + String(st.v[S_MUTE], HEX) + " length " + (st.v[S_LEN] << 8 | st.v[S_LEN + 1]) + " ms, " + (st.loop.ok ? "now at " + String(st.loop.now(millis())) + " ms" : String("clock off")) : String("no: this OS does not send them")) + "\n"; t += "longest wait, ms:"; for (int i = 0; i < 6; i++) t += String("  ") + PART[i] + " " + worst[i]; t += "\n";
    for (auto& p : TAP) { bool hi = o >> p.gpio & 1, lo = z >> p.gpio & 1; t += String(p.name) + (hi && lo ? " moves" : hi ? " always high" : lo ? " always low" : " no writes yet") + ", now " + digitalRead(p.gpio) + "\n"; }
    if (rnet::http.hasArg("mid")) tap::mid = constrain(rnet::http.arg("mid").toInt(), 0, 200);      // try another moment for the reading
    if (rnet::http.hasArg("clear")) { tap::took = 0; tap::ones = 0; tap::zeros = 0; tap::writes = 0; tap::foreign = 0; tap::lost = 0; tap::late = 0; tap::shortest = 0xFFFFFFFF; in.frames = in.lines = in.odd = 0; memset(worst, 0, sizeof worst); }
    rnet::http.send(200, "text/plain", t);
  });
  // MIDI into the SP-808, as if it came in at its MIDI plug: POST /midi?hex=9F1020 (a web page elsewhere can not send the header)
  rnet::http.on("/midi", HTTP_POST, [] {
    String h = rnet::http.arg("hex"); int n = h.length() / 2; bool ok = sp == 1 && !tap::reserved && rnet::http.header("X-Rosetta") == "1" && n && !(h.length() & 1) && (int)tap::room() >= n;
    for (unsigned i = 0; ok && i < h.length(); i++) ok = isxdigit((unsigned char)h[i]);
    for (int i = 0; ok && i < n; i++) tap::send(strtol(h.substring(i * 2, i * 2 + 2).c_str(), nullptr, 16));
    rnet::http.send(ok ? 200 : 400, "text/plain", ok ? "ok" : "not sent");
  });
  for (const char* p : {"/", "/live"}) rnet::http.on(p, HTTP_GET, [] { rnet::http.send_P(200, "text/html", PAGE); });
  rnet::http.on("/setup", HTTP_GET, [] {              // the colours and the shortcuts, for the page
    auto hex = [](uint32_t c) { char b[12]; snprintf(b, sizeof b, "\"#%06X\"", (unsigned)c); return String(b); }; String t = "{\"audio\":\"" + (meters.there(millis()) ? meters.other.toString() : String()) + "\",\"theme\":" + String(theme) + ",\"themes\":[";
    for (int i = 0; i < NTHEMES; i++) { const Theme& h = THEMES[i]; t += String(i ? "," : "") + "{\"name\":\"" + h.name + "\",\"back\":" + hex(h.back) + ",\"off\":" + hex(h.off) + ",\"label\":" + hex(h.label) + ",\"num\":" + hex(h.num) + ",\"key\":" + hex(h.key) + ",\"hot\":" + hex(h.hot) + ",\"hotInk\":" + hex(h.hotInk) + ",\"ink\":[";
      for (int k = 0; k < h.n; k++) t += (k ? "," : "") + hex(h.ink[k]); t += "],\"tag\":["; for (int k = 0; k < 3; k++) t += (k ? "," : "") + hex(h.tag[k]); t += "]}"; }
    t += "],\"sheets\":["; for (int i = 0; i < NSHEET; i++) t += String(i ? "," : "") + "\"" + SHEETS[i] + "\"";
    t += "],\"cuts\":["; for (int i = 0; i < NSHORT; i++) t += String(i ? "," : "") + "[\"" + SHORTCUTS[i].name + "\",\"" + SHORTCUTS[i].what + "\"," + SHORTCUTS[i].sheet + "]"; rnet::http.send(200, "application/json", t + "]}");
  });
  rnet::http.on("/screen", HTTP_GET, [] {             // the picture on the touch screen as it is, also when none is plugged in: 400 x 240, two bytes a dot
    if (rnet::http.arg("seen") == String(drawn)) { rnet::http.send(204); return; }
    rnet::http.sendHeader("X-Seen", String(drawn)); rnet::http.setContentLength(W * H * 2); rnet::http.send(200, "application/octet-stream", ""); rnet::http.client().write((const uint8_t*)cv.getBuffer(), W * H * 2);
  });
  // /diag?from=n: snapshots n and later: number, time in ms, 8 bytes. How to read them: snap in os_patch.py
  rnet::http.on("/diag", HTTP_GET, [] {
    uint32_t end = snapped, n = strtoul(rnet::http.arg("from").c_str(), nullptr, 10); if (n > end || end - n > 250) n = end > 250 ? end - 250 : 0; String t; t.reserve((end - n) * 34 + 8);
    for (; n < end; n++) { const Snap& s = snaps[n & 255]; char h[48]; snprintf(h, sizeof h, "%u %u %02X%02X%02X%02X%02X%02X%02X%02X\n", (unsigned)n, (unsigned)s.t, s.b[0], s.b[1], s.b[2], s.b[3], s.b[4], s.b[5], s.b[6], s.b[7]); t += h; }
    rnet::http.send(200, "text/plain", t);
  });
  // /os: a .wup file (tools/wu_pack.py) for the SP-808 itself. GET = how far it is, POST with the file = start, POST /os/stop = stop. YES is pressed on the unit
  static uint8_t* wup = nullptr; static size_t have = 0; static bool fits = false, mine = false; static rnet::lock::Sum sum; constexpr size_t MOST = 64 * 1024;
  rnet::http.on("/os", HTTP_GET, [] {
    char h[200]; snprintf(h, sizeof h, "%s\nstep %d why %d block %d of %d again %d unit %02X/%02X next %u base %08X made %u\n", osu.text(), osu.step, osu.why, osu.step >= OsUpdate::SEND ? min(osu.at, osu.blocks()) : 0, max(osu.blocks(), 0), osu.resent, osu.st, osu.err, osu.want, osu.whole ? (unsigned)osu.crc : 0u, (unsigned)osu.made);
    rnet::http.send(200, "text/plain", h);
  });
  rnet::http.on("/os", HTTP_POST, [] {
    bool ok = fits && mine && have && sp == 1 && !osu.busy() && osu.open(wup, have); fits = false; if (ok) { ui::keys.all(); osu.start(millis()); tap::reserved = true; }
    rnet::http.send(ok ? 200 : 400, "text/plain", ok ? "Sending. Press YES on the SP-808." : have && !mine ? "Not started: this ESP is locked, and the file is not signed with its owner's key." : "Not started: no update file, or the SP-808 is off.");
  }, [] {
    HTTPUpload& u = rnet::http.upload();
    if (u.status == UPLOAD_FILE_START) { fits = !osu.busy() && rnet::http.header("X-Rosetta") == "1"; if (fits) { have = 0; mine = false; sum.start(); free(wup); wup = nullptr; } }
    else if (u.status == UPLOAD_FILE_WRITE && fits) {
      if (have + u.currentSize > MOST) { fits = false; return; }
      if (have % 8192 + u.currentSize > 8192 || !wup) { uint8_t* p = (uint8_t*)realloc(wup, (have + u.currentSize + 8191) / 8192 * 8192); if (!p) { fits = false; return; } wup = p; }
      memcpy(wup + have, u.buf, u.currentSize); have += u.currentSize; sum.feed(u.buf, u.currentSize);
    } else if (u.status == UPLOAD_FILE_END && fits) mine = sum.good(rnet::http.header("X-Sign"));
    else if (u.status == UPLOAD_FILE_ABORTED) fits = false;
  });
  rnet::http.on("/os/stop", HTTP_POST, [] {
    bool ok = rnet::http.header("X-Rosetta") == "1" && osu.busy() && osu.step < OsUpdate::WRITE; if (ok) { osu.stop(); tap::flush = true; } rnet::http.send(ok ? 200 : 400, "text/plain", ok ? "Stopped." : "Nothing to stop.");
  });
  rnet::http.on("/frame", HTTP_GET, [] {
    String t; t.reserve(1700); char h[4];
    for (int r = 0; r < Frame::ROWS; r++) { for (int c = 0; c < Frame::COLS; c++) { snprintf(h, sizeof h, "%02X", fr.cell[r][c]); t += h; } t += "\n"; }
    rnet::http.send(200, "text/plain", t);
  });
}
// raw MIDI bytes over UDP, port 8809: the quick way, for a program on the PC
static void udpMidi() {
  static WiFiUDP u; static bool open = false; if (!rnet::up) { if (open) { u.stop(); open = false; } return; }
  if (!open) open = u.begin(8809);
  for (int n; open && (n = u.parsePacket()) > 0;) { uint8_t b[128]; n = u.read(b, sizeof b); if (n > 0 && sp == 1 && (int)tap::room() >= n) for (int i = 0; i < n; i++) tap::send(b[i]); }
}
// ---- phones
static uint32_t noteOn[WEBSOCKETS_SERVER_CLIENT_MAX][16][4];
static void notesOff(int id) {
  for (int c = 0; c < 16; c++) for (int n = 0; n < 128; n++) if (noteOn[id][c][n >> 5] >> (n & 31) & 1) { if (sp == 1 && tap::room() >= 3) { tap::send(0x80 | c); tap::send(n); tap::send(0); } }
  memset(noteOn[id], 0, sizeof noteOn[id]);
}
static void sendFrame(int id) { static uint8_t b[Frame::ROWS * Frame::COLS]; memcpy(b, fr.cell, sizeof b); if (id < 0) ws.screen(b, sizeof b); else ws.sendBIN(id, b, sizeof b); }
static void sendMix(int id) { uint8_t b[21]; b[0] = 6; memcpy(b + 1, mixer.v, 20); if (id < 0) ws.screen(b, sizeof b, false); else ws.sendBIN(id, b, sizeof b); }
// 7, then the values. Instead of the raw position: 1 = the clock runs, and where the loops are now, 0-65535
static void sendLive(int id) { uint8_t b[1 + S_COUNT]; b[0] = 7; memcpy(b + 1, st.v, S_COUNT); uint16_t p = st.loop.part(millis()); b[1 + S_CLOCK] = st.loop.ok; b[1 + S_POS] = p >> 8; b[2 + S_POS] = p; b[3 + S_POS] = 0; if (id < 0) ws.screen(b, sizeof b, false); else ws.sendBIN(id, b, sizeof b); }
static void onWs(uint8_t id, WStype_t type, uint8_t* p, size_t n) {
  uint32_t now = millis(); int who = Keys::PHONE + id;
  if (type == WStype_CONNECTED) { ws.quick(id); String s = String("build ") + rnet::VERSION; ws.sendTXT(id, s); s = "theme " + String(theme); ws.sendTXT(id, s); s = "sp " + String(sp); ws.sendTXT(id, s); s = "audio " + (meters.there(now) ? meters.other.toString() : String()); ws.sendTXT(id, s); sendMix(id); if (ui::live) sendLive(id); sendFrame(id); }
  else if (type == WStype_DISCONNECTED) { ui::keys.drop(who); notesOff(id); }
  else if (type == WStype_BIN && n == 3 && p[0] == 1) { if (p[2]) ui::keys.press(who, p[1], p[2] == 2, now); else ui::keys.release(who, p[1]); }
  else if (type == WStype_BIN && n == 2 && p[0] == 2 && p[1] < NSHORT) ui::run(p[1], now);
  else if (type == WStype_BIN && n == 2 && p[0] == 9 && p[1] < L_OPS) ui::loopTap(who, p[1], now);
  else if (type == WStype_BIN && n == 4 && p[0] == 4) mixer.set(p[1], p[2], p[3]);
  else if (type == WStype_BIN && n == 5 && p[0] == 3 && sp && !test) { int x = min(p[1] | p[2] << 8, W - 1), y = min<int>(p[3], H - 1); if (p[4] == 1) ui::down(x, y, now); else if (p[4] == 2) ui::move(x, y, now); else ui::up(now); }
  else if (type == WStype_BIN && n == 3 && (p[0] & 0xE0) == 0x80 && (p[0] & 15) < 14 && p[1] < 128 && p[2] < 128 && sp == 1 && tap::room() >= 3) {      // notes. Channels 15 and 16 are the buttons
    uint32_t& w = noteOn[id][p[0] & 15][p[1] >> 5]; if (p[0] & 16) w |= 1u << (p[1] & 31); else w &= ~(1u << (p[1] & 31)); for (int i = 0; i < 3; i++) tap::send(p[i]);
  }
  else if (type == WStype_TEXT && n == 5 && !memcmp(p, "panic", 5)) { ui::keys.all(); for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) notesOff(i); }
  else if (type == WStype_TEXT && n > 6 && n < 9 && !memcmp(p, "theme ", 6)) setTheme(max(0, atoi((const char*)p + 6)));
}
// ---- touch, and its setup: four crosses. It starts by itself at the first touch of a screen that was never set up
static int cross = -1; static uint32_t crossAt = 0; static float rawAt[4][2]; static const float WHERE[4][2] = {{30, 30}, {370, 30}, {370, 210}, {30, 210}};
static void drawCross(const char* say) {
  const Theme& t = THEMES[theme]; cv.fillScreen(c16(t.back)); cv.setTextColor(c16(t.ink[0])); cv.label("TOUCH SETUP", 200, 90, 300); cv.setTextColor(c16(t.label)); cv.label(say, 200, 120, 300);
  int x = WHERE[cross][0], y = WHERE[cross][1]; cv.fillRect(x - 14, y - 1, 29, 3, c16(t.num)); cv.fillRect(x - 1, y - 14, 3, 29, c16(t.num)); show(0, H);
}
static void setupTouch() { cross = 0; crossAt = millis(); drawCross("Tap the middle of the cross"); }
static void film(uint32_t now) {
  static uint32_t last = 0; if (!glass || now - last < 12) return;
  last = now; Finger::Event e = touch::read(tft.bus);
  if (cross >= 0 && now - crossAt > 60000) { cross = -1; redraw(); }
  if (e == Finger::NONE) return;
  if (cross >= 0) {
    if (e != Finger::UP || now - crossAt < 400) return;
    rawAt[cross][0] = touch::finger.x; rawAt[cross][1] = touch::finger.y; crossAt = now;
    if (++cross < 4) { drawCross("Tap the middle of the cross"); return; }
    Cal c; if (c.fit(rawAt, WHERE, 4)) { touch::cal = c; touch::save(tft.way); cross = -1; redraw(); } else { cross = 0; drawCross("That did not fit. Once more, from the first cross"); }
    return;
  }
  if (!touch::cal.ok) { if (e == Finger::UP) setupTouch(); return; }
  if (!sp || test) return;
  int x, y; touch::at(x, y); if (e == Finger::DOWN) ui::down(x, y, now); else if (e == Finger::MOVE) ui::move(x, y, now); else ui::up(now);
}
static void button() {
  static uint32_t down = 0; static bool done = false; bool p = !digitalRead(PIN_BUTTON);
  if (p && !down) { down = millis(); if (!down) down = 1; done = false; }
  if (p && down && !done && millis() - down > 1000) { done = true; test = !test; redraw(); }
  if (!p && down) { if (!done && millis() - down > 30) nextTheme(); down = 0; }
}
void setup() {
  Serial.setRxBufferSize(2048); Serial.begin(115200); pinMode(PIN_BUTTON, INPUT_PULLUP); inLock = xSemaphoreCreateMutex();
  pref.begin("sp808"); theme = pref.getUChar("theme", 0) % NTHEMES; pic.use(THEMES[theme]);
  tft.way = pref.getUChar("way", 1) & 3; tft.bgr = TFT_BGR; startScreen(); touch::load(tft.way);
  cv.setColorDepth(16); cv.setPsram(true);
  if (!cv.createSprite(W, H)) for (;;) { Serial.println("no memory for the picture: is this an N16R8 board, with OPI PSRAM?"); delay(1000); }
  ui::cv = &cv; ui::pic = &pic; ui::desk = &mixer; ui::ears = [] { return meters.there(millis()); }; ui::send = showPart; ui::act = [](ui::Kind k) { if (k == ui::LOOK) nextTheme(); else if (glass) setupTouch(); };
  ui::keys.out = [](const uint8_t* b, int n) { if (sp != 1) return true; if ((int)tap::room() < n) return false; for (int i = 0; i < n; i++) tap::send(b[i]); return true; };      // nobody there: forgotten, not kept for later
  letters(); ui::build(); drawWait(); tap::begin(); xTaskCreatePinnedToCore(feeder, "feeder", 3072, nullptr, 5, nullptr, 0);
  webPages(); rnet::begin("sp808-screen", "sp808_panel", "<<sp808_panel>>", drawUpdate); ws.onEvent(onWs);
}
void loop() {
  static uint32_t shown = 0, looked = 0, asks = 0, askAt = 0; static bool live = false, wsUp = false; static int missing = 0;
  serial(); button(); uint32_t now = ui::clockNow = millis();
  if (rnet::restartAt) tap::hold = true;             // a restart needs both cores: with the tap still running the watchdog had to end it
  { Clock c(0); rnet::poll(); } udpMidi(); meters.screenSide(rnet::up, now);
  { static bool was = false; static uint32_t told = 0; bool is = meters.there(now); if (is != was) { was = is; ws.tell("audio " + (is ? meters.other.toString() : String())); ui::dirty = true; }
    if (now - told >= 60) { told = now; if (meters.news) { meters.news = false; memcpy(ui::meter, meters.level, 4); uint8_t b[5] = {5, ui::meter[0], ui::meter[1], ui::meter[2], ui::meter[3]}; ws.screen(b, 5, false); } if (mixer.news) { mixer.news = false; sendMix(-1); } } }
  { static uint32_t last = 0, count = 0; static bool was = false; if (now - last >= 80) { last = now;      // the values out of the SP-808's memory, when its OS sends them
      xSemaphoreTake(inLock, portMAX_DELAY); if (sp == 0) stIn.clear(); bool is = stIn.on(), news = is && (!was || (stIn.count != count && memcmp(st.v, stIn.v, sizeof st.v))); count = stIn.count; if (news) st = stIn; else if (is) st.loop = stIn.loop; xSemaphoreGive(inLock);
      if (is != was) { was = is; if (!is) { ws.tell("live 0"); ui::live = nullptr; } ui::dirty = true; }
      if (is) { ui::live = &st; for (int i = 0; i < 4; i++) { mixer.real(i, 0, st.v[S_LEVEL + i], now); mixer.real(i, 1, st.v[S_PAN + i], now); mixer.real(i, 2, st.v[S_FX + i], now); mixer.real(i, 3, st.v[S_AUX + i], now); } mixer.real(4, 0, st.v[S_MAIN], now); mixer.real(4, 1, st.v[S_BALANCE], now); }
      if (news) sendLive(-1); } }
  { static uint32_t seen = 0; uint32_t e = snapped; if (e - seen > 200) seen = e - 200; for (; seen != e; seen++) osu.heard(snaps[seen & 255].b, snaps[seen & 255].t);
    static uint8_t told = 0; const uint8_t* p; size_t len; if (sp == 1 && osu.next(now, !tap::flush && tap::outHead == tap::outTail, p, len)) for (size_t i = 0; i < len; i++) tap::put(p[i]);
    if (!osu.busy() && !(osu.bye && sp == 1)) tap::reserved = false; if (told != osu.step) { told = osu.step; ws.tell(String("os ") + osu.text()); } }
  { uint8_t b[3]; if (mixer.next(now, sp == 1 && tap::outHead == tap::outTail, b)) for (uint8_t x : b) tap::send(x); } if (rnet::up && !wsUp) { wsUp = true; ws.start(); }
  if (wsUp) { Clock t(1); ws.loop(); int c = ws.late(); if (c >= 0) sendFrame(c); }
  uint32_t heard = lastByte; now = millis(); bool on = fed || (heard && (int32_t)(now - heard) < 2000);      // the SP-808 went quiet = it is off
  if (now - askAt >= 500) { uint32_t a = tap::asked; uint8_t s = !on ? 0 : a - asks > 50 ? 1 : 2; asks = a; askAt = now; if (s != sp) { sp = s; if (s != 1) ui::keys.all(); ws.tell("sp " + String(sp)); } }
  { static uint32_t took = 0, since = 0; if (tap::taken != took || tap::outHead == tap::outTail) { took = tap::taken; since = now; } else if (sp == 1 && now - since > 1000) { since = now; jams++; tap::flush = true; ui::keys.all(); }      // the way back stands still: a press that comes seconds late is worse than none
    Clock c(2); static uint32_t told = 0; ui::walk.tick(now); ui::keys.tick(now); if (told != ui::walk.runs && !ui::walk.busy()) { told = ui::walk.runs; ws.tell(ui::walk.failed ? "cut failed" : "cut done"); } film(now); }
  if (test) { if (now - shown > 250) { shown = now; drawTest(); } return; }
  if (on != live) { live = on; if (on) redraw(); else drawWait(); }
  if (now - looked > (missing > 3 ? 60000 : 1000) && cross < 0 && !touch::finger.on && (glass || !wsUp || !ws.count())) {      // no screen at all: try now and then (half a second), not while a phone plays
    Clock c(3); looked = now; if (!screenOk() && !screenOk()) { revived++; missing = startScreen(missing ? 1 : 5) ? 0 : missing + 1; if (on) redraw(); else drawWait(); } else { glass = true; missing = 0; }
  }
  if (cross < 0 && now - shown > 25) { shown = now; if (fetchFrame()) { ui::walk.look(fr, now); Clock c(4); sendFrame(-1); } if (on) { Clock c(5); letters(); ui::refresh(); } }
  delay(1);
}
