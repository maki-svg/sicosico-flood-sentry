// ================================================================
//  SICO-SICO RIVER FLASH FLOOD & RAINFALL EARLY WARNING SYSTEM
//  FIELD NODE TRANSMITTER (Polled TDMA over LoRa)
//  LOCATION : Brgy. Sico-sico, Gigaquit, Surigao del Norte
//  TARGET   : ESP32 Dev Module (WROOM-32)
//  SENSORS  :
//    - JSN-SR04T Waterproof Ultrasonic Transducer (Distance to Water)
//    - DHT22 (AM2302) Ambient Temperature & Humidity
//    - Raindrop Sensor (Digital LM393 Comparator)
//    - Onboard Status LED (GPIO 2)
//  WIRELESS : EBYTE E32-433T20D / E32-433T30D LoRa Module (UART 433 MHz)
//  FEATURES :
//    - Dynamic Speed-of-Sound Temperature Compensation:
//        c = 331.3 + (0.606 * Temperature_C)
//    - 5-Sample Median Filter with Outlier Rejection for Ultrasonic Echoes
//    - JSN-SR04T 20cm Acoustic Dead-Zone Compensation
//    - Rate-of-Rise Velocity Tracking (cm/min) over rolling time window
//    - Multi-Stage Alert Level Evaluation (Normal, Level 1, Level 2, Level 3)
//    - POLLED TDMA: transmits ONLY when the base station polls this node,
//      eliminating LoRa packet collisions between the two field nodes
//    - Autonomous fallback TX if the base station stops polling (>90s)
//    - Binary Framed Packet with CRC8 Checksum over LoRa
//    - Hardware Task Watchdog Timer (Task WDT 15s) for 24/7 reliability
// ================================================================

#include <Arduino.h>
#include <DHT.h>
#include <esp_task_wdt.h>

// ================================================================
//  FIRMWARE CONFIGURATION & VERSION
// ================================================================
#define FW_NAME           "Sico-sico Field Node"
#define FW_VERSION        "v2.0-PolledTDMA"

// ================================================================
//  *** PER-NODE CONFIGURATION — FLASH THIS SKETCH ON EACH NODE ***
//  NODE_ID 1 = UPSTREAM early-warning node (creek/tributary above village)
//  NODE_ID 2 = BRIDGE node (river bridge / spillway)
// ================================================================
#define NODE_ID           1        // <<< CHANGE TO 2 FOR THE BRIDGE NODE
#define NODE_LABEL        "UPSTREAM" // <<< CHANGE TO "BRIDGE" FOR NODE 2

// ================================================================
//  HARDWARE PIN DEFINITIONS (ESP32)
// ================================================================
// Ultrasonic JSN-SR04T Pins
#define TRIG_PIN          12       // Ultrasonic Trigger Pin
#define ECHO_PIN          14       // Ultrasonic Echo Pin

// Climate & Rain Sensors
#define DHT_PIN           4        // DHT22 Data Pin (10k pull-up to 3.3V)
#define DHT_TYPE          DHT22
#define RAIN_PIN          34       // Raindrop Sensor DO (LOW = Rain Detected)

// LoRa Module Pins (Hardware Serial2 on ESP32)
#define LORA_RX_PIN       16       // ESP32 RX2 connected to LoRa TXD
#define LORA_TX_PIN       17       // ESP32 TX2 connected to LoRa RXD
#define LORA_BAUD         9600     // Factory default for EBYTE E32 series

// Onboard Diagnostics LED
#define STATUS_LED_PIN    2        // Onboard Blue LED (HIGH = ON)

// ================================================================
//  BRIDGE & RIVER PHYSICAL CALIBRATION (in Centimeters)
//  Measure your actual bridge dimensions from sensor face to riverbed!
// ================================================================
// Total vertical distance from sensor face down to the dry bed/zero datum (cm)
// (For the bridge node: bridge height to riverbed. For upstream: creek sensor drop.)
// Default sensor-face-to-bed distance (cm). Runtime-adjustable via the
// base station's calibration downlink frame [0x5B][NODE_ID][hL][hH].
// Value persists until power cycle (compile default is restored on boot).
#define SENSOR_HEIGHT_TO_BED_CM        400.0f  // Default: 4.0 meters
#define CFG_MAGIC                      0x5B    // Base -> node config frame

// Baseline normal water depth during dry season (cm)
#define NORMAL_BASE_DEPTH_CM            40.0f  // Default: 40 cm normal river flow

// JSN-SR04T Acoustic Dead-Zone (cm) — Physical ringing blind-zone is ~20cm
#define SENSOR_MIN_DEAD_ZONE_CM         20.0f

// ================================================================
//  BDRRMC DISASTER FLOOD THRESHOLDS (Water Depth in cm)
// ================================================================
// Level 1 (Yellow - Caution): River swelling +50cm above baseline
#define ALERT_LEVEL_1_DEPTH_CM         120.0f

// Level 2 (Orange - Warning): Spillway / road deck overtopping threat
#define ALERT_LEVEL_2_DEPTH_CM         250.0f

// Level 3 (Red - Critical Flash Flood): Immediate Evacuation!
#define ALERT_LEVEL_3_DEPTH_CM         330.0f

// Flash flood surge detection: river rising faster than this rate triggers fast TX
#define SURGE_RISE_RATE_THRESHOLD      5.0f    // +5.0 cm per minute

// ================================================================
//  TIMING CONSTANTS
// ================================================================
// Primary mode is POLLED: the node only transmits when the base station
// sends a poll for this NODE_ID. These intervals apply ONLY to the
// autonomous fallback used when the base station is silent.
const unsigned long FALLBACK_TX_INTERVAL_MS = 15000UL; // 15s autonomous fallback
const unsigned long DHT_READ_INTERVAL_MS  =  2500UL; // DHT22 minimum sampling interval
#define WDT_TIMEOUT_S     15                         // Hardware Watchdog timeout (seconds)

// ================================================================
//  POLLING PROTOCOL (Base Station -> Node)
//  Base sends a 2-byte frame: [0x5A][NODE_ID]
//  Node replies with a full FloodTelemetryPacket when NODE_ID matches.
// ================================================================
#define POLL_MAGIC              0x5A
#define POLL_FALLBACK_TIMEOUT   90000UL  // Auto-TX if no poll heard for 90s

// ================================================================
//  BINARY TELEMETRY PACKET (Packed Struct over LoRa)
// ================================================================
#define PACKET_HEADER     0xAA
#define PACKET_FOOTER     0x55

typedef struct __attribute__((packed)) {
  uint8_t  header;             // 0xAA Magic Header
  uint8_t  stationID;          // 1 = Upstream Node, 2 = Bridge Node
  uint32_t packetSeq;          // Incrementing sequence counter
  float    waterDistanceCm;    // Distance from sensor down to water surface (cm)
  float    riverDepthCm;       // Calculated river water depth (cm)
  float    waterLevelPct;      // Percentage of critical flood height (0-100%)
  float    riseRateCmPerMin;   // Rate of rise velocity (+ rising, - falling)
  float    temperatureC;       // Ambient air temperature (°C)
  float    humidityPct;        // Relative humidity (%)
  bool     rainDetected;       // true if rain is detected at the bridge
  uint8_t  alertLevel;         // 0=Normal, 1=Yellow Alert, 2=Orange Warning, 3=Red Critical
  uint8_t  checksum;           // XOR CRC Checksum
  uint8_t  footer;             // 0x55 Magic Footer
} FloodTelemetryPacket;

FloodTelemetryPacket packet;
DHT dht(DHT_PIN, DHT_TYPE);

// ================================================================
//  STATE VARIABLES & ROLLING AVERAGE
// ================================================================
unsigned long lastTxTime         = 0;
unsigned long lastPollRxTime     = 0;   // Last valid poll received from base
unsigned long lastDHTReadTime    = 0;
uint32_t      packetCounter      = 0;

float cachedTempC                = 28.0f; // Default baseline tropical temp
float cachedHumPct               = 80.0f;
float lastDepthCm                = 0.0f;
unsigned long lastDepthCalcTime  = 0;
float calculatedRiseRate         = 0.0f;

uint8_t currentAlertLevel        = 0;

// Runtime sensor height (calibration downlink target)
float   sensorHeightToBedCm      = SENSOR_HEIGHT_TO_BED_CM;

// ================================================================
//  DIAGNOSTIC LED HELPER
// ================================================================
void blinkStatusLED(int times, int msOn, int msOff) {
  for (int i = 0; i < times; i++) {
    digitalWrite(STATUS_LED_PIN, HIGH);
    delay(msOn);
    digitalWrite(STATUS_LED_PIN, LOW);
    if (i < times - 1) delay(msOff);
  }
}

// ================================================================
//  CRC8 / XOR CHECKSUM CALCULATOR
// ================================================================
uint8_t calculateChecksum(const uint8_t *data, size_t length) {
  uint8_t crc = 0;
  for (size_t i = 0; i < length; i++) {
    crc ^= data[i];
  }
  return crc;
}

// ================================================================
//  READ CLIMATE (DHT22 with caching)
// ================================================================
void updateClimateData(bool forceRead = false) {
  unsigned long now = millis();
  if (forceRead || (now - lastDHTReadTime >= DHT_READ_INTERVAL_MS) || (lastDHTReadTime == 0)) {
    float t = dht.readTemperature();
    float h = dht.readHumidity();

    if (!isnan(t) && !isnan(h) && t >= -10.0f && t <= 70.0f && h >= 0.0f && h <= 100.0f) {
      cachedTempC     = t;
      cachedHumPct    = h;
      lastDHTReadTime = now;
    } else {
      Serial.println("[DHT22] Warning: Sensor reading NaN; using cached values.");
    }
  }
}

// ================================================================
//  SPEED-OF-SOUND ACOUSTIC TEMPERATURE COMPENSATION
//  Speed of sound in dry air: c = 331.3 + (0.606 * Temp_C) [m/s]
// ================================================================
float getSpeedOfSoundCmPerMicrosecond(float tempC) {
  float speedMetersPerSec = 331.3f + (0.606f * tempC);
  // Convert m/s to cm/µs: (speed * 100) / 1,000,000
  return (speedMetersPerSec * 0.0001f);
}

// ================================================================
//  MEASURE SINGLE ULTRASONIC DISTANCE (JSN-SR04T)
// ================================================================
float measureSingleEchoDistance(float speedOfSoundCmPerUs) {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(4);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  // 35000 µs timeout corresponds to approx 6 meters round-trip
  long duration = pulseIn(ECHO_PIN, HIGH, 35000);

  if (duration <= 0) {
    return -1.0f; // Timeout or missing echo
  }

  // Distance = (Duration * Speed) / 2
  float distanceCm = (duration * speedOfSoundCmPerUs) / 2.0f;
  return distanceCm;
}

// ================================================================
//  5-SAMPLE MEDIAN FILTER WITH OUTLIER REJECTION
// ================================================================
float getFilteredDistanceCm() {
  updateClimateData(false);
  float speedOfSound = getSpeedOfSoundCmPerMicrosecond(cachedTempC);

  float samples[5];
  int validCount = 0;

  for (int i = 0; i < 5; i++) {
    float dist = measureSingleEchoDistance(speedOfSound);
    // Discard negative, zero, or distances beyond bridge total height + margin
    if (dist > 0.0f && dist <= (sensorHeightToBedCm + 50.0f)) {
      samples[validCount++] = dist;
    }
    delay(40); // Sensor acoustic ring-down interval
  }

  if (validCount < 2) {
    Serial.println("[ULTRASONIC] Error: Insufficient valid echo pulses received.");
    return -1.0f;
  }

  // Simple insertion sort
  for (int i = 1; i < validCount; i++) {
    float key = samples[i];
    int j = i - 1;
    while (j >= 0 && samples[j] > key) {
      samples[j + 1] = samples[j];
      j = j - 1;
    }
    samples[j + 1] = key;
  }

  // Select median or trimmed mean of valid readings
  float medianDistanceCm = 0.0f;
  if (validCount >= 3) {
    int mid = validCount / 2;
    medianDistanceCm = (samples[mid - 1] + samples[mid] + samples[mid + 1]) / 3.0f;
  } else {
    medianDistanceCm = (samples[0] + samples[1]) / 2.0f;
  }

  // Dead-zone clamp
  if (medianDistanceCm < SENSOR_MIN_DEAD_ZONE_CM) {
    medianDistanceCm = SENSOR_MIN_DEAD_ZONE_CM;
  }

  return medianDistanceCm;
}

// ================================================================
//  RATE-OF-RISE VELOCITY CALCULATOR (cm/min)
// ================================================================
void calculateRiseVelocity(float currentDepthCm) {
  unsigned long now = millis();
  if (lastDepthCalcTime == 0) {
    lastDepthCm = currentDepthCm;
    lastDepthCalcTime = now;
    calculatedRiseRate = 0.0f;
    return;
  }

  unsigned long elapsedMs = now - lastDepthCalcTime;
  if (elapsedMs >= 10000UL) { // Calculate every 10 seconds or more
    float deltaDepthCm = currentDepthCm - lastDepthCm;
    float elapsedMinutes = (float)elapsedMs / 60000.0f;

    if (elapsedMinutes > 0.0f) {
      calculatedRiseRate = deltaDepthCm / elapsedMinutes;
    }

    lastDepthCm = currentDepthCm;
    lastDepthCalcTime = now;
  }
}

// ================================================================
//  EVALUATE DISASTER ALERT LEVEL
// ================================================================
uint8_t evaluateAlertLevel(float riverDepthCm, bool isRaining, float riseRate) {
  // Alert 3: Critical Flash Flood
  if (riverDepthCm >= ALERT_LEVEL_3_DEPTH_CM) {
    return 3;
  }
  // Alert 2: Spillway overflow threat
  if (riverDepthCm >= ALERT_LEVEL_2_DEPTH_CM || (riverDepthCm >= (ALERT_LEVEL_2_DEPTH_CM - 20.0f) && riseRate >= SURGE_RISE_RATE_THRESHOLD)) {
    return 2;
  }
  // Alert 1: Caution / River rising
  if (riverDepthCm >= ALERT_LEVEL_1_DEPTH_CM || (isRaining && riverDepthCm > (NORMAL_BASE_DEPTH_CM + 20.0f))) {
    return 1;
  }
  // Normal
  return 0;
}

// ================================================================
//  TRANSMIT TELEMETRY OVER LORA (UART Serial2)
// ================================================================
void transmitTelemetry() {
  // 1. Read distance to water
  float distanceCm = getFilteredDistanceCm();
  if (distanceCm < 0.0f) {
    // If echo fails, reuse last known distance or safe baseline
    distanceCm = (packet.waterDistanceCm > 0.0f) ? packet.waterDistanceCm : (sensorHeightToBedCm - NORMAL_BASE_DEPTH_CM);
  }

  // 2. Calculate true river depth
  float riverDepthCm = sensorHeightToBedCm - distanceCm;
  if (riverDepthCm < 0.0f) riverDepthCm = 0.0f;

  // 3. Calculate percentage of critical bridge height
  float levelPct = (riverDepthCm / ALERT_LEVEL_3_DEPTH_CM) * 100.0f;
  levelPct = constrain(levelPct, 0.0f, 150.0f);

  // 4. Update velocity & rain
  calculateRiseVelocity(riverDepthCm);
  bool rainNow = (digitalRead(RAIN_PIN) == LOW);

  // 5. Evaluate alert stage
  currentAlertLevel = evaluateAlertLevel(riverDepthCm, rainNow, calculatedRiseRate);

  // 6. Build binary packet
  packetCounter++;
  packet.header           = PACKET_HEADER;
  packet.stationID        = NODE_ID;
  packet.packetSeq        = packetCounter;
  packet.waterDistanceCm  = distanceCm;
  packet.riverDepthCm     = riverDepthCm;
  packet.waterLevelPct    = levelPct;
  packet.riseRateCmPerMin = calculatedRiseRate;
  packet.temperatureC     = cachedTempC;
  packet.humidityPct      = cachedHumPct;
  packet.rainDetected     = rainNow;
  packet.alertLevel       = currentAlertLevel;
  packet.footer           = PACKET_FOOTER;

  // Compute checksum over struct bytes excluding header, checksum, and footer
  packet.checksum = calculateChecksum((const uint8_t*)&packet + 1, sizeof(FloodTelemetryPacket) - 3);

  // 7. Transmit packet over LoRa (Serial2)
  Serial2.write((const uint8_t*)&packet, sizeof(FloodTelemetryPacket));
  Serial2.flush();

  // Visual transmission flash
  digitalWrite(STATUS_LED_PIN, HIGH);
  delay(35);
  digitalWrite(STATUS_LED_PIN, LOW);

  // Serial Diagnostic Logging
  Serial.println("==================================================");
  Serial.printf("[LORA TX #%u] Sico-sico %s Node (ID %d) Telemetry Reply\n",
                packetCounter, NODE_LABEL, NODE_ID);
  Serial.printf("  Water Surface Distance : %6.1f cm\n", distanceCm);
  Serial.printf("  Calculated River Depth : %6.1f cm (%.2f m)\n", riverDepthCm, riverDepthCm / 100.0f);
  Serial.printf("  Flood Severity Index   : %5.1f %%\n", levelPct);
  Serial.printf("  Rate of Rise Velocity  : %+5.1f cm/min\n", calculatedRiseRate);
  Serial.printf("  Ambient Temperature    : %5.1f °C  |  Humidity: %4.0f %%\n", cachedTempC, cachedHumPct);
  Serial.printf("  Rainfall Detected      : %s\n", rainNow ? "YES [RAIN ONSET]" : "NO RAIN");
  const char* alertLabels[] = {"NORMAL (GREEN)", "ALERT 1 (YELLOW - CAUTION)", "ALERT 2 (ORANGE - SPILLWAY THREAT)", "ALERT 3 (RED - CRITICAL EVACUATION)"};
  Serial.printf("  Disaster Status        : %s\n", alertLabels[currentAlertLevel]);
  Serial.printf("  Packet Size            : %d bytes (CRC: 0x%02X)\n", sizeof(FloodTelemetryPacket), packet.checksum);
}

// ================================================================
//  SETUP
// ================================================================
void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println("\n**************************************************");
  Serial.printf("  %s (%s)\n", FW_NAME, FW_VERSION);
  Serial.println("  Barangay Sico-sico, Gigaquit, Surigao del Norte");
  Serial.println("  Disaster Risk Reduction & Management Sentry");
  Serial.println("**************************************************");

  // Initialize GPIOs
  pinMode(STATUS_LED_PIN, OUTPUT);
  pinMode(TRIG_PIN,       OUTPUT);
  pinMode(ECHO_PIN,       INPUT);
  pinMode(RAIN_PIN,       INPUT); // GPIO 34 input-only, module has pull-up

  digitalWrite(TRIG_PIN,       LOW);
  digitalWrite(STATUS_LED_PIN, HIGH); // Boot indicator

  // Initialize Climate Sensor
  dht.begin();
  updateClimateData(true);

  // Initialize LoRa UART (Serial2)
  // EBYTE E32 Default: 9600 bps, 8 Data Bits, 1 Stop Bit, No Parity
  Serial2.begin(LORA_BAUD, SERIAL_8N1, LORA_RX_PIN, LORA_TX_PIN);
  Serial.printf("[LORA] Serial2 initialized on RX: GPIO %d, TX: GPIO %d at %d baud.\n",
                LORA_RX_PIN, LORA_TX_PIN, LORA_BAUD);

  // Initialize Hardware Task Watchdog Timer
  #if ESP_IDF_VERSION_MAJOR >= 5
    esp_task_wdt_config_t twdt_config = {
      .timeout_ms = WDT_TIMEOUT_S * 1000,
      .idle_core_mask = (1 << 0),
      .trigger_panic = true
    };
    esp_task_wdt_init(&twdt_config);
    esp_task_wdt_add(NULL);
  #else
    esp_task_wdt_init(WDT_TIMEOUT_S, true);
    esp_task_wdt_add(NULL);
  #endif
  Serial.printf("[WDT] Hardware Watchdog armed (%d seconds auto-recovery).\n", WDT_TIMEOUT_S);

  digitalWrite(STATUS_LED_PIN, LOW);
  blinkStatusLED(3, 80, 80);

  Serial.printf("[READY] Sico-sico %s Node (ID %d) online, height=%.0fcm.\n",
                NODE_LABEL, NODE_ID, sensorHeightToBedCm);

  // Transmit initial boot packet
  transmitTelemetry();
  lastTxTime = millis();
}

// ================================================================
//  POLL FRAME PARSER (Serial2)
//  Base station sends: [0x5A][NODE_ID]
//  When the ID matches this node, measure sensors and reply.
// ================================================================
uint8_t pollRxState = 0;
uint8_t cfgRxState  = 0;
uint8_t cfgBytes[4];

void processPollFrame() {
  while (Serial2.available()) {
    uint8_t b = Serial2.read();

    // ---- Config frame: [0x5B][NODE_ID][heightL][heightH] ----
    if (cfgRxState > 0 || b == CFG_MAGIC) {
      pollRxState = 0; // config byte stream desyncs any partial poll
      if (cfgRxState == 0) { cfgRxState = 1; continue; }
      cfgBytes[cfgRxState - 1] = b;
      cfgRxState++;
      if (cfgRxState == 4) {
        // cfgBytes[0]=nodeID, [1]=hL, [2]=hH
        if (cfgBytes[0] == NODE_ID) {
          uint16_t h = (uint16_t)cfgBytes[1] | ((uint16_t)cfgBytes[2] << 8);
          if (h >= 100 && h <= 2000) {
            sensorHeightToBedCm = (float)h;
            Serial.printf("[CFG] Sensor height set to %.0f cm\n", sensorHeightToBedCm);
          }
        }
        cfgRxState = 0;
      }
      continue;
    }

    // ---- Poll frame: [0x5A][NODE_ID] ----
    if (pollRxState == 0) {
      if (b == POLL_MAGIC) pollRxState = 1;
    } else {
      pollRxState = 0;
      if (b == NODE_ID) {
        lastPollRxTime = millis();
        transmitTelemetry();
        lastTxTime = millis();
      }
    }
  }
}

// ================================================================
//  MAIN LOOP
// ================================================================
void loop() {
  // Feed hardware watchdog timer
  esp_task_wdt_reset();

  unsigned long now = millis();

  // 1. Service LoRa polls from the base station (primary TX trigger)
  processPollFrame();

  // 2. Autonomous fallback: only if the base station has been silent
  //    for POLL_FALLBACK_TIMEOUT (e.g. base rebooting or powered off).
  //    Prevents total silence; collisions are filtered by CRC on the base.
  if ((now - lastPollRxTime >= POLL_FALLBACK_TIMEOUT) &&
      (now - lastTxTime >= FALLBACK_TX_INTERVAL_MS)) {
    transmitTelemetry();
    lastTxTime = now;
  }

  // Small delay for CPU yield
  delay(20);
}

