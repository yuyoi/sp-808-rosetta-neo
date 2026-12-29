// SP-808 colour screen: pins and settings. Board: ESP32-S3-DevKitC-1 N16R8.
#pragma once
#include <Arduino.h>
// ---- screen: 3.0" red board, chip R61509V, 400 x 240, 8 data lines. 3.3 V only. Its LED pin goes to GND = light on.
// DB0-DB6 must stay on GPIO 32-48 and the rest on GPIO 0-31: screen.h writes both groups at once.
#define PIN_TFT_CS    9
#define PIN_TFT_RS    10
#define PIN_TFT_WR    11
#define PIN_TFT_RD    12
#define PIN_TFT_RST   13
static const uint8_t PIN_TFT_DB[8] = {38, 39, 40, 41, 42, 48, 47, 1};
#define TFT_BGR       true    // false if red and blue are swapped
// ---- the picture comes in over the 50-pin option connector (CN6): Rosetta writes the same bytes it gives the old LCD to the option port (CS4, 0x800000 / 0x800001, A0 = D/I).
// 5 V: EVERY line goes through 1k, with 2.2k from there to GND (= 3.4 V at most). All on GPIO 0-31, so one register read gets the whole bus.
struct TapPin { uint8_t gpio, cn6; const char* name; };
// The order follows the built board: the dividers are placed so that the resistor legs reach the connector. D8 to D15 have to stay the first eight here.
static const TapPin TAP[11] = {{4, 21, "D8"}, {16, 22, "D9"}, {5, 23, "D10"}, {17, 24, "D11"}, {6, 25, "D12"}, {18, 26, "D13"}, {7, 27, "D14"},
  {8, 28, "D15"}, {14, 38, "WR"}, {15, 29, "A0"}, {3, 34, "CS4"}};
#define PIN_WR  14
#define PIN_DI  15
#define PIN_CS  3
#define PIN_RD  2          // CN6 pin 36: low = the SP-808 reads. Only for the way back, it is not in the wire test
#define PIN_BUTTON 0          // the BOOT button: next colour theme, held 1 s: wire test
