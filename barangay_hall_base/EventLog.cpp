#include "EventLog.h"
#include "UITheme.h"
#include <SD_MMC.h>
#include <stdarg.h>

SentryEventLog EventLog;

uint16_t evSeverityColor(uint8_t sev) {
  switch (sev) {
    case EV_CRIT: return COL_CRIT;
    case EV_WARN: return COL_WARNING;
    default:      return COL_TEXT2;
  }
}
const char* evSeverityName(uint8_t sev) {
  switch (sev) { case EV_CRIT: return "CRIT"; case EV_WARN: return "WARN"; default: return "INFO"; }
}
const char* evCategoryName(uint8_t cat) {
  switch (cat) {
    case EV_CAT_LORA: return "LORA";
    case EV_CAT_WIFI: return "WIFI";
    case EV_CAT_ALERT: return "ALERT";
    case EV_CAT_CALIB: return "CALIB";
    case EV_CAT_TIME: return "TIME";
    default: return "SYS";
  }
}

void SentryEventLog::begin(bool sdOk) {
  sdReady = sdOk;
  if (sdReady && !SD_MMC.exists(SD_EVENT_PATH)) {
    fs::File f = SD_MMC.open(SD_EVENT_PATH, FILE_WRITE);
    if (f) { f.println("TIME_PHT,UNIX_UTC,SYNC,SEV,CAT,NODE,MSG"); f.close(); }
  }
}

void SentryEventLog::add(uint8_t severity, uint8_t category, uint8_t node, const char* msg) {
  if (!msg || msg[0] == 0) return;

  // Deduplicate identical consecutive/recent routine events (keep distinct alerts & user actions)
  unsigned long nowMs = millis();
  if (category != EV_CAT_ALERT && category != EV_CAT_USER && category != EV_CAT_CALIB) {
    int checkLimit = min(total, 3);
    for (int i = 0; i < checkLimit; i++) {
      const EventEntry* prev = get(i);
      if (prev && prev->severity == severity && prev->category == category &&
          prev->node == node && strcmp(prev->msg, msg) == 0 &&
          (nowMs - prev->addedMs) < 60000UL) {
        return;
      }
    }
  }

  TimeTrust tTrust = TIME_UNSYNCED;
  uint32_t stamp = TimeMgr.currentStamp(tTrust);

  EventEntry &e = ring[head];
  e.timestamp = stamp;
  e.timeTrust = (uint8_t)tTrust;
  e.severity  = severity;
  e.category  = category;
  e.node      = node;
  e.addedMs   = nowMs;
  strlcpy(e.msg, msg, sizeof(e.msg));

  head = (head + 1) % EVENT_RING_SIZE;
  if (total < EVENT_RING_SIZE) total++;
  writeSD(e);
}

void SentryEventLog::addf(uint8_t severity, uint8_t category, uint8_t node, const char* fmt, ...) {
  char buf[56];
  va_list ap; va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  add(severity, category, node, buf);
}

int SentryEventLog::count() { return total; }

const EventEntry* SentryEventLog::get(int idx) {
  // idx 0 = newest
  if (idx < 0 || idx >= total) return nullptr;
  int pos = (head - 1 - idx + EVENT_RING_SIZE * 2) % EVENT_RING_SIZE;
  return &ring[pos];
}

void SentryEventLog::clearRAM() {
  head = 0; total = 0;
}

bool SentryEventLog::clearAll() {
  clearRAM();
  if (sdReady) {
    SD_MMC.remove(SD_EVENT_PATH);
    begin(sdReady); // recreate header
  }
  return true;
}

void SentryEventLog::writeSD(const EventEntry &e) {
  if (!sdReady) return;
  fs::File f = SD_MMC.open(SD_EVENT_PATH, FILE_APPEND);
  if (!f) return;

  char phtBuf[32];
  TimeMgr.formatEventShort(e.timestamp, (TimeTrust)e.timeTrust, phtBuf, sizeof(phtBuf));
  const char* syncTag = (e.timeTrust == TIME_NTP) ? "NTP" :
                        (e.timeTrust == TIME_MANUAL) ? "MAN" : "UNSYNC";
  uint32_t utcOut = (e.timeTrust != TIME_UNSYNCED) ? e.timestamp : 0;

  f.print(phtBuf); f.print(',');
  f.print(utcOut); f.print(',');
  f.print(syncTag); f.print(',');
  f.print(evSeverityName(e.severity)); f.print(',');
  f.print(evCategoryName(e.category)); f.print(',');
  f.print(e.node); f.print(',');
  for (const char* p = e.msg; *p; p++) {
    f.print(*p == ',' ? ';' : *p);
  }
  f.println();
  f.close();
}
