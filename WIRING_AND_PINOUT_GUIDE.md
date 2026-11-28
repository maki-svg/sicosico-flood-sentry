# Sico-sico River Flash Flood & Rainfall Early Warning System (BDRRMC Sentry)
## Complete Hardware Wiring, Pinout, and Installation Guide (v1.1-LoRa)

This document provides exact pin-by-pin electrical connections, sensor schematics, radio configurations, off-grid solar power wiring, and field mounting procedures for both stations of the **Sico-sico River Early Warning System**.

---

## 1. System Block Diagram

```
 ┌──────────────────────────────────────────────────────────┐
 │               BRIDGE SENSING STATION (NODE 1)            │
 │                                                          │
 │   [10W-18W Solar Panel + 12V 7Ah Battery + 5V Buck]      │
 │                     │                                    │
 │                     ▼ (Clean 5.0V DC Rail)               │
 │   [JSN-SR04T Waterproof Transducer] ──► GPIO 12 & 14     │
 │   [Raindrop Sensor + LM393 Module]  ──► GPIO 34          │
 │   [DHT22 Temperature & Humidity]    ──► GPIO 4 (10k pull)│
 │                                                          │
 │            ESP32 Microcontroller (WROOM-32)              │
 │                     │                                    │
 │                     ▼ UART (Serial2: GPIO 16/17)         │
 │      [EBYTE E32-433T20D LoRa Transceiver + Antenna]      │
 └─────────────────────┬────────────────────────────────────┘
                       │
                       ▼ 433 MHz LoRa Wireless Link (1–5+ km)
                       │ (No Wi-Fi, No Cellular, No SIM needed!)
                       │
 ┌─────────────────────▼────────────────────────────────────┐
 │         BARANGAY HALL COMMAND STATION (BASE)             │
 │                                                          │
 │      [EBYTE E32-433T20D LoRa Transceiver + Antenna]      │
 │                     │                                    │
 │                     ▼ UART (Serial2: GPIO 22/27)         │
 │                                                          │
 │      ESP32-2432S028R ("Cheap Yellow Display" / CYD)      │
 │       ├── 2.8" 320x240 Color TFT LCD (ILI9341 via SPI)   │
 │       ├── Zero-Conflict Touch Controller (XPT2046)       │
 │       ├── MicroSD Card Slot (VSPI CS 5, FAT32 Logger)    │
 │       ├── Audio Buzzer / Siren Engine (GPIO 26)          │
 │       └── RGB SMD LED (Red:4, Green:16, Blue:17)         │
 └──────────────────────────────────────────────────────────┘
```

---

## 2. Station 1: Bridge Sentry Transmitter (Node 1)

**Target Board:** ESP32 Dev Module (30-pin or 38-pin ESP-WROOM-32)

### Complete Pin Connection Table

| Component | Component Pin | ESP32 GPIO | Operating Voltage | Wiring / Electrical Notes |
|---|---|---|---|---|
| **JSN-SR04T Transducer** | VCC | **5V (VIN)** | 5.0V DC | Must be powered from 5V for full transducer range |
| | GND | **GND** | 0V | Common Ground |
| | TRIG | **GPIO 12** | 3.3V Logic | 10µs trigger pulse sent by ESP32 |
| | ECHO | **GPIO 14** | 3.3V Logic | Echo pulse width proportional to distance |
| **DHT22 (AM2302)** | Pin 1 (VCC) | **3.3V** | 3.3V DC | Power from ESP32 3.3V rail |
| | Pin 2 (DATA) | **GPIO 4** | 3.3V Logic | **Add 10kΩ pull-up resistor** between DATA and 3.3V |
| | Pin 3 (NC) | — | — | Leave disconnected |
| | Pin 4 (GND) | **GND** | 0V | Common Ground |
| **Raindrop Sensor (LM393)** | VCC | **3.3V** | 3.3V DC | Power from 3.3V rail |
| | GND | **GND** | 0V | Common Ground |
| | DO (Digital Out) | **GPIO 34** | 3.3V Logic | Active LOW (LOW = Rain Detected). GPIO 34 is input-only |
| | AO (Analog Out) | — | — | Not connected |
| **EBYTE E32-433T20D LoRa**| VCC | **5V (VIN)** | 3.3V–5.2V | Powered from 5V for maximum 100mW RF output power |
| | GND | **GND** | 0V | Common Ground |
| | TXD | **GPIO 16 (RX2)**| 3.3V Logic | Connects to ESP32 Hardware Serial2 Receive |
| | RXD | **GPIO 17 (TX2)**| 3.3V Logic | Connects to ESP32 Hardware Serial2 Transmit |
| | M0 | **GND** | 0V | **Tie to GND** for Normal Transparent Transmission Mode |
| | M1 | **GND** | 0V | **Tie to GND** for Normal Transparent Transmission Mode |
| | AUX | — | — | Leave floating |
| **Status LED** | Onboard Blue | **GPIO 2** | Internal | Flashes on each LoRa transmission |

---

## 3. Station 2: Barangay Hall Command Center (CYD Base)

**Target Board:** ESP32-2432S028R ("Cheap Yellow Display" / CYD)

Because the CYD board integrates the display, touch screen, SD card slot, audio buzzer, and RGB LED onto a single board, **only 4 wires** are needed to connect the LoRa module!

### Onboard Hardware Mapping & LoRa Connection Table

| Subsystem | Signal | CYD Pin / Header | Electrical Notes |
|---|---|---|---|
| **EBYTE E32-433T20D LoRa** | VCC | **5V (or VIN)** | Power from 5V rail |
| | GND | **GND** | Common ground |
| | TXD | **GPIO 22 (RX2)** | Connects to CYD Serial2 Receive (on CN1 / P3 header) |
| | RXD | **GPIO 27 (TX2)** | Connects to CYD Serial2 Transmit (on CN1 / P3 header) |
| | M0 | **GND** | Tie to GND for Transparent Mode |
| | M1 | **GND** | Tie to GND for Transparent Mode |
| **ILI9341 Color LCD** | MOSI, MISO, SCK, CS, DC, BL | Internal (GPIO 13, 12, 14, 15, 2, 21) | Driven via hardware SPI by `TFT_eSPI` |
| **XPT2046 Touchscreen** | CLK, MOSI, MISO, CS, IRQ | Internal (GPIO 25, 32, 39, 33, 36) | Driven via built-in high-speed Software SPI |
| **MicroSD Card Reader** | SD_CS | Internal (GPIO 5) | Hardware VSPI (SCK 18, MISO 19, MOSI 23) |
| **Audio Buzzer / Siren** | Sound OUT | Internal (GPIO 26) | Sweeping frequency emergency siren |
| **RGB SMD LED** | Red, Green, Blue | Internal (GPIO 4, 16, 17) | Active LOW (LOW = ON, HIGH = OFF) |

> [!IMPORTANT]
> **CYD Extended Header Location:**
> On the back of the CYD board, locate the 4-pin connector labeled **CN1** or the unpopulated header holes labeled **P3** / **Extended IO**. Pin markings typically expose `3.3V/5V`, `GND`, `IO22`, and `IO27`. Connect the LoRa module’s `TXD` to `IO22` and `RXD` to `IO27`.

---

## 4. Bridge Transducer Installation & Environmental Guidelines

### 1. JSN-SR04T Waterproof Transducer Mounting
* **Downward Vertical Alignment:** The sensor transducer must be mounted **pointing strictly 90° downward** toward the water surface. Any tilt angle greater than 15° will cause acoustic echoes to bounce away rather than reflect back.
* **Dead-Zone Clearance:** The JSN-SR04T has an acoustic ringing blind-zone of **20 cm**. Mount the transducer at least 25 cm above the absolute maximum bridge overflow level.
* **PVC Pipe Weather Shroud:** Enclose the transducer in a 2-inch PVC pipe fitting acting as a rain/wind shroud. Ensure the transducer face is flush with the open bottom of the shroud so sound waves are not impeded.
* **Cable Strain Relief:** The 2.5-meter black coaxial cable must be secured with UV-resistant nylon zip ties along the bridge steel or concrete beam.

### 2. Raindrop Sensor Exposure
* Mount the gold-plated rain sensor board on top of the weatherproof enclosure at a **15° to 30° tilt angle** facing the open sky.
* The tilt angle allows raindrops to slide off after the rain stops, preventing false "Rain Active" readings when the weather clears.

### 3. DHT22 Solar Radiation Shield
* Do not place the DHT22 in direct sunlight. Mount it under the bottom lip of the bridge beam or inside a ventilated white Stevenson screen louvre to ensure true ambient temperature measurement.

---

## 5. LoRa Antennas & Range Optimization for Sico-sico Terrain

1. **Antenna Type:** Use a **433 MHz tuned SMA Male Rubber Duck Antenna** (approx. 10 cm to 15 cm length) or an outdoor fiberglass whip antenna.
2. **Line of Sight & Ground Clearance:**
   * At the bridge: Mount the bridge enclosure as high on the bridge railing as possible (at least 2 meters above ground level).
   * At the Barangay Hall: Place the CYD Base Station near a window facing toward the river bridge, or run a short coaxial pigtail to an elevated external antenna on the barangay hall roof.
3. **Foliage Penetration:** The 433 MHz band chosen for the EBYTE E32 easily penetrates the coconut palms and tropical vegetation between the bridge and the community center.

---

## 6. Bridge Power Supply Architecture (Off-Grid Solar / Battery)

Because river bridges do not have wall power outlets, the Bridge Station is designed for 24/7 off-grid operation:

### Complete Solar Power Connection Table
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

| Source / Stage | From Terminal | To Terminal | Cable Spec | Function |
|---|---|---|---|---|
| **Stage 1: Solar Capture** | Solar Panel `(+)` / `(-)` | Controller `Solar IN (+)` / `(-)` | 18 AWG 2-core wire | Delivers 18V open-circuit solar power |
| **Stage 2: Battery Storage** | Controller `Battery (+)` / `(-)` | 12V 7Ah Battery `(+)` / `(-)` | 16 AWG red/black wire | Bidirectional charging & load protection |
| **Stage 3: Regulated Load** | Controller `Load OUT (+)` / `(-)` | Buck Converter `IN (+)` / `(-)` | 18 AWG wire | Feeds protected 12V DC into buck converter |
| **Stage 4: 5V Step-Down** | Buck Converter `OUT (+)` (5.0V) | ESP32 `VIN` & LoRa `VCC` | 20 AWG wire | Delivers clean, steady 5.0V DC to electronics |
| **Common Ground** | Buck Converter `OUT (-)` | ESP32 `GND` & Sensor `GND` | 20 AWG wire | System common ground reference |

---

### Alternative: 5V Power Bank (Ideal for Academic Defense & Prototyping)
* Connect a standard **10,000 mAh or 20,000 mAh 5V USB Phone Power Bank** directly to the ESP32’s micro-USB port.
* At an average draw of 80 mA:
  $$\text{Runtime} = \frac{10{,}000\text{ mAh}}{80\text{ mA}} \approx \mathbf{125\text{ Hours (Over 5 continuous days!)}}$$
* This allows full indoor defense demonstrations without transporting the solar panel and battery.
