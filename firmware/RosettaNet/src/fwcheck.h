// Is this file a program for THIS board? No hardware access, so test/fwcheck_test.cpp runs it on the PC with the real files.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
struct FwCheck {
  const char* mark; size_t len, hit = 0; bool found = false;       // mark = "<<sp808_panel>>": every program carries its own name
  explicit FwCheck(const char* m) : mark(m), len(strlen(m)) {}
  void reset() { hit = 0; found = false; }
  // image magic, chip 9 = ESP32-S3, and the app header that a bootloader or a full dump does not have there
  static bool isApp(const uint8_t* b, size_t n) { return n >= 36 && b[0] == 0xE9 && b[12] == 9 && b[32] == 0x32 && b[33] == 0x54 && b[34] == 0xCD && b[35] == 0xAB; }
  void feed(const uint8_t* b, size_t n) {                           // the name may be split over two pieces. It starts with "<<" and has no other '<'
    for (size_t i = 0; i < n && !found; i++) {
      if (b[i] == (uint8_t)mark[hit]) { if (++hit == len) found = true; }
      else if (b[i] == '<') hit = hit == 2 ? 2 : 1;
      else hit = 0;
    }
  }
};
