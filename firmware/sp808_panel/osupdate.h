// The SP-808's own OS over Wi-Fi: sends a .wup file (tools/wu_pack.py) block by block into the SP-808 as MIDI SysEx, and follows the 12 status bytes its receiver
// shows (os_patch.py, WU). YES is pressed on the unit, never here; from v2.23 on LAB > UPDATE: AUTO lets the unit say it itself after 10 s. The unit checks everything before it writes; this side only sends, waits and sends again.
// No Arduino code: test/osupdate_test.cpp runs it on a PC against the reference receiver.
#pragma once
#include <stddef.h>
#include <stdint.h>
struct OsUpdate {
  enum Step : uint8_t { OFF, START, ASK, SEND, END, WRITE, DONE, FAILED };
  enum Why : uint8_t { W_NONE, W_BASE, W_NO, W_TIME, W_DATA, W_IMAGE, W_ABORT, W_BUSY, W_FORMAT, W_SAVE, W_SILENT = 20, W_LOST, W_GONE, W_USER };      // 1-9 as the unit says it
  static constexpr int MAXF = 1200, LONGEST = 231; static constexpr uint32_t AGAIN = 1500, FIRST = 5000, PATIENCE = 40000;
  const uint8_t* d = nullptr; uint32_t from[MAXF + 1]; int n = 0, at = 0, tries = 0, resent = 0; Step step = OFF; uint8_t why = 0; uint32_t sentAt = 0, movedAt = 0; bool out = false, old = false, whole = false;      // whole: both halves of crc are from this try
  uint8_t st = 0, err = 0, look = 0; uint16_t want = 0; uint32_t crc = 0, made = 0; bool half = false;     // what the unit says. In state 2 want = seconds until it starts by itself, 0 = it waits for a finger
  bool bye = false;                                                                    // tell the unit to stop
  bool busy() const { return step > OFF && step < DONE; }
  int blocks() const { return n - 2; }
  // the file as it is, frames one after the other. false = not an update
  bool open(const uint8_t* p, size_t len) {
    if (busy()) return false; n = 0; step = OFF; size_t i = 0;
    while (i < len) { size_t a = i; if (n >= MAXF || len - i < 6 || p[i] != 0xF0 || p[i + 1] != 0x7D || p[i + 2] != 8 || p[i + 3] != 0x10) return false;
      for (i++; i < len && p[i] < 0x80; i++) {} if (i >= len || p[i++] != 0xF7 || i - a > LONGEST) return false; from[n++] = a; }
    from[n] = len; if (n < 3) return false; d = p; return true;
  }
  void stop() { if (busy() && step < WRITE) { fail(W_USER); bye = true; tries = 0; } }
  void start(uint32_t t) { bye = false; at = tries = resent = 0; why = 0; out = whole = half = false; movedAt = t; old = st & 0x80; step = START; }
  void fail(uint8_t w) { why = w; step = FAILED; }
  // one snapshot of the SP-808 (8 bytes)
  void heard(const uint8_t* s, uint32_t t) {
    int k = s[0] & 7; if (!k) return;
    if (k > 2 || s[1] != 0xE0) { look = 0; if (st) { st = 0; gone(t); } if (step == WRITE && t - movedAt > 3000) step = DONE; return; }      // an ordinary one: no update on the unit
    if (look < 2 && ++look < 2) return;                                                // one could be chance: an ordinary k = 1 with the clock at E0h
    if (k == 2) { whole = half; crc = (crc & 0xFFFF0000) | s[2] << 8 | s[3]; made = (uint32_t)s[4] << 24 | s[5] << 16 | s[6] << 8 | s[7]; return; }
    uint8_t was = st; st = s[2]; err = s[3]; uint16_t w = s[4] << 8 | s[5]; crc = (crc & 0xFFFF) | (uint32_t)s[6] << 24 | (uint32_t)s[7] << 16; half = st > 1; if (st != was || w != want) movedAt = t; want = w; if (!busy()) return;
    if (st == 0x80 && !err) return;                                                    // a new START is just being looked at
    if (st == 0x80) { if (step != START || !old || (tries > 1 && !out && t - sentAt > 1000)) fail(err ? err : W_LOST); return; } old = false;
    if (step == START && (st == 1 || st == 2)) step = ASK;
    if ((step == START || step == ASK) && st == 3) { step = SEND; at = 1; tries = 0; out = false; return; }      // want can still be the seconds here
    if (step == SEND && st == 3 && want + 1 > at && want <= at) { at = want + 1; tries = 0; out = false; if (at > blocks()) { step = END; at = n - 1; } }
    if ((step == SEND || step == END) && st >= 4) { step = WRITE; movedAt = t; }
  }
  void gone(uint32_t t) { if (step == ASK || step == SEND) fail(W_GONE); else if (step == END) { step = WRITE; movedAt = t; } }      // after END it may write so soon that states 4 and 5 were not seen
  // the next frame to send, if there is one now. idle = everything given before is in the SP-808
  bool next(uint32_t t, bool idle, const uint8_t*& p, size_t& len) {
    static const uint8_t ABORT[] = {0xF0, 0x7D, 8, 0x10, 0, 4, 0, 0, 0x10, 0x5C, 0xF7}; if (bye && step == FAILED && tries && !(st > 0 && st < 4)) bye = false;
    if (bye && idle && (!tries || t - sentAt >= 700)) { if (tries++ >= 8) { bye = false; return false; } sentAt = t; p = ABORT; len = sizeof ABORT; return true; }      // until the unit says so
    if (!busy() || !idle) return false; if (out) { out = false; sentAt = t; }            // the last one just went in
    if (step == ASK) return false;
    if (step == WRITE) { if (st != 4 && t - movedAt > 180000) fail(W_GONE); return false; }
    if (tries && t - sentAt < (step == START ? FIRST : AGAIN)) return false;              // a START too many would ask the question again later
    if (tries >= (step == START ? 5 : 20)) { fail(step == START && !st ? W_SILENT : W_LOST); return false; }
    if (tries) resent++; tries++; out = true; p = d + from[at]; len = from[at + 1] - from[at]; return true;
  }
  const char* text() const {
    static const char* const S[] = {"nothing", "asking the SP-808", "press YES on the SP-808", "sending", "the SP-808 checks it", "the SP-808 writes it, do not switch it off", "done, the SP-808 is back", ""};
    if (step == ASK && st == 1) return "the SP-808 looks at its own version"; if (step == ASK && st == 2 && want) return "it starts by itself in a few seconds, NO stops it"; if (step != FAILED) return S[step];
    switch (why) { case W_BASE: return "made for another version, nothing was changed"; case W_NO: return "NO was pressed, nothing was changed"; case W_TIME: return "too slow, nothing was changed"; case W_DATA: case W_IMAGE: return "the file is damaged, nothing was changed";
      case W_ABORT: case W_USER: return "stopped, nothing was changed"; case W_BUSY: return "stop the music and go to the home menu first"; case W_FORMAT: return "this file needs a newer OS"; case W_SAVE: return "the song could not be saved, nothing was changed"; case W_SILENT: return "this OS can not update over Wi-Fi yet"; case W_LOST: return "the blocks do not arrive, nothing was changed"; }
    return "the SP-808 was switched off, nothing was changed";
  }
};
