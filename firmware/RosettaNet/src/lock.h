// Optional lock: with a public key stored in the ESP, new programs (/update) and updates for the SP-808 (/os) only go in when they are signed with the
// matching private key, which never leaves the owner's PC (pc/sign.py). ECDSA P-256 over the SHA-256 of the file, as hex in the header X-Sign.
// Without a key everything is as before. Set once: POST /lock?key=<hex> with the key's own signature in X-Sign, so a key that would not work is never stored; with &try=1 it is only tried. Forget it: over USB only, "home<TAB>unlock" or "home<TAB>clear".
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
namespace rnet { namespace lock {
static String key;                                      // the public key, DER as hex. Empty = open
static bool on() { return key.length(); }
static int bytes(const String& h, uint8_t* to, int most) {
  int n = h.length() / 2; if (!n || h.length() & 1 || n > most) return 0; for (unsigned i = 0; i < h.length(); i++) if (!isxdigit((unsigned char)h[i])) return 0;
  for (int i = 0; i < n; i++) to[i] = strtol(h.substring(i * 2, i * 2 + 2).c_str(), nullptr, 16); return n;
}
static bool parse(const String& h, mbedtls_pk_context* pk) { uint8_t d[160]; int n = bytes(h, d, sizeof d); return n && !mbedtls_pk_parse_public_key(pk, d, n) && mbedtls_pk_can_do(pk, MBEDTLS_PK_ECDSA); }
static void load() { Preferences p; p.begin("home", true); key = p.getString("k", ""); p.end(); }
static bool fits(const String& k, const uint8_t* hash, const String& sign) {
  uint8_t s[80]; int n = bytes(sign, s, sizeof s); if (!n) return false;
  mbedtls_pk_context pk; mbedtls_pk_init(&pk); bool ok = parse(k, &pk) && !mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hash, 32, s, n); mbedtls_pk_free(&pk); return ok;
}
static bool set(const String& h, const String& sign, bool keep) {
  uint8_t sum[32]; if (on() || mbedtls_sha256((const uint8_t*)h.c_str(), h.length(), sum, 0) || !fits(h, sum, sign)) return false; if (!keep) return true;
  bool ok; Preferences p; p.begin("home", false); ok = p.putString("k", h) == h.length(); p.end(); if (ok) key = h; return ok;
}
// the hash of a file that comes in pieces
struct Sum {
  mbedtls_sha256_context c; Sum() { mbedtls_sha256_init(&c); }
  void start() { mbedtls_sha256_free(&c); mbedtls_sha256_init(&c); mbedtls_sha256_starts(&c, 0); }
  void feed(const uint8_t* p, size_t n) { mbedtls_sha256_update(&c, p, n); }
  // true = may go in: no lock, or signed with the right key
  bool good(const String& sign) {
    uint8_t h[32]; mbedtls_sha256_finish(&c, h); return !on() || fits(key, h, sign);
  }
};
} }
