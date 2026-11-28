// ================================================================
//  UITheme.h — Centralized design tokens for BDRRMC Flood Sentry
//  480x320 landscape canvas (ST77922, rotated)
// ================================================================
#ifndef UI_THEME_H
#define UI_THEME_H

#include <Arduino.h>
#include <TFT_eSPI.h>

// ---------- Color palette (spec section 2) ----------
#define C_BG          0x0B11  // #0B1120 -> RGB565 approx
// RGB565 conversions (computed):
// #0B1120 = 0x0C12? -> use TFT_eSPI color565 macro-free literals below.
// We define via RGB565 bit packing: (r5<<11)|(g6<<5)|b5
#define RGB565(r,g,b) ((((r)&0xF8)<<8) | (((g)&0xFC)<<3) | ((b)>>3))

#define COL_BG        RGB565(0x0B,0x11,0x20)   // main background
#define COL_CARD      RGB565(0x15,0x1F,0x30)   // card background
#define COL_ELEV      RGB565(0x1E,0x29,0x3B)   // elevated surfaces
#define COL_ACCENT    RGB565(0x38,0xBD,0xF8)   // primary accent (sky)
#define COL_ACCENT2   RGB565(0x3B,0x82,0xF6)   // secondary accent (blue)
#define COL_TEXT      RGB565(0xF8,0xFA,0xFC)   // primary text
#define COL_TEXT2     RGB565(0x94,0xA3,0xB8)   // secondary text
#define COL_BORDER    RGB565(0x29,0x35,0x48)   // border color
#define COL_OK        RGB565(0x22,0xC5,0x5E)   // normal
#define COL_ADVISORY  RGB565(0xEA,0xB3,0x08)   // advisory yellow
#define COL_WARNING   RGB565(0xF9,0x73,0x16)   // warning orange
#define COL_CRIT      RGB565(0xEF,0x44,0x44)   // critical red
#define COL_OFFLINE   RGB565(0x64,0x74,0x8B)   // offline gray (text/border)
#define COL_OFFLINE_BG RGB565(0x1E,0x29,0x3B)  // dark slate fill for offline pills
#define COL_BTN       RGB565(0x25,0x35,0x4A)   // button fill

// TFT_eSPI built-ins kept for compatibility in older sections
#define COL_PANEL     COL_CARD

// ---------- Layout metrics (480x320) ----------
#define SCR_W         480
#define SCR_H         320
#define PAD           8
#define CARD_R        8
#define HEADER_H      48                       // Y = 0..47
#define CONTENT_Y     48                       // Y = 48..263
#define NAV_H         56                       // Y = 264..319
#define NAV_Y         (SCR_H - NAV_H)          // 264
#define CONTENT_H     (NAV_Y - CONTENT_Y)      // 216

// ---------- Font handles ----------
// Smooth (anti-aliased) fonts from TFT_eSPI. uiSetFont() maps codes
// to font pointers; implemented in barangay_hall_base.ino.
#define FT_BODY   1   // FreeSans9pt7b      ~13px body text
#define FT_HEAD   2   // FreeSansBold12pt7b ~18px headings
#define FT_BIG    3   // FreeSansBold24pt7b ~35px big numerals
#define FT_MID    4   // FreeSansBold18pt7b ~26px sensor numerals

class TFT_eSprite;
void uiSetFont(TFT_eSprite &c, uint8_t ft);
uint8_t uiFontHeight(uint8_t ft);
int uiTextWidth(TFT_eSprite &c, const char* s, uint8_t ft);

// ---------- Status colors ----------
inline uint16_t alertColor(uint8_t lvl) {
  switch (lvl) {
    case 3: return COL_CRIT;
    case 2: return COL_WARNING;
    case 1: return COL_ADVISORY;
    default: return COL_OK;
  }
}

inline uint16_t linkColor(bool online) {
  return online ? COL_OK : COL_OFFLINE;
}

// Wi-Fi icon state enumeration (header indicator)
enum WiFiIconState {
  WIFI_ICON_OFF,        // disabled
  WIFI_ICON_DISC,       // enabled, not connected
  WIFI_ICON_SCAN,       // scanning
  WIFI_ICON_CONN,       // connecting
  WIFI_ICON_ON,         // connected, good signal
  WIFI_ICON_WEAK,       // connected, weak signal
  WIFI_ICON_FAIL        // last connection failed
};

// Screen/page enum — must live here (not the .ino) so Arduino's
// auto-generated prototypes can reference it.
enum ScreenPage {
  PG_HOME, PG_NODE, PG_WIFI, PG_WIFI_JOIN, PG_SETTINGS,
  PG_CLOCK, PG_LOGS, PG_TOUCHTEST, PG_CALIB, PG_SYSINFO,
  PG_BRIGHT, PG_VOLUME
};

// Unified Wi-Fi list row (saved nets first, then scanned)
struct NetRow {
  char    ssid[33];
  int8_t  rssi;
  uint8_t enc;
  uint8_t kind;   // 0 = saved, 1 = scanned
};

#endif // UI_THEME_H
