// ================================================================
//  EventLog.h — Bounded in-RAM event ring + optional SD persistence
// ================================================================
#ifndef SENTRY_EVENTLOG_H
#define SENTRY_EVENTLOG_H

#include <Arduino.h>
#include "TimeManager.h"

enum EvSeverity : uint8_t { EV_INFO = 0, EV_WARN = 1, EV_CRIT = 2 };
enum EvCategory : uint8_t {
  EV_CAT_SYSTEM = 0, EV_CAT_LORA, EV_CAT_WIFI, EV_CAT_ALERT,
  EV_CAT_CALIB, EV_CAT_TIME, EV_CAT_USER
};

struct EventEntry {
  uint32_t    timestamp;     // UTC Unix epoch when timeTrust != TIME_UNSYNCED, else boot uptime seconds
  uint8_t     timeTrust;     // TimeTrust enum
  uint8_t     severity;
  uint8_t     category;
  uint8_t     node;          // 0 = system
  char        msg[56];
  uint32_t    addedMs;       // millis() for deduplication cooldown
};

#define EVENT_RING_SIZE 120
#define SD_EVENT_PATH   "/events.csv"

class SentryEventLog {
public:
  void begin(bool sdOk);
  void add(uint8_t severity, uint8_t category, uint8_t node, const char* msg);
  void addf(uint8_t severity, uint8_t category, uint8_t node, const char* fmt, ...);

  int  count();                       // total stored (<= ring size)
  const EventEntry* get(int idx);     // idx 0 = newest
  void clearRAM();
  bool clearAll();                    // RAM + SD file

private:
  EventEntry ring[EVENT_RING_SIZE];
  int head = 0;      // next write pos
  int total = 0;     // total ever added (capped at ring size for indexing)
  bool sdReady = false;
  void writeSD(const EventEntry &e);
};

extern SentryEventLog EventLog;

// Convenience severity colors
uint16_t evSeverityColor(uint8_t sev);
const char* evSeverityName(uint8_t sev);
const char* evCategoryName(uint8_t cat);

#endif
