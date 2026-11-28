// ================================================================
//  TimeManager.h — Centralized UTC storage + PHT (UTC+8) formatting
//  Internally stores UTC Unix timestamps; converts to Philippine
//  Standard Time (UTC+8, no DST) strictly on display.
// ================================================================
#ifndef SENTRY_TIME_MANAGER_H
#define SENTRY_TIME_MANAGER_H

#include <Arduino.h>
#include <time.h>

#define TIME_TZ_PHT          "PHT-8"     // POSIX TZ: UTC+8, no DST
#define TIME_VALID_EPOCH_MIN 1700000000UL // ~Nov 2023 sanity floor

enum TimeTrust : uint8_t {
  TIME_UNSYNCED = 0, // Pre-NTP / pre-manual: uptime only, never fabricated wall clock
  TIME_MANUAL   = 1, // User-entered PHT date/time converted to UTC
  TIME_NTP      = 2  // Authoritative NTP UTC synced
};

class SentryTime {
public:
  void begin();
  void service(); // Checks SNTP completion and updates trust

  bool isValid() const { return _trust != TIME_UNSYNCED; }
  bool isNtpSynced() const { return _trust == TIME_NTP; }
  TimeTrust trust() const { return _trust; }
  void markNtpSynced() { _trust = TIME_NTP; }

  // Sets clock from user-entered PHT components (yr e.g. 2026, mo 1..12, dy 1..31, hr 0..23, mn 0..59)
  void setManualPht(uint16_t yr, uint8_t mo, uint8_t dy, uint8_t hr, uint8_t mn);

  // Authoritative current timestamp for EventLog / telemetry:
  // returns UTC Unix epoch when isValid(), else uptime seconds since boot.
  uint32_t currentStamp(TimeTrust &outTrust) const;

  // Returns PHT struct tm if isValid() (returns false if unsynced)
  bool getPhtTm(struct tm &out) const;

  // Formatters (all convert UTC -> PHT once via TZ=TIME_TZ_PHT)
  void formatHeaderPht(char* buf, size_t len) const;
  void formatClockTimePht(char* buf, size_t len) const;
  void formatClockDatePht(char* buf, size_t len) const;
  void formatCsvStamp(char* buf, size_t len) const;
  void formatEventShort(uint32_t stamp, TimeTrust tTrust, char* buf, size_t len) const;
  void formatEventFull(uint32_t stamp, TimeTrust tTrust, char* buf, size_t len) const;

  // Callback invoked once when NTP transitions from non-NTP to NTP synced
  void (*onNtpSynced)() = nullptr;

private:
  TimeTrust _trust = TIME_UNSYNCED;
};

extern SentryTime TimeMgr;

#endif
