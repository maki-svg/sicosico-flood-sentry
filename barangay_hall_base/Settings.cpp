#include "Settings.h"

SentrySettings Settings;

static const char* NS = "sentry";

void SentrySettings::begin() {
  prefs.begin(NS, false);
  strlcpy(_lastSsid, prefs.getString("lastSsid", "").c_str(), sizeof(_lastSsid));
}

bool SentrySettings::wifiEnabled() { return prefs.getBool("wifiEn", true); }
void SentrySettings::setWifiEnabled(bool en) { prefs.putBool("wifiEn", en); }
bool SentrySettings::autoReconnect() { return prefs.getBool("autoRc", true); }
void SentrySettings::setAutoReconnect(bool en) { prefs.putBool("autoRc", en); }

int SentrySettings::savedNetCount() {
  int n = 0;
  for (int i = 0; i < MAX_SAVED_NETS; i++) {
    if (prefs.getBool((String("net") + i + "u").c_str(), false)) n++;
  }
  return n;
}

bool SentrySettings::getSavedNet(int idx, SavedNet &out) {
  if (idx < 0 || idx >= MAX_SAVED_NETS) return false;
  String base = String("net") + idx;
  if (!prefs.getBool((base + "u").c_str(), false)) return false;
  strlcpy(out.ssid, prefs.getString((base + "s").c_str(), "").c_str(), WIFI_SSID_MAX);
  strlcpy(out.pass, prefs.getString((base + "p").c_str(), "").c_str(), WIFI_PASS_MAX);
  out.used = true;
  return out.ssid[0] != 0;
}

int SentrySettings::findSavedNet(const char* ssid) {
  SavedNet n;
  for (int i = 0; i < MAX_SAVED_NETS; i++) {
    if (getSavedNet(i, n) && strcmp(n.ssid, ssid) == 0) return i;
  }
  return -1;
}

bool SentrySettings::saveNet(const char* ssid, const char* pass) {
  int idx = findSavedNet(ssid);
  if (idx < 0) {
    idx = -1;
    for (int i = 0; i < MAX_SAVED_NETS; i++) {
      if (!prefs.getBool((String("net") + i + "u").c_str(), false)) { idx = i; break; }
    }
    if (idx < 0) return false; // full
  }
  String base = String("net") + idx;
  prefs.putBool((base + "u").c_str(), true);
  prefs.putString((base + "s").c_str(), ssid);
  prefs.putString((base + "p").c_str(), pass ? pass : "");
  setLastSsid(ssid);
  return true;
}

bool SentrySettings::deleteNet(const char* ssid) {
  int idx = findSavedNet(ssid);
  if (idx < 0) return false;
  String base = String("net") + idx;
  prefs.putBool((base + "u").c_str(), false);
  prefs.putString((base + "s").c_str(), "");
  prefs.putString((base + "p").c_str(), "");
  if (strcmp(_lastSsid, ssid) == 0) clearLastSsid();
  return true;
}

const char* SentrySettings::lastSsid() { return _lastSsid; }
void SentrySettings::setLastSsid(const char* ssid) {
  strlcpy(_lastSsid, ssid, sizeof(_lastSsid));
  prefs.putString("lastSsid", ssid);
}
void SentrySettings::clearLastSsid() {
  _lastSsid[0] = 0;
  prefs.putString("lastSsid", "");
}

uint8_t SentrySettings::brightness() {
  int v = prefs.getInt("bright", 100);
  if (v < 10) v = 10; if (v > 100) v = 100;
  return (uint8_t)v;
}
void SentrySettings::setBrightness(uint8_t pct) {
  if (pct < 10) pct = 10; if (pct > 100) pct = 100;
  prefs.putInt("bright", pct);
}

uint8_t SentrySettings::volume() {
  int v = prefs.getInt("volume", 70);
  if (v < 0) v = 0; if (v > 100) v = 100;
  return (uint8_t)v;
}
void SentrySettings::setVolume(uint8_t pct) {
  if (pct > 100) pct = 100;
  prefs.putInt("volume", pct);
}

bool SentrySettings::clockManual() { return prefs.getBool("clkMan", true); }
void SentrySettings::setClockManual(bool m) { prefs.putBool("clkMan", m); }
