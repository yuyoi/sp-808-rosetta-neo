// SP-808 audio tap: reads two of the three option-slot stereo pairs (CN6) and sends them to the PC over USB or Wi-Fi.
// ESP32-S3. All five lines are 5 V: 1k from the line to the ESP pin, 2.2k from that pin to GND. The ESP only listens.
//   CN6 41 EBCK -> GPIO 6    CN6 39 ELRCK -> GPIO 15    CN6 45 EDA0 (A) -> GPIO 5    CN6 46 EDA1 (B) -> GPIO 7    CN6 37, 44 GND
// The OP1 board straps its converters (AK4324, DIF = 001) to 20 bit, right justified, LRCK high = left. Expected BCK = 64 fs.
// Serial (USB): one status line per second. 's' = stream packets, 'x' = back to text, 'r' = print raw words.
// Wi-Fi: "home<TAB>name<TAB>password" over USB, once. Updates: http://sp808.local. Audio: send any UDP packet to port 8808 once a second.
// Packet: "S8AU", u32 number, u16 rate/10, u16 frames, then frames x (A L, A R, B L, B R) as int16, all little endian.
// Known limit: A and B are two separate I2S ports, so B can sit a few samples off A (constant until restart).
#include <driver/i2s_std.h>
#include <RosettaNet.h>
#include <WiFiUdp.h>
WiFiUDP udp; IPAddress peer; uint16_t peerPort = 0; uint32_t peerSeen = 0; bool udpUp = false;

constexpr gpio_num_t PIN_BCK = GPIO_NUM_6, PIN_WS = GPIO_NUM_15, PIN_A = GPIO_NUM_5, PIN_B = GPIO_NUM_7;
constexpr int FRAMES = 180;                       // 1452 bytes a packet: fits one Wi-Fi frame
i2s_chan_handle_t rx[2];
int32_t raw[2][FRAMES * 2];
struct __attribute__((packed)) Packet { char magic[4]; uint32_t seq; uint16_t rate10, frames; int16_t s[FRAMES * 4]; } pkt;
bool stream = false;
uint32_t seq = 0, frames = 0, lost = 0, t0 = 0, rate = 0;
int32_t peak[4];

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

void setup() {
  Serial.setTxBufferSize(16384);
  Serial.begin(115200);
  openPort(0, PIN_A); openPort(1, PIN_B);
  i2s_channel_enable(rx[0]); i2s_channel_enable(rx[1]);
  rnet::begin("sp808", "audio_tap", "<<audio_tap>>");
  t0 = millis();
}

void loop() {
  size_t got[2] = {0, 0};
  for (int n = 0; n < 2; n++) i2s_channel_read(rx[n], raw[n], sizeof raw[n], &got[n], 100);
  bool ok = got[0] == sizeof raw[0] && got[1] == sizeof raw[1];
  if (ok) {
    for (int i = 0; i < FRAMES; i++) for (int c = 0; c < 4; c++) {
      int32_t v = (int32_t)((uint32_t)raw[c >> 1][i * 2 + (c & 1)] << 12) >> 12;   // low 20 bits, signed
      if (abs(v) > peak[c]) peak[c] = abs(v);
      pkt.s[i * 4 + c] = v >> 4;
    }
    memcpy(pkt.magic, "S8AU", 4); pkt.seq = seq++; pkt.rate10 = rate / 10; pkt.frames = FRAMES;
    frames += FRAMES;
    if (stream && Serial.write((uint8_t *)&pkt, sizeof pkt) != sizeof pkt) lost++;
    if (peerPort && millis() - peerSeen < 3000) {
      udp.beginPacket(peer, peerPort); udp.write((uint8_t *)&pkt, sizeof pkt);
      if (!udp.endPacket()) lost++;
    }
  }
  if (!stream) rnet::poll();      // its text lines would end up in the USB stream
  if (!udpUp && rnet::up) udpUp = udp.begin(8808);
  if (udpUp && udp.parsePacket() > 0) { peer = udp.remoteIP(); peerPort = udp.remotePort(); peerSeen = millis(); udp.clear(); }
  while (Serial.available()) {
    int k = Serial.read();
    if (k == 's') stream = true;
    if (k == 'x') stream = false;
    if (k == 'h' && !stream) rnet::line("h" + Serial.readStringUntil('\n'));
    if (k == 'r' && !stream) for (int i = 0; i < 8; i++)
      Serial.printf("A %08lx %08lx   B %08lx %08lx\n", (unsigned long)raw[0][i * 2], (unsigned long)raw[0][i * 2 + 1], (unsigned long)raw[1][i * 2], (unsigned long)raw[1][i * 2 + 1]);
  }
  uint32_t dt = millis() - t0;
  if (dt >= 1000) {
    rate = (uint64_t)frames * 1000 / dt;
    if (!stream) {
      if (!frames) Serial.println("NO CLOCK: nothing on BCK / LRCK (CN6 41 / 39)");
      else Serial.printf("rate about %lu   peak %%: A %ld %ld   B %ld %ld   not sent %lu\n", (unsigned long)rate,
        (long)(peak[0] / 5243), (long)(peak[1] / 5243), (long)(peak[2] / 5243), (long)(peak[3] / 5243), (unsigned long)lost);
      if (udpUp) Serial.println("wifi " + WiFi.localIP().toString());
    }
    frames = 0; t0 = millis(); memset(peak, 0, sizeof peak);
  }
}
