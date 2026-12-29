// SP-808 ESP 2, step 1: are the audio clocks and the three direct out pairs there? It only listens, it never drives a line.
// USB serial: one line per second, "?" = who is this. Light: purple = alive, no clocks. Green = both clocks run. White on top = data moves too.
#include <driver/pulse_cnt.h>
struct Line { const char* name; int gpio; int cn6; };
static const Line LINES[] = {{"ELRCK", 15, 39}, {"EBCK", 6, 41}, {"EDA0", 5, 45}, {"EDA1", 7, 46}, {"EDA2", 4, 47}};   // same as DIV in wiring.py
static constexpr int N = 5;
static float hz[N];

// rising edges in a short window. 16 bit counter: 8 ms at 3 MHz = 24000
static float measure(int gpio, int ms) {
  pcnt_unit_config_t u = {}; u.high_limit = 32767; u.low_limit = -1; pcnt_unit_handle_t h; if (pcnt_new_unit(&u, &h) != ESP_OK) return -1;
  pcnt_chan_config_t c = {}; c.edge_gpio_num = gpio; c.level_gpio_num = -1; pcnt_channel_handle_t ch; float r = -1;
  if (pcnt_new_channel(h, &c, &ch) == ESP_OK) {
    pcnt_channel_set_edge_action(ch, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_HOLD);
    pcnt_unit_enable(h); pcnt_unit_clear_count(h); pcnt_unit_start(h); uint32_t t = micros(); delay(ms); int n = 0; pcnt_unit_get_count(h, &n); t = micros() - t;
    pcnt_unit_stop(h); pcnt_unit_disable(h); pcnt_del_channel(ch); r = n * 1e6f / t;
  }
  pcnt_del_unit(h); return r;
}
void setup() {
  Serial.begin(115200); Serial.setTxTimeoutMs(0);
  for (auto& l : LINES) pinMode(l.gpio, INPUT);
}
void loop() {
  for (int i = 0; i < N; i++) hz[i] = measure(LINES[i].gpio, i == 0 ? 100 : 8);
  bool clocks = hz[0] > 20000 && hz[0] < 100000 && hz[1] > 500000; bool data = hz[2] > 1000 || hz[3] > 1000 || hz[4] > 1000;
  rgbLedWrite(48, clocks && data ? 12 : clocks ? 0 : 6, clocks ? 12 : 0, clocks && data ? 12 : clocks ? 0 : 10);
  while (Serial.available()) if (Serial.read() == '?') Serial.println("SP-808 ESP 2, audio test 1");
  for (int i = 0; i < N; i++) Serial.printf("%s (pin %d) %.0f Hz%s", LINES[i].name, LINES[i].cn6, hz[i], i < N - 1 ? "   " : "");
  if (clocks) Serial.printf("   = %.1f bits per sample frame", hz[1] / hz[0]);
  Serial.println(clocks ? data ? "   CLOCKS + DATA" : "   CLOCKS, no data" : "   no clocks"); delay(800);
}
