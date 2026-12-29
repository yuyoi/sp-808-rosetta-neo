// From the raw numbers of the resistive film to a finger on the picture. No Arduino code: test/logic_test.cpp runs it on a PC.
#pragma once
#include <stdint.h>
#include <math.h>
struct Cal { float a = 0, b = 0, c = 0, d = 0, e = 0, f = 0; bool ok = false;                      // x = a rx + b ry + c, y = d rx + e ry + f: any turn, mirror or skew
  // the best fit through n taps (raw -> where the cross was). Refuses a film that is not there, or taps beside the crosses
  bool fit(const float (*r)[2], const float (*s)[2], int n) {
    double S[3][3] = {}, X[3] = {}, Y[3] = {}; ok = false;
    for (int i = 0; i < n; i++) { double v[3] = {r[i][0] / 4096., r[i][1] / 4096., 1}; for (int j = 0; j < 3; j++) { for (int k = 0; k < 3; k++) S[j][k] += v[j] * v[k]; X[j] += v[j] * s[i][0]; Y[j] += v[j] * s[i][1]; } }
    auto det = [](double m[3][3]) { return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]); };
    double D = det(S); if (fabs(D) < 1e-3) return false;
    float o[6]; for (int k = 0; k < 6; k++) { double m[3][3]; for (int i = 0; i < 9; i++) m[i / 3][i % 3] = S[i / 3][i % 3]; for (int i = 0; i < 3; i++) m[i][k % 3] = k < 3 ? X[i] : Y[i]; o[k] = det(m) / D; }
    a = o[0] / 4096; b = o[1] / 4096; c = o[2]; d = o[3] / 4096; e = o[4] / 4096; f = o[5];
    for (int i = 0; i < n; i++) { float x, y; map(r[i][0], r[i][1], x, y); if (hypotf(x - s[i][0], y - s[i][1]) > 12) return false; }
    return ok = true;
  }
  void map(float rx, float ry, float& x, float& y) const { x = a * rx + b * ry + c; y = d * rx + e * ry + f; }
};
// A film lies while the finger comes and goes: the first and last readings are far off. So: three readings in a row that agree make a touch, two empty ones
// end it, and a jump while held only counts when the next reading confirms it.
struct Finger {
  enum Event { NONE, DOWN, MOVE, UP };
  float x = 0, y = 0; bool on = false; int agree = 0, empty = 0; float lx = 0, ly = 0;
  static constexpr float NEAR = 90;                  // of 4096
  Event feed(bool p, float rx, float ry) {
    if (!p) { agree = 0; if (on && ++empty >= 2) { on = false; return UP; } return NONE; }
    empty = 0; bool near = agree && fabsf(rx - lx) < NEAR && fabsf(ry - ly) < NEAR; lx = rx; ly = ry; agree = near ? agree + 1 : 1;
    if (!on) { if (agree < 3) return NONE; on = true; x = rx; y = ry; return DOWN; }
    if (!near) return NONE;
    float k = fabsf(rx - x) + fabsf(ry - y) > 250 ? 1 : .35f; float ox = x, oy = y; x += (rx - x) * k; y += (ry - y) * k; return fabsf(x - ox) + fabsf(y - oy) > 4 ? MOVE : NONE;
  }
};
