// SP-808 audio tap: reads two of the three option-slot stereo pairs (CN6) and sends them out over Wi-Fi (or USB): to the phone page, and to a PC.
// ESP32-S3. All five lines are 5 V: 1k from the line to the ESP pin, 2.2k from that pin to GND. The ESP only listens.
//   CN6 41 EBCK -> GPIO 6    CN6 39 ELRCK -> GPIO 15    CN6 45 EDA0 (A) -> GPIO 5    CN6 46 EDA1 (B) -> GPIO 7    CN6 37, 44 GND
// The OP1 board straps its converters (AK4324, DIF = 001) to 20 bit, right justified, LRCK high = left. Expected BCK = 64 fs.
// Serial (USB): one status line per second. 's' = stream packets, 'x' = back to text, 'r' = print raw words.
// Wi-Fi: "home<TAB>name<TAB>password" over USB, once. Updates: http://sp808.local/update, numbers: /status.
// Audio for a program: send any UDP packet to port 8808 once a second. Audio for a web page: WebSocket, port 81, send one byte: 1 = A, 2 = B, 3 = both, 0 = stop.
// Packet: "S8AU", u32 number, u16 rate/10, u16 frames, then frames x (A L, A R, B L, B R) as int16, all little endian. To a web page: see toPhones().
// A task of its own reads the sound into a store of almost 10 s, so slow Wi-Fi loses nothing until that is full.
// The rate is the real one: with VARI on, the SP-808 runs its converters slower or faster (84 of 120 BPM = 30.9 instead of 44.1 kHz).
// Known limit: A and B are two separate I2S ports, so B can sit a few samples off A (constant until restart).
#include <driver/i2s_std.h>
#include <RosettaNet.h>
#include <WiFiUdp.h>
#include <meters.h>
#include <phones.h>
#include "pack.h"
WiFiUDP udp; IPAddress peer; uint16_t peerPort = 0; uint32_t peerSeen = 0; bool udpUp = false, wsUp = false; Meters meters; Phones ws(81);

constexpr gpio_num_t PIN_BCK = GPIO_NUM_6, PIN_WS = GPIO_NUM_15, PIN_A = GPIO_NUM_5, PIN_B = GPIO_NUM_7;
constexpr int FRAMES = 180;                       // 1452 bytes a packet: fits one Wi-Fi frame
i2s_chan_handle_t rx[2];
int32_t raw[2][FRAMES * 2];
struct __attribute__((packed)) Packet { char magic[4]; uint32_t seq; uint16_t rate10, frames; int16_t s[FRAMES * 4]; } pkt, *store;
constexpr uint32_t STORE = 2400;                   // packets, in PSRAM
volatile uint32_t head = 0, rate = 0; volatile int32_t peak[4] = {};
bool stream = false; uint32_t t0 = 0, readTo[WEBSOCKETS_SERVER_CLIENT_MAX] = {}, udpAt = 0, usbAt = 0, skipped = 0, worst = 0; uint8_t pairs[WEBSOCKETS_SERVER_CLIENT_MAX] = {};

void openPort(int n, gpio_num_t din) {
  i2s_chan_config_t c = I2S_CHANNEL_DEFAULT_CONFIG((i2s_port_t)n, I2S_ROLE_SLAVE);
  c.dma_desc_num = 16; c.dma_frame_num = FRAMES;  // about 65 ms of slack
  ESP_ERROR_CHECK(i2s_new_channel(&c, nullptr, &rx[n]));
  i2s_std_config_t s = {
    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(48000),
    .slot_cfg = I2S_STD_MSB_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
    .gpio_cfg = { .mclk = I2S_GPIO_UNUSED, .bclk = PIN_BCK, .ws = PIN_WS, .dout = I2S_GPIO_UNUSED, .din = din, .invert_flags = {} },
  };
  ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx[n], &s));
}
void reader(void*) {                              // above loop(): only this one has to be on time
  for (;;) {
    static uint32_t mark = 0, count = 0; size_t got[2] = {0, 0}; for (int n = 0; n < 2; n++) i2s_channel_read(rx[n], raw[n], sizeof raw[n], &got[n], 100);
    if (got[0] != sizeof raw[0] || got[1] != sizeof raw[1]) { rate = count = 0; vTaskDelay(1); continue; }
    if (!count) mark = micros(); else if (count >= 245) { uint32_t t = micros(); rate = (uint64_t)count * FRAMES * 1000000 / (t - mark); mark = t; count = 0; }
    count++;
    int32_t top[4] = {}; uint32_t h = head; Packet& p = store[h % STORE];
    for (int i = 0; i < FRAMES; i++) for (int c = 0; c < 4; c++) {
      int32_t v = (int32_t)((uint32_t)raw[c >> 1][i * 2 + (c & 1)] << 12) >> 12;      // low 20 bits, signed
      if (abs(v) > top[c]) top[c] = abs(v);
      p.s[i * 4 + c] = v >> 4;
    }
    memcpy(p.magic, "S8AU", 4); p.seq = h; p.rate10 = rate / 10; p.frames = FRAMES;
    for (int c = 0; c < 4; c++) if (top[c] > peak[c]) peak[c] = top[c];
    __sync_synchronize(); head = h + 1;
  }
}
// the next packet for someone who has had everything before `at`. Too far behind: go on near the front, the numbers in the packets show the hole
Packet* nextFor(uint32_t& at) {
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
  store = (Packet*)ps_calloc(STORE, sizeof(Packet)); if (!store) for (;;) { Serial.println("no memory: is this an N16R8 board, with OPI PSRAM?"); delay(1000); }
  openPort(0, PIN_A); openPort(1, PIN_B);
  i2s_channel_enable(rx[0]); i2s_channel_enable(rx[1]);
  xTaskCreatePinnedToCore(reader, "reader", 4096, nullptr, 10, nullptr, 1);
  rnet::http.on("/status", HTTP_GET, [] {
    String t = String("up ") + millis() / 1000 + " s, restart reason " + (int)esp_reset_reason() + "\nrate about " + rate + (rate ? "" : " (no clock: is the SP-808 on?)") + "  packets " + head + "  skipped " + skipped + "\n";
    int n = 0; for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) n += pairs[i] != 0; t += String("listeners ") + n + "  program " + (peerPort && millis() - peerSeen < 3000 ? "yes" : "no") + "  screen board " + (meters.there(millis()) ? meters.other.toString() : String("not heard")) + "\n";
    t += String("peaks A ") + meters.level[0] + " " + meters.level[1] + "  B " + meters.level[2] + " " + meters.level[3] + "\nWi-Fi " + WiFi.RSSI() + " dBm  free memory " + ESP.getFreeHeap() + ", least so far " + ESP.getMinFreeHeap() + "  longest round " + worst + " ms\n";
    if (rnet::http.hasArg("clear")) skipped = worst = 0; rnet::http.send(200, "text/plain", t);
  });
  rnet::begin("sp808", "audio_tap", "<<audio_tap>>"); ws.onEvent(onWs);
  t0 = millis();
}

void loop() {
  static uint32_t last = millis(); uint32_t now = millis(); if (now - last > worst) worst = now - last; last = now;
  Packet* p;
  if (stream) { for (int k = 0; k < 8 && (p = nextFor(usbAt)); k++) { pkt = *p; if (Serial.write((uint8_t*)&pkt, sizeof pkt) != sizeof pkt) skipped++; } } else { usbAt = head; rnet::poll(); }      // its text lines would end up in the USB stream
  if (rnet::up && !udpUp) udpUp = udp.begin(8808);
  if (rnet::up && !wsUp) { wsUp = true; ws.start(); }
  if (udpUp && udp.parsePacket() > 0) { peer = udp.remoteIP(); peerPort = udp.remotePort(); peerSeen = now; udp.clear(); }
  if (rnet::up && peerPort && now - peerSeen < 3000) for (int k = 0; k < 8 && (p = nextFor(udpAt)); k++) { pkt = *p; udp.beginPacket(peer, peerPort); udp.write((uint8_t*)&pkt, sizeof pkt); if (!udp.endPacket()) { udpAt--; break; } } else udpAt = head;      // the radio is busy: the same one again next time
  if (wsUp) { Phones::panel = meters.other; ws.loop(); toPhones(); }
  meters.audioSide(rnet::up, now, peak);
  while (Serial.available()) {
    int k = Serial.read();
    if (k == 's') stream = true;
    if (k == 'x') stream = false;
    if (k == 'h' && !stream) rnet::line("h" + Serial.readStringUntil('\n'));
    if (k == 'r' && !stream) for (int i = 0; i < 8; i++)
      Serial.printf("A %08lx %08lx   B %08lx %08lx\n", (unsigned long)raw[0][i * 2], (unsigned long)raw[0][i * 2 + 1], (unsigned long)raw[1][i * 2], (unsigned long)raw[1][i * 2 + 1]);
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
