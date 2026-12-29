// House Wi-Fi + new programs over Wi-Fi, for both ESPs in the SP-808. After the S2000 panel's home.h and fwupdate.h.
// Login: over USB serial, once: home<TAB>name<TAB>password   ("home<TAB>clear" forgets it). Kept in the ESP's settings, never in the code.
// Update: http://<name>.local/update in a browser, or build.ps1 -Wifi <name>.local. The new program goes in the other slot and is kept only
// after 15 s of running with Wi-Fi up. If it crashes before that, or the power goes, the old one starts again.
#pragma once
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>
#include "fwcheck.h"
#include "lock.h"
extern "C" bool verifyRollbackLater() { return true; }   // the core would approve a new program before it has done anything

namespace rnet {
static WebServer http(80);
static const char *host = "", *prog = ""; static String ssid, pass, error; static FwCheck* chk = nullptr;
static bool up = false, trying = false, good = false, running = false; static uint32_t since = 0, restartAt = 0;
static void (*onUpdate)(int kb) = nullptr;               // kb so far, -1 = it failed: go on as before
static const char VERSION[] = __DATE__ " " __TIME__;
static const char FORM[] PROGMEM = R"H(<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>__PROG__</title>
<style>body{margin:0;padding:20px;background:#15171c;color:#e8e6e0;font:17px system-ui,sans-serif;max-width:480px}input,button{display:block;width:100%;box-sizing:border-box;margin:14px 0;padding:14px;font:inherit;color:inherit;background:#262a33;border:1px solid #3a404c;border-radius:6px}button{background:#5adc8c;color:#10130f}button:disabled{opacity:.4}progress{width:100%;height:20px}</style>
<h2>Update __PROG__</h2><p>Running now: __VER__ (__SLOT__)</p><input type=file id=f><button id=go disabled>Install</button><progress id=p max=1 value=0></progress><p id=s>Pick __PROG__.ino.bin</p>
<script>function $(i){return document.getElementById(i)}$('f').onchange=function(){$('go').disabled=!$('f').files.length};
$('go').onclick=function(){var x=new XMLHttpRequest,d=new FormData;d.append('f',$('f').files[0]);$('go').disabled=true;$('s').textContent='Installing. Leave the power on.';
x.upload.onprogress=function(e){$('p').value=e.loaded/e.total};x.onload=function(){$('s').textContent=x.responseText;$('go').disabled=x.status==200};
x.onerror=function(){$('s').textContent='Lost the connection. The old version is still there.';$('go').disabled=false};
x.open('POST','/update');x.setRequestHeader('X-Rosetta','1');x.send(d)}</script></html>)H";

static const char* slot() { const esp_partition_t* p = esp_ota_get_running_partition(); return p ? p->label : "?"; }
static void fail(const String& why) { error = why; if (running) Update.abort(); running = false; if (onUpdate) onUpdate(-1); }
static void chunk() {
  feedLoopWDT();
  HTTPUpload& u = http.upload(); static bool first; static lock::Sum sum;
  if (u.status == UPLOAD_FILE_START) {
    error = ""; good = false; first = true; chk->reset(); sum.start();
    if (http.header("X-Rosetta") != "1") { error = "Use the update page."; return; }        // a web page elsewhere can not send this header
    if (onUpdate) onUpdate(0);
    if (Update.begin(UPDATE_SIZE_UNKNOWN)) running = true; else fail(Update.errorString());
  } else if (u.status == UPLOAD_FILE_WRITE && running) {
    if (first && !FwCheck::isApp(u.buf, u.currentSize)) { fail(String("That is not an update file. Pick ") + prog + ".ino.bin."); return; }
    first = false; chk->feed(u.buf, u.currentSize); sum.feed(u.buf, u.currentSize);
    if (Update.write(u.buf, u.currentSize) != u.currentSize) { fail(Update.errorString()); return; }
    if (onUpdate) onUpdate(u.totalSize / 1024);
  } else if (u.status == UPLOAD_FILE_END && running) {
    if (first) fail("The file is empty.");
    else if (!chk->found) fail(String("That program is for the other ESP. Pick ") + prog + ".ino.bin.");
    else if (!sum.good(http.header("X-Sign"))) fail("This ESP is locked: the update is not signed with its owner's key.");
    else if (Update.end(true)) { good = true; running = false; }                            // checks the whole image first
    else fail(Update.errorString());
  } else if (u.status == UPLOAD_FILE_ABORTED && running) fail("Cut off");
}
static void connect() { if (ssid.length()) { trying = true; since = millis(); WiFi.begin(ssid.c_str(), pass.c_str()); } }
static void load() { Preferences p; p.begin("home", true); ssid = p.getString("s", ""); pass = p.getString("p", ""); p.end(); }
// mark = "<<program>>", name = the program without the marks
static void begin(const char* hostname, const char* name, const char* mark, void (*cb)(int) = nullptr) {
  esp_task_wdt_config_t dog = {.timeout_ms = 20000, .idle_core_mask = 1, .trigger_panic = true}; esp_task_wdt_reconfigure(&dog); enableLoopWDT();      // loop() stands still for 20 s: start again, nobody can reach the reset button in there
  static FwCheck c(mark); chk = &c; host = hostname; prog = name; onUpdate = cb;
  Serial.printf("%s %s, built %s, in %s\n", mark, host, VERSION, slot());
  static const char* keep[] = {"X-Rosetta", "X-Sign"}; http.collectHeaders(keep, 2); lock::load();
  auto page = [] { String p = FPSTR(FORM); p.replace("__PROG__", prog); p.replace("__VER__", VERSION); p.replace("__SLOT__", slot()); http.send(200, "text/html", p); };
  http.on("/", HTTP_GET, page); http.on("/update", HTTP_GET, page);
  http.on("/update", HTTP_POST, [] {
    if (good) { http.send(200, "text/plain", "Done. It restarts now."); restartAt = millis() + 800; }
    else http.send(400, "text/plain", "Not installed: " + (error.length() ? error : String("no file")));
    good = false;
  }, chunk);
  http.on("/lock", HTTP_GET, [] { http.send(200, "text/plain", lock::on() ? "locked " + lock::key : String("open")); });
  http.on("/lock", HTTP_POST, [] { bool ok = http.header("X-Rosetta") == "1" && lock::set(http.arg("key"), http.header("X-Sign"), !http.hasArg("try")); http.send(ok ? 200 : 400, "text/plain", ok ? http.hasArg("try") ? "That key works. Nothing was locked." : "Locked." : lock::on() ? "It is locked already. Only USB can take the key out." : "The key and its signature do not fit."); });
  WiFi.persistent(false); load(); if (!ssid.length()) { Serial.println("home: no Wi-Fi saved, radio off"); return; }
  WiFi.setHostname(host); WiFi.mode(WIFI_STA); WiFi.setSleep(false); WiFi.setAutoReconnect(false); connect();
}
static void line(String l) {                               // "home<TAB>name<TAB>password"
  l.trim(); int a = l.indexOf('\t'), b = a < 0 ? -1 : l.indexOf('\t', a + 1);
  Preferences p; p.begin("home", false);
  if (l == "home\tclear") { p.clear(); Serial.println("home: forgotten, restarting"); }
  else if (l == "home\tunlock") { p.remove("k"); Serial.println("lock: open, restarting"); }
  else if (l.startsWith("home\t") && b > a + 1) { p.putString("s", l.substring(a + 1, b)); p.putString("p", l.substring(b + 1)); Serial.println("home: saved, restarting"); }
  else { p.end(); Serial.println("home: not understood"); return; }
  p.end(); restartAt = millis() + 300;
}
static void poll() {
  static bool told = false, web = false; uint32_t now = millis();
  if (restartAt && (int32_t)(now - restartAt) > 0) ESP.restart();
  if (!ssid.length()) return;
  bool on = WiFi.status() == WL_CONNECTED;
  if (on && !up) { up = true; trying = false; MDNS.end(); MDNS.begin(host); MDNS.addService("http", "tcp", 80); if (!web) { http.begin(); web = true; } Serial.printf("home: http://%s  http://%s.local\n", WiFi.localIP().toString().c_str(), host); }
  if (!on && up) { up = false; since = now; Serial.println("home: lost"); }
  if (!on && trying && now - since > 12000) { trying = false; since = now; WiFi.disconnect(false); Serial.println("home: no answer, trying again in a minute"); }
  if (!on && !trying && now - since > 60000) connect();
  if (up) http.handleClient();
  if (!told && up && now > 15000) { told = true; esp_ota_img_states_t s;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY) { esp_ota_mark_app_valid_cancel_rollback(); Serial.println("update: the new program is good, keeping it"); } }
}
}
