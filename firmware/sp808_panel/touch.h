// The resistive film of the 3.0" screen. It hangs on four of the picture lines: X between DB6 and RS, Y between DB7 and WR. With CS high the screen ignores
// them, so between two pictures they can measure. Only called from loop(), like everything that draws. Afterwards the lines are the screen's again.
#pragma once
#include "screen.h"
#include "finger.h"
#include <Preferences.h>
namespace touch {
static Cal cal; static Finger finger; static bool pressed = false; static int rx = 0, ry = 0; static uint32_t tookUs = 0;
static const int XP = PIN_TFT_DB[6], XM = PIN_TFT_RS, YP = PIN_TFT_DB[7], YM = PIN_TFT_WR;                // read on RS (GPIO 10) and DB7 (GPIO 1): ADC 1, which works with Wi-Fi on
static void load(uint8_t way) { Preferences p; p.begin("touch", true); Cal c; char k[4] = {'c', char('0' + way), 0}; if (p.getBytes(k, &c, sizeof c) == sizeof c) cal = c; else cal = Cal(); p.end(); }     // one set per way the screen is mounted
static void save(uint8_t way) { Preferences p; p.begin("touch", false); char k[4] = {'c', char('0' + way), 0}; p.putBytes(k, &cal, sizeof cal); p.end(); }
static int axis(int a, int b, int sense, int other) {
  pinMode(sense, INPUT); pinMode(other, INPUT); pinMode(a, OUTPUT); digitalWrite(a, HIGH); pinMode(b, OUTPUT); digitalWrite(b, LOW); delayMicroseconds(60);
  int v[5]; for (int& s : v) s = analogRead(sense); for (int i = 1; i < 5; i++) for (int k = i; k && v[k] < v[k - 1]; k--) { int t = v[k]; v[k] = v[k - 1]; v[k - 1] = t; } return (v[1] + v[2] + v[3]) / 3;
}
static bool touching() {                              // Y film to GND, the X film pulled up: pressed = pulled down through the film
  pinMode(XM, INPUT); pinMode(YM, INPUT); pinMode(YP, OUTPUT); digitalWrite(YP, LOW); pinMode(XP, INPUT_PULLUP); delayMicroseconds(60); return !digitalRead(XP);
}
static Finger::Event read(PinBus& bus) {              // a new event? then finger.x / y are raw, at() gives the place on the picture
  uint32_t t = micros(); bus.idle(); pressed = touching();
  if (pressed) { rx = axis(XP, XM, YP, YM); ry = axis(YM, YP, XM, XP); pressed = touching(); }       // still there after measuring? otherwise the numbers are half a lift
  for (int p : {XP, XM, YP, YM}) pinMode(p, OUTPUT);
  bus.idle(); bus.drive(); tookUs = micros() - t; return finger.feed(pressed, rx, ry);
}
static void at(int& x, int& y) { float a, b; cal.map(finger.x, finger.y, a, b); x = constrain((int)a, 0, 399); y = constrain((int)b, 0, 239); }
}
