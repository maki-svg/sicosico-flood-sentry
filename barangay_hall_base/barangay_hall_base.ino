// ================================================================
//  SICO-SICO RIVER FLASH FLOOD & RAINFALL EARLY WARNING SYSTEM
//  STATION  : BARANGAY HALL COMMAND CENTER (BASE STATION)
//  BOARD    : PCBFUN ESP32-S3 3.5" Capacitive Touch (ST77922 QSPI)
//  FEATURES :
//    - 480x320 dark-mode industrial dashboard (full PSRAM canvas)
//    - Centralized navigation, viewport clipping & partial header refresh
//    - Dual-node polled TDMA over LoRa (Node 1 Upstream, Node 2 Bridge)
//    - Explicit flood vs link state (UNKNOWN/STALE/NORMAL/ADVIS/WARN/CRIT)
//    - Centralized UTC Unix time with single PHT (UTC+8) conversion
//    - Non-blocking RGB LED & ES8311 audio alert state machine
//    - Touchscreen Wi-Fi manager, QWERTY/Symbol keyboard & MicroSD logger
// ================================================================

#include <Arduino.h>
#include <stdarg.h>
#include <math.h>
#include <FS.h>
#include <SD_MMC.h>
#include <EEPROM.h>
#include <SPI.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <time.h>
#include <TFT_eSPI.h>
#include <Adafruit_NeoPixel.h>
#include <driver/i2s.h>

#include "ST77922.h"
#include "ST77922_Touch.h"
#include "es8311.h"
#include "UITheme.h"
#include "TimeManager.h"
#include "Settings.h"
#include "EventLog.h"
#include "NetManager.h"
#include "Keyboard.h"

// ================================================================
//  FIRMWARE VERSION & BRANDING
// ================================================================
#define FW_TITLE         "FLOOD SENTRY"
#define FW_SUBTITLE      "BDRRMC Monitoring Station"
#define FW_VERSION       "v3.1-ESP32S3"
#define LOCATION_TAG     "Brgy. Sico-sico, Gigaquit, SDN"

// ================================================================
//  PIN DEFINITIONS (ESP32-S3 3.5" display — verified working)
// ================================================================
#define LORA_RX_PIN      16
#define LORA_TX_PIN      45
#define LORA_BAUD        9600

// MicroSD (4-bit SDMMC, onboard TF slot)
#define SD_CLK_PIN       5
#define SD_CMD_PIN       4
#define SD_D0_PIN        6
#define SD_D1_PIN        7
#define SD_D2_PIN        2
#define SD_D3_PIN        3

// Audio: ES8311 codec I2C 0x18 (shared touch bus 38/39); I2S MCK17 BCK18 DOUT15 WS21
#define AMP_ENABLE_PIN   1
#define BACKLIGHT_PIN    41

// WS2812 RGB status LED
#define RGB_LED_PIN      40
#define NUM_RGB_LEDS     1

#define DEFAULT_SENSOR_HEIGHT_CM  400.0f

// ================================================================
//  LINK / POLLING PROTOCOL (node firmware compatible)
// ================================================================
#define LINK_LOST_TIMEOUT_MS      45000UL
#define CALIB_ACK_TIMEOUT_MS      20000UL
#define NUM_NODES                 2
#define NODE_ID_UPSTREAM          1
#define NODE_ID_BRIDGE            2
#define POLL_MAGIC                0x5A
#define CFG_MAGIC                 0x5B    // downlink: [0x5B][id][hL][hH]
#define POLL_NORMAL_MS            8000UL
#define POLL_SURGE_MS             3000UL

#define PACKET_HEADER     0xAA
#define PACKET_FOOTER     0x55

typedef struct __attribute__((packed)) {
  uint8_t  header;
  uint8_t  stationID;
  uint32_t packetSeq;
  float    waterDistanceCm;
  float    riverDepthCm;
  float    waterLevelPct;
  float    riseRateCmPerMin;
  float    temperatureC;
  float    humidityPct;
  bool     rainDetected;
  uint8_t  alertLevel;
  uint8_t  checksum;
  uint8_t  footer;
} FloodTelemetryPacket;

FloodTelemetryPacket currentData;    // Bridge node (ID 2)
FloodTelemetryPacket upstreamData;   // Upstream node (ID 1)

unsigned long nodeLastSeenMs[NUM_NODES + 1] = {0};
uint8_t       nodeEverSeen[NUM_NODES + 1]   = {0};
bool          latchedCritical = false; // Preserved if comms drop during active Level 3 flood

// Per-node depth history for sparklines (real data only)
#define HIST_LEN 48
float   nodeDepthHist[NUM_NODES + 1][HIST_LEN];
uint8_t nodeHistIdx[NUM_NODES + 1]   = {0};
uint8_t nodeHistCount[NUM_NODES + 1] = {0};

// ================================================================
//  FLOOD RISK CLASSIFICATION
// ================================================================
enum FloodRiskState : uint8_t {
  RISK_UNKNOWN = 0,  // No telemetry received yet
  RISK_NORMAL,       // >=1 node online, all online nodes level 0
  RISK_ADVISORY,     // Level 1
  RISK_WARNING,      // Level 2
  RISK_CRITICAL,     // Level 3 (live or latched on comms loss)
  RISK_STALE         // Prior data expired (>45s), non-critical
};

// ================================================================
//  EEPROM LAYOUT (Calibration Heights Preserved)
// ================================================================
#define EEPROM_SIZE        64
#define EEPROM_MAGIC_ADDR  0
#define EEPROM_MAGIC       0xB5
#define EEPROM_H_BR_L      10
#define EEPROM_H_BR_H      11
#define EEPROM_H_US_L      14
#define EEPROM_H_US_H      15

float calibHeightCm[NUM_NODES + 1] = {0, DEFAULT_SENSOR_HEIGHT_CM, DEFAULT_SENSOR_HEIGHT_CM};

enum CalibAckState : uint8_t {
  CALIB_IDLE = 0,
  CALIB_PENDING,
  CALIB_CONFIRMED,
  CALIB_FAILED_OFFLINE,
  CALIB_TIMEOUT
};
CalibAckState calibAckState[NUM_NODES + 1] = {CALIB_IDLE, CALIB_IDLE, CALIB_IDLE};
unsigned long calibSentMs[NUM_NODES + 1]   = {0, 0, 0};

// ================================================================
//  CLOUD UPLINK CONFIG (optional)
// ================================================================
#define WIFI_SSID         "YOUR_WIFI_SSID"
#define WIFI_PASSWORD     "YOUR_WIFI_PASSWORD"
#define CLOUD_API_URL     "https://YOUR-APP.vercel.app/api/telemetry"
#define CLOUD_API_KEY     "change-me-to-a-long-random-string"

// ================================================================
//  HARDWARE OBJECTS & RENDER STATE
// ================================================================
ST77922        display;
ST77922_TOUCH  touch;
TFT_eSPI       tftRaw;
TFT_eSprite    tft(&tftRaw);
Adafruit_NeoPixel statusLed(NUM_RGB_LEDS, RGB_LED_PIN, NEO_GRB + NEO_KHZ800);

bool dirtyFull   = false;
bool dirtyHeader = false;

// ================================================================
//  GLOBAL APPLICATION & UI STATE
// ================================================================
uint32_t totalPacketsReceived = 0;
uint32_t packetErrors = 0;

uint8_t       pollTarget   = NODE_ID_UPSTREAM;
unsigned long lastPollTxMs = 0;
bool          cloudConfigured = false;

ScreenPage currentPage = PG_HOME;
uint8_t    detailNode  = NODE_ID_BRIDGE;

// Modal dialog state
bool    modalActive = false;
uint8_t modalType   = 0;
enum { MODAL_NONE = 0, MODAL_RESTART, MODAL_FORGET, MODAL_CLEARLOGS, MODAL_RESTORE, MODAL_EVENT_DETAIL };

// Alarm acknowledge (snoozes siren & full-header banner; does NOT clear flood state)
unsigned long alarmAckUntil = 0;

// Touch & gesture state
unsigned long touchIgnoreUntil = 0;
bool prevTouched = false;
int  prevTx = -1, prevTy = -1;
int8_t pressedNavIdx = -1;
uint8_t touchRot = 1;

// Numpad state (clock + calibration direct entry)
String  numpadBuffer = "";
uint8_t numpadMode   = 0; // 0=clock, 1=calib
uint8_t clockStep    = 0; // 1=HR, 2=MIN, 3=DAY, 4=MON, 5=YEAR
uint16_t manYear = 2026;
uint8_t  manMon = 1, manDay = 1, manHr = 0, manMin = 0;

// Calibration UI state
uint8_t calibNode  = NODE_ID_BRIDGE;
float   calibValue = DEFAULT_SENSOR_HEIGHT_CM;

// Wi-Fi UI state
int      wifiScroll    = 0;
int      wifiScrollMax = 0;
String   joinSsid      = "";
uint8_t  joinEnc       = 0;
int8_t   joinRssi      = 0;
String   joinPass      = "";
bool     joinShowPass  = false;
bool     joinIsSaved   = false;
String   joinErrorMsg  = "";
bool     wifiDetailsOpen = false;
enum { KB_TARGET_NONE = 0, KB_TARGET_PASS, KB_TARGET_HIDDEN_SSID } kbTarget = KB_TARGET_NONE;

// Logs UI state
#define LOGS_VISIBLE 4
#define LOGS_ROW_H   36
uint8_t logFilter = 0;
int     logScroll = 0;
int     eventDetailIdx = -1; // Selected filtered event index for modal

// Cached display/audio settings
uint8_t uiBrightness = 100;
uint8_t uiVolume     = 70;

// ================================================================
//  FORWARD DECLARATIONS
// ================================================================
void renderFull();
void renderHeaderPartial();
void drawHeader();
void drawAlarmOverlay();
void drawWifiIcon(int x, int y, uint8_t state);
uint8_t wifiIconState();
void uploadTelemetry(uint8_t sid, const FloodTelemetryPacket &d);

// ================================================================
//  FONT / TEXT METRICS & DRAWING PRIMITIVES
// ================================================================
void uiSetFont(TFT_eSprite &c, uint8_t ft) {
  switch (ft) {
    case FT_HEAD: c.setFreeFont(&FreeSansBold12pt7b); break;
    case FT_MID:  c.setFreeFont(&FreeSansBold18pt7b); break;
    case FT_BIG:  c.setFreeFont(&FreeSansBold24pt7b); break;
    default:      c.setFreeFont(&FreeSans9pt7b); break;
  }
}

uint8_t uiCapHeight(uint8_t ft) {
  switch (ft) {
    case FT_HEAD: return 18;
    case FT_MID:  return 26;
    case FT_BIG:  return 35;
    default:      return 13;
  }
}

uint8_t uiFontHeight(uint8_t ft) {
  switch (ft) {
    case FT_HEAD: return FreeSansBold12pt7b.yAdvance;
    case FT_MID:  return FreeSansBold18pt7b.yAdvance;
    case FT_BIG:  return FreeSansBold24pt7b.yAdvance;
    default:      return FreeSans9pt7b.yAdvance;
  }
}

int uiTextWidth(TFT_eSprite &c, const char* s, uint8_t ft) {
  uiSetFont(c, ft);
  return c.textWidth(s);
}

void drawCentered(TFT_eSprite &c, const char* s, int x, int y, int w, uint16_t col, uint8_t ft) {
  uiSetFont(c, ft);
  int tw = c.textWidth(s);
  c.setTextColor(col);
  c.drawString(s, x + (w - tw) / 2, y);
}

void drawTruncated(TFT_eSprite &c, const String& s, int x, int y, int maxW, uint16_t col, uint8_t ft) {
  uiSetFont(c, ft);
  c.setTextColor(col);
  if (maxW <= 8) return;
  if (c.textWidth(s) <= maxW) {
    c.drawString(s, x, y);
    return;
  }
  String t = s;
  while (t.length() > 1 && c.textWidth(t + "..") > maxW) {
    t.remove(t.length() - 1);
  }
  c.drawString(t + "..", x, y);
}

void uiBeginFrame() {
  tft.resetViewport();
  tft.setTextDatum(TL_DATUM);
  tft.setTextWrap(false, false);
  tft.fillSprite(COL_BG); // Clears full 480x320 PSRAM canvas (never use fillScreen on TFT_eSprite!)
}

void drawCard(int x, int y, int w, int h) {
  tft.fillRoundRect(x, y, w, h, CARD_R, COL_CARD);
  tft.drawRoundRect(x, y, w, h, CARD_R, COL_BORDER);
}

void drawBtn(int x, int y, int w, int h, const char* label,
             uint16_t bg, uint16_t fg, bool active = false) {
  tft.fillRoundRect(x, y, w, h, 6, active ? bg : COL_BTN);
  tft.drawRoundRect(x, y, w, h, 6, active ? COL_ACCENT : COL_BORDER);
  drawCentered(tft, label, x, y + (h - uiCapHeight(FT_BODY)) / 2, w, fg, FT_BODY);
}

// Dynamically sized status pill (text never overflows container). Returns rendered width.
int drawPill(int x, int y, int h, const char* txt, uint16_t bg, uint16_t border, uint16_t fg, int padX = 8, int minW = 0) {
  uiSetFont(tft, FT_BODY);
  int tw = tft.textWidth(txt);
  int pw = max(minW, tw + padX * 2);
  tft.fillRoundRect(x, y, pw, h, 4, bg);
  if (border != bg) tft.drawRoundRect(x, y, pw, h, 4, border);
  tft.setTextColor(fg);
  tft.drawString(txt, x + (pw - tw) / 2, y + (h - uiCapHeight(FT_BODY)) / 2);
  return pw;
}

int drawPillRight(int rx, int y, int h, const char* txt, uint16_t bg, uint16_t border, uint16_t fg, int padX = 8, int minW = 0) {
  uiSetFont(tft, FT_BODY);
  int tw = tft.textWidth(txt);
  int pw = max(minW, tw + padX * 2);
  int x = rx - pw;
  tft.fillRoundRect(x, y, pw, h, 4, bg);
  if (border != bg) tft.drawRoundRect(x, y, pw, h, 4, border);
  tft.setTextColor(fg);
  tft.drawString(txt, x + (pw - tw) / 2, y + (h - uiCapHeight(FT_BODY)) / 2);
  return pw;
}

void riskPillStyle(FloodRiskState r, uint16_t &bg, uint16_t &border, uint16_t &fg) {
  switch (r) {
    case RISK_CRITICAL: bg = COL_CRIT;        border = COL_CRIT;     fg = COL_TEXT;  break;
    case RISK_WARNING:  bg = COL_WARNING;     border = COL_WARNING;  fg = COL_BG;    break;
    case RISK_ADVISORY: bg = COL_ADVISORY;    border = COL_ADVISORY; fg = COL_BG;    break;
    case RISK_NORMAL:   bg = COL_OK;          border = COL_OK;       fg = COL_BG;    break;
    case RISK_STALE:    bg = COL_OFFLINE_BG;  border = COL_ADVISORY; fg = COL_ADVISORY; break;
    default:            bg = COL_OFFLINE_BG;  border = COL_OFFLINE;  fg = COL_TEXT2; break;
  }
}

bool inRect(int x, int y, int rx, int ry, int rw, int rh) {
  return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

void drawStatusDot(int x, int y, uint16_t col) {
  tft.fillCircle(x, y, 4, col);
}

void drawSignalBars(int x, int y, int8_t rssi, uint16_t col) {
  int bars = 0;
  if (rssi > -55) bars = 4; else if (rssi > -65) bars = 3;
  else if (rssi > -75) bars = 2; else if (rssi > -85) bars = 1;
  for (int i = 0; i < 4; i++) {
    int bh = 4 + i * 3;
    tft.fillRect(x + i * 5, y + 12 - bh, 4, bh, (i < bars) ? col : COL_BORDER);
  }
}

// ================================================================
//  NODE STATUS & FLOOD RISK HELPERS
// ================================================================
bool nodeOnline(uint8_t id) {
  return (id >= 1 && id <= NUM_NODES) &&
         nodeEverSeen[id] &&
         (millis() - nodeLastSeenMs[id] < LINK_LOST_TIMEOUT_MS);
}

bool nodeStale(uint8_t id) {
  return (id >= 1 && id <= NUM_NODES) &&
         nodeEverSeen[id] &&
         (millis() - nodeLastSeenMs[id] >= LINK_LOST_TIMEOUT_MS);
}

int onlineNodeCount() {
  int n = 0;
  for (uint8_t i = 1; i <= NUM_NODES; i++) if (nodeOnline(i)) n++;
  return n;
}

FloodTelemetryPacket* nodeData(uint8_t id) {
  return (id == NODE_ID_UPSTREAM) ? &upstreamData : &currentData;
}

const char* nodeName(uint8_t id) {
  return (id == NODE_ID_UPSTREAM) ? "UPSTREAM" : "BRIDGE";
}

uint8_t maxOnlineAlertLevel() {
  uint8_t lvl = 0;
  for (uint8_t i = 1; i <= NUM_NODES; i++) {
    if (nodeOnline(i)) {
      uint8_t a = nodeData(i)->alertLevel;
      if (a > lvl) lvl = a;
    }
  }
  return lvl;
}

FloodRiskState evaluateRiskState() {
  uint8_t onCnt = onlineNodeCount();
  uint8_t maxOnline = maxOnlineAlertLevel();
  if (latchedCritical || (onCnt > 0 && maxOnline >= 3)) {
    return RISK_CRITICAL;
  }
  if (onCnt == 0) {
    return (nodeEverSeen[1] || nodeEverSeen[2]) ? RISK_STALE : RISK_UNKNOWN;
  }
  if (maxOnline == 2) return RISK_WARNING;
  if (maxOnline == 1) return RISK_ADVISORY;
  return RISK_NORMAL;
}

const char* riskLabel(FloodRiskState r) {
  switch (r) {
    case RISK_CRITICAL: return "CRITICAL";
    case RISK_WARNING:  return "WARNING";
    case RISK_ADVISORY: return "ADVISORY";
    case RISK_NORMAL:   return "NORMAL";
    case RISK_STALE:    return "STALE";
    default:            return "UNKNOWN";
  }
}

const char* riskShortLabel(FloodRiskState r) {
  switch (r) {
    case RISK_CRITICAL: return "CRIT";
    case RISK_WARNING:  return "WARN";
    case RISK_ADVISORY: return "ADVIS";
    case RISK_NORMAL:   return "NORMAL";
    case RISK_STALE:    return "STALE";
    default:            return "UNKNOWN";
  }
}

uint16_t riskColor(FloodRiskState r) {
  switch (r) {
    case RISK_CRITICAL: return COL_CRIT;
    case RISK_WARNING:  return COL_WARNING;
    case RISK_ADVISORY: return COL_ADVISORY;
    case RISK_NORMAL:   return COL_OK;
    case RISK_STALE:    return COL_ADVISORY;
    default:            return COL_OFFLINE;
  }
}

uint8_t worstNodeId() {
  uint8_t bestId = 0;
  uint8_t bestLvl = 0;
  for (uint8_t i = 1; i <= NUM_NODES; i++) {
    if (nodeEverSeen[i] && nodeData(i)->alertLevel >= bestLvl && nodeData(i)->alertLevel > 0) {
      bestLvl = nodeData(i)->alertLevel;
      bestId = i;
    }
  }
  return bestId;
}

// ================================================================
//  LED MANAGER (WS2812 RGB on GPIO 40 — non-blocking, priority-driven)
// ================================================================
static uint8_t  ledLastR = 255, ledLastG = 255, ledLastB = 255, ledLastBr = 255;
static unsigned long ledLastCheckMs = 0;

void applyLedColor(uint8_t r, uint8_t g, uint8_t b) {
  uint8_t bright = map(uiBrightness, 10, 100, 16, 72); // Moderate non-blinding brightness
  if (r == ledLastR && g == ledLastG && b == ledLastB && bright == ledLastBr) return;
  ledLastR = r; ledLastG = g; ledLastB = b; ledLastBr = bright;
  statusLed.setBrightness(bright);
  statusLed.setPixelColor(0, statusLed.Color(r, g, b));
  statusLed.show();
}

void updateLedStatus() {
  unsigned long now = millis();
  if (now - ledLastCheckMs < 50UL) return;
  ledLastCheckMs = now;

  FloodRiskState risk = evaluateRiskState();
  switch (risk) {
    case RISK_CRITICAL:
      // Confirmed critical flood (or latched critical on comms loss): Solid Red
      applyLedColor(255, 0, 0);
      break;
    case RISK_WARNING:
      applyLedColor(255, 95, 0);
      break;
    case RISK_ADVISORY:
      applyLedColor(255, 200, 0);
      break;
    case RISK_NORMAL:
      // Valid telemetry normal monitoring: Green
      applyLedColor(0, 220, 0);
      break;
    case RISK_STALE:
    case RISK_UNKNOWN:
    default: {
      // LoRa unavailable / offline (never red!): Blinking Blue
      bool on = ((now % 1000UL) < 450UL);
      applyLedColor(0, 0, on ? 255 : 0);
      break;
    }
  }
}

// ================================================================
//  AUDIO ENGINE (ES8311 I2S — non-blocking, volume-scaled)
// ================================================================
#define I2S_PORT            I2S_NUM_0
#define AUDIO_SAMPLE_RATE   16000
#define AUDIO_FRAMES        256
#define AUDIO_BUF_SAMPLES   (AUDIO_FRAMES * 2)

static bool          i2sReady       = false;
static float         audioPhase     = 0.0f;
static int16_t       audioBuf[AUDIO_BUF_SAMPLES];
static float         audioFreq      = 0.0f;
static bool          audioSounding  = false;
static float         audioBeepFreq  = 2400.0f;
static unsigned long audioBeepEndMs = 0;
static unsigned long lastSirenStep  = 0;
static int           sirenFreq      = 1000;
static bool          sirenSweepUp   = true;

void audioBeep(float freq, unsigned long ms) {
  audioBeepFreq = freq;
  audioBeepEndMs = millis() + ms;
}

bool audioInit() {
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = AUDIO_SAMPLE_RATE;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  cfg.dma_buf_count = 8;
  cfg.dma_buf_len = 240;
  cfg.use_apll = true;
  cfg.tx_desc_auto_clear = true;
  #ifdef I2S_MCLK_MULTIPLE_384
  cfg.mclk_multiple = I2S_MCLK_MULTIPLE_384;
  #else
  cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
  #endif
  if (i2s_driver_install(I2S_PORT, &cfg, 0, NULL) != ESP_OK) return false;
  i2s_pin_config_t pins = {};
  pins.mck_io_num = 17; pins.bck_io_num = 18; pins.ws_io_num = 21;
  pins.data_out_num = 15; pins.data_in_num = GPIO_NUM_NC;
  i2s_set_pin(I2S_PORT, &pins);
  pinMode(AMP_ENABLE_PIN, OUTPUT);
  digitalWrite(AMP_ENABLE_PIN, LOW);
  if (es8311_codec_init() != ESP_OK) return false;
  return true;
}

void audioService() {
  if (!i2sReady) return;
  float f = audioSounding ? audioFreq : 0.0f;
  float vol = uiVolume / 100.0f;
  int16_t amp = (int16_t)(11000.0f * vol);
  const float step = 6.2831853f * f / AUDIO_SAMPLE_RATE;
  for (int i = 0; i < AUDIO_FRAMES; i++) {
    int16_t s = 0;
    if (f > 0.0f) {
      s = (int16_t)(sinf(audioPhase) * amp);
      audioPhase += step;
      if (audioPhase >= 6.2831853f) audioPhase -= 6.2831853f;
    }
    audioBuf[i * 2] = s; audioBuf[i * 2 + 1] = s;
  }
  size_t written = 0;
  i2s_write(I2S_PORT, audioBuf, sizeof(audioBuf), &written, pdMS_TO_TICKS(20));
}

void updateAudioAlerts() {
  unsigned long now = millis();
  if (audioBeepEndMs && now < audioBeepEndMs) {
    audioFreq = audioBeepFreq; audioSounding = true; return;
  }
  if (uiVolume == 0) { audioSounding = false; return; }

  FloodRiskState risk = evaluateRiskState();
  if (risk == RISK_CRITICAL) {
    if (now < alarmAckUntil) { audioSounding = false; return; } // Snoozed siren for 60s
    if (now - lastSirenStep >= 15UL) {
      lastSirenStep = now;
      if (sirenSweepUp) { sirenFreq += 80; if (sirenFreq >= 2800) sirenSweepUp = false; }
      else { sirenFreq -= 80; if (sirenFreq <= 1000) sirenSweepUp = true; }
    }
    audioFreq = sirenFreq; audioSounding = true;
  } else if (risk == RISK_WARNING) {
    unsigned long c = now % 2000UL;
    audioSounding = (c < 120 || (c >= 200 && c < 320));
    audioFreq = 2000.0f;
  } else if (risk == RISK_ADVISORY) {
    unsigned long c = now % 8000UL;
    audioSounding = (c < 150);
    audioFreq = 1600.0f;
  } else {
    audioSounding = false;
  }
}

// ================================================================
//  MICROSD
// ================================================================
bool sdReady = false;

void logToSD(const char* path, const String& line) {
  if (!sdReady) return;
  File f = SD_MMC.open(path, FILE_APPEND);
  if (f) { f.println(line); f.close(); }
}

void initSDCard() {
  if (!SD_MMC.setPins(SD_CLK_PIN, SD_CMD_PIN, SD_D0_PIN, SD_D1_PIN, SD_D2_PIN, SD_D3_PIN)) {
    Serial.println("[SD] pin mapping failed");
    sdReady = false;
  } else if (!SD_MMC.begin("/sdcard", false)) {
    Serial.println("[SD] not detected");
    sdReady = false;
  } else {
    sdReady = true;
    Serial.println("[SD] mounted (4-bit SDMMC)");
    if (!SD_MMC.exists("/flood_history.csv"))
      logToSD("/flood_history.csv", "TIMESTAMP_PHT,UNIX_UTC,STATION,SEQ,DEPTH_CM,CLEARANCE_CM,RISE_RATE,TEMP_C,HUM_PCT,RAIN,ALERT_LEVEL");
    if (!SD_MMC.exists("/evacuation_alerts.csv"))
      logToSD("/evacuation_alerts.csv", "TIMESTAMP_PHT,UNIX_UTC,STATION,ALERT_STAGE,DEPTH_CM,RISE_RATE,STATUS");
  }
  EventLog.begin(sdReady);
}

// ================================================================
//  CALIBRATION DOWNLINK & VERIFICATION
// ================================================================
void sendCalibFrame(uint8_t nodeId, float heightCm) {
  uint16_t h = (uint16_t)constrain(heightCm, 100.0f, 2000.0f);
  uint8_t frame[4] = {CFG_MAGIC, nodeId, (uint8_t)(h & 0xFF), (uint8_t)(h >> 8)};
  Serial2.write(frame, 4);
  Serial2.flush();
}

void saveCalibHeight(uint8_t nodeId, float h) {
  calibHeightCm[nodeId] = h;
  uint16_t v = (uint16_t)h;
  EEPROM.write(EEPROM_MAGIC_ADDR, EEPROM_MAGIC);
  if (nodeId == NODE_ID_BRIDGE) {
    EEPROM.write(EEPROM_H_BR_L, v & 0xFF);
    EEPROM.write(EEPROM_H_BR_H, v >> 8);
  } else {
    EEPROM.write(EEPROM_H_US_L, v & 0xFF);
    EEPROM.write(EEPROM_H_US_H, v >> 8);
  }
  EEPROM.commit();

  sendCalibFrame(nodeId, h);
  calibSentMs[nodeId] = millis();
  if (nodeOnline(nodeId)) {
    calibAckState[nodeId] = CALIB_PENDING;
  } else {
    calibAckState[nodeId] = CALIB_FAILED_OFFLINE;
  }
}

void loadCalibHeights() {
  EEPROM.begin(EEPROM_SIZE);
  if (EEPROM.read(EEPROM_MAGIC_ADDR) == EEPROM_MAGIC) {
    uint16_t b = EEPROM.read(EEPROM_H_BR_L) | (EEPROM.read(EEPROM_H_BR_H) << 8);
    if (b >= 100 && b <= 2000) calibHeightCm[NODE_ID_BRIDGE] = b;
    uint16_t u = EEPROM.read(EEPROM_H_US_L) | (EEPROM.read(EEPROM_H_US_H) << 8);
    if (u >= 100 && u <= 2000) calibHeightCm[NODE_ID_UPSTREAM] = u;
  }
}

// ================================================================
//  CRC + LORA RX
// ================================================================
uint8_t calculateChecksum(const uint8_t *data, size_t length) {
  uint8_t crc = 0;
  for (size_t i = 0; i < length; i++) crc ^= data[i];
  return crc;
}

uint8_t rxBuffer[sizeof(FloodTelemetryPacket) + 8];
int     rxIndex = 0;

void processLoRaStream() {
  while (Serial2.available()) {
    uint8_t byteIn = Serial2.read();
    if (rxIndex == 0) {
      if (byteIn == PACKET_HEADER) rxBuffer[rxIndex++] = byteIn;
      continue;
    }
    rxBuffer[rxIndex++] = byteIn;
    if (rxIndex == sizeof(FloodTelemetryPacket)) {
      FloodTelemetryPacket *cand = (FloodTelemetryPacket*)rxBuffer;
      if (cand->footer == PACKET_FOOTER) {
        uint8_t exp  = cand->checksum;
        uint8_t calc = calculateChecksum(rxBuffer + 1, sizeof(FloodTelemetryPacket) - 3);
        if (exp == calc) {
          uint8_t sid = cand->stationID;
          if (sid < 1 || sid > NUM_NODES) { rxIndex = 0; continue; }

          FloodTelemetryPacket *dest = nodeData(sid);
          bool wasOnline = nodeOnline(sid);
          bool firstEver = !nodeEverSeen[sid];
          memcpy(dest, cand, sizeof(FloodTelemetryPacket));
          nodeLastSeenMs[sid] = millis();
          nodeEverSeen[sid]   = 1;
          totalPacketsReceived++;

          // Sparkline history
          uint8_t hi = nodeHistIdx[sid];
          nodeDepthHist[sid][hi] = dest->riverDepthCm;
          nodeHistIdx[sid] = (hi + 1) % HIST_LEN;
          if (nodeHistCount[sid] < HIST_LEN) nodeHistCount[sid]++;

          // Latched critical alarm policy
          if (dest->alertLevel >= 3) {
            latchedCritical = true;
          } else if (maxOnlineAlertLevel() < 3) {
            latchedCritical = false;
          }

          // Link events
          if (!wasOnline) {
            EventLog.add(EV_INFO, EV_CAT_LORA, sid,
                         firstEver ? "Node connected" : "Node link restored");
            if (calibAckState[sid] == CALIB_FAILED_OFFLINE) {
              // Retry downlink calibration once node returns online
              sendCalibFrame(sid, calibHeightCm[sid]);
              calibAckState[sid] = CALIB_PENDING;
              calibSentMs[sid] = millis();
            }
          }

          // Verify pending remote calibration against returned telemetry
          if (calibAckState[sid] == CALIB_PENDING && (millis() - calibSentMs[sid]) >= 300UL) {
            if (dest->riverDepthCm > 0.5f &&
                fabsf((dest->waterDistanceCm + dest->riverDepthCm) - calibHeightCm[sid]) <= 2.5f) {
              calibAckState[sid] = CALIB_CONFIRMED;
              EventLog.addf(EV_INFO, EV_CAT_CALIB, sid, "Calib confirmed: %.0fcm", calibHeightCm[sid]);
              if (currentPage == PG_CALIB) dirtyFull = true;
            }
          }

          // Alert escalation / recovery logging
          static uint8_t lastStage[NUM_NODES + 1] = {0};
          if (dest->alertLevel != lastStage[sid]) {
            const char* names[] = {"NORMAL", "ADVISORY", "WARNING", "CRITICAL"};
            uint8_t clamped = min((uint8_t)3, dest->alertLevel);
            if (dest->alertLevel > lastStage[sid]) {
              EventLog.addf(dest->alertLevel >= 3 ? EV_CRIT : EV_WARN, EV_CAT_ALERT, sid,
                            "Alert -> %s (%.1fcm)", names[clamped], dest->riverDepthCm);
            } else {
              EventLog.addf(EV_INFO, EV_CAT_ALERT, sid,
                            "Alert cleared -> %s", names[clamped]);
            }
            lastStage[sid] = dest->alertLevel;
            dirtyHeader = true;
          }

          // SD telemetry CSV (consistent PHT + UTC Unix stamp)
          char csvTime[32];
          TimeMgr.formatCsvStamp(csvTime, sizeof(csvTime));
          TimeTrust tt;
          uint32_t stamp = TimeMgr.currentStamp(tt);
          uint32_t utcVal = (tt != TIME_UNSYNCED) ? stamp : 0;

          String hist = String(csvTime) + "," + String(utcVal) + "," + String(sid) + "," +
                        String(dest->packetSeq) + "," + String(dest->riverDepthCm, 1) + "," +
                        String(dest->waterDistanceCm, 1) + "," + String(dest->riseRateCmPerMin, 1) + "," +
                        String(dest->temperatureC, 1) + "," + String(dest->humidityPct, 0) + "," +
                        (dest->rainDetected ? "1" : "0") + "," + String(dest->alertLevel);
          logToSD("/flood_history.csv", hist);

          if (dest->alertLevel >= 1) {
            const char* stages[] = {"NORMAL", "ADVISORY", "WARNING", "CRITICAL"};
            String evLine = String(csvTime) + "," + String(utcVal) + "," + String(sid) + "," +
                            stages[min((uint8_t)3, dest->alertLevel)] + "," +
                            String(dest->riverDepthCm, 1) + "," + String(dest->riseRateCmPerMin, 1) + ",ACTIVE";
            logToSD("/evacuation_alerts.csv", evLine);
          }

          uploadTelemetry(sid, *dest);

          // Event-driven UI refresh only on active pages showing telemetry
          if (currentPage == PG_HOME || (currentPage == PG_NODE && detailNode == sid)) {
            dirtyFull = true;
          } else {
            dirtyHeader = true;
          }
        } else {
          packetErrors++;
        }
      } else {
        packetErrors++;
      }
      rxIndex = 0;
    }
  }
}

// ================================================================
//  CLOUD UPLOAD
// ================================================================
void uploadTelemetry(uint8_t sid, const FloodTelemetryPacket &d) {
  if (!cloudConfigured || !Net.isConnected()) return;
  char json[320];
  snprintf(json, sizeof(json),
    "{\"node\":%u,\"seq\":%lu,\"depthCm\":%.1f,\"clearanceCm\":%.1f,"
    "\"levelPct\":%.1f,\"riseCmMin\":%.1f,\"tempC\":%.1f,\"humPct\":%.0f,"
    "\"rain\":%s,\"alert\":%u,\"uptimeMs\":%lu}",
    sid, (unsigned long)d.packetSeq, d.riverDepthCm, d.waterDistanceCm,
    d.waterLevelPct, d.riseRateCmPerMin, d.temperatureC, d.humidityPct,
    d.rainDetected ? "true" : "false", d.alertLevel, millis());
  HTTPClient http;
  http.begin(CLOUD_API_URL);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Authorization", String("Bearer ") + CLOUD_API_KEY);
  http.setTimeout(3000);
  int code = http.POST((uint8_t*)json, strlen(json));
  http.end();
  if (code <= 0) Serial.printf("[CLOUD] node %u upload failed\n", sid);
}

// ================================================================
//  BACKLIGHT (PWM on GPIO41)
// ================================================================
void setBacklight(uint8_t pct) {
  if (pct < 5) pct = 5;
  if (pct > 100) pct = 100;
  ledcWrite(BACKLIGHT_PIN, (pct * 255) / 100);
}

// ================================================================
//  SHARED WIDGETS: HEADER, ALARM BANNER, WIFI ICON, BOTTOM NAV
// ================================================================
uint8_t wifiIconState() {
  if (!Net.wifiEnabled()) return WIFI_ICON_OFF;
  if (Net.scanning()) return WIFI_ICON_SCAN;
  if (Net.state() == NET_CONNECTING || currentPage == PG_WIFI_JOIN) return WIFI_ICON_CONN;
  if (Net.isConnected()) return (Net.rssi() < -75) ? WIFI_ICON_WEAK : WIFI_ICON_ON;
  if (Net.state() == NET_FAILED) return WIFI_ICON_FAIL;
  return WIFI_ICON_DISC;
}

void drawWifiIcon(int x, int y, uint8_t state) {
  // Subtle framed button (34x28) so header icon looks clickable and distinct
  tft.fillRoundRect(x, y, 34, 28, 6, COL_CARD);
  tft.drawRoundRect(x, y, 34, 28, 6, (state == WIFI_ICON_ON) ? COL_BORDER : COL_BORDER);

  int cx = x + 17, cy = y + 21;
  uint16_t col;
  switch (state) {
    case WIFI_ICON_OFF:  col = COL_OFFLINE; break;
    case WIFI_ICON_DISC: col = COL_TEXT2; break;
    case WIFI_ICON_SCAN: col = COL_ACCENT; break;
    case WIFI_ICON_CONN: col = COL_ADVISORY; break;
    case WIFI_ICON_ON:   col = COL_OK; break;
    case WIFI_ICON_WEAK: col = COL_WARNING; break;
    default:             col = COL_CRIT; break;
  }
  tft.fillCircle(cx, cy, 2, col);
  int arcs = (state == WIFI_ICON_WEAK || state == WIFI_ICON_OFF || state == WIFI_ICON_DISC) ? 1 : 3;
  for (int a = 0; a < arcs; a++) {
    int r = 5 + a * 4;
    uint16_t ac = col;
    if (state == WIFI_ICON_SCAN && ((millis() / 250UL) % 3) != (unsigned)a) ac = COL_BORDER;
    for (int deg = 38; deg <= 142; deg += 4) {
      float rad = deg * PI / 180.0f;
      int px = cx + (int)(r * cosf(rad));
      int py = cy - (int)(r * sinf(rad));
      tft.drawPixel(px, py, ac);
      tft.drawPixel(px + 1, py, ac);
    }
  }
  if (state == WIFI_ICON_OFF) {
    tft.drawLine(x + 8, y + 22, x + 26, y + 6, COL_CRIT);
  }
}

void drawAlarmOverlay() {
  if (evaluateRiskState() != RISK_CRITICAL) return;
  if (millis() < alarmAckUntil) return;
  uint8_t nid = worstNodeId();
  FloodTelemetryPacket *d = nodeData(nid ? nid : NODE_ID_BRIDGE);
  tft.fillRect(0, 0, SCR_W, HEADER_H, COL_CRIT);
  tft.drawFastHLine(0, HEADER_H - 1, SCR_W, COL_TEXT);
  char b[64];
  if (onlineNodeCount() == 0) {
    snprintf(b, sizeof(b), "CRITICAL LATCHED (COMMS LOST)");
  } else {
    snprintf(b, sizeof(b), "CRITICAL - %s %.1fcm", nodeName(nid), d->riverDepthCm);
  }
  drawTruncated(tft, String(b), PAD, 14, SCR_W - 86, COL_TEXT, FT_HEAD);
  tft.fillRoundRect(SCR_W - 72, 10, 64, 28, 6, COL_BG);
  tft.drawRoundRect(SCR_W - 72, 10, 64, 28, 6, COL_TEXT);
  drawCentered(tft, "ACK", SCR_W - 72, 10 + (28 - uiCapHeight(FT_BODY)) / 2, 64, COL_TEXT, FT_BODY);
}

void drawHeader() {
  tft.fillRect(0, 0, SCR_W, HEADER_H, COL_BG);
  tft.drawFastHLine(0, HEADER_H - 1, SCR_W, COL_BORDER);

  // Right-to-left layout so badges never overlap or clip
  // 1. Nodes count pill (rightmost, minW=46 -> x=426..472)
  int up = onlineNodeCount();
  char nb[12];
  snprintf(nb, sizeof(nb), "%d/%d", up, NUM_NODES);
  uint16_t nBg = (up == NUM_NODES) ? COL_OK : (up == 0 ? COL_OFFLINE_BG : COL_WARNING);
  uint16_t nBd = (up == 0) ? COL_OFFLINE : nBg;
  uint16_t nFg = (up == 0) ? COL_TEXT2 : COL_BG;
  int nodeW = drawPillRight(SCR_W - PAD, 10, 28, nb, nBg, nBd, nFg, 9, 46);

  // 2. Wi-Fi icon button (34x28, 6px gap left of node pill)
  int wifiX = SCR_W - PAD - nodeW - 6 - 34;
  drawWifiIcon(wifiX, 10, wifiIconState());

  // 3. Flood Risk pill (6px gap left of Wi-Fi button, sized dynamically to text)
  FloodRiskState risk = evaluateRiskState();
  uint16_t rBg, rBd, rFg;
  riskPillStyle(risk, rBg, rBd, rFg);
  int riskW = drawPillRight(wifiX - 6, 10, 28, riskLabel(risk), rBg, rBd, rFg, 9, 68);
  int rightLimit = wifiX - 6 - riskW - 8;

  // Left: Title & PHT clock constrained strictly within rightLimit
  uiSetFont(tft, FT_HEAD);
  tft.setTextColor(COL_ACCENT);
  tft.drawString(FW_TITLE, PAD, 4);

  char clk[36];
  TimeMgr.formatHeaderPht(clk, sizeof(clk));
  drawTruncated(tft, String(clk), PAD, 27, rightLimit - PAD,
                TimeMgr.isValid() ? COL_TEXT2 : COL_ADVISORY, FT_BODY);

  // Unacknowledged critical alarm banner overrides header cleanly
  drawAlarmOverlay();
}

void drawNavIcon(int idx, int cx, int cy, uint16_t col) {
  switch (idx) {
    case 0: // HOME: house outline
      tft.drawLine(cx - 7, cy, cx, cy - 6, col);
      tft.drawLine(cx, cy - 6, cx + 7, cy, col);
      tft.drawRect(cx - 5, cy, 11, 7, col);
      break;
    case 1: // CALIB: target / gauge
      tft.drawCircle(cx, cy, 6, col);
      tft.drawFastHLine(cx - 8, cy, 17, col);
      tft.drawFastVLine(cx, cy - 8, 17, col);
      break;
    case 2: // LOGS: list lines
      for (int r = -4; r <= 4; r += 4) {
        tft.fillRect(cx - 7, cy + r, 3, 2, col);
        tft.fillRect(cx - 2, cy + r, 10, 2, col);
      }
      break;
    default: // SET: sliders
      tft.drawFastHLine(cx - 7, cy - 4, 15, col);
      tft.fillCircle(cx - 2, cy - 4, 2, col);
      tft.drawFastHLine(cx - 7, cy + 1, 15, col);
      tft.fillCircle(cx + 3, cy + 1, 2, col);
      tft.drawFastHLine(cx - 7, cy + 6, 15, col);
      tft.fillCircle(cx - 4, cy + 6, 2, col);
      break;
  }
}

void drawNavBar(int active) {
  tft.fillRect(0, NAV_Y, SCR_W, NAV_H, COL_CARD);
  tft.drawFastHLine(0, NAV_Y, SCR_W, COL_BORDER);
  const char* labels[4] = {"HOME", "CALIB", "LOGS", "SET"};
  for (int i = 0; i < 4; i++) {
    int x = i * 120;
    bool isAct = (i == active);
    bool isPrs = (i == pressedNavIdx);
    if (isAct || isPrs) {
      tft.fillRoundRect(x + 5, NAV_Y + 5, 110, NAV_H - 10, 6, isPrs ? COL_BTN : COL_BG);
      tft.drawRoundRect(x + 5, NAV_Y + 5, 110, NAV_H - 10, 6, COL_ACCENT);
      tft.fillRect(x + 28, NAV_Y + 5, 64, 2, COL_ACCENT);
    }
    uint16_t fg = (isAct || isPrs) ? COL_ACCENT : COL_TEXT2;
    drawNavIcon(i, x + 60, NAV_Y + 19, fg);
    drawCentered(tft, labels[i], x, NAV_Y + 34, 120, fg, FT_BODY);
  }
}

// ================================================================
//  PAGE: HOME DASHBOARD (Content Y = 48..263)
// ================================================================
void drawNodeMiniCard(int x, int y, int w, int h, uint8_t nodeId) {
  drawCard(x, y, w, h);
  FloodTelemetryPacket *d = nodeData(nodeId);
  bool online = nodeOnline(nodeId);
  bool stale  = nodeStale(nodeId);

  // Header row (y+4..y+25) + crisp divider
  uiSetFont(tft, FT_BODY);
  tft.setTextColor(COL_TEXT);
  tft.drawString(nodeName(nodeId), x + 10, y + 7);

  if (online) {
    drawPillRight(x + w - 8, y + 4, 19, "ONLINE", COL_OK, COL_OK, COL_BG, 7);
  } else if (stale) {
    drawPillRight(x + w - 8, y + 4, 19, "STALE", COL_OFFLINE_BG, COL_ADVISORY, COL_ADVISORY, 7);
  } else {
    drawPillRight(x + w - 8, y + 4, 19, "OFFLINE", COL_OFFLINE_BG, COL_OFFLINE, COL_TEXT2, 7);
  }
  tft.drawFastHLine(x + 8, y + 26, w - 16, COL_BORDER);

  // Primary water level (FT_MID 18pt) + right-aligned stage pill (no overlap up to 999.9 cm)
  if (!online && !stale) {
    uiSetFont(tft, FT_MID);
    tft.setTextColor(COL_OFFLINE);
    tft.drawString("--", x + 10, y + 32);
    int nw = tft.textWidth("--");
    uiSetFont(tft, FT_BODY);
    tft.setTextColor(COL_TEXT2);
    tft.drawString("cm", x + 14 + nw, y + 43);
    drawPillRight(x + w - 8, y + 35, 20, "NO DATA", COL_OFFLINE_BG, COL_BORDER, COL_TEXT2, 6);
  } else {
    uint8_t lvl = min((uint8_t)3, d->alertLevel);
    uint16_t valCol = online ? alertColor(lvl) : COL_TEXT2;
    uiSetFont(tft, FT_MID);
    tft.setTextColor(valCol);
    char db[16]; snprintf(db, sizeof(db), "%.1f", d->riverDepthCm);
    tft.drawString(db, x + 10, y + 32);
    int nw = tft.textWidth(db);
    uiSetFont(tft, FT_BODY);
    tft.setTextColor(COL_TEXT2);
    tft.drawString("cm", x + 14 + nw, y + 43);

    const char* stages[] = {"NORMAL", "ADVIS", "WARN", "CRIT"};
    uint16_t sBg = online ? alertColor(lvl) : COL_OFFLINE_BG;
    uint16_t sBd = online ? sBg : COL_ADVISORY;
    uint16_t sFg = !online ? COL_ADVISORY : ((lvl == 3) ? COL_TEXT : COL_BG);
    drawPillRight(x + w - 8, y + 35, 20, online ? stages[lvl] : "STALE", sBg, sBd, sFg, 6);
  }
  tft.drawFastHLine(x + 8, y + 61, w - 16, COL_BORDER);

  // 4 cleanly spaced telemetry rows (y+67, 83, 99, 115 -> ends y+128 inside h=135)
  int sy = y + 66;
  auto row = [&](const char* l, const char* v, uint16_t vc) {
    uiSetFont(tft, FT_BODY);
    tft.setTextColor(COL_TEXT2); tft.drawString(l, x + 10, sy);
    int vw = tft.textWidth(v);
    tft.setTextColor(vc); tft.drawString(v, x + w - 10 - vw, sy);
    sy += 16;
  };

  if (!online && !stale) {
    row("Rise rate", "-- cm/m", COL_TEXT2);
    row("Temp / RH", "-- C  --%", COL_TEXT2);
    row("Rain", "--", COL_TEXT2);
    row("Updated", "No data", COL_OFFLINE);
  } else {
    uint16_t vc = online ? COL_TEXT : COL_TEXT2;
    char b1[24];
    snprintf(b1, sizeof(b1), "%+.1f cm/m", d->riseRateCmPerMin);
    row("Rise rate", b1, (online && d->riseRateCmPerMin >= 5.0f) ? COL_CRIT : vc);

    snprintf(b1, sizeof(b1), "%.1fC  %.0f%%", d->temperatureC, d->humidityPct);
    row("Temp / RH", b1, vc);

    row("Rain", d->rainDetected ? "YES" : "No", (online && d->rainDetected) ? COL_ACCENT : vc);

    unsigned long ageS = (millis() - nodeLastSeenMs[nodeId]) / 1000UL;
    if (online) snprintf(b1, sizeof(b1), "%lus ago", ageS);
    else snprintf(b1, sizeof(b1), "Stale %lus", ageS);
    row("Updated", b1, online ? COL_TEXT2 : COL_ADVISORY);
  }
}

void drawHome() {
  uiBeginFrame();
  drawHeader();

  int sw = SCR_W - 2 * PAD; // 464

  // 1. Flood Risk & LoRa Status Strip (y=50..76, h=26)
  int rsy = CONTENT_Y + 2;
  drawCard(PAD, rsy, sw, 26);
  FloodRiskState risk = evaluateRiskState();
  uint16_t rBg, rBd, rFg;
  riskPillStyle(risk, rBg, rBd, rFg);
  int pw = drawPill(PAD + 4, rsy + 3, 20, riskLabel(risk), rBg, rBd, rFg, 7, 68);

  const char* bannerMsg;
  uint16_t msgCol = COL_TEXT2;
  if (risk == RISK_UNKNOWN) {
    bannerMsg = "Flood status unknown - nodes offline";
    msgCol = COL_TEXT2;
  } else if (risk == RISK_STALE) {
    bannerMsg = "Telemetry stale - no active LoRa link";
    msgCol = COL_ADVISORY;
  } else if (risk == RISK_CRITICAL && onlineNodeCount() == 0) {
    bannerMsg = "CRITICAL latched - link lost!";
    msgCol = COL_CRIT;
  } else if (onlineNodeCount() < NUM_NODES) {
    bannerMsg = "Partial LoRa link (1/2 online)";
    msgCol = COL_WARNING;
  } else {
    bannerMsg = "All nodes online - tap card for detail";
    msgCol = COL_TEXT2;
  }
  drawTruncated(tft, String(bannerMsg), PAD + 4 + pw + 8, rsy + 6, sw - (pw + 18), msgCol, FT_BODY);

  // 2. Two Equal Monitoring Cards (y=80..215, h=135)
  int cardW = 228, cardH = 135, gap = 8;
  int cy = rsy + 30;
  drawNodeMiniCard(PAD, cy, cardW, cardH, NODE_ID_BRIDGE);
  drawNodeMiniCard(PAD + cardW + gap, cy, cardW, cardH, NODE_ID_UPSTREAM);

  // 3. System Health Panel (y=219..260, h=41)
  int hy = cy + cardH + 4;
  int hh = NAV_Y - hy - 4;
  drawCard(PAD, hy, sw, hh);

  // Helper: draw "LABEL VALUE" — value positioned after measured label width
  auto drawKV = [&](int bx, int by, const char* lbl, const char* val, uint16_t vc, bool dot = false) {
    if (dot) {
      tft.fillCircle(bx + 3, by + 6, 3, vc);
      bx += 11;
    }
    uiSetFont(tft, FT_BODY);
    tft.setTextColor(COL_TEXT2);
    tft.drawString(lbl, bx, by);
    int lw = tft.textWidth(lbl);
    tft.setTextColor(vc);
    tft.drawString(val, bx + lw + 4, by);
  };

  int row1Y = hy + 5, row2Y = hy + 22;

  // Row 1: 3 evenly divided columns with hairline dividers
  tft.drawFastVLine(PAD + 154, hy + 4, 15, COL_BORDER);
  tft.drawFastVLine(PAD + 312, hy + 4, 15, COL_BORDER);

  drawKV(PAD + 8, row1Y, "BASE:", "ONLINE", COL_OK, true);

  int onCnt = onlineNodeCount();
  drawKV(PAD + 162, row1Y, "LORA:",
         onCnt == 0 ? "NO LINK" : (onCnt == 1 ? "1/2 OK" : "2/2 OK"),
         onCnt == NUM_NODES ? COL_OK : (onCnt == 0 ? COL_OFFLINE : COL_WARNING), true);

  drawKV(PAD + 320, row1Y, "WIFI:",
         Net.isConnected() ? "CONN" : (Net.wifiEnabled() ? "DISC" : "OFF"),
         Net.isConnected() ? COL_OK : (Net.wifiEnabled() ? COL_ADVISORY : COL_OFFLINE), true);

  // Row 2: 4 balanced telemetry counters/flags
  char pktStr[20], errStr[16];
  snprintf(pktStr, sizeof(pktStr), "%lu", totalPacketsReceived);
  snprintf(errStr, sizeof(errStr), "%lu", packetErrors);

  drawKV(PAD + 8,   row2Y, "PKT:", pktStr, COL_TEXT);
  drawKV(PAD + 126, row2Y, "ERR:", errStr, packetErrors > 0 ? COL_WARNING : COL_TEXT);
  drawKV(PAD + 236, row2Y, "SD:",  sdReady ? "OK" : "NONE", sdReady ? COL_OK : COL_OFFLINE);
  drawKV(PAD + 344, row2Y, "NTP:", TimeMgr.isNtpSynced() ? "SYNCED" : (TimeMgr.isValid() ? "MANUAL" : "--"),
         TimeMgr.isNtpSynced() ? COL_OK : COL_ADVISORY);

  drawNavBar(0);
}

// ================================================================
//  PAGE: NODE DETAIL (Content Y = 48..263)
// ================================================================
void drawSparkline(int x, int y, int w, int h, uint8_t nodeId, uint16_t col) {
  tft.fillRect(x, y, w, h, COL_ELEV);
  tft.drawRect(x, y, w, h, COL_BORDER);
  int n = nodeHistCount[nodeId];
  if (n < 2) {
    drawCentered(tft, "collecting history...", x, y + (h - uiCapHeight(FT_BODY)) / 2, w, COL_TEXT2, FT_BODY);
    return;
  }
  float mn = 1e9f, mx = -1e9f;
  for (int i = 0; i < n; i++) {
    int idx = (nodeHistIdx[nodeId] - 1 - i + HIST_LEN * 2) % HIST_LEN;
    float v = nodeDepthHist[nodeId][idx];
    if (v < mn) mn = v; if (v > mx) mx = v;
  }
  if (mx - mn < 1.0f) { float m = (mx + mn) / 2.0f; mn = m - 0.5f; mx = m + 0.5f; }
  int px = x + 2, py = 0;
  for (int i = n - 1; i >= 0; i--) {
    int idx = (nodeHistIdx[nodeId] - 1 - i + HIST_LEN * 2) % HIST_LEN;
    float v = nodeDepthHist[nodeId][idx];
    int sx = x + 2 + (int)((float)(n - 1 - i) / (n - 1) * (w - 4));
    int sy = y + h - 2 - (int)((v - mn) / (mx - mn) * (h - 4));
    if (i == n - 1) { px = sx; py = sy; }
    tft.drawLine(px, py, sx, sy, col);
    px = sx; py = sy;
  }
}

void drawNodePage() {
  uiBeginFrame();
  drawHeader();

  int x = PAD, y = CONTENT_Y + 2, w = SCR_W - 2 * PAD, h = CONTENT_H - 6; // 50..260, h=210
  drawCard(x, y, w, h);
  FloodTelemetryPacket *d = nodeData(detailNode);
  bool online = nodeOnline(detailNode);
  bool stale  = nodeStale(detailNode);

  // Title + Back button
  uiSetFont(tft, FT_HEAD);
  tft.setTextColor(COL_ACCENT);
  char title[32];
  snprintf(title, sizeof(title), "%s NODE", nodeName(detailNode));
  tft.drawString(title, x + 12, y + 6);
  drawBtn(x + w - 94, y + 4, 82, 24, "< BACK", COL_BTN, COL_ACCENT);

  if (!online && !stale) {
    drawPill(x + 12, y + 32, 20, "OFFLINE - NO TELEMETRY YET", COL_OFFLINE_BG, COL_OFFLINE, COL_TEXT2, 8, w - 24);
    uiSetFont(tft, FT_MID);
    tft.setTextColor(COL_OFFLINE);
    tft.drawString("--", x + 12, y + 60);
    int nw = tft.textWidth("--");
    uiSetFont(tft, FT_BODY);
    tft.setTextColor(COL_TEXT2);
    tft.drawString("cm depth", x + 16 + nw, y + 71);
    tft.drawString("Clearance / Bed", x + 238, y + 58);
    char cb[24]; snprintf(cb, sizeof(cb), "-- / %.0f cm", calibHeightCm[detailNode]);
    uiSetFont(tft, FT_HEAD);
    tft.setTextColor(COL_TEXT2);
    tft.drawString(cb, x + 238, y + 73);

    int ry = y + 98, colW = (w - 44) / 2;
    const char* lL[4] = {"Depth (m)", "Level %", "Rise rate", "Rain"};
    const char* lR[4] = {"Temperature", "Humidity", "Packet #", "Updated"};
    for (int r = 0; r < 4; r++) {
      int ry2 = ry + r * 16;
      uiSetFont(tft, FT_BODY);
      tft.setTextColor(COL_TEXT2); tft.drawString(lL[r], x + 12, ry2);
      tft.drawString("--", x + 12 + colW - tft.textWidth("--"), ry2);
      int rx2 = x + 12 + colW + 20;
      tft.drawString(lR[r], rx2, ry2);
      const char* rv = (r == 3) ? "No data" : "--";
      tft.drawString(rv, rx2 + colW - tft.textWidth(rv), ry2);
    }
    tft.setTextColor(COL_TEXT2);
    tft.drawString("DEPTH HISTORY", x + 12, y + h - 42);
    drawSparkline(x + 12, y + h - 28, w - 24, 24, detailNode, COL_OFFLINE);
    drawNavBar(0);
    return;
  }

  uint8_t lvl = min((uint8_t)3, d->alertLevel);
  const char* stages[] = {"NORMAL", "ADVISORY", "WARNING", "CRITICAL"};
  uint16_t bBg = online ? alertColor(lvl) : COL_OFFLINE_BG;
  uint16_t bBd = online ? bBg : COL_ADVISORY;
  uint16_t bFg = !online ? COL_ADVISORY : ((lvl == 3) ? COL_TEXT : COL_BG);
  char banTxt[40];
  if (online) snprintf(banTxt, sizeof(banTxt), "%s", stages[lvl]);
  else snprintf(banTxt, sizeof(banTxt), "STALE (LAST: %s)", stages[lvl]);
  drawPill(x + 12, y + 32, 20, banTxt, bBg, bBd, bFg, 8, w - 24);

  // Mid-big depth + clearance/bed (y+56..y+91)
  uiSetFont(tft, FT_MID);
  tft.setTextColor(online ? alertColor(lvl) : COL_TEXT2);
  char db[16]; snprintf(db, sizeof(db), "%.1f", d->riverDepthCm);
  tft.drawString(db, x + 12, y + 59);
  int nw = tft.textWidth(db);
  uiSetFont(tft, FT_BODY);
  tft.setTextColor(COL_TEXT2);
  tft.drawString("cm depth", x + 16 + nw, y + 70);

  tft.drawString("Clearance / Bed", x + 238, y + 58);
  char cb[32]; snprintf(cb, sizeof(cb), "%.0f / %.0f cm", d->waterDistanceCm, calibHeightCm[detailNode]);
  uiSetFont(tft, FT_HEAD);
  tft.setTextColor(online ? COL_TEXT : COL_TEXT2);
  tft.drawString(cb, x + 238, y + 73);

  // 2 columns x 4 rows (y+96..y+158)
  struct Row { const char* l; char v[24]; uint16_t c; };
  Row rows[8]; int rn = 0;
  uint16_t vc = online ? COL_TEXT : COL_TEXT2;
  auto mk = [&](const char* l, uint16_t col, const char* fmt, ...) {
    va_list ap; va_start(ap, fmt);
    vsnprintf(rows[rn].v, sizeof(rows[rn].v), fmt, ap);
    va_end(ap);
    rows[rn].l = l; rows[rn].c = col; rn++;
  };
  mk("Depth (m)", vc, "%.2f m", d->riverDepthCm / 100.0f);
  mk("Level %", vc, "%.1f%%", d->waterLevelPct);
  mk("Rise rate", (online && d->riseRateCmPerMin >= 5.0f) ? COL_CRIT : vc, "%+.1f cm/m", d->riseRateCmPerMin);
  mk("Rain", (online && d->rainDetected) ? COL_ACCENT : vc, "%s", d->rainDetected ? "YES" : "No");
  mk("Temperature", vc, "%.1f C", d->temperatureC);
  mk("Humidity", vc, "%.0f%%", d->humidityPct);
  mk("Packet #", vc, "%lu", (unsigned long)d->packetSeq);
  unsigned long ageS = (millis() - nodeLastSeenMs[detailNode]) / 1000UL;
  mk("Updated", online ? COL_TEXT2 : COL_ADVISORY, online ? "%lus ago" : "Stale %lus", ageS);

  int ry = y + 96;
  int colW = (w - 44) / 2;
  for (int i = 0; i < rn; i++) {
    int col = i / 4, r = i % 4;
    int cx = x + 12 + col * (colW + 20);
    int ry2 = ry + r * 16;
    uiSetFont(tft, FT_BODY);
    tft.setTextColor(COL_TEXT2); tft.drawString(rows[i].l, cx, ry2);
    int vw = tft.textWidth(rows[i].v);
    tft.setTextColor(rows[i].c);
    tft.drawString(rows[i].v, cx + colW - vw, ry2);
  }

  // Sparkline bottom (y+166..y+206)
  uiSetFont(tft, FT_BODY);
  tft.setTextColor(COL_TEXT2);
  tft.drawString("DEPTH HISTORY", x + 12, y + h - 42);
  drawSparkline(x + 12, y + h - 28, w - 24, 24, detailNode, online ? alertColor(lvl) : COL_OFFLINE);

  drawNavBar(0);
}

// ================================================================
//  PAGE: WIFI MANAGER (Content Y = 48..263)
// ================================================================
int buildNetRows(NetRow* out, int maxN) {
  int n = 0;
  SavedNet sn;
  for (int i = 0; i < MAX_SAVED_NETS && n < maxN; i++) {
    if (Settings.getSavedNet(i, sn)) {
      strlcpy(out[n].ssid, sn.ssid, sizeof(out[n].ssid));
      out[n].rssi = 0; out[n].enc = WIFI_AUTH_WPA2_PSK; out[n].kind = 0;
      n++;
    }
  }
  int scanN = Net.scanCount();
  for (int i = 0; i < scanN && n < maxN; i++) {
    WifiNetInfo t;
    if (!Net.scanResult(i, t)) continue;
    if (t.ssid[0] == 0) continue;
    if (Settings.findSavedNet(t.ssid) >= 0) continue;
    bool dup = false;
    for (int j = 0; j < n; j++) {
      if (out[j].kind == 1 && strcmp(out[j].ssid, t.ssid) == 0) {
        if (t.rssi > out[j].rssi) { out[j].rssi = t.rssi; out[j].enc = t.enc; }
        dup = true; break;
      }
    }
    if (dup) continue;
    strlcpy(out[n].ssid, t.ssid, sizeof(out[n].ssid));
    out[n].rssi = t.rssi; out[n].enc = t.enc; out[n].kind = 1;
    n++;
  }
  int firstScan = 0;
  while (firstScan < n && out[firstScan].kind == 0) firstScan++;
  for (int i = firstScan + 1; i < n; i++) {
    NetRow k = out[i]; int j = i - 1;
    while (j >= firstScan && out[j].rssi < k.rssi) { out[j + 1] = out[j]; j--; }
    out[j + 1] = k;
  }
  return n;
}

#define WIFI_CARD_Y  (CONTENT_Y + 2)   // 50
#define WIFI_BTN_Y   (WIFI_CARD_Y + 54) // 104
#define WIFI_BTN_GAP 5
static const int WIFI_BTN_XS[5] = {8, 103, 186, 269, 370};
static const int WIFI_BTN_WS[5] = {90, 78, 78, 96, 102}; // sum=444 + 4*5=464px (8..472)
#define WIFI_LIST_Y  (WIFI_BTN_Y + 34)  // 138
#define WIFI_ROW_H   29

void drawWifiPage() {
  uiBeginFrame();
  drawHeader();

  int x = PAD, y = WIFI_CARD_Y, w = SCR_W - 2 * PAD;
  drawCard(x, y, w, 50);
  uiSetFont(tft, FT_BODY);
  NetState ns = Net.state();
  const char* stxt;
  uint16_t scol;
  switch (ns) {
    case NET_CONNECTED:  stxt = "CONNECTED"; scol = COL_OK; break;
    case NET_CONNECTING: stxt = "CONNECTING..."; scol = COL_ADVISORY; break;
    case NET_FAILED:     stxt = "FAILED"; scol = COL_CRIT; break;
    case NET_OFF:        stxt = "DISABLED"; scol = COL_OFFLINE; break;
    default:             stxt = Net.wifiEnabled() ? "READY" : "OFF"; scol = COL_TEXT2;
  }
  tft.setTextColor(COL_TEXT2); tft.drawString("Wi-Fi", x + 10, y + 6);
  tft.setTextColor(scol); tft.drawString(stxt, x + 10, y + 25);

  if (Net.isConnected()) {
    drawTruncated(tft, Net.connectedSsid(), x + 146, y + 6, w - 220, COL_TEXT, FT_BODY);
    char ib[48];
    snprintf(ib, sizeof(ib), "%s  %ddBm", Net.localIP().toString().c_str(), Net.rssi());
    drawTruncated(tft, String(ib), x + 146, y + 25, w - 220, COL_TEXT2, FT_BODY);
    drawSignalBars(x + w - 66, y + 10, Net.rssi(), COL_OK);
    int ix = x + w - 34, iy = y + 8;
    tft.fillRoundRect(ix, iy, 26, 26, 5, COL_ACCENT2);
    drawCentered(tft, "i", ix, iy + (26 - uiCapHeight(FT_HEAD)) / 2, 26, COL_TEXT, FT_HEAD);
  } else if (Net.state() == NET_CONNECTING) {
    char eb[32]; snprintf(eb, sizeof(eb), "Elapsed %lus", Net.connectElapsed() / 1000UL);
    drawTruncated(tft, String(eb), x + 148, y + 25, w - 160, COL_TEXT2, FT_BODY);
  } else if (Net.state() == NET_FAILED && Net.lastError().length()) {
    drawTruncated(tft, Net.lastError(), x + 148, y + 25, w - 160, COL_CRIT, FT_BODY);
  }

  // Controls row (sized cleanly to each button label)
  int by = WIFI_BTN_Y;
  drawBtn(WIFI_BTN_XS[0], by, WIFI_BTN_WS[0], 28, Net.wifiEnabled() ? "WIFI ON" : "WIFI OFF", COL_ACCENT2, COL_TEXT, Net.wifiEnabled());
  drawBtn(WIFI_BTN_XS[1], by, WIFI_BTN_WS[1], 28, "SCAN", COL_BTN, COL_TEXT);
  drawBtn(WIFI_BTN_XS[2], by, WIFI_BTN_WS[2], 28, "DISC", COL_BTN, COL_TEXT);
  drawBtn(WIFI_BTN_XS[3], by, WIFI_BTN_WS[3], 28, "HIDDEN", COL_BTN, COL_TEXT);
  drawBtn(WIFI_BTN_XS[4], by, WIFI_BTN_WS[4], 28, Settings.autoReconnect() ? "AUTO:ON" : "AUTO:OFF", COL_BTN, COL_TEXT, Settings.autoReconnect());

  // Network list area (138..260, h=122)
  int ly = WIFI_LIST_Y;
  int lh = NAV_Y - ly - 4;
  tft.fillRect(x, ly, w, lh, COL_CARD);
  tft.drawRect(x, ly, w, lh, COL_BORDER);

  if (!Net.wifiEnabled()) {
    drawCentered(tft, "Wi-Fi is OFF - enable to scan/connect", x, ly + lh / 2 - 7, w, COL_TEXT2, FT_BODY);
    drawNavBar(3);
    return;
  }

  static NetRow rows[WIFI_MAX_NETWORKS + MAX_SAVED_NETS];
  int total = buildNetRows(rows, WIFI_MAX_NETWORKS + MAX_SAVED_NETS);
  wifiScrollMax = max(0, total - 4);
  if (wifiScroll > wifiScrollMax) wifiScroll = wifiScrollMax;
  if (wifiScroll < 0) wifiScroll = 0;

  // Clip strictly inside list frame
  tft.setViewport(x + 2, ly + 2, w - 4, lh - 4, false);
  int ry = ly + 3;
  for (int i = wifiScroll; i < total && i < wifiScroll + 4; i++) {
    int ry2 = ry + (i - wifiScroll) * WIFI_ROW_H;
    bool isSaved = (rows[i].kind == 0);
    bool isCur = Net.isConnected() && Net.connectedSsid() == rows[i].ssid;
    uint16_t bg = isCur ? COL_ELEV : COL_BG;
    tft.fillRect(x + 4, ry2, w - 12, WIFI_ROW_H - 3, bg);
    tft.drawFastHLine(x + 4, ry2 + WIFI_ROW_H - 3, w - 12, COL_BORDER);

    // Clean padlock icon (open vs secured)
    bool open = (rows[i].enc == WIFI_AUTH_OPEN);
    uint16_t lc = open ? COL_TEXT2 : COL_ACCENT;
    tft.drawRoundRect(x + 11, ry2 + 5, 6, 6, 2, lc);
    tft.fillRect(x + 10, ry2 + 9, 8, 7, lc);
    if (open) tft.fillRect(x + 14, ry2 + 5, 4, 4, bg);

    String label = String(rows[i].ssid);
    if (isSaved) label += " [SAVED]";
    if (isCur) label += " *";
    int maxLblW = w - (isSaved ? 74 : 112);
    drawTruncated(tft, label, x + 26, ry2 + 6, maxLblW, isCur ? COL_ACCENT : COL_TEXT, FT_BODY);

    if (rows[i].kind == 1 && rows[i].rssi != 0) {
      drawSignalBars(x + w - 36, ry2 + 6, rows[i].rssi, COL_TEXT2);
      char rb[8]; snprintf(rb, sizeof(rb), "%d", rows[i].rssi);
      int rbw = tft.textWidth(rb);
      tft.setTextColor(COL_TEXT2);
      tft.drawString(rb, x + w - 42 - rbw, ry2 + 6);
    }
    if (isSaved) {
      tft.fillRoundRect(x + w - 34, ry2 + 2, 22, 22, 4, COL_CRIT);
      drawCentered(tft, "X", x + w - 34, ry2 + 6, 22, COL_TEXT, FT_BODY);
    }
  }
  tft.resetViewport();

  if (total == 0) {
    if (Net.scanning()) {
      drawCentered(tft, "Scanning for Wi-Fi networks...", x, ly + lh / 2 - 7, w, COL_ACCENT, FT_BODY);
    } else {
      drawCentered(tft, "No networks found. Tap SCAN.", x, ly + lh / 2 - 7, w, COL_TEXT2, FT_BODY);
    }
  }

  if (wifiScrollMax > 0) {
    tft.fillRect(x + w - 7, ly + 4, 3, lh - 8, COL_ELEV);
    int th = max(12, (lh - 12) * 4 / total);
    int ty = ly + 6 + (lh - 14 - th) * wifiScroll / max(1, wifiScrollMax);
    tft.fillRect(x + w - 7, ty, 3, th, COL_ACCENT);
  }

  if (wifiDetailsOpen && Net.isConnected()) {
    for (int i = 0; i < SCR_H; i += 4) {
      tft.drawFastHLine(0, i, SCR_W, 0x0000);
      tft.drawFastHLine(0, i + 1, SCR_W, 0x0000);
    }
    int dw = 350, dh = 206, dx = (SCR_W - dw) / 2, dy = (SCR_H - dh) / 2 - 6;
    tft.fillRoundRect(dx, dy, dw, dh, 10, COL_ELEV);
    tft.drawRoundRect(dx, dy, dw, dh, 10, COL_ACCENT);
    uiSetFont(tft, FT_HEAD);
    tft.setTextColor(COL_ACCENT);
    tft.drawString("NETWORK DETAILS", dx + 12, dy + 8);
    int ry2 = dy + 34;
    auto drow = [&](const char* l, const char* v) {
      uiSetFont(tft, FT_BODY);
      tft.setTextColor(COL_TEXT2); tft.drawString(l, dx + 12, ry2);
      drawTruncated(tft, String(v), dx + 110, ry2, dw - 122, COL_TEXT, FT_BODY);
      ry2 += 16;
    };
    char b[48];
    drow("SSID", Net.connectedSsid().c_str());
    drow("Status", "Connected (local Wi-Fi)");
    snprintf(b, sizeof(b), "%s", Net.localIP().toString().c_str()); drow("IP", b);
    snprintf(b, sizeof(b), "%s", Net.gatewayIP().c_str());      drow("Gateway", b);
    snprintf(b, sizeof(b), "%s", Net.subnetMask().c_str());     drow("Subnet", b);
    snprintf(b, sizeof(b), "%s", Net.dnsIP().c_str());          drow("DNS", b);
    snprintf(b, sizeof(b), "%d dBm  ch%d", Net.rssi(), Net.channel()); drow("Signal", b);
    drow("Internet", Net.internetOk() ? "NTP OK" : "not verified");
    drawBtn(dx + dw - 94, dy + dh - 34, 82, 26, "CLOSE", COL_BTN, COL_TEXT);
  }

  drawNavBar(3);
}

// ================================================================
//  PAGE: WIFI JOIN (Full-screen input + QWERTY keyboard)
// ================================================================
#define JOIN_FY   (CONTENT_Y + 58)          // 106
#define JOIN_KBY  (JOIN_FY + 48)            // 154
#define JOIN_AY   (JOIN_KBY + SentryKeyboard::KB_H + 6) // 280

void drawJoinPage() {
  uiBeginFrame();
  drawHeader();
  int x = PAD, y = CONTENT_Y + 2, w = SCR_W - 2 * PAD;

  drawCard(x, y, w, 52);
  uiSetFont(tft, FT_HEAD);
  tft.setTextColor(COL_ACCENT);
  tft.drawString("CONNECT", x + 10, y + 4);
  if (joinErrorMsg.length()) {
    drawTruncated(tft, joinErrorMsg, x + 138, y + 6, w - 208, COL_CRIT, FT_BODY);
  }
  drawTruncated(tft, joinSsid.length() ? joinSsid : String("(new network)"),
                x + 10, y + 22, w - 76, COL_TEXT, FT_BODY);
  char info[64];
  snprintf(info, sizeof(info), "%s  %ddBm  %s",
           (joinEnc == WIFI_AUTH_OPEN) ? "OPEN (unsecured)" : "Secured", joinRssi,
           joinIsSaved ? "saved" : "new");
  drawTruncated(tft, String(info), x + 10, y + 36, w - 76, COL_TEXT2, FT_BODY);
  drawSignalBars(x + w - 58, y + 10, joinRssi, COL_OK);

  bool editingSsid = (kbTarget == KB_TARGET_HIDDEN_SSID);
  bool open = (joinEnc == WIFI_AUTH_OPEN);

  int fy = JOIN_FY;
  drawCard(x, fy, w, 44);
  uiSetFont(tft, FT_BODY);
  tft.setTextColor(COL_TEXT2);
  tft.drawString(editingSsid ? "Network name (SSID)" : (open ? "No password needed" : "Password"),
                 x + 10, fy + 4);
  String shown;
  if (editingSsid) {
    shown = joinSsid.length() ? joinSsid : "_";
  } else if (joinShowPass) {
    shown = joinPass.length() ? joinPass : "_";
  } else {
    for (size_t i = 0; i < joinPass.length(); i++) shown += '*';
    if (shown.length() == 0) shown = "_";
  }
  uiSetFont(tft, FT_BODY);
  int availW = w - (editingSsid ? 82 : 156);
  while (shown.length() > 1 && tft.textWidth(shown) > availW) {
    shown.remove(0, 1);
  }
  tft.setTextColor(COL_TEXT);
  tft.drawString(shown, x + 10, fy + 22);
  if (!editingSsid) {
    drawBtn(x + w - 134, fy + 7, 66, 30, joinShowPass ? "HIDE" : "SHOW", COL_BTN, COL_TEXT);
  }
  drawBtn(x + w - 62, fy + 7, 54, 30, "CLR", COL_BTN, COL_TEXT);

  Kbd.setPos(0, JOIN_KBY);
  Kbd.draw(tft);

  int ay = JOIN_AY;
  bool canConnect = editingSsid ? (joinSsid.length() > 0) : (open || joinPass.length() >= 8);
  drawBtn(x + 10, ay, 140, 32, editingSsid ? "NEXT" : "CONNECT",
          canConnect ? COL_OK : COL_ELEV, canConnect ? COL_BG : COL_TEXT2, canConnect);
  drawBtn(x + w - 150, ay, 140, 32, "CANCEL", COL_BTN, COL_TEXT);
}

// ================================================================
//  PAGE: SETTINGS (Content Y = 48..263)
// ================================================================
void drawSettings() {
  uiBeginFrame();
  drawHeader();

  int x = PAD, y = CONTENT_Y + 2, w = SCR_W - 2 * PAD; // y=50..260 (h=210)
  struct It { const char* l; const char* v; uint8_t a; };
  It items[] = {
    {"Wi-Fi Manager",   Net.isConnected() ? "connected" : "tap to setup", 1},
    {"Date & Time",     TimeMgr.isNtpSynced() ? "NTP synced" : (TimeMgr.isValid() ? "manual" : "unsynced"), 2},
    {"Display",         "brightness", 3},
    {"Alert Volume",    "speaker level", 4},
    {"Calibration",     "node sensor height", 5},
    {"System Info",     "firmware & memory", 6},
    {"Touch Test",      "diagnostic", 7},
    {"Restart System",  "reboot device", 8},
  };
  int rh = 25, n = 8;
  drawCard(x, y, w, n * rh + 8);
  for (int i = 0; i < n; i++) {
    int iy = y + 4 + i * rh;
    if (i > 0) tft.drawFastHLine(x + 10, iy, w - 20, COL_BORDER);
    uiSetFont(tft, FT_BODY);
    tft.setTextColor(COL_TEXT); tft.drawString(items[i].l, x + 14, iy + 5);

    String rv = String(items[i].v);
    if (items[i].a == 3) rv = String(uiBrightness) + "%";
    if (items[i].a == 4) rv = String(uiVolume) + "%";
    if (items[i].a == 1 && Net.isConnected()) rv = Net.connectedSsid();
    int maxRvW = w - 210;
    if (uiTextWidth(tft, rv.c_str(), FT_BODY) > maxRvW) {
      while (rv.length() > 1 && uiTextWidth(tft, (rv + "..").c_str(), FT_BODY) > maxRvW) {
        rv.remove(rv.length() - 1);
      }
      rv += "..";
    }
    int vw = uiTextWidth(tft, rv.c_str(), FT_BODY);
    tft.setTextColor(COL_ACCENT);
    tft.drawString(rv.c_str(), x + w - 30 - vw, iy + 5);
    tft.setTextColor(COL_TEXT2);
    tft.drawString(">", x + w - 20, iy + 5);
  }
  drawNavBar(3);
}

// ================================================================
//  PAGE: BRIGHTNESS / VOLUME (Content Y = 48..263)
// ================================================================
void drawAdjustPage(bool isBright) {
  uiBeginFrame();
  drawHeader();
  int x = PAD, y = CONTENT_Y + 6, w = SCR_W - 2 * PAD;
  drawCard(x, y, w, 168);
  uiSetFont(tft, FT_HEAD);
  tft.setTextColor(COL_ACCENT);
  tft.drawString(isBright ? "DISPLAY BRIGHTNESS" : "ALERT VOLUME", x + 12, y + 10);

  uint8_t val = isBright ? uiBrightness : uiVolume;
  char vb[8]; snprintf(vb, sizeof(vb), "%d%%", val);
  drawCentered(tft, vb, x, y + 42, w, COL_TEXT, FT_BIG);

  int bx = x + 20, bw = w - 40, by = y + 96;
  tft.fillRoundRect(bx, by, bw, 14, 7, COL_ELEV);
  int fw = (bw - 4) * val / 100;
  if (fw > 0) tft.fillRoundRect(bx + 2, by + 2, fw, 10, 5, COL_ACCENT);

  drawBtn(x + 20, y + 124, 70, 30, "-10", COL_BTN, COL_TEXT);
  drawBtn(x + w - 90, y + 124, 70, 30, "+10", COL_BTN, COL_TEXT);
  drawBtn(x + w / 2 - 45, y + 124, 90, 30, "DONE", COL_ACCENT2, COL_TEXT);
  drawNavBar(3);
}

// ================================================================
//  NUMPAD OVERLAY (Content Y = 48..263)
// ================================================================
#define NP_X     16
#define NP_KX    {16, 122, 228}
#define NP_KW    98
#define NP_KH    30
#define NP_KY    {108, 142, 176, 210}
#define NP_BTN_X 338
#define NP_BTN_W 124

void drawNumPadArea(const String& label, const String& buf) {
  tft.fillRoundRect(PAD, CONTENT_Y + 2, SCR_W - 2 * PAD, CONTENT_H - 6, 8, COL_ELEV);
  tft.drawRoundRect(PAD, CONTENT_Y + 2, SCR_W - 2 * PAD, CONTENT_H - 6, 8, COL_BORDER);
  uiSetFont(tft, FT_BODY);
  tft.setTextColor(COL_TEXT2); tft.drawString(label, NP_X, CONTENT_Y + 8);

  tft.fillRoundRect(NP_X, 72, 310, 30, 5, COL_BG);
  tft.drawRoundRect(NP_X, 72, 310, 30, 5, COL_ACCENT);
  uiSetFont(tft, FT_HEAD);
  String shown = buf.length() ? buf : "_";
  if ((int)shown.length() > 18) shown = shown.substring(shown.length() - 18);
  tft.setTextColor(COL_TEXT); tft.drawString(shown, NP_X + 8, 78);

  const char* keys[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", "<"};
  const int kx[3] = NP_KX;
  const int ky[4] = NP_KY;
  for (int i = 0; i < 12; i++) {
    int col = i % 3, row = i / 3;
    int x = kx[col], y = ky[row];
    tft.fillRoundRect(x, y, NP_KW, NP_KH, 5, COL_BTN);
    tft.drawRoundRect(x, y, NP_KW, NP_KH, 5, COL_BORDER);
    drawCentered(tft, keys[i], x, y + (NP_KH - uiCapHeight(FT_BODY)) / 2, NP_KW, COL_TEXT, FT_BODY);
  }
  drawBtn(NP_BTN_X, 108, NP_BTN_W, 64, "OK", COL_OK, COL_TEXT);
  drawBtn(NP_BTN_X, 178, NP_BTN_W, 64, "CANCEL", COL_BTN, COL_TEXT);
}

bool numpadHit(int tx, int ty, char &out) {
  const char keys[12] = {'1', '2', '3', '4', '5', '6', '7', '8', '9', '.', '0', '<'};
  const int kx[3] = NP_KX;
  const int ky[4] = NP_KY;
  for (int i = 0; i < 12; i++) {
    int col = i % 3, row = i / 3;
    if (inRect(tx, ty, kx[col], ky[row], NP_KW, NP_KH)) { out = keys[i]; return true; }
  }
  return false;
}
bool numpadOkHit(int tx, int ty)     { return inRect(tx, ty, NP_BTN_X, 108, NP_BTN_W, 64); }
bool numpadCancelHit(int tx, int ty) { return inRect(tx, ty, NP_BTN_X, 178, NP_BTN_W, 64); }

void numpadAppend(char c) {
  if (c == '<') { if (numpadBuffer.length()) numpadBuffer.remove(numpadBuffer.length() - 1); }
  else if (numpadBuffer.length() < 6 && (c == '.' || (c >= '0' && c <= '9'))) numpadBuffer += c;
}

// ================================================================
//  PAGE: CLOCK (Content Y = 48..263)
// ================================================================
void drawClockPage() {
  uiBeginFrame();
  drawHeader();

  int x = PAD, y = CONTENT_Y + 2, w = SCR_W - 2 * PAD;
  drawCard(x, y, w, 196);

  uiSetFont(tft, FT_HEAD);
  tft.setTextColor(COL_ACCENT);
  tft.drawString("DATE & TIME", x + 12, y + 8);

  char tb[24], db[48];
  TimeMgr.formatClockTimePht(tb, sizeof(tb));
  TimeMgr.formatClockDatePht(db, sizeof(db));

  drawCentered(tft, tb, x, y + 34, w, COL_TEXT, FT_BIG);
  drawCentered(tft, db, x, y + 78, w,
               TimeMgr.isNtpSynced() ? COL_OK : (TimeMgr.isValid() ? COL_TEXT2 : COL_ADVISORY), FT_BODY);

  int by = y + 104;
  drawBtn(x + 12, by, w / 2 - 18, 32, "SYNC NOW (NTP)", COL_ACCENT2, COL_TEXT);
  drawBtn(x + w / 2 + 6, by, w / 2 - 18, 32, "SET MANUAL", COL_BTN, COL_TEXT);
  by += 40;
  drawBtn(x + 12, by, w - 24, 32, "BACK", COL_BTN, COL_TEXT);

  if (clockStep > 0) {
    const char* prompts[] = {"", "ENTER HOUR (0-23)", "ENTER MINUTE (0-59)",
                             "ENTER DAY (1-31)", "ENTER MONTH (1-12)", "ENTER YEAR (e.g. 2026)"};
    drawNumPadArea(prompts[clockStep], numpadBuffer);
  }

  drawNavBar(3);
}

// ================================================================
//  PAGE: LOGS (Content Y = 48..263 — strict viewport clipping)
// ================================================================
const char* logFilterNames[] = {"ALL", "WARN+", "LORA", "WIFI", "ALERT", "SYS"};

bool logPassFilter(const EventEntry* e) {
  if (!e) return false;
  switch (logFilter) {
    case 1: return e->severity >= EV_WARN;
    case 2: return e->category == EV_CAT_LORA;
    case 3: return e->category == EV_CAT_WIFI;
    case 4: return e->category == EV_CAT_ALERT;
    case 5: return e->category == EV_CAT_SYSTEM || e->category == EV_CAT_TIME ||
                   e->category == EV_CAT_USER   || e->category == EV_CAT_CALIB;
    default: return true;
  }
}

int getFilteredEventIndex(int filteredPos) {
  int seen = 0;
  for (int i = 0; i < EventLog.count(); i++) {
    if (!logPassFilter(EventLog.get(i))) continue;
    if (seen == filteredPos) return i;
    seen++;
  }
  return -1;
}

#define LOGS_FILTER_Y (CONTENT_Y + 2)   // 50, h=24 -> 50..74
#define LOGS_LIST_Y   (LOGS_FILTER_Y + 28) // 78
#define LOGS_LIST_H   150               // 78..228 (4*36 = 144px)
#define LOGS_FOOTER_Y 232               // 232..260 (h=28)

void drawLogs() {
  uiBeginFrame();
  drawHeader();

  int x = PAD, w = SCR_W - 2 * PAD;

  // 1. Filter chips row (y=50..74)
  for (int i = 0; i < 6; i++) {
    int cw = 74, cx = x + i * (cw + 4);
    drawBtn(cx, LOGS_FILTER_Y, cw, 24, logFilterNames[i],
            i == logFilter ? COL_ACCENT2 : COL_BTN,
            i == logFilter ? COL_TEXT : COL_TEXT2, i == logFilter);
  }

  // 2. Scrollable event list viewport (y=78..228)
  int ly = LOGS_LIST_Y, lh = LOGS_LIST_H;
  tft.fillRect(x, ly, w, lh, COL_CARD);
  tft.drawRect(x, ly, w, lh, COL_BORDER);

  int match = 0;
  for (int i = 0; i < EventLog.count(); i++) {
    if (logPassFilter(EventLog.get(i))) match++;
  }
  int maxScroll = max(0, match - LOGS_VISIBLE);
  if (logScroll > maxScroll) logScroll = maxScroll;
  if (logScroll < 0) logScroll = 0;

  // Strictly clip drawing inside the event list box
  tft.setViewport(x + 2, ly + 2, w - 4, lh - 4, false);
  int ry = ly + 3, shown = 0, skipped = 0;
  for (int i = 0; i < EventLog.count() && shown < LOGS_VISIBLE; i++) {
    const EventEntry* e = EventLog.get(i);
    if (!logPassFilter(e)) continue;
    if (skipped < logScroll) { skipped++; continue; }

    uint16_t sc = evSeverityColor(e->severity);
    uint16_t sfg = (e->severity == EV_INFO) ? COL_TEXT2 : COL_BG;
    uint16_t sbg = (e->severity == EV_INFO) ? COL_OFFLINE_BG : sc;
    uint16_t sbd = (e->severity == EV_INFO) ? COL_BORDER : sc;
    int swPill = drawPill(x + 6, ry + 1, 16, evSeverityName(e->severity), sbg, sbd, sfg, 7, 56);

    char tbuf[24];
    TimeMgr.formatEventShort(e->timestamp, (TimeTrust)e->timeTrust, tbuf, sizeof(tbuf));
    uiSetFont(tft, FT_BODY);
    tft.setTextColor(e->timeTrust == TIME_UNSYNCED ? COL_ADVISORY : COL_TEXT2);
    tft.drawString(tbuf, x + 6 + swPill + 8, ry + 2);

    String cat = String(evCategoryName(e->category));
    if (e->node) cat += " N" + String(e->node);
    int cw = tft.textWidth(cat.c_str());
    tft.setTextColor(COL_ACCENT);
    tft.drawString(cat, x + w - 14 - cw, ry + 2);

    drawTruncated(tft, String(e->msg), x + 8, ry + 18, w - 22, COL_TEXT, FT_BODY);
    if (shown < LOGS_VISIBLE - 1) {
      tft.drawFastHLine(x + 6, ry + LOGS_ROW_H - 1, w - 16, COL_BORDER);
    }
    ry += LOGS_ROW_H;
    shown++;
  }
  tft.resetViewport();

  if (match == 0) {
    drawCentered(tft, "No matching events", x, ly + lh / 2 - 7, w, COL_TEXT2, FT_BODY);
  }

  if (maxScroll > 0) {
    tft.fillRect(x + w - 6, ly + 4, 3, lh - 8, COL_ELEV);
    int th = max(12, (lh - 12) * LOGS_VISIBLE / match);
    int ty = ly + 6 + (lh - 14 - th) * logScroll / max(1, maxScroll);
    tft.fillRect(x + w - 6, ty, 3, th, COL_ACCENT);
  }

  // 3. Dedicated Event Footer (y=232..260 — never overlaps list or nav)
  drawBtn(x, LOGS_FOOTER_Y, 126, 28, "CLEAR LOGS", COL_CRIT, COL_TEXT, true);
  char sb[40];
  if (match == 0) snprintf(sb, sizeof(sb), "0 / %d total", EventLog.count());
  else snprintf(sb, sizeof(sb), "%d-%d of %d (%d total)",
                logScroll + 1, min(match, logScroll + LOGS_VISIBLE), match, EventLog.count());
  int sw = uiTextWidth(tft, sb, FT_BODY);
  tft.setTextColor(COL_TEXT2);
  tft.drawString(sb, x + w - sw, LOGS_FOOTER_Y + 7);

  drawNavBar(2);
}

// ================================================================
//  PAGE: CALIBRATION (Content Y = 48..263)
// ================================================================
void drawCalib() {
  uiBeginFrame();
  drawHeader();

  int x = PAD, y = CONTENT_Y + 2, w = SCR_W - 2 * PAD; // 50..236 (h=186)
  drawCard(x, y, w, 186);

  uiSetFont(tft, FT_HEAD);
  tft.setTextColor(COL_ACCENT);
  tft.drawString("CALIBRATION", x + 12, y + 7);
  drawBtn(x + w - 210, y + 4, 108, 26, "UPSTREAM", calibNode == NODE_ID_UPSTREAM ? COL_ACCENT2 : COL_BTN,
          calibNode == NODE_ID_UPSTREAM ? COL_TEXT : COL_TEXT2, calibNode == NODE_ID_UPSTREAM);
  drawBtn(x + w - 96, y + 4, 86, 26, "BRIDGE", calibNode == NODE_ID_BRIDGE ? COL_ACCENT2 : COL_BTN,
          calibNode == NODE_ID_BRIDGE ? COL_TEXT : COL_TEXT2, calibNode == NODE_ID_BRIDGE);

  drawCentered(tft, "Sensor height to dry bed (cm)", x, y + 36, w, COL_TEXT2, FT_BODY);
  char vb[16]; snprintf(vb, sizeof(vb), "%.0f", calibValue);
  drawCentered(tft, vb, x, y + 53, w, COL_TEXT, FT_BIG);
  drawCentered(tft, "Downlink [0x5B] applies on node reply", x, y + 92, w, COL_TEXT2, FT_BODY);

  int by = y + 112;
  drawBtn(x + 12, by, 56, 30, "-5", COL_BTN, COL_TEXT);
  drawBtn(x + 74, by, 56, 30, "-1", COL_BTN, COL_TEXT);
  drawBtn(x + 196, by, 56, 30, "+1", COL_BTN, COL_TEXT);
  drawBtn(x + 258, by, 56, 30, "+5", COL_BTN, COL_TEXT);
  drawBtn(x + w - 92, by, 80, 30, "TYPE", COL_BTN, COL_TEXT);

  by += 36;
  drawBtn(x + 12, by, 126, 30, "SAVE+SEND", COL_OK, COL_BG, true);
  drawBtn(x + 150, by, 100, 30, "DEFAULT", COL_WARNING, COL_BG, true);
  drawBtn(x + w - 102, by, 90, 30, "CANCEL", COL_BTN, COL_TEXT);

  // Status line cleanly below card (y=241..260)
  int stY = y + 190;
  char stMsg[64];
  uint16_t stCol = COL_TEXT2;
  switch (calibAckState[calibNode]) {
    case CALIB_PENDING:
      snprintf(stMsg, sizeof(stMsg), "%s: Pending node acknowledgment...", nodeName(calibNode));
      stCol = COL_ADVISORY;
      break;
    case CALIB_CONFIRMED:
      snprintf(stMsg, sizeof(stMsg), "%s: Confirmed by node (%.0f cm)", nodeName(calibNode), calibHeightCm[calibNode]);
      stCol = COL_OK;
      break;
    case CALIB_FAILED_OFFLINE:
      snprintf(stMsg, sizeof(stMsg), "%s: Node offline - saved locally (queued)", nodeName(calibNode));
      stCol = COL_WARNING;
      break;
    case CALIB_TIMEOUT:
      snprintf(stMsg, sizeof(stMsg), "%s: No ACK from node (saved locally)", nodeName(calibNode));
      stCol = COL_CRIT;
      break;
    default:
      snprintf(stMsg, sizeof(stMsg), "%s saved height: %.0f cm", nodeName(calibNode), calibHeightCm[calibNode]);
      stCol = COL_TEXT2;
      break;
  }
  drawTruncated(tft, String(stMsg), x + 4, stY, w - 8, stCol, FT_BODY);

  if (numpadMode == 1) {
    drawNumPadArea("ENTER HEIGHT (100-2000 cm)", numpadBuffer);
  }

  drawNavBar(1);
}

// ================================================================
//  PAGE: SYSINFO (Content Y = 48..263)
// ================================================================
void drawSysInfo() {
  uiBeginFrame();
  drawHeader();

  int x = PAD, y = CONTENT_Y + 2, w = SCR_W - 2 * PAD; // 50..258 (h=208)
  drawCard(x, y, w, 208);
  uiSetFont(tft, FT_HEAD);
  tft.setTextColor(COL_ACCENT);
  tft.drawString("SYSTEM INFO", x + 12, y + 7);

  char topLine[80];
  snprintf(topLine, sizeof(topLine), "FW: %s  |  %s", FW_VERSION, LOCATION_TAG);
  drawTruncated(tft, String(topLine), x + 12, y + 32, w - 24, COL_TEXT2, FT_BODY);
  tft.drawFastHLine(x + 12, y + 49, w - 24, COL_BORDER);

  const char* labels[8] = {"Uptime", "Free heap", "PSRAM", "Packets",
                           "SD card", "Wi-Fi", "Time", "Console"};
  char vals[8][40];
  snprintf(vals[0], 40, "%lus", millis() / 1000UL);
  snprintf(vals[1], 40, "%lu KB", (unsigned long)(ESP.getFreeHeap() / 1024UL));
  snprintf(vals[2], 40, "%.1f MB", ESP.getPsramSize() / (1024.0f * 1024.0f));
  snprintf(vals[3], 40, "%lu/%lu", totalPacketsReceived, packetErrors);
  snprintf(vals[4], 40, "%s", sdReady ? "mounted" : "none");
  snprintf(vals[5], 40, "%s", Net.isConnected() ? Net.connectedSsid().c_str() : "off");
  snprintf(vals[6], 40, "%s", TimeMgr.isNtpSynced() ? "NTP PHT" : (TimeMgr.isValid() ? "Manual" : "Unsynced"));
  snprintf(vals[7], 40, "COM4 USB");

  int ry = y + 57;
  int colW = (w - 48) / 2;
  for (int i = 0; i < 8; i++) {
    int col = i / 4, r = i % 4;
    int cx = x + 12 + col * (colW + 24);
    int ry2 = ry + r * 22;
    uiSetFont(tft, FT_BODY);
    tft.setTextColor(COL_TEXT2); tft.drawString(labels[i], cx, ry2);
    String v = String(vals[i]);
    if (uiTextWidth(tft, v.c_str(), FT_BODY) > colW - 88) {
      while (v.length() > 1 && uiTextWidth(tft, (v + "..").c_str(), FT_BODY) > colW - 88) {
        v.remove(v.length() - 1);
      }
      v += "..";
    }
    int vw = uiTextWidth(tft, v.c_str(), FT_BODY);
    tft.setTextColor(COL_TEXT);
    tft.drawString(v.c_str(), cx + colW - vw, ry2);
  }

  drawBtn(x + 12, y + 164, w - 24, 32, "BACK", COL_BTN, COL_TEXT);
  drawNavBar(3);
}

// ================================================================
//  PAGE: TOUCH TEST (Content Y = 48..263)
// ================================================================
void drawTouchTest() {
  uiBeginFrame();
  drawHeader();

  int x = PAD, y = CONTENT_Y + 2, w = SCR_W - 2 * PAD, h = CONTENT_H - 6;
  drawCard(x, y, w, h);
  uiSetFont(tft, FT_HEAD);
  tft.setTextColor(COL_ACCENT);
  tft.drawString("TOUCH TEST", x + 12, y + 8);
  uiSetFont(tft, FT_BODY);
  char b[80];
  snprintf(b, sizeof(b), "last: x=%d y=%d   rot=%d", prevTx, prevTy, touchRot);
  tft.setTextColor(COL_TEXT); tft.drawString(b, x + 12, y + 36);
  snprintf(b, sizeof(b), "pts=%d  scr=%dx%d", touch.max_points, SCR_W, SCR_H);
  tft.drawString(b, x + 12, y + 56);
  tft.setTextColor(COL_TEXT2);
  tft.drawString("Tap anywhere - dot shows mapped coords", x + 12, y + 78);

  if (prevTx >= 0 && prevTy >= CONTENT_Y && prevTy < NAV_Y) {
    tft.fillCircle(prevTx, prevTy, 6, COL_CRIT);
    tft.drawCircle(prevTx, prevTy, 10, COL_ACCENT);
  }
  drawBtn(x + w - 186, y + h - 38, 78, 28, "ROT", COL_BTN, COL_TEXT);
  drawBtn(x + w - 90, y + h - 38, 78, 28, "BACK", COL_BTN, COL_TEXT);
  drawNavBar(3);
}

// ================================================================
//  MODAL DIALOG OVERLAYS
// ================================================================
void drawModal() {
  if (!modalActive) return;

  // Dim underlying screen
  for (int i = 0; i < SCR_H; i += 4) {
    tft.drawFastHLine(0, i, SCR_W, 0x0000);
    tft.drawFastHLine(0, i + 1, SCR_W, 0x0000);
  }

  if (modalType == MODAL_EVENT_DETAIL && eventDetailIdx >= 0) {
    const EventEntry* e = EventLog.get(eventDetailIdx);
    if (!e) { modalActive = false; return; }
    int mw = 380, mh = 166, mx = (SCR_W - mw) / 2, my = (SCR_H - mh) / 2;
    tft.fillRoundRect(mx, my, mw, mh, 10, COL_ELEV);
    tft.drawRoundRect(mx, my, mw, mh, 10, COL_ACCENT);

    char hdr[48];
    if (e->node) snprintf(hdr, sizeof(hdr), "%s - %s (N%u)", evSeverityName(e->severity), evCategoryName(e->category), e->node);
    else snprintf(hdr, sizeof(hdr), "%s - %s", evSeverityName(e->severity), evCategoryName(e->category));
    uiSetFont(tft, FT_HEAD);
    tft.setTextColor(COL_ACCENT);
    tft.drawString(hdr, mx + 14, my + 10);

    char tFull[48];
    TimeMgr.formatEventFull(e->timestamp, (TimeTrust)e->timeTrust, tFull, sizeof(tFull));
    drawTruncated(tft, String(tFull), mx + 14, my + 36, mw - 28, COL_TEXT2, FT_BODY);

    // Wrap message cleanly across 2 lines if needed
    String m = String(e->msg);
    uiSetFont(tft, FT_BODY);
    int splitAt = m.length();
    while (splitAt > 1 && tft.textWidth(m.substring(0, splitAt)) > mw - 28) splitAt--;
    if (splitAt < (int)m.length()) {
      int sp = m.lastIndexOf(' ', splitAt);
      if (sp > 6) splitAt = sp;
      tft.setTextColor(COL_TEXT);
      tft.drawString(m.substring(0, splitAt), mx + 14, my + 60);
      drawTruncated(tft, m.substring(splitAt + (m[splitAt] == ' ' ? 1 : 0)), mx + 14, my + 80, mw - 28, COL_TEXT, FT_BODY);
    } else {
      tft.setTextColor(COL_TEXT);
      tft.drawString(m, mx + 14, my + 60);
    }

    drawBtn(mx + mw - 110, my + mh - 38, 96, 28, "CLOSE", COL_BTN, COL_TEXT);
    return;
  }

  int mw = 310, mh = 114, mx = (SCR_W - mw) / 2, my = (SCR_H - mh) / 2;
  tft.fillRoundRect(mx, my, mw, mh, 10, COL_ELEV);
  tft.drawRoundRect(mx, my, mw, mh, 10, COL_ACCENT);
  const char* title = "";
  const char* body  = "";
  switch (modalType) {
    case MODAL_RESTART:   title = "RESTART SYSTEM?";  body = "Device will reboot."; break;
    case MODAL_FORGET:    title = "FORGET NETWORK?";  body = joinSsid.c_str(); break;
    case MODAL_CLEARLOGS: title = "CLEAR ALL LOGS?";  body = "RAM and SD events erased."; break;
    case MODAL_RESTORE:   title = "RESTORE DEFAULT?"; body = "Sensor height -> 400 cm"; break;
  }
  drawCentered(tft, title, mx, my + 12, mw, COL_ACCENT, FT_HEAD);
  if (uiTextWidth(tft, body, FT_BODY) <= mw - 24) {
    drawCentered(tft, body, mx, my + 44, mw, COL_TEXT, FT_BODY);
  } else {
    drawTruncated(tft, String(body), mx + 12, my + 44, mw - 24, COL_TEXT, FT_BODY);
  }
  drawBtn(mx + 20, my + mh - 38, 124, 28, "CONFIRM", COL_CRIT, COL_TEXT);
  drawBtn(mx + mw - 144, my + mh - 38, 124, 28, "CANCEL", COL_BTN, COL_TEXT);
}

// ================================================================
//  CENTRALIZED RENDER & NAVIGATION ENGINE
// ================================================================
void renderFull() {
  switch (currentPage) {
    case PG_HOME:      drawHome(); break;
    case PG_NODE:      drawNodePage(); break;
    case PG_WIFI:      drawWifiPage(); break;
    case PG_WIFI_JOIN: drawJoinPage(); break;
    case PG_SETTINGS:  drawSettings(); break;
    case PG_CLOCK:     drawClockPage(); break;
    case PG_LOGS:      drawLogs(); break;
    case PG_TOUCHTEST: drawTouchTest(); break;
    case PG_CALIB:     drawCalib(); break;
    case PG_SYSINFO:   drawSysInfo(); break;
    case PG_BRIGHT:
    case PG_VOLUME:    drawAdjustPage(currentPage == PG_BRIGHT); break;
  }
  if (modalActive) drawModal();
  tft.resetViewport();
  display.Fill_Sprite_Rect(0, 0, SCR_W, SCR_H, (const uint16_t*)tft.getPointer(), SCR_W);
  dirtyFull = false;
  dirtyHeader = false;
}

void renderHeaderPartial() {
  if (modalActive || wifiDetailsOpen || numpadMode != 0 || clockStep != 0) {
    dirtyHeader = false;
    return;
  }
  tft.resetViewport();
  tft.setTextDatum(TL_DATUM);
  tft.setTextWrap(false, false);
  drawHeader();
  display.Fill_Sprite_Rect(0, 0, SCR_W, HEADER_H, (const uint16_t*)tft.getPointer(), SCR_W);
  dirtyHeader = false;
}

void goPage(ScreenPage p) {
  currentPage = p;
  modalActive = false;
  wifiDetailsOpen = false;
  eventDetailIdx = -1;
  numpadMode = 0;
  clockStep = 0;
  numpadBuffer = "";
  pressedNavIdx = -1;
  if (p != PG_WIFI_JOIN) {
    kbTarget = KB_TARGET_NONE;
    joinErrorMsg = "";
  }
  renderFull();
}

// ================================================================
//  TOUCH DISPATCH (Active-Screen Isolated)
// ================================================================
bool handleNavTouch(int tx, int ty, int selfIdx) {
  if (ty < NAV_Y) return false;
  int idx = constrain(tx / 120, 0, 3);
  if (idx == selfIdx) { pressedNavIdx = -1; dirtyFull = true; return true; }
  if (idx == 0) goPage(PG_HOME);
  else if (idx == 1) { calibNode = NODE_ID_BRIDGE; calibValue = calibHeightCm[calibNode]; goPage(PG_CALIB); }
  else if (idx == 2) { logScroll = 0; logFilter = 0; goPage(PG_LOGS); }
  else goPage(PG_SETTINGS);
  return true;
}

void handleTouch(int tx, int ty) {
  audioBeep(2400.0f, 15);

  // ---- Modal intercept (blocks all underlying controls) ----
  if (modalActive) {
    if (modalType == MODAL_EVENT_DETAIL) {
      int mw = 380, mh = 166, mx = (SCR_W - mw) / 2, my = (SCR_H - mh) / 2;
      if (inRect(tx, ty, mx + mw - 110, my + mh - 38, 96, 28) || !inRect(tx, ty, mx, my, mw, mh)) {
        modalActive = false;
        eventDetailIdx = -1;
        renderFull();
      }
      return;
    }

    int mw = 310, mh = 114, mx = (SCR_W - mw) / 2, my = (SCR_H - mh) / 2;
    if (inRect(tx, ty, mx + 20, my + mh - 38, 124, 28)) {
      modalActive = false;
      if (modalType == MODAL_RESTART) {
        EventLog.add(EV_INFO, EV_CAT_USER, 0, "System restart requested");
        delay(200);
        ESP.restart();
      } else if (modalType == MODAL_FORGET) {
        Settings.deleteNet(joinSsid.c_str());
        EventLog.addf(EV_INFO, EV_CAT_WIFI, 0, "Forgot network %s", joinSsid.c_str());
        joinSsid = "";
      } else if (modalType == MODAL_CLEARLOGS) {
        EventLog.clearAll();
        EventLog.add(EV_INFO, EV_CAT_USER, 0, "Event logs cleared");
        logScroll = 0;
      } else if (modalType == MODAL_RESTORE) {
        calibValue = DEFAULT_SENSOR_HEIGHT_CM;
        saveCalibHeight(calibNode, calibValue);
        EventLog.addf(EV_INFO, EV_CAT_CALIB, calibNode, "Default height -> %.0fcm", calibValue);
      }
      renderFull();
    } else if (inRect(tx, ty, mx + mw - 144, my + mh - 38, 124, 28)) {
      modalActive = false;
      renderFull();
    }
    return;
  }

  // ---- Header: Critical ACK or Global Wi-Fi icon ----
  if (evaluateRiskState() == RISK_CRITICAL && millis() >= alarmAckUntil) {
    if (inRect(tx, ty, SCR_W - 76, 4, 70, 40)) {
      alarmAckUntil = millis() + 60000UL;
      renderFull();
      return;
    }
    if (ty < HEADER_H) return;
  }

  int wifiHitX = SCR_W - PAD - max(46, uiTextWidth(tft, "0/2", FT_BODY) + 18) - 6 - 38;
  if (inRect(tx, ty, wifiHitX, 0, 44, HEADER_H)) {
    goPage(PG_WIFI);
    if (Net.wifiEnabled() && !Net.scanning() && !Net.isConnected() && Net.state() != NET_CONNECTING) {
      Net.startScan();
    }
    return;
  }

  switch (currentPage) {

    // ================= HOME =================
    case PG_HOME: {
      if (handleNavTouch(tx, ty, 0)) return;
      int cy = CONTENT_Y + 32, cw = 228, ch = 135;
      if (inRect(tx, ty, PAD, cy, cw, ch)) { detailNode = NODE_ID_BRIDGE; goPage(PG_NODE); return; }
      if (inRect(tx, ty, PAD + cw + 8, cy, cw, ch)) { detailNode = NODE_ID_UPSTREAM; goPage(PG_NODE); return; }
      break;
    }

    // ================= NODE DETAIL =================
    case PG_NODE: {
      if (handleNavTouch(tx, ty, 0)) return;
      if (inRect(tx, ty, SCR_W - PAD - 98, CONTENT_Y, 96, 34)) { goPage(PG_HOME); return; }
      break;
    }

    // ================= WIFI =================
    case PG_WIFI: {
      if (wifiDetailsOpen) {
        int dw = 350, dh = 206, dx = (SCR_W - dw) / 2, dy = (SCR_H - dh) / 2 - 6;
        if (inRect(tx, ty, dx + dw - 94, dy + dh - 34, 82, 26) || !inRect(tx, ty, dx, dy, dw, dh)) {
          wifiDetailsOpen = false;
          renderFull();
        }
        return;
      }
      if (handleNavTouch(tx, ty, -1)) return;

      int x = PAD, y = WIFI_CARD_Y, w = SCR_W - 2 * PAD;
      if (Net.isConnected() && inRect(tx, ty, x + w - 38, y + 4, 34, 34)) {
        wifiDetailsOpen = true;
        renderFull();
        return;
      }

      int by = WIFI_BTN_Y;
      if (inRect(tx, ty, WIFI_BTN_XS[0], by, WIFI_BTN_WS[0], 28)) {
        bool en = !Net.wifiEnabled();
        Net.setWifiEnabled(en);
        Settings.setWifiEnabled(en);
        EventLog.addf(EV_INFO, EV_CAT_WIFI, 0, "Wi-Fi %s by user", en ? "enabled" : "disabled");
        renderFull(); return;
      }
      if (inRect(tx, ty, WIFI_BTN_XS[1], by, WIFI_BTN_WS[1], 28)) {
        if (Net.wifiEnabled()) {
          if (Net.state() == NET_CONNECTING) Net.cancelConnect();
          Net.startScan();
        }
        renderFull(); return;
      }
      if (inRect(tx, ty, WIFI_BTN_XS[2], by, WIFI_BTN_WS[2], 28)) {
        Net.disconnect();
        renderFull(); return;
      }
      if (inRect(tx, ty, WIFI_BTN_XS[3], by, WIFI_BTN_WS[3], 28)) {
        joinSsid = ""; joinPass = ""; joinEnc = WIFI_AUTH_WPA2_PSK; joinRssi = 0; joinIsSaved = false;
        joinErrorMsg = "";
        kbTarget = KB_TARGET_HIDDEN_SSID;
        Kbd.begin(0, JOIN_KBY);
        goPage(PG_WIFI_JOIN);
        return;
      }
      if (inRect(tx, ty, WIFI_BTN_XS[4], by, WIFI_BTN_WS[4], 28)) {
        Settings.setAutoReconnect(!Settings.autoReconnect());
        renderFull(); return;
      }

      int ly = WIFI_LIST_Y, lh = NAV_Y - ly - 4;
      if (ty >= ly && ty < ly + lh && Net.wifiEnabled()) {
        static NetRow rows[WIFI_MAX_NETWORKS + MAX_SAVED_NETS];
        int total = buildNetRows(rows, WIFI_MAX_NETWORKS + MAX_SAVED_NETS);
        int row = (ty - (ly + 3)) / WIFI_ROW_H + wifiScroll;
        if (row >= 0 && row < total) {
          int ry2 = ly + 3 + (row - wifiScroll) * WIFI_ROW_H;
          if (rows[row].kind == 0 && inRect(tx, ty, x + w - 40, ry2, 36, WIFI_ROW_H)) {
            joinSsid = rows[row].ssid;
            modalType = MODAL_FORGET; modalActive = true;
            renderFull(); return;
          }
          if (rows[row].kind == 0) {
            int sidx = Settings.findSavedNet(rows[row].ssid);
            if (sidx >= 0) {
              SavedNet sn; Settings.getSavedNet(sidx, sn);
              Net.connectTo(sn.ssid, sn.pass);
              EventLog.addf(EV_INFO, EV_CAT_WIFI, 0, "Connecting to %s", sn.ssid);
            }
            renderFull(); return;
          }
          joinSsid = rows[row].ssid;
          joinEnc  = rows[row].enc;
          joinRssi = rows[row].rssi;
          joinIsSaved = (Settings.findSavedNet(joinSsid.c_str()) >= 0);
          joinPass = "";
          if (joinEnc == WIFI_AUTH_OPEN) {
            Net.connectTo(joinSsid.c_str(), "");
            EventLog.addf(EV_INFO, EV_CAT_WIFI, 0, "Connecting to open %s", joinSsid.c_str());
            renderFull(); return;
          }
          if (joinEnc == WIFI_AUTH_ENTERPRISE || joinEnc == WIFI_AUTH_WPA_ENTERPRISE ||
              joinEnc == WIFI_AUTH_WPA2_ENTERPRISE || joinEnc == WIFI_AUTH_WPA3_ENT_192) {
            EventLog.add(EV_WARN, EV_CAT_WIFI, 0, "Enterprise Wi-Fi not supported");
            joinSsid = "";
            renderFull(); return;
          }
          int sidx = Settings.findSavedNet(joinSsid.c_str());
          if (sidx >= 0) { SavedNet sn; Settings.getSavedNet(sidx, sn); joinPass = sn.pass; }
          joinErrorMsg = "";
          kbTarget = KB_TARGET_PASS;
          Kbd.begin(0, JOIN_KBY);
          joinShowPass = false;
          goPage(PG_WIFI_JOIN);
          return;
        }
      }
      break;
    }

    // ================= WIFI JOIN =================
    case PG_WIFI_JOIN: {
      int x = PAD, w = SCR_W - 2 * PAD;
      int fy = JOIN_FY, ay = JOIN_AY;
      bool editingSsid = (kbTarget == KB_TARGET_HIDDEN_SSID);
      bool open = (joinEnc == WIFI_AUTH_OPEN);

      auto doConnect = [&]() -> bool {
        if (editingSsid) {
          if (joinSsid.length() == 0) {
            joinErrorMsg = "Enter network SSID";
            renderFull(); return false;
          }
          kbTarget = KB_TARGET_PASS;
          Kbd.begin(0, JOIN_KBY);
          joinPass = ""; joinShowPass = false; joinErrorMsg = "";
          renderFull(); return true;
        }
        if (!open && joinPass.length() < 8) {
          joinErrorMsg = "Min 8 chars required";
          renderFull(); return true;
        }
        joinErrorMsg = "";
        Net.connectTo(joinSsid.c_str(), joinPass.c_str());
        EventLog.addf(EV_INFO, EV_CAT_WIFI, 0, "Connecting to %s", joinSsid.c_str());
        goPage(PG_WIFI);
        return true;
      };

      if (inRect(tx, ty, x + 10, ay, 140, 32)) { doConnect(); return; }
      if (inRect(tx, ty, x + w - 150, ay, 140, 32)) {
        joinSsid = ""; joinPass = ""; joinErrorMsg = ""; kbTarget = KB_TARGET_NONE;
        goPage(PG_WIFI); return;
      }
      if (!editingSsid && inRect(tx, ty, x + w - 136, fy + 4, 70, 36)) {
        joinShowPass = !joinShowPass; renderFull(); return;
      }
      if (inRect(tx, ty, x + w - 64, fy + 4, 58, 36)) {
        if (editingSsid) joinSsid = ""; else joinPass = "";
        joinErrorMsg = ""; renderFull(); return;
      }

      Kbd.setPos(0, JOIN_KBY);
      KbAction act; char ch;
      if (Kbd.hit(tx, ty, act, ch)) {
        String &target = editingSsid ? joinSsid : joinPass;
        uint8_t tmax = editingSsid ? WIFI_SSID_MAX - 1 : 63;
        if (act == KB_ACT_CHAR) {
          if (target.length() < tmax) { target += ch; joinErrorMsg = ""; }
          renderFull(); return;
        } else if (act == KB_ACT_BACK) {
          if (target.length()) { target.remove(target.length() - 1); joinErrorMsg = ""; }
          renderFull(); return;
        } else if (act == KB_ACT_SPACE) {
          if (target.length() < tmax) { target += ' '; joinErrorMsg = ""; }
          renderFull(); return;
        } else if (act == KB_ACT_SHIFT) {
          KbMode m = Kbd.mode();
          if (m == KB_LOWER) m = KB_UPPER;
          else if (m == KB_UPPER) m = KB_LOWER;
          else if (m == KB_SYM) m = KB_SYM2;
          else m = KB_SYM;
          Kbd.setMode(m); renderFull(); return;
        } else if (act == KB_ACT_SYMB) {
          Kbd.setMode(KB_SYM); renderFull(); return;
        } else if (act == KB_ACT_ABC) {
          Kbd.setMode(KB_LOWER); renderFull(); return;
        } else if (act == KB_ACT_DONE) {
          doConnect(); return;
        } else if (act == KB_ACT_CANCEL) {
          joinSsid = ""; joinPass = ""; joinErrorMsg = ""; kbTarget = KB_TARGET_NONE;
          goPage(PG_WIFI); return;
        }
      }
      break;
    }

    // ================= SETTINGS =================
    case PG_SETTINGS: {
      if (handleNavTouch(tx, ty, 3)) return;
      int y = CONTENT_Y + 2, rh = 25;
      int idx = (ty - (y + 4)) / rh;
      if (ty >= y + 4 && idx >= 0 && idx < 8 && ty < y + 4 + 8 * rh) {
        switch (idx) {
          case 0:
            goPage(PG_WIFI);
            if (Net.wifiEnabled() && !Net.scanning() && !Net.isConnected() && Net.state() != NET_CONNECTING) Net.startScan();
            return;
          case 1: goPage(PG_CLOCK); return;
          case 2: goPage(PG_BRIGHT); return;
          case 3: goPage(PG_VOLUME); return;
          case 4: calibNode = NODE_ID_BRIDGE; calibValue = calibHeightCm[calibNode]; goPage(PG_CALIB); return;
          case 5: goPage(PG_SYSINFO); return;
          case 6: goPage(PG_TOUCHTEST); return;
          case 7: modalType = MODAL_RESTART; modalActive = true; renderFull(); return;
        }
      }
      break;
    }

    // ================= BRIGHTNESS / VOLUME =================
    case PG_BRIGHT:
    case PG_VOLUME: {
      if (handleNavTouch(tx, ty, 3)) return;
      bool isB = (currentPage == PG_BRIGHT);
      int x = PAD, y = CONTENT_Y + 6, w = SCR_W - 2 * PAD;
      int by = y + 124;
      if (inRect(tx, ty, x + 20, by, 70, 30)) {
        if (isB) { uiBrightness = max(10, (int)uiBrightness - 10); Settings.setBrightness(uiBrightness); setBacklight(uiBrightness); }
        else { uiVolume = uiVolume >= 10 ? uiVolume - 10 : 0; Settings.setVolume(uiVolume); }
        renderFull(); return;
      }
      if (inRect(tx, ty, x + w - 90, by, 70, 30)) {
        if (isB) { uiBrightness = min(100, (int)uiBrightness + 10); Settings.setBrightness(uiBrightness); setBacklight(uiBrightness); }
        else { uiVolume = min(100, (int)uiVolume + 10); Settings.setVolume(uiVolume); }
        renderFull(); return;
      }
      if (inRect(tx, ty, x + w / 2 - 45, by, 90, 30)) { goPage(PG_SETTINGS); return; }
      break;
    }

    // ================= CLOCK =================
    case PG_CLOCK: {
      if (clockStep > 0) {
        char k;
        if (numpadCancelHit(tx, ty)) { clockStep = 0; numpadBuffer = ""; renderFull(); return; }
        if (numpadOkHit(tx, ty)) {
          int val = numpadBuffer.toInt();
          switch (clockStep) {
            case 1: manHr  = constrain(val, 0, 23); clockStep = 2; break;
            case 2: manMin = constrain(val, 0, 59); clockStep = 3; break;
            case 3: manDay = constrain(val, 1, 31); clockStep = 4; break;
            case 4: manMon = constrain(val, 1, 12); clockStep = 5; break;
            case 5:
              if (val < 100) val += 2000;
              manYear = constrain(val, 2024, 2099);
              clockStep = 0;
              TimeMgr.setManualPht(manYear, manMon, manDay, manHr, manMin);
              EventLog.add(EV_INFO, EV_CAT_TIME, 0, "Manual clock set (PHT)");
              break;
          }
          numpadBuffer = "";
          renderFull(); return;
        }
        if (numpadHit(tx, ty, k)) { numpadAppend(k); renderFull(); return; }
        return; // Block underlying hits while numpad active
      }
      if (handleNavTouch(tx, ty, 3)) return;

      int x = PAD, y = CONTENT_Y + 2, w = SCR_W - 2 * PAD;
      int by = y + 104;
      if (inRect(tx, ty, x + 12, by, w / 2 - 18, 32)) {
        if (Net.isConnected()) {
          Net.requestNtpSync();
          EventLog.add(EV_INFO, EV_CAT_TIME, 0, "NTP sync requested");
        } else {
          EventLog.add(EV_WARN, EV_CAT_TIME, 0, "NTP requires Wi-Fi");
        }
        renderFull(); return;
      }
      if (inRect(tx, ty, x + w / 2 + 6, by, w / 2 - 18, 32)) {
        struct tm t;
        if (TimeMgr.getPhtTm(t)) {
          manYear = t.tm_year + 1900; manMon = t.tm_mon + 1; manDay = t.tm_mday;
          manHr = t.tm_hour; manMin = t.tm_min;
        } else {
          manYear = 2026; manMon = 11; manDay = 28; manHr = 12; manMin = 0;
        }
        clockStep = 1; numpadBuffer = ""; numpadMode = 0;
        renderFull(); return;
      }
      by += 40;
      if (inRect(tx, ty, x + 12, by, w - 24, 32)) { goPage(PG_SETTINGS); return; }
      break;
    }

    // ================= LOGS =================
    case PG_LOGS: {
      if (handleNavTouch(tx, ty, 2)) return;
      int x = PAD;
      if (ty >= LOGS_FILTER_Y && ty < LOGS_FILTER_Y + 24) {
        int fi = (tx - x) / 78;
        if (fi >= 0 && fi < 6) { logFilter = fi; logScroll = 0; renderFull(); return; }
      }
      if (inRect(tx, ty, x, LOGS_FOOTER_Y, 126, 28)) {
        modalType = MODAL_CLEARLOGS; modalActive = true; renderFull(); return;
      }
      if (ty >= LOGS_LIST_Y && ty < LOGS_LIST_Y + LOGS_LIST_H) {
        int row = (ty - (LOGS_LIST_Y + 3)) / LOGS_ROW_H;
        if (row >= 0 && row < LOGS_VISIBLE) {
          int realIdx = getFilteredEventIndex(logScroll + row);
          if (realIdx >= 0) {
            eventDetailIdx = realIdx;
            modalType = MODAL_EVENT_DETAIL;
            modalActive = true;
            renderFull(); return;
          }
        }
      }
      break;
    }

    // ================= TOUCH TEST =================
    case PG_TOUCHTEST: {
      if (handleNavTouch(tx, ty, 3)) return;
      int x = PAD, y = CONTENT_Y + 2, w = SCR_W - 2 * PAD, h = CONTENT_H - 6;
      if (inRect(tx, ty, x + w - 186, y + h - 38, 78, 28)) {
        touchRot = (touchRot + 1) % 4;
        touch.Set_Rotation(touchRot);
        renderFull(); return;
      }
      if (inRect(tx, ty, x + w - 90, y + h - 38, 78, 28)) { goPage(PG_SETTINGS); return; }
      renderFull(); // Show tap dot
      break;
    }

    // ================= CALIBRATION =================
    case PG_CALIB: {
      if (numpadMode == 1) {
        char k;
        if (numpadCancelHit(tx, ty)) { numpadMode = 0; numpadBuffer = ""; renderFull(); return; }
        if (numpadOkHit(tx, ty)) {
          float v = numpadBuffer.toFloat();
          if (v >= 100.0f && v <= 2000.0f) calibValue = v;
          numpadMode = 0; numpadBuffer = ""; renderFull(); return;
        }
        if (numpadHit(tx, ty, k)) { numpadAppend(k); renderFull(); return; }
        return;
      }
      if (handleNavTouch(tx, ty, 1)) return;

      int x = PAD, y = CONTENT_Y + 2, w = SCR_W - 2 * PAD;
      if (inRect(tx, ty, x + w - 210, y + 4, 108, 26)) {
        calibNode = NODE_ID_UPSTREAM; calibValue = calibHeightCm[calibNode]; renderFull(); return;
      }
      if (inRect(tx, ty, x + w - 96, y + 4, 86, 26)) {
        calibNode = NODE_ID_BRIDGE; calibValue = calibHeightCm[calibNode]; renderFull(); return;
      }
      int by = y + 112;
      auto adj = [&](int dx) {
        calibValue = constrain(calibValue + dx, 100.0f, 2000.0f);
        renderFull();
      };
      if (inRect(tx, ty, x + 12, by, 56, 30)) { adj(-5); return; }
      if (inRect(tx, ty, x + 74, by, 56, 30)) { adj(-1); return; }
      if (inRect(tx, ty, x + 196, by, 56, 30)) { adj(1); return; }
      if (inRect(tx, ty, x + 258, by, 56, 30)) { adj(5); return; }
      if (inRect(tx, ty, x + w - 92, by, 80, 30)) {
        numpadMode = 1; numpadBuffer = String((int)calibValue); renderFull(); return;
      }
      by += 36;
      if (inRect(tx, ty, x + 12, by, 126, 30)) {
        saveCalibHeight(calibNode, calibValue);
        EventLog.addf(EV_INFO, EV_CAT_CALIB, calibNode, "Calib sent: %.0fcm", calibValue);
        renderFull(); return;
      }
      if (inRect(tx, ty, x + 150, by, 100, 30)) {
        modalType = MODAL_RESTORE; modalActive = true; renderFull(); return;
      }
      if (inRect(tx, ty, x + w - 102, by, 90, 30)) { goPage(PG_SETTINGS); return; }
      break;
    }

    // ================= SYSINFO =================
    case PG_SYSINFO: {
      if (handleNavTouch(tx, ty, 3)) return;
      int x = PAD, y = CONTENT_Y + 2, w = SCR_W - 2 * PAD;
      if (inRect(tx, ty, x + 12, y + 164, w - 24, 32)) { goPage(PG_SETTINGS); return; }
      break;
    }
  }
}

// ================================================================
//  SETUP
// ================================================================
void setup() {
  Serial.begin(115200);
  delay(300);

  Serial.println("\n**************************************************");
  Serial.printf("  %s (%s)\n", FW_TITLE, FW_VERSION);
  Serial.printf("  %s\n", LOCATION_TAG);
  Serial.println("**************************************************");

  // Purple LED during system initialization
  statusLed.begin();
  applyLedColor(180, 0, 220);

  display.Set_Rotation(1);
  touch.init();
  touch.Set_Rotation(touchRot);
  Serial.printf("[TOUCH] init done, max_points=%d\n", touch.max_points);

  tft.setSwapBytes(true);
  if (!tft.createSprite(display.Get_Width(), display.Get_Height())) {
    Serial.println("[DISPLAY] FATAL: no PSRAM framebuffer");
    while (true) delay(1000);
  }
  Serial.printf("[DISPLAY] canvas %dx%d\n", display.Get_Width(), display.Get_Height());

  Settings.begin();
  ledcAttach(BACKLIGHT_PIN, 5000, 8);
  uiBrightness = Settings.brightness();
  uiVolume     = Settings.volume();
  setBacklight(uiBrightness);

  TimeMgr.begin();
  loadCalibHeights();
  initSDCard();

  Serial2.begin(LORA_BAUD, SERIAL_8N1, LORA_RX_PIN, LORA_TX_PIN);
  Serial.printf("[LORA] poller on RX%d/TX%d\n", LORA_RX_PIN, LORA_TX_PIN);
  lastPollTxMs = millis() - POLL_NORMAL_MS;

  cloudConfigured = (String(CLOUD_API_URL).indexOf("YOUR-APP") < 0 &&
                     String(CLOUD_API_URL).startsWith("http"));
  Net.onEvent = [](const char* msg, uint8_t sev) {
    EventLog.add(sev >= 2 ? EV_CRIT : sev, EV_CAT_WIFI, 0, msg);
    if (currentPage == PG_WIFI) dirtyFull = true;
    else dirtyHeader = true;
  };
  Net.begin();

  i2sReady = audioInit();
  if (i2sReady) Serial.println("[AUDIO] ES8311 ready");

  EventLog.add(EV_INFO, EV_CAT_SYSTEM, 0, "System boot");

  updateLedStatus();
  goPage(PG_HOME);
}

// ================================================================
//  MAIN LOOP (Non-blocking, event-driven UI updates)
// ================================================================
void loop() {
  // 1. NTP check & time progression
  struct tm tmt;
  bool wasNtp = TimeMgr.isNtpSynced();
  if (Net.applyNtpToClock(tmt) && !wasNtp) {
    dirtyHeader = true;
    if (currentPage == PG_CLOCK || currentPage == PG_SYSINFO || currentPage == PG_LOGS) {
      dirtyFull = true;
    }
  }

  // 2. Network state machine
  NetState prevNetSt = Net.state();
  bool prevScanning  = Net.scanning();
  Net.service();
  if (Net.state() != prevNetSt || Net.scanning() != prevScanning) {
    if (currentPage == PG_WIFI) dirtyFull = true;
    else dirtyHeader = true;
  }

  // 3. Link-loss & calibration timeout monitoring
  static unsigned long lastLinkCheck = 0;
  if (millis() - lastLinkCheck >= 1000UL) {
    lastLinkCheck = millis();
    for (uint8_t i = 1; i <= NUM_NODES; i++) {
      static bool wasUp[NUM_NODES + 1] = {false, false, false};
      bool up = nodeOnline(i);
      if (wasUp[i] && !up) {
        EventLog.addf(EV_WARN, EV_CAT_LORA, i, "%s link lost", nodeName(i));
        dirtyFull = (currentPage == PG_HOME || currentPage == PG_NODE);
        dirtyHeader = true;
      }
      wasUp[i] = up;

      if (calibAckState[i] == CALIB_PENDING && (millis() - calibSentMs[i] >= CALIB_ACK_TIMEOUT_MS)) {
        calibAckState[i] = CALIB_TIMEOUT;
        EventLog.addf(EV_WARN, EV_CAT_CALIB, i, "Calib ACK timeout");
        if (currentPage == PG_CALIB) dirtyFull = true;
      }
    }
  }

  // 4. LoRa RX & TDMA Poller
  processLoRaStream();

  FloodRiskState risk = evaluateRiskState();
  bool surge = (risk >= RISK_WARNING) ||
               (nodeOnline(NODE_ID_BRIDGE) && (currentData.riseRateCmPerMin >= 5.0f || currentData.rainDetected)) ||
               (nodeOnline(NODE_ID_UPSTREAM) && (upstreamData.riseRateCmPerMin >= 5.0f || upstreamData.rainDetected));
  unsigned long pollInt = surge ? POLL_SURGE_MS : POLL_NORMAL_MS;
  if (millis() - lastPollTxMs >= pollInt) {
    uint8_t pf[2] = {POLL_MAGIC, pollTarget};
    Serial2.write(pf, 2);
    Serial2.flush();
    pollTarget = (pollTarget == NODE_ID_UPSTREAM) ? NODE_ID_BRIDGE : NODE_ID_UPSTREAM;
    lastPollTxMs = millis();
  }

  // 5. Audio & RGB LED status managers
  updateAudioAlerts();
  audioService();
  updateLedStatus();

  // 6. Touchscreen polling & gesture handling
  static unsigned long lastTouchPoll = 0;
  static int downX = -1, downY = -1, lastTY = -1, dragAcc = 0;
  static bool dragConsumed = false;
  if (millis() - lastTouchPoll >= 40UL) {
    lastTouchPoll = millis();
    int tx = -1, ty = -1;
    if (touch.Get_Touch() && touch.max_points > 0) {
      tx = touch.touch.x[0];
      ty = touch.touch.y[0];
    }
    if (tx >= 0 && ty >= 0) {
      prevTx = tx; prevTy = ty;
      if (!prevTouched) {
        prevTouched = true;
        downX = tx; downY = ty; lastTY = ty; dragAcc = 0;
        dragConsumed = false;
        // Immediate press feedback on bottom nav (partial nav bar flush)
        if (!modalActive && !wifiDetailsOpen && numpadMode == 0 && clockStep == 0 &&
            currentPage != PG_WIFI_JOIN && ty >= NAV_Y) {
          pressedNavIdx = constrain(tx / 120, 0, 3);
          int activeIdx = (currentPage == PG_HOME || currentPage == PG_NODE) ? 0 :
                          (currentPage == PG_CALIB) ? 1 :
                          (currentPage == PG_LOGS) ? 2 : 3;
          drawNavBar(activeIdx);
          display.Fill_Sprite_Rect(0, NAV_Y, SCR_W, NAV_H, (const uint16_t*)tft.getPointer(), SCR_W);
        }
      } else if (lastTY >= 0) {
        int dy = ty - lastTY;
        lastTY = ty;
        bool scrollable = !modalActive && !wifiDetailsOpen &&
                          (currentPage == PG_WIFI || currentPage == PG_LOGS) &&
                          ty > CONTENT_Y && ty < NAV_Y;
        if (!dragConsumed && scrollable && abs(ty - downY) > 14) {
          dragConsumed = true;
        }
        if (dragConsumed && scrollable) {
          dragAcc += dy;
          if (currentPage == PG_WIFI) {
            static NetRow rows[WIFI_MAX_NETWORKS + MAX_SAVED_NETS];
            int total = buildNetRows(rows, WIFI_MAX_NETWORKS + MAX_SAVED_NETS);
            wifiScrollMax = max(0, total - 4);
            int steps = dragAcc / WIFI_ROW_H;
            if (steps != 0) {
              dragAcc -= steps * WIFI_ROW_H;
              wifiScroll = constrain(wifiScroll - steps, 0, wifiScrollMax);
              dirtyFull = true;
            }
          } else {
            int match = 0;
            for (int i = 0; i < EventLog.count(); i++) {
              if (logPassFilter(EventLog.get(i))) match++;
            }
            int maxLogScroll = max(0, match - LOGS_VISIBLE);
            int steps = dragAcc / LOGS_ROW_H;
            if (steps != 0) {
              dragAcc -= steps * LOGS_ROW_H;
              logScroll = constrain(logScroll - steps, 0, maxLogScroll);
              dirtyFull = true;
            }
          }
        }
      }
    } else if (prevTouched) {
      int8_t wasPressedNav = pressedNavIdx;
      pressedNavIdx = -1;
      if (!dragConsumed && downX >= 0 && millis() >= touchIgnoreUntil) {
        handleTouch(downX, downY);
        touchIgnoreUntil = millis() + 80UL;
      } else if (wasPressedNav >= 0) {
        int activeIdx = (currentPage == PG_HOME || currentPage == PG_NODE) ? 0 :
                        (currentPage == PG_CALIB) ? 1 :
                        (currentPage == PG_LOGS) ? 2 : 3;
        drawNavBar(activeIdx);
        display.Fill_Sprite_Rect(0, NAV_Y, SCR_W, NAV_H, (const uint16_t*)tft.getPointer(), SCR_W);
      }
      prevTouched = false;
      downX = -1; downY = -1; lastTY = -1; dragAcc = 0;
      dragConsumed = false;
    }
  }

  // 7. Periodic partial updates (strictly active page only — never full-screen loop redraws!)
  static uint8_t lastSecShown = 255;
  static unsigned long lastAnimMs = 0;
  time_t nowSec = time(nullptr);
  uint8_t curSec = TimeMgr.isValid() ? (uint8_t)(nowSec % 60) : (uint8_t)((millis() / 1000UL) % 60);
  if (curSec != lastSecShown) {
    lastSecShown = curSec;
    if (currentPage == PG_CLOCK && clockStep == 0 && !modalActive) {
      dirtyFull = true;
    } else if (currentPage == PG_WIFI && Net.state() == NET_CONNECTING && !modalActive && !wifiDetailsOpen) {
      dirtyFull = true;
    } else if ((currentPage == PG_HOME || currentPage == PG_NODE) &&
               (nodeEverSeen[1] || nodeEverSeen[2]) && !modalActive) {
      dirtyFull = true;
    } else {
      dirtyHeader = true;
    }
  }
  if (Net.scanning() && (millis() - lastAnimMs >= 300UL)) {
    lastAnimMs = millis();
    dirtyHeader = true;
  }

  // 8. Execute single synchronized display flush
  if (dirtyFull) {
    renderFull();
  } else if (dirtyHeader) {
    renderHeaderPartial();
  }
}
