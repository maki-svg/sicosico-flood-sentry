// ================================================================
//  NetManager.h — Wi-Fi scan / connect / saved networks / NTP
//  All operations are asynchronous (polled from loop()).
// ================================================================
#ifndef SENTRY_NET_H
#define SENTRY_NET_H

#include <Arduino.h>
#include <WiFi.h>
#include <time.h>

#define WIFI_SCAN_ASYNC    true
#define WIFI_CONNECT_TIMEOUT_MS 20000UL
#define WIFI_RETRY_MS      30000UL
#define WIFI_MAX_NETWORKS  20
#define NTP_GMT_OFFSET     28800   // UTC+8 Philippine Standard Time
#define NTP_DAYLIGHT       0

enum NetState {
  NET_OFF,            // Wi-Fi disabled
  NET_IDLE,           // enabled, not connected, no attempt running
  NET_CONNECTING,     // WiFi.begin() issued, waiting
  NET_CONNECTED,      // associated
  NET_FAILED          // last attempt failed (until next attempt)
};

struct WifiNetInfo {
  char     ssid[33];
  int8_t   rssi;
  uint8_t  enc;        // WIFI_AUTH_* ; 0 = open
  bool     isSaved;
  bool     isCurrent;
};

class SentryNet {
public:
  void begin();                       // applies saved prefs, starts auto-reconnect

  // State
  NetState state();
  bool     wifiEnabled();
  void     setWifiEnabled(bool en);
  bool     isConnected();
  String   connectedSsid();
  IPAddress localIP();
  int8_t   rssi();
  uint8_t  channel();
  String   gatewayIP();
  String   subnetMask();
  String   dnsIP();
  bool     internetOk();              // ping-ish check via NTP success flag

  // Scanning (async)
  void     startScan();
  bool     scanning();
  int      scanCount();               // valid after scan done
  bool     scanResult(int i, WifiNetInfo &out);
  void     stopScan();

  // Connecting
  void     connectTo(const char* ssid, const char* pass);
  void     disconnect();
  void     cancelConnect();
  unsigned long connectElapsed();
  String   lastError();               // human readable

  // Saved-network auto reconnect (called from loop)
  void     service();

  // NTP / time
  bool     ntpSynced();
  void     requestNtpSync();
  bool     applyNtpToClock(struct tm &out); // fills tm if synced

  // Events callback: set by .ino to log events
  void (*onEvent)(const char* msg, uint8_t severity);

private:
  NetState _state = NET_IDLE;
  bool     _wifiEn = true;
  bool     _connecting = false;
  bool     _manualDisc = false;   // user tapped DISCONNECT — pause auto-reconnect
  unsigned long _connStart = 0;
  unsigned long _lastAttempt = 0;
  String   _pendingSsid, _pendingPass;
  String   _error;
  String   _lastLoggedErr;
  bool     _scanning = false;
  unsigned long _scanStart = 0;
  int      _scanNets = 0;
  bool     _ntpOk = false;
  unsigned long _lastNtpTry = 0;

  void     tryConnectSaved();
};

extern SentryNet Net;

#endif
