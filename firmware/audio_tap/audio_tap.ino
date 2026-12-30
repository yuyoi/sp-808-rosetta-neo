// SP-808 audio tap: reads the three option-slot stereo pairs (CN6) and sends them out over Wi-Fi (or USB): to the phone page, and to a PC.
// ESP32-S3. The lines are 5 V: 1k from the line to the ESP pin, 2.2k from that pin to GND. The ESP only listens.
//   CN6 41 EBCK -> GPIO 6    CN6 39 ELRCK -> GPIO 15    CN6 45 EDA0 (A) -> GPIO 5    CN6 46 EDA1 (B) -> GPIO 7    CN6 47 EDA2 (C) -> GPIO 4    CN6 37, 44 GND
// The OP1 board straps its converters (AK4324, DIF = 001) to 20 bit, right justified, LRCK high = left. Expected BCK = 64 fs.
// Serial (USB): one status line per second. 's' = stream packets, 'x' = back to text, 'r' = print raw words.
// Wi-Fi: "home<TAB>name<TAB>password" over USB, once. Updates: http://sp808.local/update, numbers: /status.
// Audio for a program: send any UDP packet to port 8808 once a second. Audio for a web page: WebSocket, port 81, send one byte: 1 = A, 2 = B, 3 = both, 0 = stop.
// Packet: "S8AU", u32 number, u16 rate/10, u16 frames, then frames x (A L, A R, B L, B R) as int16, all little endian. If the packet that asked was "go6", each one
// is followed by "S8AC" with the same head and frames x (C L, C R). To a web page: see toPhones().
// A task of its own reads the sound into a store of almost 10 s, so slow Wi-Fi loses nothing until that is full.
// The rate is the real one: with VARI on, the SP-808 runs its converters slower or faster (84 of 120 BPM = 30.9 instead of 44.1 kHz).
// All three pairs are read on the same clock edge (trio.h), so they line up to the sample.
#include <RosettaNet.h>
#include <WiFiUdp.h>
#include <meters.h>
#include <phones.h>
#include "pack.h"
#include "trio.h"
WiFiUDP udp; IPAddress peer; uint16_t peerPort = 0; uint32_t peerSeen = 0; bool udpUp = false, wsUp = false; Meters meters; Phones ws(81);

constexpr gpio_num_t PIN_BCK = GPIO_NUM_6, PIN_WS = GPIO_NUM_15, PIN_A = GPIO_NUM_5, PIN_B = GPIO_NUM_7, PIN_C = GPIO_NUM_4;
constexpr int FRAMES = 180;                       // 1452 bytes a packet: fits one Wi-Fi frame
Trio trio; Bits3 bits; bool wantC = false; uint32_t gapC = 0;
struct __attribute__((packed)) Packet { char magic[4]; uint32_t seq; uint16_t rate10, frames; int16_t s[FRAMES * 4]; } pkt;
struct __attribute__((packed)) Third { char magic[4]; uint32_t seq; uint16_t rate10, frames; int16_t s[FRAMES * 2]; } third;
struct Slot : Packet { int16_t c[FRAMES * 2]; } *store;
constexpr uint32_t STORE = 2400;                   // packets, in PSRAM
volatile uint32_t head = 0, rate = 0; volatile int32_t peak[4] = {}, peakC[2] = {};
bool stream = false; uint32_t t0 = 0, readTo[WEBSOCKETS_SERVER_CLIENT_MAX] = {}, udpAt = 0, usbAt = 0, skipped = 0, worst = 0; uint8_t pairs[WEBSOCKETS_SERVER_CLIENT_MAX] = {};

void reader(void*) {                              // above loop(): only this one has to be on time
  static int16_t six[(FRAMES + 48) * 6]; int n = 0; uint32_t mark = 0, count = 0, seen = millis();
  for (;;) {
    const uint8_t* q = trio.mem ? trio.piece() : nullptr;
    if (!q) { if (millis() - seen > 200) { rate = count = 0; if (trio.mem && !trio.why) trio.kick(); vTaskDelay(50); } vTaskDelay(1); continue; }
    int got = bits.feed(q, Trio::SIZE, six + n * 6); trio.next(); if (got) seen = millis(); n += got; if (n < FRAMES) continue;
    if (!count) mark = micros(); else if (count >= 245) { uint32_t t = micros(); rate = (uint64_t)count * FRAMES * 1000000 / (t - mark); mark = t; count = 0; }
    count++;
    int32_t top[6] = {}; uint32_t h = head; Slot& p = store[h % STORE];
    for (int i = 0; i < FRAMES; i++) { const int16_t* v = six + i * 6; for (int c = 0; c < 6; c++) if (abs(v[c]) > top[c]) top[c] = abs(v[c]); memcpy(p.s + i * 4, v, 8); memcpy(p.c + i * 2, v + 4, 4); }
    n -= FRAMES; memmove(six, six + FRAMES * 6, n * 12);
    memcpy(p.magic, "S8AU", 4); p.seq = h; p.rate10 = rate / 10; p.frames = FRAMES;
    for (int c = 0; c < 4; c++) if (top[c] << 4 > peak[c]) peak[c] = top[c] << 4;
    for (int c = 0; c < 2; c++) if (top[c + 4] << 4 > peakC[c]) peakC[c] = top[c + 4] << 4;
    __sync_synchronize(); head = h + 1;
  }
}
// the next packet for someone who has had everything before `at`. Too far behind: go on near the front, the numbers in the packets show the hole
Slot* nextFor(uint32_t& at) {
  uint32_t b = head - at; if (!b) return nullptr; if (b > STORE - 20) { skipped += b - 40; at = head - 40; }
  return &store[at++ % STORE];
}
void onWs(uint8_t id, WStype_t type, uint8_t* p, size_t n) {
  if (type == WStype_BIN && n == 1) { if (!pairs[id]) readTo[id] = head; pairs[id] = p[0] & 3; }
  else if (type == WStype_CONNECTED || type == WStype_DISCONNECTED) { pairs[id] = 0; if (type == WStype_CONNECTED) ws.quick(id); }
}
// to a web page: "S8PK", u32 number of the first packet, u16 rate/10, u8 pairs, u8 how many, then each: u16 bytes (top bit = not packed), and the sound (pack.h).
// Four or more go together, and no more than fits without waiting: a few big messages get through where many small ones do not
void toPhones() {
  constexpr int ROOM = 2840; static uint8_t box[WEBSOCKETS_MAX_HEADER_SIZE + ROOM + 4], one[FRAMES * 8]; uint8_t* out = box + WEBSOCKETS_MAX_HEADER_SIZE; bool more = true;
  for (int round = 0; more && round < 8; round++) { more = false;
    for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) { if (!pairs[i] || head - readTo[i] < 4 || !ws.here(i) || !ws.takes(i)) continue;
      if (head - readTo[i] > STORE - 20) { skipped += head - readTo[i] - 40; readTo[i] = head - 40; }
      const int m = pairs[i], plain = FRAMES * (m == 3 ? 8 : 4); int n = 12, count = 0; const Packet& first = store[readTo[i] % STORE]; memcpy(out, "S8PK", 4); memcpy(out + 4, &first.seq, 4); memcpy(out + 8, &first.rate10, 2); out[10] = m;
      while (readTo[i] != head && count < 24) { const Packet& p = store[readTo[i] % STORE]; int b = Pack::packet(p.s, FRAMES, m, one, plain - 1); uint16_t len = b ? b : plain | 0x8000; if (!b) b = plain; if (n + 2 + b > ROOM) break;
        memcpy(out + n, &len, 2); n += 2; if (len & 0x8000) { if (m == 3) memcpy(out + n, p.s, b); else for (int k = 0; k < FRAMES; k++) memcpy(out + n + k * 4, p.s + k * 4 + (m - 1) * 2, 4); } else memcpy(out + n, one, b); n += b; count++; readTo[i]++; }
      out[11] = count; ws.sendBIN(i, box, n, true); more = true; }
  }
}

void setup() {
  Serial.setTxBufferSize(16384); Serial.begin(115200); Serial.setTxTimeoutMs(20);
  store = (Slot*)ps_calloc(STORE, sizeof(Slot)); if (!store) for (;;) { Serial.println("no memory: is this an N16R8 board, with OPI PSRAM?"); delay(1000); }
  if (!trio.begin(PIN_BCK, PIN_WS, PIN_A, PIN_B, PIN_C)) Serial.printf("sound input: %s\n", trio.why);
  xTaskCreatePinnedToCore(reader, "reader", 4096, nullptr, 10, nullptr, 1);
  rnet::http.on("/status", HTTP_GET, [] {
    String t = String("up ") + millis() / 1000 + " s, restart reason " + (int)esp_reset_reason() + "\nrate about " + rate + (rate ? "" : " (no clock: is the SP-808 on?)") + "  packets " + head + "  skipped " + skipped + "\n";
    int n = 0; for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) n += pairs[i] != 0; t += String("listeners ") + n + "  program " + (peerPort && millis() - peerSeen < 3000 ? "yes" : "no") + "  screen board " + (meters.there(millis()) ? meters.other.toString() : String("not heard")) + "\n";
    t += String("peaks A ") + meters.level[0] + " " + meters.level[1] + "  B " + meters.level[2] + " " + meters.level[3] + "  C " + (peakC[0] >> 12) + " " + (peakC[1] >> 12) + "  input: " + (trio.why ? trio.why : "ok") + ", frame lost " + bits.slips + " times, too late " + trio.lost + " times\nWi-Fi "; peakC[0] = peakC[1] = 0; t += String() + WiFi.RSSI() + " dBm  free memory " + ESP.getFreeHeap() + ", least so far " + ESP.getMinFreeHeap() + "  longest round " + worst + " ms\n";
    if (rnet::http.hasArg("clear")) skipped = worst = 0; rnet::http.send(200, "text/plain", t);
  });
  rnet::begin("sp808", "audio_tap", "<<audio_tap>>"); ws.onEvent(onWs);
  t0 = millis();
}

void loop() {
  static uint32_t last = millis(); uint32_t now = millis(); if (now - last > worst) worst = now - last; last = now;
  Slot* p;
  if (stream) { for (int k = 0; k < 8 && (p = nextFor(usbAt)); k++) { pkt = *p; if (Serial.write((uint8_t*)&pkt, sizeof pkt) != sizeof pkt) skipped++; } } else { usbAt = head; rnet::poll(); }      // its text lines would end up in the USB stream
  if (rnet::up && !udpUp) udpUp = udp.begin(8808);
  if (rnet::up && !wsUp) { wsUp = true; ws.start(); }
  if (udpUp && udp.parsePacket() > 0) { peer = udp.remoteIP(); peerPort = udp.remotePort(); peerSeen = now; char w[4] = {}; int n = udp.read(w, 3); wantC = n == 3 && w[2] == '6'; udp.clear(); }
  if (rnet::up && peerPort && now - peerSeen < 3000) for (int k = 0; k < 8 && (p = nextFor(udpAt)); k++) { pkt = *p; udp.beginPacket(peer, peerPort); udp.write((uint8_t*)&pkt, sizeof pkt); bool ok = udp.endPacket();
    if (ok && wantC) { memcpy(&third, (Packet*)p, 12); memcpy(third.magic, "S8AC", 4); memcpy(third.s, p->c, sizeof third.s); udp.beginPacket(peer, peerPort); udp.write((uint8_t*)&third, sizeof third); ok = udp.endPacket(); }
    if (!ok) { udpAt--; break; } } else udpAt = head;      // the radio is busy: the same one again next time
  if (wsUp) { Phones::panel = meters.other; ws.loop(); toPhones(); }
  meters.audioSide(rnet::up, now, peak);
  while (Serial.available()) {
    int k = Serial.read();
    if (k == 's') stream = true;
    if (k == 'x') stream = false;
    if (k == 'h' && !stream) rnet::line("h" + Serial.readStringUntil('\n'));
    if (k == 'r' && !stream) for (int i = 0; i < 8; i++)
      Serial.printf("%02x %02x %02x %02x\n", trio.mem[i * 4], trio.mem[i * 4 + 1], trio.mem[i * 4 + 2], trio.mem[i * 4 + 3]);
  }
  uint32_t dt = now - t0;
  if (dt >= 1000) {
    t0 = now;
    if (!stream) {
      if (!rate) Serial.println("NO CLOCK: nothing on BCK / LRCK (CN6 41 / 39)");
      else Serial.printf("rate about %lu   peaks of 127: A %d %d   B %d %d   skipped %lu\n", (unsigned long)rate, meters.level[0], meters.level[1], meters.level[2], meters.level[3], (unsigned long)skipped);
      if (udpUp) Serial.println("wifi " + WiFi.localIP().toString());
    }
  }
  delay(1);
}
