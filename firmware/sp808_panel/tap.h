// Listens to the LCD bus (80 type: /WR low = the SP-808 writes). Core 1 only reads the pins, everything else runs on core 0.
// It drives the eight data lines only while the SP-808 reads its answer (see `answer`), through the 1k resistors. Boot ROM: 3 wait states on this bus, so a write should last ~250 ns; `shortest` shows what it really is.
#pragma once
#include <soc/gpio_reg.h>
#include <driver/dedic_gpio.h>
#include <hal/dedic_gpio_cpu_ll.h>
#include "config.h"
#include "receipt.h"
#include "rawgate.h"
namespace tap {
constexpr uint32_t RING = 4096;
static uint32_t ring[RING];
static volatile uint32_t head = 0, tail = 0, writes = 0, lost = 0, foreign = 0, shortest = 0xFFFFFFFF, ones = 0, zeros = 0;
static volatile bool hold = false;                   // an update writes the flash: this core has to stand still for that
constexpr uint32_t WR = 1u << PIN_WR, DI = 1u << PIN_DI, CS = 1u << PIN_CS;

static inline void IRAM_ATTR breathe() {
  portENABLE_INTERRUPTS(); __asm__ __volatile__("nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop"); while (hold) vTaskDelay(10); portDISABLE_INTERRUPTS();
}
// HWR on the 50-pin plug carries every write of the CPU, also those to the sound chips, one right after the other. So this loop only takes a
// break right after a picture byte (CS low): the next one is ~45 us away. Without any picture byte it takes one every 2 ms.
// /WR is watched through a "dedicated GPIO" (one CPU cycle, the normal way takes ~20), the bus is read once, in the middle of the pulse.
constexpr uint32_t GAP = 1u << 31;                   // bytes were lost before this one
static volatile uint32_t mid = 0, took = 0;          // CPU cycles from the edge to the start of the reading, and until it was done (longest)
static volatile uint32_t late = 0;                   // /WR was high again before the reading was done: not trusted, but kept
static inline __attribute__((always_inline)) bool high() { return dedic_gpio_cpu_ll_read_in() & 1; }
// ---- the way back: MIDI bytes for the SP-808. The patched OS writes a question to the slot, once per picture line, and reads four bytes at once; the last two
// count. C0 = anything there? (A4 / A5, changes with every byte), C1 = the byte, C2 = the byte inverted, C3 = got it. Nothing to say = nothing is driven.
constexpr uint32_t OUTQ = 512;
static volatile uint8_t outq[OUTQ]; static volatile uint32_t outHead = 0, outTail = 0, asked = 0, answered = 0, taken = 0;
static uint32_t spread[256], DATA = 0, Q = 0;        // a byte as GPIO bits; all eight lines; the lines of C0
static volatile bool flush = false;                  // forget what is waiting
static bool reserved = false;                        // an OS update is going in: nobody else may talk in between
static bool put(uint8_t b) { uint32_t h = outHead; if (h - outTail >= OUTQ) return false; outq[h & (OUTQ - 1)] = b; __sync_synchronize(); outHead = h + 1; return true; }
// Everybody else's MIDI. An update for the SP-808 (F0 7D 08 10 ..) is cut off here: those only come from osupdate.h, after /os looked at the signature
static RawGate gate;
static bool send(uint8_t b) { if (reserved) return false; int x = gate.look(b); if (x < 0) return true; if (!put(x)) return false; gate.sent(b); return true; }
static uint32_t room() { return OUTQ - (outHead - outTail); }
static void IRAM_ATTR answer(uint32_t q) {
  static DRAM_ATTR Receipt r; uint32_t n = outTail;
  if (q == 0) { asked = asked + 1; if (flush) { outTail = n = outHead; r.ever = r.twice = 0; flush = false; } }
  if (n == outHead) return;
  r.ask(q); if (q == 3) { if (r.got()) { outTail = n + 1; taken = taken + 1; } return; }
  uint8_t b = outq[n & (OUTQ - 1)], a = q == 0 ? 0xA4 | r.seq : q == 1 ? b : (uint8_t)~b;
  REG_WRITE(GPIO_OUT_W1TS_REG, spread[a]); REG_WRITE(GPIO_OUT_W1TC_REG, spread[a ^ 255]);      // ready, but not on the wires yet
  const uint32_t us = ESP.getCpuFreqMHz(); uint32_t t = ESP.getCycleCount(), done = 0; bool gave = false;
  while (ESP.getCycleCount() - t < 10 * us) {
    uint32_t in = dedic_gpio_cpu_ll_read_in();       // bit 0 = WR, 1 = CS, 2 = RD
    if (!(in & 3)) break;                            // the next write is already there: back to listening
    if (!(in & 6)) {                                 // it reads: hold the lines until the slot is left, never into a write
      REG_WRITE(GPIO_ENABLE_W1TS_REG, DATA); uint32_t u = ESP.getCycleCount();
      while ((dedic_gpio_cpu_ll_read_in() & 3) == 1 && ESP.getCycleCount() - u < 4 * us) {}
      REG_WRITE(GPIO_ENABLE_W1TC_REG, DATA); gave = true; done = ESP.getCycleCount();
    } else if (gave && ESP.getCycleCount() - done > us / 2) break;
  }
  if (gave) { answered = answered + 1; r.read(q); }
}
static void IRAM_ATTR task(void*) {
  static const int pin[3] = {PIN_WR, PIN_CS, PIN_RD}; dedic_gpio_bundle_config_t c = {}; c.gpio_array = pin; c.array_size = 3; c.flags.in_en = 1; dedic_gpio_bundle_handle_t h0;
  ESP_ERROR_CHECK(dedic_gpio_new_bundle(&c, &h0));   // belongs to the core it was made on; the only one here, so it is bits 0-2
  uint32_t last = ESP.getCycleCount(); const uint32_t quiet = 2000u * ESP.getCpuFreqMHz(); bool gap = false;
  const uint32_t question = Q, one = spread[1], two = spread[2];
  uint32_t o = 0, z = 0, w = 0, f = 0, lt = 0, tk = 0, sh = 0xFFFFFFFF;                // counted here, written out in the breaks: every cycle counts, writes come in rows
  auto count = [&]() __attribute__((always_inline)) { ones = ones | o; zeros = zeros | z; writes = writes + w; foreign = foreign + f; late = late + lt; if (tk > took) took = tk; if (sh < shortest) shortest = sh;
    o = z = w = f = lt = tk = 0; sh = 0xFFFFFFFF; };
  portDISABLE_INTERRUPTS();
  for (;;) {
    if (!high()) {
      uint32_t t = ESP.getCycleCount(); for (uint32_t m = mid; m && ESP.getCycleCount() - t < m;) {}
      uint32_t v = REG_READ(GPIO_IN_REG); bool ok = !high(); uint32_t e = ESP.getCycleCount() - t;
      while (!high() && ESP.getCycleCount() - t < 5000) {}
      uint32_t k = ESP.getCycleCount() - t;
      if (k < 5000) {                                // longer: no SP-808 there, the resistors hold the line low
        o |= v; z |= ~v; w++;
        if (v & CS) { f++; continue; }
        if (!(v & DI) && (v & question) == question) { answer((v & one ? 1 : 0) | (v & two ? 2 : 0)); continue; }     // a question, no picture byte
        if (k < sh) sh = k;
        if (!ok) lt++;
        if (e > tk) tk = e;
        uint32_t h = head;
        if (h - tail < RING) { ring[h & (RING - 1)] = gap ? v | GAP : v & ~GAP; __sync_synchronize(); head = h + 1; gap = false; } else { lost = lost + 1; gap = true; }
        count(); breathe(); last = ESP.getCycleCount(); continue;
      }
    }
    if (ESP.getCycleCount() - last > quiet) { count(); breathe(); last = ESP.getCycleCount(); }
  }
}
static bool next(bool& data, uint8_t& d, bool& gap) {
  if (tail == head) return false;
  uint32_t v = ring[tail & (RING - 1)]; __sync_synchronize(); tail = tail + 1;
  data = v & DI; gap = v & GAP; d = 0;
  for (int i = 0; i < 8; i++) d |= (v >> TAP[i].gpio & 1) << i;
  return true;
}
static void begin() {
  for (auto& p : TAP) { static_assert(PIN_WR < 32 && PIN_DI < 32 && PIN_CS < 32, "GPIO 0-31 only"); pinMode(p.gpio, INPUT); }
  pinMode(PIN_RD, INPUT); for (int b = 0; b < 256; b++) { spread[b] = 0; for (int i = 0; i < 8; i++) if (b >> i & 1) spread[b] |= 1u << TAP[i].gpio; }
  DATA = spread[255]; Q = spread[0xC0];
  send(0xFD);                                        // means nothing in MIDI: after a restart of the ESP alone the A4 / A5 may be out of step, then this one gets lost
  gpio_pullup_en((gpio_num_t)PIN_WR);                // no cable: /WR rests high, nothing is read
  xTaskCreatePinnedToCore(task, "tap", 2048, nullptr, 20, nullptr, 1);
}
}
