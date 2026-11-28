#include "NetManager.h"
#include "Settings.h"
#include "TimeManager.h"
#include <WiFiClient.h>

SentryNet Net;

static const char* NTP_SERVERS[] = {"pool.ntp.org", "time.google.com", "time.nist.gov"};
static const int NTP_SERVER_COUNT = 3;

void SentryNet::begin() {
  _wifiEn = Settings.wifiEnabled();
  Serial.printf("[WIFI] begin: enabled=%d\n", (int)_wifiEn);
  WiFi.mode(WIFI_STA);
  if (_wifiEn) {
    WiFi.disconnect(true, true);   // clear any stale config
    WiFi.setAutoReconnect(false);  // we manage reconnection ourselves
    tryConnectSaved();
  } else {
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
    _state = NET_OFF;
  }
}

// ---------------- state ----------------
NetState SentryNet::state() { return _state; }
bool SentryNet::wifiEnabled() { return _wifiEn; }

void SentryNet::setWifiEnabled(bool en) {
  Serial.printf("[WIFI] setWifiEnabled(%d)\n", (int)en);
  _wifiEn = en;
  Settings.setWifiEnabled(en);
  if (en) {
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(true, true);
    _state = NET_IDLE;
    _lastAttempt = 0;              // allow immediate attempt
    tryConnectSaved();
    if (onEvent) onEvent("Wi-Fi enabled", 0);
  } else {
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
    _connecting = false;
    _state = NET_OFF;
    if (onEvent) onEvent("Wi-Fi disabled", 0);
  }
}

bool SentryNet::isConnected() { return WiFi.status() == WL_CONNECTED; }
String SentryNet::connectedSsid() { return WiFi.SSID(); }
IPAddress SentryNet::localIP() { return WiFi.localIP(); }
int8_t SentryNet::rssi() { return WiFi.RSSI(); }
uint8_t SentryNet::channel() { return WiFi.channel(); }
String SentryNet::gatewayIP() { return WiFi.gatewayIP().toString(); }
String SentryNet::subnetMask() { return WiFi.subnetMask().toString(); }
String SentryNet::dnsIP() { return WiFi.dnsIP().toString(); }
bool SentryNet::internetOk() { return _ntpOk; }

// ---------------- scanning ----------------
void SentryNet::startScan() {
  if (!_wifiEn || _connecting || _scanning) return;
  WiFi.scanDelete();
  WiFi.scanNetworks(true);        // async
  _scanning = true;
  _scanStart = millis();
  _scanNets = -1;
  Serial.println("[WIFI] scan started");
}

bool SentryNet::scanning() {
  if (!_scanning) return false;
  // timeout guard — a wedged scan must not hang the UI state
  if (millis() - _scanStart > 20000) { stopScan(); Serial.println("[WIFI] scan timeout"); return false; }
  int n = WiFi.scanComplete();
  if (n >= 0) {
    _scanNets = n;
    _scanning = false;
    Serial.printf("[WIFI] scan done: %d networks\n", n);
    for (int i = 0; i < n && i < 10; i++) {
      Serial.printf("[WIFI]   #%d %s rssi=%d enc=%d\n", i, WiFi.SSID(i).c_str(), WiFi.RSSI(i), (int)WiFi.encryptionType(i));
    }
  }
  return _scanning;
}

int SentryNet::scanCount() { return (_scanNets > 0) ? _scanNets : 0; }

bool SentryNet::scanResult(int i, WifiNetInfo &out) {
  if (i < 0 || i >= _scanNets) return false;
  memset(&out, 0, sizeof(out));
  String s = WiFi.SSID(i);
  strlcpy(out.ssid, s.c_str(), sizeof(out.ssid));
  out.rssi = WiFi.RSSI(i);
  out.enc = (uint8_t)WiFi.encryptionType(i);
  out.isSaved = (Settings.findSavedNet(out.ssid) >= 0);
  out.isCurrent = (WiFi.status() == WL_CONNECTED && s == WiFi.SSID());
  return true;
}

void SentryNet::stopScan() {
  if (_scanning) WiFi.scanDelete();
  _scanning = false;
  _scanNets = 0;
}

// ---------------- connecting ----------------
void SentryNet::connectTo(const char* ssid, const char* pass) {
  if (!_wifiEn) { _error = "Wi-Fi is disabled"; _state = NET_FAILED; return; }
  Serial.printf("[WIFI] connectTo '%s' (pass len %d)\n", ssid, (int)strlen(pass));
  _manualDisc = false;
  _lastLoggedErr = "";
  _pendingSsid = ssid;
  _pendingPass = pass;
  WiFi.disconnect(true, false);
  bool ok = WiFi.begin(ssid, pass);
  Serial.printf("[WIFI] WiFi.begin -> %d, status=%d\n", (int)ok, (int)WiFi.status());
  _connecting = true;
  _connStart = millis();
  _state = NET_CONNECTING;
  _error = "";
}

void SentryNet::disconnect() {
  _connecting = false;
  _manualDisc = true;             // pause auto-reconnect until user acts
  _lastLoggedErr = "";
  WiFi.disconnect(true, true);
  WiFi.mode(WIFI_STA);
  _state = NET_IDLE;
  if (onEvent) onEvent("Disconnected from Wi-Fi", 0);
}

void SentryNet::cancelConnect() {
  _connecting = false;
  WiFi.disconnect(true, true);
  _state = NET_IDLE;
  _error = "";
}

unsigned long SentryNet::connectElapsed() {
  return _connecting ? (millis() - _connStart) : 0;
}

String SentryNet::lastError() { return _error; }

// ---------------- service (call every loop) ----------------
void SentryNet::service() {
  // Finish async scan bookkeeping
  scanning();

  // Connection in progress
  if (_connecting) {
    wl_status_t st = WiFi.status();
    static int lastSt = -1;   // debug: log status changes
    if ((int)st != lastSt) {
      Serial.printf("[WIFI] status %d -> %d (elapsed %lus)\n",
                    lastSt, (int)st, (millis() - _connStart) / 1000);
      lastSt = (int)st;
    }
    if (st == WL_CONNECTED) {
      _connecting = false;
      _state = NET_CONNECTED;
      _error = "";
      _lastLoggedErr = "";
      _ntpOk = false;
      _lastNtpTry = 0;
      Settings.saveNet(_pendingSsid.c_str(), _pendingPass.c_str());
      char buf[64];
      snprintf(buf, sizeof(buf), "Wi-Fi connected: %s (%s)",
               _pendingSsid.c_str(), WiFi.localIP().toString().c_str());
      if (onEvent) onEvent(buf, 0);
      requestNtpSync();
    } else if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL ||
               st == WL_CONNECTION_LOST || st == WL_DISCONNECTED) {
      // Allow 1500ms initial scan/association settle before treating status as error
      unsigned long elapsed = millis() - _connStart;
      bool timedOut = (elapsed > WIFI_CONNECT_TIMEOUT_MS);
      bool settledErr = (st != WL_DISCONNECTED && elapsed > 1500UL);
      if (settledErr || timedOut) {
        _connecting = false;
        _state = NET_FAILED;
        switch (st) {
          case WL_NO_SSID_AVAIL: _error = "Network not found"; break;
          case WL_CONNECTION_LOST: _error = "Connection lost"; break;
          case WL_CONNECT_FAILED: _error = "Wrong password or auth failure"; break;
          default: _error = "Connection timed out"; break;
        }
        WiFi.disconnect(true, true);
        WiFi.mode(WIFI_STA);
        if (onEvent && _error != _lastLoggedErr) {
          _lastLoggedErr = _error;
          onEvent(_error.c_str(), 1);
        }
      }
    } else if (millis() - _connStart > WIFI_CONNECT_TIMEOUT_MS) {
      _connecting = false;
      _state = NET_FAILED;
      _error = "Connection timed out";
      Serial.printf("[WIFI] connect timeout, last status=%d\n", (int)WiFi.status());
      WiFi.disconnect(true, true);
      WiFi.mode(WIFI_STA);
      if (onEvent && _error != _lastLoggedErr) {
        _lastLoggedErr = _error;
        onEvent("Wi-Fi connect timeout", 1);
      }
    }
    return;
  }

  // Connected: track drops
  if (_state == NET_CONNECTED) {
    if (WiFi.status() != WL_CONNECTED) {
      _state = NET_IDLE;
      if (onEvent) onEvent("Wi-Fi disconnected", 1);
    }
    return;
  }

  // Idle/failed: try saved networks periodically (only when auto-
  // reconnect enabled and user hasn't manually disconnected)
  if (_wifiEn && _state != NET_OFF && !_connecting && !_manualDisc &&
      Settings.autoReconnect() &&
      millis() - _lastAttempt >= WIFI_RETRY_MS) {
    tryConnectSaved();
  }
}

void SentryNet::tryConnectSaved() {
  if (!_wifiEn || _manualDisc || !Settings.autoReconnect()) {
    _lastAttempt = millis();
    return;
  }
  SavedNet n;
  // prefer last-used, then any saved
  int idx = Settings.findSavedNet(Settings.lastSsid());
  if (idx < 0) {
    for (int i = 0; i < MAX_SAVED_NETS; i++) {
      if (Settings.getSavedNet(i, n)) { idx = i; break; }
    }
  }
  if (idx < 0) { _lastAttempt = millis(); return; }
  if (!Settings.getSavedNet(idx, n)) { _lastAttempt = millis(); return; }

  _lastAttempt = millis();
  _pendingSsid = n.ssid;
  _pendingPass = n.pass;
  WiFi.disconnect(true, false);
  WiFi.begin(n.ssid, n.pass);
  _connecting = true;
  _connStart = millis();
  _state = NET_CONNECTING;
  _error = "";
}

// ---------------- NTP ----------------
bool SentryNet::ntpSynced() { return _ntpOk; }

void SentryNet::requestNtpSync() {
  if (!isConnected()) return;
  // Use POSIX TZ string explicitly (PHT-8 = UTC+8, no DST) — avoids double offsets
  configTzTime(TIME_TZ_PHT, NTP_SERVERS[0], NTP_SERVERS[1], NTP_SERVERS[2]);
  _lastNtpTry = millis();
}

bool SentryNet::applyNtpToClock(struct tm &out) {
  if (!isConnected()) return false;
  time_t now = time(nullptr);
  if ((uint32_t)now < TIME_VALID_EPOCH_MIN) {
    // retry every 30s while connected
    if (millis() - _lastNtpTry > 30000UL) requestNtpSync();
    return false;
  }
  if (!_ntpOk) {
    _ntpOk = true;
    TimeMgr.markNtpSynced();
    if (onEvent) onEvent("NTP synced (PHT UTC+8)", 0);
  }
  setenv("TZ", TIME_TZ_PHT, 1);
  tzset();
  localtime_r(&now, &out);
  return true;
}
