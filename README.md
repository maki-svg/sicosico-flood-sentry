# 🌊 Sico-sico River Flash Flood & Rainfall Early Warning System (BDRRMC Sentry)

### An Autonomous, Solar-Powered, Long-Range LoRa Microprocessor Disaster Early Warning System for Barangay Sico-sico, Municipality of Gigaquit, Province of Surigao del Norte

---

## 📌 1. Project Overview & Local Justification

**Barangay Sico-sico** is an interior agricultural community in **Gigaquit, Surigao del Norte**, situated in the foothills below mountain watersheds. During typhoons and heavy northeast monsoon (*Amihan*) rains, torrents of water rush down mountain creeks into the river system.

### The Critical Local Problem:
1. **Sudden Flash Flooding from Mountain Runoff:** Heavy rainfall in the highlands surges down into Sico-sico within minutes — often before local families or farmers even notice it raining in the lowlands.
2. **Spillway & Bridge Cut-Offs:** The river crossing along the San Isidro–Sico-Sico access road frequently overflows. Commuters, *habal-habal* drivers, and school children risk drowning or become stranded when crossing swift floodwaters.
3. **Telecommunication Blackouts:** Typhoons frequently knock down commercial cell towers (Globe/Smart) and the power grid. When disasters strike, SMS-based alerts fail completely.
4. **Absence of Electrical Utilities on the Bridge:** River bridges in Sico-sico have no AC electrical outlets. The bridge telemetry unit must generate its own power via solar energy and maintain multi-day battery autonomy during storms.

### The Solution:
The **BDRRMC Sentry** is an autonomous, battery/solar-ready **LoRa wireless early warning system**. A single, self-contained sensor unit installed on the bridge continuously measures river depth, rate of rise, rainfall, and temperature, transmitting real-time telemetry over **1 to 5+ kilometers** to a color touchscreen command station located in the **Barangay Hall** — **100% off-grid, with zero internet or cell service required.**

---

## 🏗️ 2. System Architecture

```
 ┌──────────────────────────────────────────────────────────┐
 │          SICO-SICO BRIDGE SENTRY STATION (NODE 1)        │
 │                                                          │
 │   • 10W-18W Solar Panel + 12V 7Ah Battery + 5V Buck Conv │
 │     └─► 24/7 Off-Grid Power (8.4 Days Zero-Sun Autonomy) │
 │   • JSN-SR04T Waterproof Ultrasonic Sensor               │
 │     └─► Measures distance down to river water surface    │
 │   • Raindrop Sensor (LM393 Digital Comparator)           │
 │     └─► Detects immediate local rainfall at the bridge   │
 │   • DHT22 Ambient Temperature & Humidity Sensor          │
 │     └─► Dynamically compensates acoustic speed of sound  │
 │   • ESP32 Dev Module (WROOM-32)                          │
 │     └─► Computes True Depth, Rate of Rise, Alert Level   │
 │   • EBYTE E32-433T20D LoRa Transceiver (100mW, 433MHz)   │
 └────────────────────────────┬─────────────────────────────┘
                              │
                              ▼ LoRa Long-Range Wireless (1–5+ km)
                              │ Penetrates coconut trees, hills, and heavy rain!
                              │
 ┌────────────────────────────▼─────────────────────────────┐
 │        BARANGAY HALL COMMAND CENTER (BASE STATION)       │
 │                                                          │
 │   • EBYTE E32-433T20D LoRa Transceiver (Receiver)        │
 │   • ESP32-S3 3.5" 480x320 IPS Touch Display (ST77922 QSPI)
 │     ├── Capacitive Touch (ST77922 integrated, I2C 0x55)
 │     ├── Multi-Tone Emergency Audio Siren (GPIO 26)       │
 │     ├── Tri-Color RGB Emergency Strobe LED               │
 │     ├── Software RTC Clock (Backed by EEPROM)            │
 │     └── MicroSD Card Reader (FAT32 /flood_history.csv)   │
 └──────────────────────────────────────────────────────────┘
```

> **Dual-Node Operation:** The system supports **two field nodes** sharing one base station — **Node 1 (Upstream)** on the creek/tributary for early warning, and **Node 2 (Bridge)** at the river crossing. The base station polls each node in alternating time slots (`[0x5A][NODE_ID]`, every 8s normal / 3s during surge), so the two LoRa transmitters never collide. Nodes only transmit when addressed; each node runs the same `bridge_station.ino` sketch with a different `NODE_ID`/`NODE_LABEL`/`SENSOR_HEIGHT_TO_BED_CM` config block. Siren, RGB LED, and alert badge use the **worst alert level across both nodes**.

---

## ⚡ 3. Field Nodes Off-Grid Solar Power System & Energy Budget

Because rural river installations in Sico-sico have **no electrical outlets**, both field nodes (Node 1 Upstream and Node 2 Bridge) are engineered around an ultra-low **80 mA average power budget (10 Wh/day each)**:

* **Solar Panel (Per Node):** 10 Watt to 18 Watt 18V Monocrystalline Panel generates 40–50 Wh/day, replenishing the daily battery load in **under 2 hours of direct sunlight**.
* **Battery Storage (Per Node - Option A):** 12V 7.0 Ah Sealed Lead-Acid (SLA) or LiFePO4 battery stores 84 Wh.
* **Days of Autonomy:** $84\text{ Wh} / 10\text{ Wh/day} =$ **8.4 Days of continuous operation with zero sunlight per node!** (Essential for surviving consecutive typhoon days in Caraga).
* **Compact Lithium Alternative (Option B):** 5V/6V 10W panel + Dual 18650 Battery Shield V8 (6,000 mAh) provides **2.2 days of zero-sun autonomy** in a compact, portable form factor.
* **Classroom Defense Alternative:** For school presentations, plug a standard **5V 10,000mAh USB Power Bank** directly into each ESP32 to provide **over 125 continuous hours (>5 days)** of operation.

---

## 🚦 4. Multi-Tier Disaster Risk Levels (BDRRMC Standards)

The system automatically categorizes river conditions into four standardized stages aligned with the Philippine National Disaster Risk Reduction and Management Council (NDRRMC):

| Alert Stage | River Condition | Screen Color | Audio Alarm Engine | Recommended Barangay Action |
|:---:|---|:---:|---|---|
| **STAGE 0: NORMAL** | River depth < 120 cm (Safe flow) | 🟢 **GREEN** | **Silent** | Safe for all vehicles, farming, and pedestrian crossing. |
| **STAGE 1: CAUTION** | Depth ≥ 120 cm or rapid swell | 🟡 **YELLOW** | Intermittent double-beep every 8s | BDRRMC issues advisory; warn farmers to move livestock from riverbank. |
| **STAGE 2: WARNING** | Depth ≥ 250 cm (Spillway threat) | 🟠 **ORANGE** | Fast pulsing 2000 Hz warning tone | **Close the bridge/spillway** to motorcycles, tricycles, and school children. |
| **STAGE 3: CRITICAL** | Depth ≥ 330 cm (Flash flood overflow) | 🔴 **FLASHING RED** | **Continuous sweeping police siren** | **Sound community siren & initiate immediate evacuation** of riverside homes! |

---

## 🧮 5. Scientific & Mathematical Engineering Formulations

### A. Dynamic Acoustic Speed-of-Sound Temperature Compensation
Standard ultrasonic calculations assume the speed of sound is fixed at $343\text{ m/s}$ (at 20°C). In tropical Surigao del Norte, air temperatures swing between 23°C during midnight rains to 36°C in direct sun. To eliminate measurement errors, the bridge station dynamically computes the acoustic velocity using the DHT22 temperature:
$$c = 331.3 + (0.606 \times T) \quad [\text{m/s}]$$
The firmware converts this to centimeters per microsecond ($c_{\text{cm/\mu s}} = c \times 10^{-4}$) to compute one-way distance:
$$\text{Distance to Water (cm)} = \frac{\text{Echo Pulse Duration (\mu s)} \times c_{\text{cm/\mu s}}}{2}$$

### B. True River Depth Calculation
$$\text{River Water Depth (cm)} = \text{Bridge Height to Bed (cm)} - \text{Measured Distance to Water (cm)}$$

### C. Rate of Rise Velocity ($\Delta h / \Delta t$)
The bridge unit tracks changes in depth over time to calculate surge velocity:
$$\text{Rate of Rise (cm/min)} = \frac{\text{Current Depth (cm)} - \text{Previous Depth (cm)}}{\text{Elapsed Time (minutes)}}$$
* If $\text{Rate of Rise} \ge 5.0\text{ cm/min}$, the system flags an immediate **"FLASH SURGE RISK"** and automatically switches transmission frequency from every 15 seconds to **every 5 seconds**.

---

## 📁 6. Repository Structure

```
Microprocessor Project/
├── bridge_station/
│   └── bridge_station.ino        # Node Firmware (ESP32 + JSN-SR04T + DHT22 + Rain + LoRa, polled TDMA)
├── barangay_hall_base/
│   ├── barangay_hall_base.ino    # Base Firmware v3.0 (ESP32-S3 3.5" touch + LoRa poller + Siren + SD + WiFi + NTP)
│   ├── UITheme.h                 # Design tokens: colors, layout, font handles, ScreenPage/NetRow types
│   ├── Settings.h/.cpp           # Persistent prefs (Preferences/NVS): Wi-Fi creds, brightness, volume, clock
│   ├── EventLog.h/.cpp           # 120-entry RAM event ring + /events.csv on SD
│   ├── NetManager.h/.cpp         # Async Wi-Fi scan/connect/save/reconnect + NTP (PHT UTC+8)
│   ├── Keyboard.h/.cpp           # On-screen QWERTY + 2 symbol pages + numpad
│   ├── ST77922.* / ST77922_Touch.* / es8311.*  # Bundled board drivers (QSPI display, touch, codec)
├── web/                          # Cloud dashboard (Next.js 15 + Vercel + Upstash Redis)
│   ├── app/api/telemetry/        # POST ingest endpoint (bearer-token auth)
│   ├── app/api/latest/           # GET latest + history for the dashboard
│   └── app/page.tsx              # Auto-refreshing live web dashboard
├── docs/
│   ├── Sico-Sico_River_Flood_Early_Warning_System_Full_Documentation.docx # Complete Formal Word Report
│   └── FULL_DOCUMENTATION_AND_BOM.md # Exhaustive Markdown Technical Documentation & BOM
├── WIRING_AND_PINOUT_GUIDE.md    # Detailed electrical schematics, pinout tables, solar wiring & installation rules
├── BOM_AND_SPECIFICATIONS.md     # Full Bill of Materials, component datasheets & pricing in PHP
└── README.md                     # Master project documentation & operations manual
```

---

## 🛠️ 7. Arduino IDE Installation & Flashing Guide

### Required Libraries
Install the following libraries via **Arduino IDE → Sketch → Include Library → Manage Libraries**:

1. **`TFT_eSPI`** by *Bodmer* (v2.5.x) — used as the CPU-side drawing canvas (480×320 sprite framebuffer in PSRAM). The ST77922 panel itself is driven by the bundled driver files, so any valid `User_Setup` works and `tft.init()` is never called. **Important:** `LOAD_GFXFF` must be enabled in `User_Setup.h` (default) — the UI uses the anti-aliased FreeSans fonts.
2. **`Adafruit NeoPixel`** by *Adafruit* — drives the onboard WS2812 RGB status LED (GPIO 40).

*(Note: `WiFi`, `HTTPClient`, `Preferences`, `SD_MMC`, `EEPROM`, `SPI`, `FS`, `driver/i2s`, and `HardwareSerial` are all included automatically with the ESP32 Board Package — no extra installs needed for the Wi-Fi manager, NTP, or cloud uplink.)*

### Bundled Board Drivers (no install needed)
The `barangay_hall_base/` sketch folder already contains the vendor driver sources for the **ESP32-S3 3.5" ST77922** board — they compile automatically with the sketch:

- `ST77922.h/.cpp` — QSPI display driver (GPIO 9–14, CS 10, backlight 41)
- `ST77922_Touch.h/.cpp` — integrated capacitive touch (I2C 0x55 on GPIO 38/39, RST 48, INT 47)
- `es8311.h/.cpp/es8311_reg.h` — ES8311 audio codec driver (I2C 0x18 on the shared touch bus)

### Arduino IDE Board Settings (ESP32-S3 Display)
1. **Board:** `ESP32S3 Dev Module`
2. **USB CDC On Boot:** `Enabled`
3. **USB Mode:** `Hardware CDC and JTAG`
4. **Flash Size:** `16MB (128Mb)`
5. **PSRAM:** `OPI PSRAM` — **required** (the 480×320 UI canvas lives in PSRAM)
6. **Partition Scheme:** `16M Flash (3MB APP/9.9MB FATFS)` or `Default 4MB with spiffs`
7. **Upload Speed:** `921600`

> ⚠️ **Flash usage is ~96% (1.26 MB / 1.31 MB).** The anti-aliased FreeSans fonts are large. Avoid adding more GFXFF fonts; if space runs out, drop `FreeSansBold24pt7b` or reduce font usage.
>
> **Flashing quirk:** this board's USB is native USB-Serial-JTAG — esptool cannot auto-reset it. Hold **BOOT**, tap **RST**, release **BOOT**, then upload. After flashing, unplug/replug USB so the screen re-initializes.

### Uploading to the Boards

#### 1. Bridge Station (`bridge_station.ino`):
1. Connect the Bridge ESP32 to your computer via USB.
2. In Arduino IDE:
   * **Board:** `ESP32 Dev Module`
   * **Upload Speed:** `921600`
   * **Port:** Corresponding COM port.
3. Click **Upload**.

#### 2. Barangay Hall Base Station (`barangay_hall_base.ino`):
1. Connect your **ESP32-S3 3.5" Smart Touch Display** to your computer via USB-C.
2. In Arduino IDE:
   * **Board:** `ESP32S3 Dev Module`
   * **USB CDC On Boot:** `Enabled`
   * **Flash Size:** `16MB (128Mb)`
   * **PSRAM:** `OPI PSRAM` (required — the UI canvas needs it)
   * **Upload Speed:** `921600`
   * **Port:** Corresponding COM port.
3. Click **Upload**.
4. **LoRa wiring:** connect the E32 module's TXD → GPIO 16, RXD → GPIO 45 (GPIO 19/20 are the native USB data lines — do NOT use them; GPIO 17 is the audio codec MCLK).

---

## 📊 8. MicroSD Card Data Logging Formats

The Base Station logs all flood telemetry and emergency events to an onboard FAT32 MicroSD card:

### 1. `/flood_history.csv` (Periodic River Log — one row per node packet)
```csv
TIMESTAMP,STATION,SEQ,DEPTH_CM,CLEARANCE_CM,RISE_RATE,TEMP_C,HUM_PCT,RAIN,ALERT_LEVEL
2026-11-09 20:15:30,1,1,85.2,314.8,0.0,28.2,78,0,0
2026-11-09 20:15:45,2,2,92.0,308.0,+27.2,28.1,82,1,0
2026-11-09 20:20:00,2,18,145.0,255.0,+10.6,27.8,85,1,1
```
`STATION` = node ID (1 = Upstream, 2 = Bridge).

### 2. `/evacuation_alerts.csv` (Disaster Escalation Audit Trail)
```csv
TIMESTAMP,STATION,ALERT_STAGE,DEPTH_CM,RISE_RATE,STATUS
2026-11-09 20:20:00,2,ALERT 1 (CAUTION),145.0,+10.6,ESCALATION
```

### 3. `/events.csv` (System Event Log — written by EventLog module)
```csv
TIME,SEV,CAT,NODE,MSG
11-28 14:32:05,INFO,WIFI,0,Wi-Fi connected: BrgyHall (192.168.1.50)
11-28 14:32:09,INFO,TIME,0,Time synchronized via NTP (PHT UTC+8)
11-28 14:40:12,WARN,ALERT,2,Alert -> WARNING (depth 258.0cm)
```

---

## 📱 9. Touchscreen User Operation Guide (Firmware v3.0)

The base station runs a dark-mode industrial UI (480×320) with a header, content area, and bottom nav (**HOME / CALIB / LOGS / SET**).

* **Header:** `FLOOD SENTRY` branding, live PHT clock (`*` = not NTP-synced), clickable **Wi-Fi icon** (color = state: gray=off/disconnected, blue=scanning, yellow=connecting, green=connected, orange=weak, red=failed), and a node-count badge (`2/2`).
* **Home:** two node cards — **BRIDGE** and **UPSTREAM** — showing depth, alert stage, rise rate, level %, temp/humidity, clearance, and last-update age. `OFFLINE` cards show last-seen time and dashes — never stale data. Tap a card for the **node detail page** (all telemetry + depth-history sparkline). Bottom strip shows system status, packet/error counters, SD/NTP health.
* **Critical alarm:** a red banner appears under the header on every screen during CRITICAL alerts, naming the node and depth, with an **ACK** button (snoozes 60 s — does not clear the alert). Sirens, RGB strobe, and LoRa reception continue regardless of which screen is open.
* **Wi-Fi Manager** (tap the header Wi-Fi icon or SET → Wi-Fi Manager):
  * **SCAN** runs a real async `WiFi.scanNetworks()` — sorted by signal, deduped, lock icons, RSSI dBm, drag-to-scroll.
  * Tap a network → password page with full on-screen keyboard (letters/SHIFT/123-symbols×2 pages/space/backspace/DONE), masked password with SHOW/HIDE, CONNECT/CANCEL buttons.
  * **SAVED** networks connect with one tap; the red **X** forgets (with confirmation). **ADD HID** adds a hidden network (SSID first, then password).
  * **AUTO:ON/OFF** toggles background auto-reconnect; **DISC** disconnects and pauses auto-reconnect until you act. **i** (top-right of status card, when connected) opens network details: IP, gateway, subnet, DNS, RSSI, channel, NTP/internet status.
* **CALIB:** select UPSTREAM or BRIDGE node, adjust sensor height with −5/−1/+1/+5, TYPE for exact entry (numpad), **SAVE+SEND** transmits `[0x5B]` config frame over LoRa (applies on the node's next poll — status text says so honestly). DEFAULT restores 400 cm with confirmation.
* **LOGS:** event history (alert changes, link loss/restore, Wi-Fi events, calibration, boot, NTP) with severity filter chips (ALL/WARN+/LORA/WIFI/ALERT/SYS), drag-scroll, CLEAR with confirmation. Mirrored to `/events.csv` on SD when present.
* **SET:** Wi-Fi Manager, Date & Time (SYNC NOW via NTP / SET MANUAL 5-step numpad), Display brightness, Alert volume, Calibration, System Info, Touch Test (raw coordinates diagnostic), Restart (confirmed).

**Offline-first:** every screen works with Wi-Fi and internet completely absent — LoRa monitoring, sirens, calibration downlink, SD logging, and the event log are all local.

---

## ⚠️ 10. Assumptions, Limitations & Security Notes

* **Wi-Fi credential storage:** saved network passwords are stored in ESP32 NVS via `Preferences` — **plaintext, not encrypted**. Anyone with physical flash access could extract them. This is an ESP32 platform limitation, not a firmware bug. Do not store credentials for networks you wouldn't want exposed on this device.
* **RTC is software-only:** the ESP32-S3 has no battery-backed RTC, so after a full power loss the clock reverts to compile-date until NTP syncs (or you set it manually). The `*` marker in the header indicates "not NTP-synced".
* **Internet vs. Wi-Fi:** "Connected" means associated to the AP. Internet reachability is only inferred from a successful NTP sync — the dashboard distinguishes the two.
* **No ACK for calibration:** the `[0x5B]` config frame is fire-and-forget; the node applies it on its next sensor cycle. The UI reports "applies next poll" rather than claiming confirmation.
* **RSSI/battery on nodes:** the LoRa UART protocol does not carry per-packet RSSI or battery voltage, so those fields show "—" rather than estimated values.
* **Backlight PWM:** brightness is driven by LEDC PWM on GPIO 41 (the ST77922 backlight pin). If the backlight misbehaves on your unit, set Display brightness back to 100% in Settings.
* **Flash headroom:** firmware uses ~96% of the 1.31 MB app partition. Adding features may require removing fonts or shrinking code.

---

## 🧪 11. Academic Defense & Demonstration Guide ("The Pitcher Test")

To demonstrate the full system in front of your panel or class without a real river:

1. Mount the Bridge Station over an empty **bucket or tall trash bin**.
2. Power the Bridge Station with a 5V USB power bank and the ESP32-S3 Base Station with a 5V USB adapter.
3. Show the panel that the base station's HOME dashboard shows **NORMAL (green)** status with live depth values for each node.
4. Slowly pour water into the bucket from a pitcher:
   * As water rises past 30%, the screen turns **YELLOW** (Alert 1) and sounds a caution double-beep.
   * As water rises past 65%, the screen turns **ORANGE** (Alert 2) with rapid warning pulses.
   * As water reaches near the top, the screen flashes **RED**, the buzzer screams like a police siren, and the red LED strobes!
5. Tap **"MUTE SIREN"** on the touchscreen to demonstrate the emergency acknowledgment feature.
6. Spritz a single drop of water on the rain sensor to show the immediate **"RAIN AT BRIDGE: YES"** indicator.
7. Pop out the MicroSD card and open `/flood_history.csv` on a laptop to show the panel the timestamped Excel audit trail.
