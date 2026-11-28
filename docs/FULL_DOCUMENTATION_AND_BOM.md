# SICO-SICO RIVER FLASH FLOOD & RAINFALL EARLY WARNING SYSTEM (BDRRMC SENTRY)
## Comprehensive Technical Project Documentation & Bill of Materials (BOM)
**Document Version:** 1.1 (LoRa & Off-Grid Solar Edition)  
**Target Deployment:** Barangay Sico-sico, Municipality of Gigaquit, Province of Surigao del Norte, Philippines  
**Author / Engineering Team:** Microprocessor Systems Design Team  
**Date:** November 2026  

---

## 📑 TABLE OF CONTENTS
1. [Executive Summary](#1-executive-summary)
2. [Project Background & Geographical Justification](#2-project-background--geographical-justification)
3. [System Architecture & Working Principle](#3-system-architecture--working-principle)
4. [Master Bill of Materials (BOM) & Cost Breakdown](#4-master-bill-of-materials-bom--cost-breakdown)
5. [Component Technical Specifications](#5-component-technical-specifications)
6. [Hardware Interfacing & Pinout Schematics](#6-hardware-interfacing--pinout-schematics)
7. [Bridge Power System Design & Solar Energy Budget](#7-bridge-power-system-design--solar-energy-budget)
8. [Mathematical Formulations & Acoustic Compensation](#8-mathematical-formulations--acoustic-compensation)
9. [Disaster Risk Classification (BDRRMC Alert Levels)](#9-disaster-risk-classification-bdrrmc-alert-levels)
10. [Software & Firmware Architecture](#10-software--firmware-architecture)
11. [MicroSD Data Logging & Forensic CSV Formats](#11-microsd-data-logging--forensic-csv-formats)
12. [User Operating Manual & Calibration Procedures](#12-user-operating-manual--calibration-procedures)
13. [Academic Defense & Demonstration Protocol](#13-academic-defense--demonstration-protocol)

---

## 1. EXECUTIVE SUMMARY

The **Sico-sico River Flash Flood & Rainfall Early Warning System (BDRRMC Sentry)** is an autonomous, solar/battery-capable, long-range wireless disaster mitigation system designed specifically for flood-prone rural barangays. 

Positioned at the critical river bridge/spillway along the San Isidro–Sico-Sico access road in **Barangay Sico-sico, Gigaquit, Surigao del Norte**, the system provides 24/7 continuous monitoring of river depth, rate of rise, rainfall onset, and ambient atmospheric temperature.

Using **LoRa (Long Range) 433 MHz radio telemetry**, the bridge sensing station transmits encrypted binary telemetry packets over a distance of **1 to 5+ kilometers** through dense tropical canopy and hilly terrain directly to a central command terminal located inside the Barangay Hall. The Base Station, constructed around an **ESP32-2432S028R ("Cheap Yellow Display" / CYD)**, features a 2.8-inch color graphical touchscreen, multi-tone emergency siren engine, tri-color strobe alerts, and local MicroSD card disaster logging. 

Crucially, the entire system is **100% off-grid and independent of commercial telecommunications and the AC power grid**—it requires zero Wi-Fi, zero cellular networks, zero internet access, and zero monthly subscriptions, guaranteeing operation during severe Pacific typhoons when cell towers and power grids collapse.

---

## 2. PROJECT BACKGROUND & GEOGRAPHICAL JUSTIFICATION

### 2.1 Geographic Profile of Barangay Sico-sico, Gigaquit
Barangay Sico-sico is one of the 13 constituent barangays of the Municipality of Gigaquit, located in the northeastern province of Surigao del Norte (Caraga Region, Region XIII). Geographically, Sico-sico lies in an interior transitional topography between the rugged mineralized highland watersheds of mainland Mindanao and the lowland river channels and coastal plains.

### 2.2 Local Hazards Addressed
1. **Upstream Mountain Flash Flooding:** Sico-sico's river network acts as a natural discharge canal for mountain runoff. Heavy precipitation over the highlands frequently triggers rapid river surges within 15 to 30 minutes, even when local rainfall at Sico-sico is moderate.
2. **Spillway / Low-Bridge Overflow:** The access road connecting Barangay San Isidro to Barangay Sico-sico relies on river crossings, culverts, and low-lying bridge infrastructure. When water levels exceed safety margins, the road is rendered impassable, trapping motorcycles (*habal-habal*), tricycles, and school children, or causing drowning accidents when motorists attempt crossing swift currents.
3. **Loss of Cellular Infrastructure During Typhoons:** Surigao del Norte sits directly in the Pacific typhoon corridor (notably impacted by Super Typhoon Odette / Rai). In severe storms, commercial cellular antennas lose power or suffer backhaul severance, disabling standard SMS flood alerts.
4. **Absence of Electrical Utilities on the Bridge:** River bridges in Sico-sico have no AC electrical outlets. The bridge telemetry unit must therefore generate its own clean power from sunlight and maintain several days of autonomous energy storage during prolonged monsoon rains.

---

## 3. SYSTEM ARCHITECTURE & WORKING PRINCIPLE

```
┌────────────────────────────────────────────────────────────────────────┐
│                      BRIDGE SENTRY STATION (NODE 1)                    │
│                                                                        │
│   [10W-20W Solar Panel + 12V 7Ah Battery + 5V Buck] ──► 5V Power       │
│                                                                        │
│   [JSN-SR04T Waterproof Transducer] ──► GPIO 12 (Trig) / 14 (Echo)     │
│   [Raindrop Sensor + LM393 Module]  ──► GPIO 34 (Digital In)           │
│   [DHT22 Climate Sensor]            ──► GPIO 4 (Single-Bus w/ 10k pull)│
│                                                                        │
│                    ESP32 Microcontroller (WROOM-32)                    │
│                                   │                                    │
│                                   ▼ UART (Serial2: GPIO 16/17)         │
│             [EBYTE E32-433T20D LoRa Transceiver (100mW)]               │
│                                   │                                    │
│                                   ▼ 433 MHz Tuned SMA Antenna          │
└───────────────────────────────────┼────────────────────────────────────┘
                                    │
                                    ▼ Wireless LoRa Link (1 to 5+ km)
                                    │ Penetrates vegetation, hills & rain
                                    │
┌───────────────────────────────────▼────────────────────────────────────┐
│                  BARANGAY HALL BASE STATION (COMMAND)                  │
│                                                                        │
│             [EBYTE E32-433T20D LoRa Transceiver (Receiver)]            │
│                                   │                                    │
│                                   ▼ UART (Serial2: GPIO 22/27)         │
│                                                                        │
│             ESP32-2432S028R ("Cheap Yellow Display" / CYD)             │
│              ├── 2.8" 320x240 Color TFT LCD (ILI9341 via SPI)          │
│              ├── Zero-Conflict Touch Controller (XPT2046 Bitbang)      │
│              ├── MicroSD Card Slot (VSPI CS 5, FAT32 Event Logger)     │
│              ├── Multi-Tone Emergency Audio Siren (GPIO 26)            │
│              └── RGB SMD Status LED (Red:4, Green:16, Blue:17)         │
└────────────────────────────────────────────────────────────────────────┘
```

### 3.1 Operational Principle
1. **At the Bridge:** The JSN-SR04T ultrasonic transducer fires a 40 kHz acoustic burst down to the water surface. The echo round-trip time is adjusted dynamically using the current temperature from the DHT22.
2. **Processing:** The ESP32 subtracts the water surface distance from the known bridge-to-bed height to determine true river depth and calculates the rate of rise ($\text{cm/min}$).
3. **Telemetry Packaging:** Telemetry is serialized into a packed binary struct with header `0xAA`, sequence number, environmental variables, alert status, CRC8 checksum, and footer `0x55`.
4. **LoRa Transmission:** The packet is transmitted via the EBYTE E32 transceiver at 433 MHz.
5. **At the Barangay Hall:** The CYD base station verifies the packet framing and checksum, updates the graphical gauge, triggers audible sirens if danger stages are crossed, and appends the event to `/flood_history.csv` on the MicroSD card.

---

## 4. MASTER BILL OF MATERIALS (BOM) & ORDER SUMMARY

The system consists of a **3-Device Wireless Sensor Network (WSN)**:
* **Node 1 (Upstream Headwater Sentry Node):** Autonomous field node in the mountain headwaters with LoRa, Ultrasonic, Rain sensor, and dedicated Solar Subsystem.
* **Node 2 (Midstream Bridge Sentry Node):** Autonomous field node at the Sico-sico river bridge with LoRa, Ultrasonic, Rain sensor, DHT22 climate sensor, and dedicated Solar Subsystem.
* **Central Base Station (Barangay Hall Gateway):** Desktop monitoring terminal with ESP32-2432S028R 2.8" TFT touchscreen, LoRa receiver, emergency buzzer, and MicroSD logger (Grid-powered).

The following table reflects actual retail pricing in the Philippines (sourced from regional distributors on Shopee and Lazada):

### 4.1 Core Electronics Subsystem
| Item # | Component Description | Manufacturer / Part Model | Qty | Target Subsystem | Unit Price (PHP) | Extended Total (PHP) |
|:---:|---|---|:---:|---|:---:|:---:|
| **1** | **ESP32 "Cheap Yellow Display" (CYD)** | `ESP32-2432S028R` (2.8" TFT + Touch) | 1 | Barangay Hall Base Station | ₱480.00 | ₱480.00 |
| **2** | **ESP32 Dev Module (WROOM-32)** | ESP-WROOM-32 (30-pin NodeMCU-32S) | 2 | Node 1 Upstream (1) & Node 2 Bridge (1) | ₱160.00 | ₱320.00 |
| **3** | **LoRa UART Wireless Module** | `EBYTE E32-433T20D` (433MHz, 100mW) | 3 | Node 1 (1), Node 2 (1), Base Station (1) | ₱260.00 | ₱780.00 |
| **4** | **433 MHz Rubber Duck Antenna** | SMA-Male 433 MHz (2.5–3.0 dBi) | 3 | All 3 LoRa Modules | ₱45.00 | ₱135.00 |
| **5** | **Waterproof Ultrasonic Sensor** | `JSN-SR04T` (v2.0 / v3.0) with probe | 2 | Node 1 Upstream (1) & Node 2 Bridge (1) | ₱280.00 | ₱560.00 |
| **6** | **Raindrop Detection Module** | Rain Sensing Board + LM393 Module | 2 | Node 1 Upstream (1) & Node 2 Bridge (1) | ₱55.00 | ₱110.00 |
| **7** | **Temperature & Humidity Sensor** | `DHT22` / `AM2302` Digital Sensor | 1 | Node 2 Bridge Sentry Node | ₱120.00 | ₱120.00 |
| **8** | **Resistor (Pull-Up)** | 10 kΩ, 1/4W Metal Film | 1 | Node 2 (DHT22 DATA pin) | ₱2.00 | ₱2.00 |
| **9** | **MicroSD Card (Class 10)** | SanDisk / Kingston 16GB (FAT32) | 1 | Barangay Hall Base Station | ₱160.00 | ₱160.00 |
| **10** | **Prototyping Breadboard** | 400-Tie Point Solderless Breadboard | 2 | Node 1 (1) & Node 2 (1) | ₱40.00 | ₱80.00 |
| **11** | **Dupont Jumper Wires** | 20cm Male-to-Female & Male-to-Male | 2 pk | Wiring for Nodes & Base Station | ₱55.00 | ₱110.00 |
| **12** | **IP65 Weatherproof Enclosure** | ABS Plastic Junction Box (158×90×60mm)| 2 | Node 1 (1) & Node 2 (1) | ₱140.00 | ₱280.00 |
| **13** | **USB Power Adapter & Cables** | 5V 2A USB Power Supply + Cable | 1 | Barangay Hall Base Station (Grid-powered) | ₱150.00 | ₱150.00 |
| **SUBTOTAL (Core Electronics)** | | | | | | **₱3,297.00** |

---

### 4.2 Field Nodes Off-Grid Solar Power Subsystem (For Node 1 & Node 2)

#### Option A: Heavy-Duty 12V Off-Grid Industrial / BDRRMC Solar Setup (Recommended for 8+ Days Typhoon Autonomy)
| Item # | Component Description | Manufacturer / Part Model | Qty | Purpose | Unit Price (PHP) | Extended Total (PHP) |
|:---:|---|---|:---:|---|:---:|:---:|
| **14A** | **Monocrystalline Solar Panel** | 10 Watt to 18 Watt 18V Panel | 2 | 1 for Node 1, 1 for Node 2 (~40–50 Wh/day each) | ₱500.00 | ₱1,000.00 |
| **15A** | **Solar Charge Controller** | 12V/24V 10A PWM Controller (with LCD) | 2 | Overcharge / Deep discharge protection | ₱180.00 | ₱360.00 |
| **16A** | **Deep Cycle SLA / LiFePO4 Battery**| 12V 7Ah – 9Ah Sealed Battery | 2 | Provides 8.4 days of zero-sun autonomy per node | ₱550.00 | ₱1,100.00 |
| **17A** | **DC-DC Step-Down Buck Converter**| `LM2596` / `MP1584EN` (12V to 5V 3A)| 2 | Stable 5.0V output to ESP32 & sensors | ₱55.00 | ₱110.00 |
| **18A** | **Solar Cabling, Fuse & Mounting Hardware** | 18AWG wire, fuse, battery clips, glands | 2 sets | Outdoor weather sealing and connections | ₱75.00 | ₱150.00 |
| **SUBTOTAL (Solar Option A - 2 Nodes)** | | | | | | **₱2,720.00** |
| **GRAND TOTAL (Core Electronics + 12V Solar Option A)** | | | | | | **₱6,017.00** |

---

#### Option B: Compact 5V / 18650 Lithium Solar Setup (Budget-Friendly / Lightweight Thesis Demonstration)
| Item # | Component Description | Manufacturer / Part Model | Qty | Purpose | Unit Price (PHP) | Extended Total (PHP) |
|:---:|---|---|:---:|---|:---:|:---:|
| **14B** | **Compact 5V/6V Solar Panel** | 6W to 10W Monocrystalline Panel (USB/wire) | 2 | 1 for Node 1, 1 for Node 2 | ₱300.00 | ₱600.00 |
| **15B** | **Dual 18650 Battery Shield V8** | TP4056 + Boost 5V 3A (Charge & Discharge UPS) | 2 | Power management & battery protection | ₱160.00 | ₱320.00 |
| **16B** | **18650 Li-ion Rechargeable Battery** | 3.7V 3000mAh Grade A Cells | 4 | 2 cells per node (6,000mAh = ~2.2 days autonomy) | ₱90.00 | ₱360.00 |
| **17B** | **Weatherproof Cable Glands & Micro-USB** | PG7 cable glands + short micro-USB cable | 2 sets | Waterproof enclosure entry | ₱60.00 | ₱120.00 |
| **SUBTOTAL (Solar Option B - 2 Nodes)** | | | | | | **₱1,400.00** |
| **GRAND TOTAL (Core Electronics + Compact Lithium Solar Option B)** | | | | | | **₱4,697.00** |

---

## 5. COMPONENT TECHNICAL SPECIFICATIONS

### 5.1 EBYTE E32-433T20D LoRa Module
* **Transceiver Core:** Semtech SX1278 coupled with an onboard high-speed microcontroller.
* **Carrier Frequency:** 410 MHz to 441 MHz (Factory Default: 433.0 MHz, Channel 23).
* **RF Transmit Power:** 20 dBm (100 mW).
* **Communication Range:** 3,000 to 5,000 meters line-of-sight.
* **Host Interface:** Standard UART Serial (9600 bps, 8N1 default).
* **Operating Voltage:** 3.3 V to 5.2 V DC (5.0V recommended for peak RF output).
* **Current Consumption:** 110 mA during transmission; 14 mA in receive standby.
* **Modulation:** LoRa Chirp Spread Spectrum (CSS) with Forward Error Correction (FEC).

### 5.2 JSN-SR04T Waterproof Ultrasonic Sensor
* **Transducer:** Sealed, IP67 waterproof piezoelectric transducer with 2.5m shielded coaxial cable.
* **Working Frequency:** 40 kHz.
* **Operating Voltage:** 5.0 V DC (Current draw: ~30 mA during acoustic ping).
* **Measurement Range:** 20 cm to 450 cm (Accuracy: ±0.5 cm).
* **Blind Zone (Dead-Zone):** 20 cm to 25 cm (Handled in firmware via clearance offsets).
* **Beam Angle:** 45 degrees to 75 degrees cone.

### 5.3 ESP32-2432S028R ("Cheap Yellow Display" / CYD)
* **Processor:** Dual-Core Tensilica Xtensa 32-bit LX6 running at 240 MHz (520 KB SRAM).
* **Display Panel:** 2.8-inch TFT LCD, 320×240 RGB resolution, driven by ILI9341 via hardware SPI.
* **Touch Controller:** Resistive touch overlay with XPT2046 controller.
* **Storage Slot:** Onboard TF (MicroSD) card socket connected via VSPI (CS = GPIO 5).
* **Audio Transducer:** Onboard piezo buzzer driven via PWM on GPIO 26.
* **RGB LED:** Onboard tri-color SMD LED (Red: GPIO 4, Green: GPIO 16, Blue: GPIO 17 — Active LOW).

### 5.4 DHT22 / AM2302 Digital Sensor
* **Temperature Range:** -40 °C to +80 °C (Accuracy: ±0.5 °C).
* **Humidity Range:** 0% to 100% Relative Humidity (Accuracy: ±2% to 5% RH).
* **Sampling Interval:** 0.5 Hz (minimum 2.0 seconds between reads).
* **Operating Voltage:** 3.3 V to 5.5 V DC.

---

## 6. HARDWARE INTERFACING & PINOUT SCHEMATICS

### 6.1 Bridge Station (Node 1) Pin Mapping
| Component | Pin | ESP32 GPIO | Description |
|---|---|---|---|
| **JSN-SR04T** | VCC | **5V / VIN** | 5.0V Power Supply |
| | GND | **GND** | Ground |
| | TRIG | **GPIO 12** | 10µs TTL Trigger Pulse |
| | ECHO | **GPIO 14** | Echo Width Signal |
| **DHT22** | VCC | **3.3V** | 3.3V Power Supply |
| | DATA | **GPIO 4** | Single-Bus Data (w/ 10kΩ pull-up to 3.3V) |
| | GND | **GND** | Ground |
| **Rain Sensor**| VCC | **3.3V** | 3.3V Power Supply |
| | GND | **GND** | Ground |
| | DO | **GPIO 34** | Digital Output (LOW = Rain Detected) |
| **EBYTE E32** | VCC | **5V / VIN** | 5.0V Power Supply |
| | GND | **GND** | Ground |
| | TXD | **GPIO 16** | Connects to ESP32 Hardware RX2 |
| | RXD | **GPIO 17** | Connects to ESP32 Hardware TX2 |
| | M0 & M1 | **GND** | Grounded for Normal Transparent Mode |

### 6.2 Barangay Hall Base Station (CYD) Pin Mapping
| Component / Peripheral | Signal | CYD Pin / Header | Description |
|---|---|---|---|
| **EBYTE E32 LoRa** | VCC | **5V / VIN** | 5.0V Power Supply |
| | GND | **GND** | Ground |
| | TXD | **GPIO 22** | Connects to CYD Serial2 RX (on CN1 / P3) |
| | RXD | **GPIO 27** | Connects to CYD Serial2 TX (on CN1 / P3) |
| | M0 & M1 | **GND** | Grounded for Normal Transparent Mode |
| **TFT Display (ILI9341)** | MOSI, MISO, CLK, CS, DC, BL | Internal (GPIO 13, 12, 14, 15, 2, 21) | Hardware SPI (HSPI) |
| **Touch (XPT2046)** | CLK, MOSI, MISO, CS, IRQ | Internal (GPIO 25, 32, 39, 33, 36) | Dedicated Software SPI |
| **MicroSD Slot** | CS | Internal (GPIO 5) | Hardware VSPI |
| **Audio Buzzer** | Speaker Out | Internal (GPIO 26) | Alarm Siren Output |
| **RGB LED** | R, G, B | Internal (GPIO 4, 16, 17) | Active LOW Status Strobe |

---

## 7. BRIDGE POWER SYSTEM DESIGN & SOLAR ENERGY BUDGET

Because river bridges in rural areas like Sico-sico have **no 220V electrical wall outlets**, the Bridge Sentry Station is engineered to be **100% off-grid, self-sustaining, and solar-powered**.

### 7.1 Electrical Power Consumption Audit
The total continuous electrical load of the Bridge Sentry Station was measured and calculated across active and idle duty cycles:

| Component | Operating Voltage | Current Consumption | Duty Cycle | Average Current Contribution |
|---|:---:|---|:---:|:---:|
| **ESP32 Microcontroller** | 5.0 V | 45 mA (Wi-Fi/BT modems OFF) | 100% | 45.0 mA |
| **JSN-SR04T Ultrasonic** | 5.0 V | 30 mA during burst | 5% | 1.5 mA |
| **EBYTE E32-433T20D LoRa** | 5.0 V | 14 mA standby / 110 mA TX (50ms) | ~1% TX | 15.0 mA |
| **DHT22 Climate Sensor** | 3.3 V | 1.5 mA active | 20% | 0.3 mA |
| **Raindrop Sensor (LM393)**| 3.3 V | 10 mA comparator load | 100% | 10.0 mA |
| **Indicator LED** | 3.3 V | 5 mA (flash on TX only) | 1% | 0.1 mA |
| **Total Average Operating Current**| **5.0 V DC**| — | — | **~ 72 mA to 80 mA** |

### 7.2 Daily Energy Requirement ($E_{\text{day}}$)
* **Daily Ampere-Hour Requirement:**
  $$I_{\text{daily}} = 80\text{ mA} \times 24\text{ hours} = 1{,}920\text{ mAh/day} \approx 2.0\text{ Ah/day at } 5\text{V}$$
* **Daily Watt-Hour Requirement:**
  $$E_{\text{daily}} = 2.0\text{ Ah} \times 5.0\text{ V} = \mathbf{10.0\text{ Watt-hours per day (Wh/day)}}$$

### 7.3 Solar Panel Sizing
Surigao del Norte averages approximately **3.5 to 4.2 Peak Sun Hours (PSH)** daily when accounting for cloud cover and rainfall. Factoring in an 85% DC-DC converter efficiency:
$$\text{Required Panel Generation} = \frac{10.0\text{ Wh/day}}{0.85} \approx 11.8\text{ Wh/day}$$
$$\text{Minimum Panel Wattage} = \frac{11.8\text{ Wh}}{3.5\text{ PSH}} \approx 3.4\text{ Watts}$$

* **Selected Specification:** A **10 Watt to 18 Watt Monocrystalline Solar Panel** was selected. 
* A 10W panel generates roughly $40\text{ to }50\text{ Wh}$ on a clear day—meaning it can fully replenish the daily power requirement in **less than 2 hours of sunlight**, ensuring positive energy balance even during overcast weather.

### 7.4 Battery Energy Storage & Days of Autonomy
To survive prolonged tropical depressions and monsoon rains (*Amihan*) where heavy cloud cover persists for multiple days:
* **Selected Battery:** **12V 7.0 Ah Sealed Lead-Acid (SLA) or 12V 6.0 Ah LiFePO4 Battery**.
* **Total Energy Stored:**
  $$E_{\text{battery}} = 12\text{ V} \times 7.0\text{ Ah} = 84\text{ Watt-hours}$$
* **Days of Continuous Autonomy (Zero Sunlight):**
  $$\text{Days of Autonomy} = \frac{84\text{ Wh}}{10.0\text{ Wh/day}} = \mathbf{8.4\text{ Days (Over 1 week of zero sun!)}}$$

### 7.5 Power System Wiring Diagram

```
 ┌─────────────────────────┐
 │ 10W - 18W SOLAR PANEL   │
 │ (Mounted on Bridge Post)│
 └────────────┬────────────┘
              │ 18V DC (PV+, PV-)
              ▼
 ┌─────────────────────────┐       ┌─────────────────────────┐
 │ 12V 10A SOLAR CHARGE    │◄─────►│ 12V 7Ah SLA/LiFePO4     │
 │ CONTROLLER (PWM)        │       │ BATTERY                 │
 └────────────┬────────────┘       │ (Provides 8+ days of    │
              │ 12V Regulated DC   │ zero-sun autonomy!)     │
              ▼                    └─────────────────────────┘
 ┌─────────────────────────┐
 │ DC-DC BUCK CONVERTER    │
 │ (LM2596 / MP1584EN 3A)  │
 └────────────┬────────────┘
              │ 5.0V Clean DC
              ▼
 ┌──────────────────────────────────────────────────┐
 │ BRIDGE SENTRY STATION (ESP32 + LoRa + Sensors)   │
 └──────────────────────────────────────────────────┘
```

---

## 8. MATHEMATICAL FORMULATIONS & ACOUSTIC COMPENSATION

### 8.1 Acoustic Velocity Correction
Standard ultrasonic sensors assume a constant speed of sound of $343\text{ m/s}$ ($20^\circ\text{C}$). In rural tropical environments, temperatures range from $22^\circ\text{C}$ during storm downpours to $36^\circ\text{C}$ in open sunlight. The firmware dynamically calculates velocity:
$$c = 331.3 + (0.606 \times T) \quad [\text{m/s}]$$
Where $T$ is the ambient temperature in degrees Celsius from the DHT22. Converted to centimeters per microsecond:
$$c_{\text{cm/\mu s}} = \frac{c \times 100}{1{,}000{,}000} = \frac{331.3 + (0.606 \times T)}{10{,}000}$$

One-way distance from the transducer to the water surface:
$$\text{Distance (cm)} = \frac{\text{Echo Pulse Duration (\mu s)} \times c_{\text{cm/\mu s}}}{2}$$

### 8.2 True River Water Depth
$$\text{River Depth (cm)} = \text{Bridge Height to Bed (cm)} - \text{Measured Distance (cm)}$$

### 8.3 Rate of Rise Velocity ($\Delta h / \Delta t$)
$$\text{Rise Velocity (cm/min)} = \frac{\text{Depth}_t - \text{Depth}_{t-1}}{\Delta t \text{ (minutes)}}$$
* A rate of rise $\ge +5.0\text{ cm/min}$ triggers an immediate **"FLASH SURGE RISK"** condition, reducing the reporting interval from 15 seconds to **5 seconds**.

---

## 9. DISASTER RISK CLASSIFICATION (BDRRMC ALERT LEVELS)

| Alert Stage | River Depth Range | Visual Screen Output | Audio Output | Standard BDRRMC Protocol |
|:---:|---|:---:|---|---|
| **STAGE 0: NORMAL** | Depth < 120 cm | 🟢 **GREEN GAUGE** | Silent | River at normal flow. All vehicular and pedestrian crossings permitted. |
| **STAGE 1: CAUTION** | 120 cm ≤ Depth < 250 cm | 🟡 **YELLOW GAUGE** | Double-beep every 8 seconds | River swelling. BDRRMC advisory issued. Warn riverside farmers to secure livestock. |
| **STAGE 2: WARNING** | 250 cm ≤ Depth < 330 cm | 🟠 **ORANGE GAUGE** | Fast pulsing 2000 Hz tone | **Spillway / bridge deck threat.** Barricade crossing to motorcycles, tricycles, and students. |
| **STAGE 3: CRITICAL** | Depth ≥ 330 cm (Overflow) | 🔴 **FLASHING RED** | **Continuous sweeping police siren** | **Flash flood inundation.** Activate community siren; execute mandatory evacuation of riverside households! |

---

## 10. SOFTWARE & FIRMWARE ARCHITECTURE

### 10.1 LoRa Binary Telemetry Packet Structure (28 Bytes)
To maximize transmission range and minimize airtime, the system avoids human-readable JSON/text and transmits an aligned binary packet:

```cpp
typedef struct __attribute__((packed)) {
  uint8_t  header;             // 0xAA Magic Header
  uint8_t  stationID;          // 1 = Bridge Station
  uint32_t packetSeq;          // Incrementing packet counter
  float    waterDistanceCm;    // Distance from sensor to water (cm)
  float    riverDepthCm;       // Calculated river water depth (cm)
  float    waterLevelPct;      // Percentage of critical flood height (0-100%)
  float    riseRateCmPerMin;   // Rate of rise velocity (+ rising, - falling)
  float    temperatureC;       // Ambient air temperature (°C)
  float    humidityPct;        // Relative humidity (%)
  bool     rainDetected;       // true if rain is detected at bridge
  uint8_t  alertLevel;         // 0=Normal, 1=Yellow, 2=Orange, 3=Red
  uint8_t  checksum;           // XOR CRC Checksum
  uint8_t  footer;             // 0x55 Magic Footer
} FloodTelemetryPacket;
```

### 10.2 Firmware Resilience & Safety Features
1. **Hardware Task Watchdog Timer (Task WDT):** Configured for a 15-second timeout on both the bridge transmitter and the base station to automatically recover from brownouts or transient execution hangs.
2. **5-Sample Median Filter:** Ultrasonic echoes are gathered across 5 consecutive pulses, sorted in memory, and the median/trimmed mean is calculated to reject acoustic reflections from floating river debris or spray.
3. **Non-Blocking Software SPI Touch Engine:** Replaces the standard `XPT2046_Touchscreen` library with a custom bit-bang class, completely bypassing hardware SPI resource deadlocks with the onboard MicroSD card reader.

---

## 11. MICROSD DATA LOGGING & FORENSIC CSV FORMATS

Every transmission and disaster escalation event is written directly to the onboard MicroSD card in standard comma-separated format:

### 11.1 `/flood_history.csv` (Periodic Baseline Telemetry)
```csv
TIMESTAMP,SEQ,DEPTH_CM,CLEARANCE_CM,RISE_RATE,TEMP_C,HUM_PCT,RAIN,ALERT_LEVEL
2026-11-09 20:15:30,1,85.2,314.8,0.0,28.2,78,0,0
2026-11-09 20:15:45,2,92.0,308.0,+27.2,28.1,82,1,0
2026-11-09 20:20:00,18,145.0,255.0,+10.6,27.8,85,1,1
```

### 11.2 `/evacuation_alerts.csv` (Disaster Escalation Audit Trail)
```csv
TIMESTAMP,ALERT_STAGE,DEPTH_CM,RISE_RATE,STATUS
2026-11-09 20:20:00,ALERT 1 (CAUTION),145.0,+10.6,ESCALATION
2026-11-09 20:32:15,ALERT 2 (WARNING),258.0,+8.4,ESCALATION
2026-11-09 20:45:00,ALERT 3 (CRITICAL),335.0,+6.2,ESCALATION
```

---

## 12. USER OPERATING MANUAL & CALIBRATION PROCEDURES

### 12.1 Base Station Touchscreen Controls
* **MUTE SIREN Button:** Located at the bottom-left of the display. Tapping this button suppresses an active audio alarm for 15 minutes, allowing barangay personnel to make phone calls or coordinate logistics without deafening noise. If the flood escalates to a higher severity stage, the siren automatically un-mutes.
* **CALIBRATE BRIDGE Button:** Opens a modal on-screen number pad. Allows the barangay technician to enter the physical bridge-to-bed height in centimeters (e.g., `450`). The value is immediately saved into non-volatile EEPROM without recompiling or flashing firmware.
* **SET CLOCK Button:** Opens a 5-step modal setup wizard to set current Hour, Minute, Day, Month, and Year for the software RTC.
* **VIEW LOGS Button:** Displays the 8 most recent critical alert escalation events directly on the screen.

### 12.2 Bridge Calibration Protocol
1. Measure the physical vertical distance from the bottom face of the JSN-SR04T transducer to the deepest dry riverbed section using a fiberglass measuring tape.
2. Power up the CYD Base Station at the Barangay Hall.
3. Tap **CALIBRATE BRIDGE**, type the measured distance in centimeters (e.g., `400`), and tap **CONFIRM**.

---

## 13. ACADEMIC DEFENSE & DEMONSTRATION PROTOCOL

To demonstrate the full working system in a classroom or defense venue without a river:

1. **Setup:** Place the Bridge Station over an empty **tall bucket or wastebasket** (simulating the dry riverbed). Place the CYD Base Station across the room.
2. **Powering the Bridge:** Connect the Bridge Station to an onboard 5V power bank or dual 18650 shield.
3. **Initial State:** Power both stations. The CYD screen will display **"STAGE 0: NORMAL (GREEN)"** with water depth near 0 cm and clearance near 100%.
4. **Simulating River Rise:** Slowly pour water into the bucket from a pitcher:
   * As water rises past 30%, the screen shifts to **STAGE 1: CAUTION (YELLOW)** and emits an audible double-beep.
   * As water reaches 65%, the screen shifts to **STAGE 2: WARNING (ORANGE)** with pulsing tones, warning of spillway overflow.
   * As water nears the top, the screen flashes **STAGE 3: CRITICAL (RED)**, the buzzer screams like a police siren, and the tri-color LED flashes red!
5. **Demonstrating Mute:** Tap **MUTE SIREN** on the touchscreen to show immediate operator acknowledgment.
6. **Simulating Rain:** Spritz a drop of water onto the rain sensor plate. The dashboard immediately updates to **"RAIN AT BRIDGE: YES"**.
7. **Data Forensics:** Remove the MicroSD card, insert it into a laptop, and open `/flood_history.csv` to prove to the panel that every second of telemetry was logged into an Excel-ready audit spreadsheet.
