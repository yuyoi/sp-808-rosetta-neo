// Rosetta colour screen for the Roland SP-808 / SP-808EX. An ESP32-S3 listens to the wires of the old LCD (which stays connected: the SP-808
// waits for it at power-on) and draws the same picture in colour. Screen: 3.0", 400 x 240 (R61509V).
// BOOT button: next theme. Held for 1 s: wire test. USB serial: "F" + 782 bytes = show this picture (bench test without the SP-808), "T" theme, "R" turn / mirror the picture, "W" wire test, "?" numbers, "home<TAB>name<TAB>password" house Wi-Fi (then updates: http://sp808-screen.local).
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "screen.h"
#include "draw.h"
#include "tap.h"
#include <Preferences.h>
#include <RosettaNet.h>
#include <WiFiUdp.h>

struct Canvas : LGFX_Sprite { uint16_t* pixels() { return (uint16_t*)getBuffer(); } };      // only the memory and the letters
static Screen tft; static Canvas cv; static Frame fr; static Draw<Canvas> pic(cv, fr); static Preferences pref;
static uint32_t fed = 0; static bool test = false; static uint8_t theme = 0;

static void show(int y, int h) { tft.push((const uint8_t*)cv.getBuffer(), 0, y, W, h); }
static void drawPicture() { int y, h; cv.setTextSize(1); cv.setFont(&fonts::Font2); if (pic.changed(y, h)) show(y, h); }
static void redraw() { pic.t = &THEMES[theme]; cv.fillScreen(c16(pic.t->back)); show(0, H); fr.all(); }
static void drawTest() {                             // each line must have been both high and low
  cv.fillScreen(0); cv.setFont(&fonts::Font0); cv.setTextSize(2); cv.setTextColor(0xFFFF); cv.drawString("WIRE TEST", 8, 6);
  uint32_t o = tap::ones, z = tap::zeros;
  for (int i = 0; i < 11; i++) {
    bool hi = o >> TAP[i].gpio & 1, lo = z >> TAP[i].gpio & 1; bool need = i < 6 || i == 9;     // DB6, DB7 may rest, WR and CS are low in every sample
    uint16_t c = hi && lo ? 0x07E0 : i == 8 ? (tap::writes ? 0x07E0 : 0xF800) : i == 10 ? (lo && !hi ? 0x07E0 : 0xF800) : need ? 0xF800 : 0xFFE0;
    cv.setTextColor(c); cv.drawString(TAP[i].name, 8 + (i % 6) * 64, 34 + (i / 6) * 24);
  }
  cv.setTextSize(1); cv.setTextColor(0xFFFF);
  cv.drawString(String("writes ") + tap::writes + "  pictures " + fr.frames + "  lost " + tap::lost + "  other chip " + tap::foreign, 8, 96);
  cv.drawString(String("shortest pulse: ") + (tap::shortest == 0xFFFFFFFF ? String("-") : String(tap::shortest * 1000 / ESP.getCpuFreqMHz())) + " ns (150 or more is good)", 8, 112);
  cv.drawString("green = moves, yellow = has not moved yet, red = no contact", 8, 126); show(0, H);
}
static void drawWait() {
  cv.fillScreen(c16(0x07030F)); cv.setFont(&fonts::Font0); cv.setTextSize(3); cv.setTextColor(c16(0xC79BFF)); cv.drawString("ROSETTA OS", 8, 30);
  cv.setTextSize(2); cv.setTextColor(c16(0x5CFF9A)); cv.drawString("waiting for the SP-808", 8, 76);
  for (int i = 0; i < 3; i++) { cv.fillRect(8 + i * 60, 120, 50, 30, c16(0xFF0000 >> i * 8)); cv.setTextColor(0xFFFF); cv.drawString(i == 0 ? "R" : i == 1 ? "G" : "B", 26 + i * 60, 128); }
  show(0, H);
}
static void drawUpdate(int kb) {                     // called from the web page's upload, kb = -1: failed, go on
  static int shown = -1; tap::hold = kb >= 0;
  if (kb < 0) { shown = -1; redraw(); return; }
  if (kb && kb - shown < 32) return;
  shown = kb; cv.fillScreen(c16(0x07030F)); cv.setFont(&fonts::Font0); cv.setTextSize(3); cv.setTextColor(c16(0xC79BFF)); cv.drawString("UPDATING", 8, 30);
  cv.setTextSize(2); cv.setTextColor(c16(0x5CFF9A)); cv.drawString(String(kb) + " KB, leave the power on", 8, 76); show(0, H);
}
static void nextTheme() { theme = (theme + 1) % NTHEMES; pref.putUChar("theme", theme); redraw(); }
static void numbers() {
  Serial.printf("writes %u pictures %u lost %u other %u shortest %u theme %s heap %u\n", (unsigned)tap::writes, (unsigned)fr.frames, (unsigned)tap::lost,
    (unsigned)tap::foreign, (unsigned)tap::shortest, THEMES[theme].name, (unsigned)ESP.getFreeHeap());
}
// the settings are read back: a screen that did not take them stays white
static int revived = 0;
static bool screenOk() { return tft.bus.read(0x400) == 0x6200 && tft.bus.read(0x007) == 0x0100 && tft.bus.read(0x100) == 0x0330; }
static bool startScreen(int tries = 5) { for (int i = 0; i < tries; i++) { tft.bus.begin(); tft.init(); if (screenOk()) return true; } return false; }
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
      for (int r = 0; r < Frame::ROWS; r++) { fr.write(false, 0x20); fr.write(false, 0x80 | r); for (int c = 0; c < Frame::COLS; c++) fr.write(true, b[r * Frame::COLS + c]); }
      fed = millis() | 1; uint32_t t0 = micros(); fr.all(); drawPicture(); Serial.printf("ok, drawn in %u us\n", (unsigned)(micros() - t0)); break; }
    case 'T': nextTheme(); numbers(); break;
    case 'R': tft.way = (tft.way + 1) & 3; pref.putUChar("way", tft.way); if (fed) redraw(); else drawWait(); break;
    case 'W': test = !test; redraw(); break;
    case '?': numbers(); break;
    case 'P': pace(); break;
    case 'D': check(); break;
    case 'V': { int v = Serial.parseInt(); tft.bus.pace = v % 100; tft.bus.push = v / 100; startScreen(); if (fed) redraw(); else drawWait(); check(); break; }
    case 'h': rnet::line("h" + Serial.readStringUntil('\n')); break;
  }
}
// http://sp808-screen.local/live: the 138 x 32 dots in a browser, about 8 times a second
static const char LIVE[] PROGMEM = R"H(<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>SP-808</title>
<style>body{margin:0;min-height:100vh;display:grid;place-items:center;background:#07030f;color:#c79bff;font:16px system-ui,sans-serif}canvas{width:min(96vw,1100px);image-rendering:pixelated;border-radius:6px}
#k,#p{display:grid;grid-template-columns:repeat(4,1fr);gap:8px;margin:12px 0}#k{grid-template-columns:repeat(auto-fit,minmax(88px,1fr))}button{font:inherit;color:#e8d9ff;background:#1c1030;border:1px solid #7a3cff;border-radius:8px;padding:12px 4px;touch-action:none;user-select:none}#p button{padding:26px 4px}button.on{background:#7a3cff}</style>
<main><canvas id=c width=828 height=192></canvas><p id=s></p><div id=k></div><div id=p></div></main><script>
var g=document.getElementById('c').getContext('2d'),s=document.getElementById('s');
async function go(){try{var t=(await (await fetch('/frame')).text()).trim().split('\n');g.fillStyle='#12081f';g.fillRect(0,0,828,192);g.fillStyle='#c79bff';
for(var y=2;y<34;y++)for(var c=0;c<23;c++){var b=parseInt(t[y].substr(c*2,2),16);for(var i=0;i<6;i++)if(b>>(5-i)&1)g.fillRect((c*6+i)*6,(y-2)*6,5,5)}s.textContent=''}
catch(e){s.textContent='No contact with the ESP'}setTimeout(go,100)}go();
var line=Promise.resolve();function midi(a){line=line.then(function(){return fetch('/midi?hex='+a.map(function(x){return(x+256).toString(16).slice(1)}).join(''),{method:'POST',headers:{'X-Rosetta':'1'}})}).catch(function(){})}
function key(box,name,code){var b=document.createElement('button'),ch=code<128?15:14,on=false;b.textContent=name;function up(){if(on){on=false;b.className='';midi([0x80|ch,code&127,0])}}
b.onpointerdown=function(e){e.preventDefault();b.setPointerCapture(e.pointerId);if(!on){on=true;b.className='on';midi([0x90|ch,code&127,32])}};b.onpointerup=b.onpointercancel=up;document.getElementById(box).appendChild(b)}
[['EXIT',176],['ENTER',177],['LEFT',114],['RIGHT',115],['UP',112],['DOWN',113],['SONG',128],['SYSTEM',129],['SAMPLE',130],['PAD BANK',32],['LOC 1',64],['LOC 2',65],['LOC 3',66],['LOC 4',67]].forEach(function(x){key('k',x[0],x[1])});
for(var i=0;i<16;i++)key('p','PAD '+(i+1),16+i)</script></html>)H";
// http://sp808-screen.local/status: the same as the wire test, readable while the board sits in the SP-808. /status?clear=1 starts the count again.
// /frame: the picture as it came in, 34 rows of 23 bytes. Read only
static void webPages() {
  rnet::http.on("/status", HTTP_GET, [] {
    uint32_t o = tap::ones, z = tap::zeros; String t = String("up ") + millis() / 1000 + " s, restart reason " + (int)esp_reset_reason() + ", screen " + (screenOk() ? "ok" : "not found") + ", restarted " + revived + "\n";
    t += String("writes ") + tap::writes + "  for the screen " + (tap::writes - tap::foreign) + "  other chips " + tap::foreign + "  pictures " + fr.frames + "  lost " + tap::lost + "  shortest pulse " + (tap::shortest == 0xFFFFFFFF ? String("-") : String(tap::shortest * 1000 / ESP.getCpuFreqMHz())) + " ns  read after " + tap::took * 1000 / ESP.getCpuFreqMHz() + " ns at most, too late " + tap::late + "\nlines " + fr.lines + "  with a wrong number of bytes " + fr.odd + "\n";
    t += String("questions ") + tap::asked + "  answers read " + tap::answered + "  MIDI bytes taken " + tap::taken + "  waiting " + (tap::outHead - tap::outTail) + "  RD now " + digitalRead(PIN_RD) + "\n";
    for (auto& p : TAP) { bool hi = o >> p.gpio & 1, lo = z >> p.gpio & 1; t += String(p.name) + (hi && lo ? " moves" : hi ? " always high" : lo ? " always low" : " no writes yet") + ", now " + digitalRead(p.gpio) + "\n"; }
    if (rnet::http.hasArg("mid")) tap::mid = constrain(rnet::http.arg("mid").toInt(), 0, 200);      // try another moment for the reading
    if (rnet::http.hasArg("clear")) { tap::took = 0; tap::ones = 0; tap::zeros = 0; tap::writes = 0; tap::foreign = 0; tap::lost = 0; tap::late = 0; tap::shortest = 0xFFFFFFFF; fr.frames = fr.lines = fr.odd = 0; }
    rnet::http.send(200, "text/plain", t);
  });
  // MIDI into the SP-808, as if it came in at its MIDI plug: POST /midi?hex=9F1020 (a web page elsewhere can not send the header)
  rnet::http.on("/midi", HTTP_POST, [] {
    String h = rnet::http.arg("hex"); int n = h.length() / 2; bool ok = rnet::http.header("X-Rosetta") == "1" && n && !(h.length() & 1) && (int)tap::room() >= n;
    for (unsigned i = 0; ok && i < h.length(); i++) ok = isxdigit((unsigned char)h[i]);
    for (int i = 0; ok && i < n; i++) tap::send(strtol(h.substring(i * 2, i * 2 + 2).c_str(), nullptr, 16));
    rnet::http.send(ok ? 200 : 400, "text/plain", ok ? "ok" : "not sent");
  });
  rnet::http.on("/live", HTTP_GET, [] { rnet::http.send_P(200, "text/html", LIVE); });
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
  for (int n; open && (n = u.parsePacket()) > 0;) { uint8_t b[128]; n = u.read(b, sizeof b); if (n > 0 && (int)tap::room() >= n) for (int i = 0; i < n; i++) tap::send(b[i]); }
}
static void button() {
  static uint32_t down = 0; static bool done = false; bool p = !digitalRead(PIN_BUTTON);
  if (p && !down) { down = millis() | 1; done = false; }
  if (p && down && !done && millis() - down > 1000) { done = true; test = !test; redraw(); }
  if (!p && down) { if (!done && millis() - down > 30) nextTheme(); down = 0; }
}
void setup() {
  Serial.setRxBufferSize(2048); Serial.begin(115200); pinMode(PIN_BUTTON, INPUT_PULLUP);
  pref.begin("sp808"); theme = pref.getUChar("theme", 0) % NTHEMES;
  tft.way = pref.getUChar("way", 1) & 3; tft.bgr = TFT_BGR; startScreen(); pic.t = &THEMES[theme];
  cv.setColorDepth(16); cv.setPsram(true);
  if (!cv.createSprite(W, H)) for (;;) { Serial.println("no memory for the picture: is this an N16R8 board, with OPI PSRAM?"); delay(1000); }
  drawWait(); tap::begin(); rnet::begin("sp808-screen", "sp808_panel", "<<sp808_panel>>", drawUpdate); webPages();
}
void loop() {
  bool data, gap; uint8_t d; static uint32_t shown = 0, last = 0; static bool live = false;
  while (tap::next(data, d, gap)) { if (gap) fr.gap(); fr.write(data, d); last = millis() | 1; }
  serial(); button(); uint32_t now = millis();
  if (rnet::restartAt) tap::hold = true;             // a restart needs both cores: with the tap still running the watchdog had to end it
  rnet::poll(); udpMidi();
  if (test) { if (now - shown > 250) { shown = now; drawTest(); } return; }
  bool on = fed || (last && now - last < 2000);      // the SP-808 went quiet = it is off
  if (on != live) { live = on; if (on) redraw(); else drawWait(); }
  static uint32_t looked = 0; static int missing = 0;  // no screen at all: try now and then, the rest must go on
  if (now - looked > (missing > 3 ? 60000 : 1000)) { looked = now;
    if (!screenOk() && !screenOk()) { revived++; missing = startScreen(missing ? 1 : 5) ? 0 : missing + 1; if (on) redraw(); else drawWait(); } else missing = 0; }
  if (on && fr.dirty() && now - shown > 25) { shown = now; drawPicture(); }
  delay(1);
}
