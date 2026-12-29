// The phones' line to the panel, for several at once. After the S2000 panel's phones.h: the library waits up to 5 s for a phone that doesn't take its data, and
// one asleep in a pocket then froze the pads of all the others. Here nobody is waited for: a phone that is behind gets the newest picture when it can take it.
// Another web page can not use this line: a browser says where its page came from, and that has to be this panel.
#pragma once
#include <WebSocketsServer.h>
#include <WiFi.h>
#include <lwip/sockets.h>
struct Phones : WebSocketsServer {
  Phones(uint16_t port) : WebSocketsServer(port) {}
  bool behind[WEBSOCKETS_SERVER_CLIENT_MAX] = {}; uint32_t stuck[WEBSOCKETS_SERVER_CLIENT_MAX] = {};
  bool here(int i) { return _clients[i].status == WSC_CONNECTED && _clients[i].tcp; }
  bool takes(int i) {
    int fd = _clients[i].tcp->fd(); if (fd < 0) return false;
    fd_set w; FD_ZERO(&w); FD_SET(fd, &w); timeval no = {0, 0}; if (lwip_select(fd + 1, nullptr, &w, nullptr, &no) > 0) { stuck[i] = 0; return true; }
    if (!stuck[i]) stuck[i] = millis() | 1; else if (millis() - stuck[i] > 3000) { _clients[i].tcp->stop(); stuck[i] = 0; }
    return false;
  }
  void start() {
    static const char* need[] = {""};
    onValidateHttpHeader([](String name, String value) { if (!name.equalsIgnoreCase("Origin")) return true; value.trim(); return value == "http://" + WiFi.localIP().toString() || value.equalsIgnoreCase("http://sp808-screen.local"); }, need, 0);
    begin(); enableHeartbeat(2500, 2000, 2);
  }
  int count() { int n = 0; for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) n += here(i); return n; }
  void screen(uint8_t* b, size_t n) { for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) if (here(i)) { behind[i] = !takes(i); if (!behind[i]) sendBIN(i, b, n); } }
  void tell(String s) { for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) if (here(i) && takes(i)) sendTXT(i, s); }
  int late() { for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) if (behind[i]) { if (!here(i)) behind[i] = false; else if (takes(i)) { behind[i] = false; return i; } } return -1; }
};
