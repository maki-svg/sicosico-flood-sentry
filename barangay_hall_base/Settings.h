// ================================================================
//  Settings.h — Persistent device settings (Preferences/NVS)
//  NOTE: NVS/Preferences on ESP32 is NOT encrypted. Wi-Fi passwords
//  are stored in plaintext flash. This is documented in README.
// ================================================================
#ifndef SENTRY_SETTINGS_H
#define SENTRY_SETTINGS_H

#include <Arduino.h>
#include <Preferences.h>

#define MAX_SAVED_NETS 8
#define WIFI_PASS_MAX  64
#define WIFI_SSID_MAX  33

struct SavedNet {
  char ssid[WIFI_SSID_MAX];
  char pass[WIFI_PASS_MAX];
  bool used;
};

class SentrySettings {
public:
  void begin();

  // Wi-Fi prefs
  bool wifiEnabled();
  void setWifiEnabled(bool en);
  bool autoReconnect();
  void setAutoReconnect(bool en);
  int  savedNetCount();
  bool getSavedNet(int idx, SavedNet &out);
  int  findSavedNet(const char* ssid);
  bool saveNet(const char* ssid, const char* pass);   // upsert, returns false if full & new
  bool deleteNet(const char* ssid);
  const char* lastSsid();
  void setLastSsid(const char* ssid);
  void clearLastSsid();

  // Display / audio prefs
  uint8_t brightness();          // 10..100 (%)
  void setBrightness(uint8_t pct);
  uint8_t volume();              // 0..100 (%)
  void setVolume(uint8_t pct);

  // Misc
  bool clockManual();            // true if user set clock manually (no NTP yet)
  void setClockManual(bool m);

private:
  Preferences prefs;
  char _lastSsid[WIFI_SSID_MAX] = "";
};

extern SentrySettings Settings;

#endif
