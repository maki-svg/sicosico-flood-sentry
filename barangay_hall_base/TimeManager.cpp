#include "TimeManager.h"
#include <sys/time.h>

SentryTime TimeMgr;

static void ensurePhtTz() {
  setenv("TZ", TIME_TZ_PHT, 1);
  tzset();
}

void SentryTime::begin() {
  ensurePhtTz();
  time_t now = time(nullptr);
  if ((uint32_t)now >= TIME_VALID_EPOCH_MIN) {
    // Warm reboot kept valid RTC time in ESP32 RTC domain
    _trust = TIME_MANUAL;
  } else {
    _trust = TIME_UNSYNCED;
  }
}

void SentryTime::service() {
  if (_trust == TIME_NTP) return;
  time_t now = time(nullptr);
  if ((uint32_t)now >= TIME_VALID_EPOCH_MIN) {
    ensurePhtTz();
    // Distinguish genuine NTP sync vs manual: NetManager calls requestNtpSync;
    // when SNTP sets system time after Wi-Fi connects, mark TIME_NTP.
    // To avoid falsely marking TIME_MANUAL as TIME_NTP without NTP, NetManager
    // sets _ntpReady via SNTP check; see markNtpSynced or check here if needed.
  }
}

void SentryTime::setManualPht(uint16_t yr, uint8_t mo, uint8_t dy, uint8_t hr, uint8_t mn) {
  ensurePhtTz();
  struct tm t = {};
  t.tm_year = (yr >= 1900) ? (yr - 1900) : 126;
  t.tm_mon  = constrain(mo, 1, 12) - 1;
  t.tm_mday = constrain(dy, 1, 31);
  t.tm_hour = constrain(hr, 0, 23);
  t.tm_min  = constrain(mn, 0, 59);
  t.tm_sec  = 0;
  t.tm_isdst = 0;
  time_t utc = mktime(&t); // Interprets t as TIME_TZ_PHT -> produces UTC epoch
  if (utc >= (time_t)TIME_VALID_EPOCH_MIN) {
    struct timeval tv = { .tv_sec = utc, .tv_usec = 0 };
    settimeofday(&tv, nullptr);
    _trust = TIME_MANUAL;
  }
}

uint32_t SentryTime::currentStamp(TimeTrust &outTrust) const {
  if (_trust != TIME_UNSYNCED) {
    time_t now = time(nullptr);
    if ((uint32_t)now >= TIME_VALID_EPOCH_MIN) {
      outTrust = _trust;
      return (uint32_t)now;
    }
  }
  outTrust = TIME_UNSYNCED;
  return (uint32_t)(millis() / 1000UL);
}

bool SentryTime::getPhtTm(struct tm &out) const {
  if (_trust == TIME_UNSYNCED) return false;
  time_t now = time(nullptr);
  if ((uint32_t)now < TIME_VALID_EPOCH_MIN) return false;
  ensurePhtTz();
  localtime_r(&now, &out);
  return true;
}

void SentryTime::formatHeaderPht(char* buf, size_t len) const {
  struct tm t;
  if (getPhtTm(t)) {
    snprintf(buf, len, "%04d-%02d-%02d %02d:%02d %s",
             t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
             t.tm_hour, t.tm_min,
             (_trust == TIME_NTP) ? "PHT" : "PHT*");
  } else {
    unsigned long up = millis() / 1000UL;
    unsigned long h = up / 3600UL;
    unsigned long m = (up % 3600UL) / 60UL;
    unsigned long s = up % 60UL;
    snprintf(buf, len, "NO NTP  UP %02lu:%02lu:%02lu", h, m, s);
  }
}

void SentryTime::formatClockTimePht(char* buf, size_t len) const {
  struct tm t;
  if (getPhtTm(t)) {
    snprintf(buf, len, "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
  } else {
    unsigned long up = millis() / 1000UL;
    snprintf(buf, len, "%02lu:%02lu:%02lu",
             (up / 3600UL) % 100UL, (up % 3600UL) / 60UL, up % 60UL);
  }
}

void SentryTime::formatClockDatePht(char* buf, size_t len) const {
  struct tm t;
  if (getPhtTm(t)) {
    snprintf(buf, len, "%04d-%02d-%02d  %s",
             t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
             (_trust == TIME_NTP) ? "NTP SYNCED (PHT UTC+8)" : "MANUAL (PHT UTC+8)");
  } else {
    snprintf(buf, len, "UNSYNCED - Waiting for NTP");
  }
}

void SentryTime::formatCsvStamp(char* buf, size_t len) const {
  struct tm t;
  if (getPhtTm(t)) {
    snprintf(buf, len, "%04d-%02d-%02d %02d:%02d:%02d",
             t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
             t.tm_hour, t.tm_min, t.tm_sec);
  } else {
    snprintf(buf, len, "UNSYNC+%lus", millis() / 1000UL);
  }
}

void SentryTime::formatEventShort(uint32_t stamp, TimeTrust tTrust, char* buf, size_t len) const {
  if (tTrust != TIME_UNSYNCED && stamp >= TIME_VALID_EPOCH_MIN) {
    ensurePhtTz();
    time_t t = (time_t)stamp;
    struct tm tmOut;
    localtime_r(&t, &tmOut);
    snprintf(buf, len, "%02d-%02d %02d:%02d:%02d%s",
             tmOut.tm_mon + 1, tmOut.tm_mday,
             tmOut.tm_hour, tmOut.tm_min, tmOut.tm_sec,
             (tTrust == TIME_MANUAL) ? "*" : "");
  } else {
    unsigned long m = stamp / 60UL;
    unsigned long s = stamp % 60UL;
    snprintf(buf, len, "BOOT +%02lu:%02lu", m, s);
  }
}

void SentryTime::formatEventFull(uint32_t stamp, TimeTrust tTrust, char* buf, size_t len) const {
  if (tTrust != TIME_UNSYNCED && stamp >= TIME_VALID_EPOCH_MIN) {
    ensurePhtTz();
    time_t t = (time_t)stamp;
    struct tm tmOut;
    localtime_r(&t, &tmOut);
    snprintf(buf, len, "%04d-%02d-%02d %02d:%02d:%02d PHT (%s)",
             tmOut.tm_year + 1900, tmOut.tm_mon + 1, tmOut.tm_mday,
             tmOut.tm_hour, tmOut.tm_min, tmOut.tm_sec,
             (tTrust == TIME_NTP) ? "NTP" : "Manual");
  } else {
    snprintf(buf, len, "Unsynced (boot +%lus)", (unsigned long)stamp);
  }
}
