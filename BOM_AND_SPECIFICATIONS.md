# Sico-sico River Flash Flood & Rainfall Early Warning System (BDRRMC Sentry)
## Bill of Materials (BOM) & Technical Specifications

This document contains the complete parts list, technical datasheets, operating parameters, and estimated procurement costs in Philippine Pesos (PHP) for the **Sico-sico Flood Early Warning System**.

---

## 1. Master Bill of Materials (BOM) & Order Summary

### System Topology (2-Sensor-Node WSN + 1 Central Base Station)
* **Node 1 (Upstream Headwater Sentry Node):** Autonomous field node deployed in the mountain/headwater zone. Uses solar power.
* **Node 2 (Midstream Bridge Sentry Node):** Autonomous field node deployed at the Sico-sico river bridge/spillway. Uses solar power.
* **Central Base Station (Barangay Hall Gateway):** Desktop unit with 2.8" CYD color touchscreen, LoRa receiver, emergency buzzer, and MicroSD logger. Uses 5V AC grid adapter.

---

### 1.1 Core Electronics Subsystem
| Item # | Part Description | Manufacturer / Part Model | Qty | Location / Subsystem | Estimated Unit Price (PHP) | Estimated Subtotal (PHP) |
|:---:|---|---|:---:|---|:---:|:---:|
| **1** | **ESP32 "Cheap Yellow Display" (CYD)** | `ESP32-2432S028R` (2.8" 320x240 TFT + Touch) | 1 | Barangay Hall Base Station | ₱480.00 | ₱480.00 |
| **2** | **ESP32 Dev Module (WROOM-32)** | ESP-32S / NodeMCU-32S (30 or 38 pin) | 2 | Node 1 Upstream (1) & Node 2 Bridge (1) | ₱160.00 | ₱320.00 |
| **3** | **LoRa UART Wireless Transceiver** | `EBYTE E32-433T20D` (433MHz, 100mW) | 3 | Node 1 (1), Node 2 (1), Base Station (1) | ₱260.00 | ₱780.00 |
| **4** | **433 MHz Rubber Duck Antenna** | SMA Male 433 MHz Antenna (2.5 dBi to 3 dBi) | 3 | For all 3 LoRa Modules | ₱45.00 | ₱135.00 |
| **5** | **Waterproof Ultrasonic Sensor** | `JSN-SR04T` (v2.0 or v3.0) with sealed probe | 2 | Node 1 Upstream (1) & Node 2 Bridge (1) | ₱280.00 | ₱560.00 |
| **6** | **Raindrop Detection Module** | Rain Sensing Plate + LM393 Comparator | 2 | Node 1 Upstream (1) & Node 2 Bridge (1) | ₱55.00 | ₱110.00 |
| **7** | **Temperature & Humidity Sensor** | `DHT22` / `AM2302` Digital Sensor | 1 | Node 2 Bridge Sentry Station | ₱120.00 | ₱120.00 |
| **8** | **Resistor (Pull-Up)** | 10 kΩ, 1/4W Metal Film Resistor | 1 | Node 2 (DHT22 DATA pin) | ₱2.00 | ₱2.00 |
| **9** | **MicroSD Card** | SanDisk / Kingston 16GB or 32GB (FAT32) | 1 | Barangay Hall Base Station | ₱160.00 | ₱160.00 |
| **10** | **Prototyping Perfboard / Breadboard** | 400-Point Half-size breadboard | 2 | Node 1 (1) & Node 2 (1) | ₱40.00 | ₱80.00 |
| **11** | **Dupont Jumper Wires** | 20cm Male-to-Female, Male-to-Male (40 pcs) | 2 packs | Node wiring & Base Station wiring | ₱55.00 | ₱110.00 |
| **12** | **IP65 Weatherproof Junction Box** | ABS Waterproof Enclosure (158×90×60 mm) | 2 | Node 1 (1) & Node 2 (1) | ₱140.00 | ₱280.00 |
| **13** | **USB Power Adapter & Cable** | 5V 2A USB Adapter + Micro-USB Cable | 1 | Barangay Hall Base Station (Grid-powered) | ₱150.00 | ₱150.00 |
| **SUBTOTAL (Core Electronics)** | | | | | | **₱3,297.00** |

---

### 1.2 Field Nodes Off-Grid Solar Power Subsystem (For Node 1 & Node 2)

#### Option A: Heavy-Duty 12V Off-Grid Industrial / BDRRMC Solar Setup (Recommended for Permanent Deployment & 8+ Days Autonomy)
| Item # | Part Description | Manufacturer / Part Model | Qty | Function in Power System | Estimated Unit Price (PHP) | Estimated Subtotal (PHP) |
|:---:|---|---|:---:|---|:---:|:---:|
| **14A** | **Monocrystalline Solar Panel** | 10W to 18W 18V Panel | 2 | 1 for Node 1, 1 for Node 2 (~40–50 Wh/day each) | ₱500.00 | ₱1,000.00 |
| **15A** | **Solar Charge Controller** | 12V 10A PWM Controller (with LCD) | 2 | Regulates charging, prevents over-discharge | ₱180.00 | ₱360.00 |
| **16A** | **Deep Cycle SLA / LiFePO4 Battery** | 12V 7.0Ah to 9.0Ah Sealed Battery | 2 | Provides 8.4 days of zero-sun autonomy per node | ₱550.00 | ₱1,100.00 |
| **17A** | **DC-DC Step-Down Buck Converter** | `LM2596` or `MP1584EN` (12V to 5V 3A) | 2 | Steps 12V down to stable 5.0V for ESP32 & sensors | ₱55.00 | ₱110.00 |
| **18A** | **Solar Cabling, Fuse & Mounting Hardware** | 18AWG wire, in-line fuse, clips, glands | 2 sets | Outdoor weather sealing and connections | ₱75.00 | ₱150.00 |
| **SUBTOTAL (Solar Option A - 2 Nodes)** | | | | | | **₱2,720.00** |
| **GRAND TOTAL (Core Electronics + 12V Solar Option A)** | | | | | | **₱6,017.00** |

---

#### Option B: Compact 5V / 18650 Lithium Solar Setup (Budget-Friendly / Lightweight Thesis Demonstration)
| Item # | Part Description | Manufacturer / Part Model | Qty | Function in Power System | Estimated Unit Price (PHP) | Estimated Subtotal (PHP) |
|:---:|---|---|:---:|---|:---:|:---:|
| **14B** | **Compact 5V/6V Solar Panel** | 6W to 10W Monocrystalline Panel (USB/wire) | 2 | 1 for Node 1, 1 for Node 2 | ₱300.00 | ₱600.00 |
| **15B** | **Dual 18650 Battery Shield V8** | TP4056 + Boost 5V 3A (Charge & Discharge UPS) | 2 | Power management & battery protection | ₱160.00 | ₱320.00 |
| **16B** | **18650 Li-ion Rechargeable Battery** | 3.7V 3000mAh Grade A Cells | 4 | 2 cells per node (6,000mAh = ~2.2 days autonomy) | ₱90.00 | ₱360.00 |
| **17B** | **Weatherproof Cable Glands & Micro-USB** | PG7 cable glands + short micro-USB cable | 2 sets | Waterproof enclosure entry | ₱60.00 | ₱120.00 |
| **SUBTOTAL (Solar Option B - 2 Nodes)** | | | | | | **₱1,400.00** |
| **GRAND TOTAL (Core Electronics + Compact Lithium Solar Option B)** | | | | | | **₱4,697.00** |

---

## 2. Power Consumption Audit & Energy Sizing

### A. Individual Field Node Load Analysis (Node 1 & Node 2)
* **ESP32 Dev Module:** ~45 mA (Wi-Fi and Bluetooth disabled, saving ~150 mA).
* **JSN-SR04T Ultrasonic Sensor:** ~30 mA during active ping (~1.5 mA averaged over 5% duty cycle).
* **EBYTE E32-433T20D LoRa Transceiver:** 14 mA in receive standby / 110 mA peak during 50ms transmission bursts (~15 mA continuous equivalent).
* **DHT22 Climate Sensor (Node 2):** ~1.5 mA active load (sampled every 2.5s).
* **Raindrop Sensor (LM393):** ~10 mA comparator circuit load.
* **Total Average Current at 5.0V DC:** **~ 75 mA to 80 mA continuous per node**.

### B. Energy Calculations & Days of Autonomy (Per Node)
* **Daily Current Requirement:**
  $$I_{\text{daily}} = 80\text{ mA} \times 24\text{ hours} = 1{,}920\text{ mAh/day} \approx 2.0\text{ Ah/day at } 5\text{V}$$
* **Daily Watt-Hour Requirement:**
  $$E_{\text{daily}} = 2.0\text{ Ah} \times 5.0\text{ V} = \mathbf{10.0\text{ Watt-hours per day (Wh/day)}}$$
* **Solar Panel Generation (10W Panel in Surigao del Norte):**
  * Under 4 Peak Sun Hours (PSH), a 10W panel produces approx. **40 to 50 Wh per day**.
  * Fully replenishes the entire 24-hour daily energy consumption in **less than 2 hours of direct sunlight**!
* **Option A Battery Storage (12V 7Ah SLA / LiFePO4):**
  * Stored energy: $12\text{V} \times 7\text{Ah} = 84\text{ Watt-hours}$.
  * **Days of Autonomy:**
    $$\text{Autonomy} = \frac{84\text{ Wh}}{10\text{ Wh/day}} = \mathbf{8.4\text{ Days (Over 1 week of zero sun during typhoons!)}}$$
* **Option B Battery Storage (2x 18650 3.7V 3000mAh):**
  * Stored energy: $3.7\text{V} \times 6\text{Ah} = 22.2\text{ Watt-hours}$.
  * **Days of Autonomy:**
    $$\text{Autonomy} = \frac{22.2\text{ Wh}}{10\text{ Wh/day}} = \mathbf{2.2\text{ Days}}$$

---

## 3. Technical Datasheet Specifications

### A. EBYTE E32-433T20D LoRa Transceiver Module
* **Silicon Core:** Semtech SX1278 transceiver chip coupled with an ultra-low-power industrial MCU.
* **Carrier Frequency:** 410 MHz to 441 MHz (Default: **433.0 MHz**, Channel 23).
* **RF Output Power:** 20 dBm (100 mW).
* **Communication Range:** **3,000 to 5,000 meters** (Line of Sight with 3 dBi antenna).
* **Interface Protocol:** Standard UART (Serial2) at 9600 bps, 8N1.
* **Operating Voltage:** 3.3 V to 5.2 V DC (5.0V recommended for maximum transmission power).
* **Current Consumption:** 
  * Receiving Mode: ~14 mA.
  * Transmitting Mode: ~110 mA peak.
  * Deep Sleep Mode: ~2.0 µA.
* **Modulation:** LoRa Spread Spectrum with Forward Error Correction (FEC).
* **Antenna Connector:** Standard SMA-K Female (50 Ω impedance).

### B. JSN-SR04T Waterproof Ultrasonic Sensor
* **Transducer Type:** Weatherproof sealed piezoelectric acoustic transducer with 2.5-meter shielded coaxial cable.
* **Environmental Rating:** **IP67 Waterproof** (resistant to rain, water splashes, high river humidity, and mud).
* **Operating Frequency:** 40 kHz.
* **Working Voltage:** 5.0 V DC (Current draw: ~30 mA during pulse).
* **Ranging Distance:** 20 cm to 450 cm (Resolution: ±0.5 cm).
* **Acoustic Dead-Zone:** **20 cm to 25 cm** (Firmware compensates with `SENSOR_MIN_DEAD_ZONE_CM = 20.0f`).
* **Trigger Pulse:** 10 µs TTL pulse on `TRIG_PIN` (GPIO 12).
* **Echo Signal:** Active HIGH pulse width proportional to round-trip time on `ECHO_PIN` (GPIO 14).

### C. ESP32-2432S028R ("Cheap Yellow Display" / CYD)
* **Processor:** ESP32-D0WD-V3 Dual-Core Xtensa 32-bit LX6 running at 240 MHz.
* **Display Panel:** 2.8-inch TFT LCD, 320×240 RGB resolution, 65K colors, driven by ILI9341 over high-speed hardware SPI.
* **Touch Controller:** Resistive touch overlay driven by XPT2046 over dedicated high-speed Software SPI.
* **Storage Slot:** Onboard TF (MicroSD) card socket connected via Hardware VSPI (CS = GPIO 5, FAT32 format).
* **Audio Transducer:** Onboard piezo speaker / buzzer driven via PWM on GPIO 26.
* **RGB LED:** Integrated SMD tri-color LED (Red: GPIO 4, Green: GPIO 16, Blue: GPIO 17 — Active LOW).
* **Power Supply:** 5.0 V DC via Micro-USB or USB-C (Current draw: ~180 mA – 260 mA).

### D. DHT22 (AM2302) Digital Climate Sensor
* **Temperature Range:** -40 °C to +80 °C (Accuracy: ±0.5 °C).
* **Relative Humidity Range:** 0% to 100% RH (Accuracy: ±2% to 5% RH).
* **Operating Voltage:** 3.3 V to 5.5 V DC (Powered from 3.3V rail).
* **Measurement Interval:** Minimum 2.0 seconds between consecutive reads.
* **Primary Role in Flood System:** Provides real-time ambient temperature to dynamically calculate the acoustic speed of sound:
  $$c = 331.3 + (0.606 \times T) \quad [\text{m/s}]$$

### E. Raindrop Sensor + LM393 Comparator Module
* **Sensing Plate:** Double-sided nickel-plated FR-04 PCB with interleaved conductive traces.
* **Comparator IC:** LM393 dual voltage comparator with onboard sensitivity adjustment potentiometer.
* **Operating Voltage:** 3.3 V to 5.0 V DC (Powered from 3.3V rail).
* **Output:** Digital Output (`DO`) active LOW when moisture bridges the traces (connected to GPIO 34).
* **Primary Role in Flood System:** Detects rainfall onset directly at the bridge to distinguish between local rain vs. upstream mountain flash flooding.

---

## 4. Sourcing & Procurement Advice (Shopee / Lazada Philippines)

* **LoRa Modules:** Search for `"EBYTE E32-433T20D"` or `"E32-433T20D 433MHz LoRa"`. Make sure to also purchase two `"433MHz SMA Male Antenna"` units so the modules have proper RF tuning.
* **Waterproof Ultrasonic:** Search for `"JSN-SR04T waterproof ultrasonic"`. Version 2.0 or 3.0 are both 100% compatible with the firmware.
* **MicroSD Card:** Ensure you purchase a standard 8GB, 16GB, or 32GB card from a reputable brand (SanDisk, Kingston). Format it to **FAT32** using Windows File Explorer or SD Card Formatter before inserting into the CYD.
* **Solar Panel & Battery:** Search for `"10W 18V monocrystalline solar panel"` and `"12V 7Ah SLA battery"` or `"12V 6Ah LiFePO4 battery"`. A basic `"10A 12V PWM solar charge controller"` is sufficient.
