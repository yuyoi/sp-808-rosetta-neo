// The phones' line to the panel, for several at once. After the S2000 panel's phones.h: the library waits up to 5 s for a phone that doesn't take its data, and
// one asleep in a pocket then froze the pads of all the others. Here nobody is waited for: a phone that is behind gets the newest picture when it can take it.
// Another web page can not use this line: a browser says where its page came from, and that has to be the panel. The audio board gets the panel's address in `panel`.
#pragma once
#include <WebSocketsServer.h>
#include <WiFi.h>
#include <lwip/sockets.h>
#include "owed.h"
struct Phones : WebSocketsServer {
  inline static IPAddress panel;
  Phones(uint16_t port) : WebSocketsServer(port) {}
  bool behind[WEBSOCKETS_SERVER_CLIENT_MAX] = {}; uint32_t stuck[WEBSOCKETS_SERVER_CLIENT_MAX] = {};
  Owed<String> owed[WEBSOCKETS_SERVER_CLIENT_MAX];
  bool here(int i) { return _clients[i].status == WSC_CONNECTED && _clients[i].tcp; }
  bool takes(int i) {
    int fd = _clients[i].tcp->fd(); if (fd < 0) return false;
    fd_set w; FD_ZERO(&w); FD_SET(fd, &w); timeval no = {0, 0}; if (lwip_select(fd + 1, nullptr, &w, nullptr, &no) > 0) { stuck[i] = 0; return true; }
    if (!stuck[i]) stuck[i] = millis() | 1; else if ((int32_t)(millis() - stuck[i]) > 3000) { _clients[i].tcp->stop(); stuck[i] = 0; }
    return false;
  }
  // The library's own way to send waits up to 10 s for a phone that takes nothing (its pings do that too), and the pads of all the others wait with it.
  // Here a message goes out now or not at all. Only one that is already half out gets 200 ms more, then that phone is cut off: it comes back by itself
  bool half[WEBSOCKETS_SERVER_CLIENT_MAX] = {};                              // the head of a message is out, what is in it still has to follow
  size_t write(WSclient_t* c, uint8_t* out, size_t n) override {
    if (!c || !out || !c->tcp || !c->tcp->connected()) return 0;
    int i = c->num, fd = c->tcp->fd(); if (fd < 0 || i >= WEBSOCKETS_SERVER_CLIENT_MAX) return 0;
    bool rest = half[i]; half[i] = false; if (!rest && !takes(i)) return 0;
    size_t sent = 0; uint32_t t = millis();
    while (sent < n) {
      int r = lwip_send(fd, out + sent, n - sent, MSG_DONTWAIT);
      if (r > 0) { sent += r; t = millis(); continue; }
      if (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK) { c->tcp->stop(); break; }
      if (!sent && !rest) return 0;
      if (millis() - t > 200) { c->tcp->stop(); break; }
      delay(1);
    }
    half[i] = !rest && sent == n && n <= 4 && out[0] & 0x80 && out[1] & 0x7F; return sent;
  }
  void quick(int i) { if (here(i)) _clients[i].tcp->setNoDelay(true); }      // at once, not held back to be sent together with more. Without it the pictures and the sound come in jerks
  void start() {
    static const char* need[] = {""};
    onValidateHttpHeader([](String name, String value) { if (!name.equalsIgnoreCase("Origin")) return true; value.trim(); return value == "http://" + ((uint32_t)panel ? panel : WiFi.localIP()).toString() || value.equalsIgnoreCase("http://sp808-screen.local"); }, need, 0);
    begin(); enableHeartbeat(2500, 2000, 2);
  }
  int count() { int n = 0; for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) n += here(i); return n; }
  // again: this one matters, so whoever is behind gets the newest picture later. Meters are just left out
  void screen(uint8_t* b, size_t n, bool again = true) { for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) if (here(i)) { bool free = takes(i); if (again) behind[i] = !free; if (free) sendBIN(i, b, n); } }
  // text is never left out: who is behind gets it later (`loop`), in the same order
  void tell(String s) { for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) if (here(i)) { if (!owed[i].n && takes(i)) sendTXT(i, s); else owed[i].add(s); } }
  void loop() { WebSocketsServer::loop(); for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) if (!here(i)) half[i] = false, stuck[i] = 0; else takes(i);
    for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) if (owed[i].n) { if (!here(i)) owed[i].clear(); else if (takes(i)) { String s = owed[i].line[0]; owed[i].drop(0); sendTXT(i, s); } } }
  int late() { for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) if (behind[i]) { if (!here(i)) behind[i] = false; else if (takes(i)) { behind[i] = false; return i; } } return -1; }
};
