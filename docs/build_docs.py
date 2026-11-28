import docx
from docx.shared import Inches, Pt, RGBColor
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.enum.table import WD_TABLE_ALIGNMENT, WD_ALIGN_VERTICAL
from docx.oxml import OxmlElement
from docx.oxml.ns import qn

def set_cell_background(cell, fill_hex):
    tcPr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement('w:shd')
    shd.set(qn('w:val'), 'clear')
    shd.set(qn('w:color'), 'auto')
    shd.set(qn('w:fill'), fill_hex)
    tcPr.append(shd)

def create_document():
    doc = docx.Document()

    # Page Margins (1 inch all around)
    for section in doc.sections:
        section.top_margin = Inches(1)
        section.bottom_margin = Inches(1)
        section.left_margin = Inches(1)
        section.right_margin = Inches(1)

    # Base Styles
    style_normal = doc.styles['Normal']
    style_normal.font.name = 'Calibri'
    style_normal.font.size = Pt(11)
    style_normal.font.color.rgb = RGBColor(0x22, 0x22, 0x22)

    # --- TITLE SECTION ---
    p_title = doc.add_paragraph()
    p_title.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run_title = p_title.add_run("COMMUNITY RIVER FLASH FLOOD & RAINFALL EARLY WARNING SYSTEM\n(BDRRMC SENTRY)")
    run_title.font.name = 'Arial'
    run_title.font.size = Pt(20)
    run_title.font.bold = True
    run_title.font.color.rgb = RGBColor(0x00, 0x33, 0x66) # Deep Navy

    p_sub = doc.add_paragraph()
    p_sub.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run_sub = p_sub.add_run("An Autonomous, Solar-Powered, Long-Range LoRa Wireless Disaster Monitoring System\nTailored for Barangay Sico-sico, Municipality of Gigaquit, Surigao del Norte")
    run_sub.font.size = Pt(12)
    run_sub.font.italic = True
    run_sub.font.color.rgb = RGBColor(0x55, 0x55, 0x55)

    p_meta = doc.add_paragraph()
    p_meta.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run_meta = p_meta.add_run("Comprehensive Technical Project Documentation & Master Bill of Materials (BOM)\nVersion 1.1 (LoRa & Off-Grid Solar Edition) — November 2026")
    run_meta.font.size = Pt(10)
    run_meta.font.bold = True
    run_meta.font.color.rgb = RGBColor(0x00, 0x66, 0x99)

    doc.add_paragraph().paragraph_format.space_after = Pt(14)

    # --- SECTION 1: EXECUTIVE SUMMARY ---
    h1 = doc.add_heading("1. Executive Summary", level=1)
    h1.style.font.color.rgb = RGBColor(0x00, 0x33, 0x66)
    
    doc.add_paragraph(
        "The Sico-sico River Flash Flood & Rainfall Early Warning System (BDRRMC Sentry) is an off-grid, "
        "microprocessor-based disaster risk reduction terminal designed to protect the rural river community "
        "of Barangay Sico-sico, Gigaquit, Surigao del Norte. Located directly in the path of tropical Pacific "
        "cyclones and heavy northeast monsoons (Amihan), the area is highly vulnerable to rapid river surges and "
        "flash floods originating in highland mountain watersheds."
    )
    doc.add_paragraph(
        "The system features a self-contained, solar/battery-powered sensing station deployed at the river bridge/spillway "
        "that continuously measures water surface distance using an industrial JSN-SR04T waterproof ultrasonic transducer, "
        "detects rainfall onset via a digital raindrop plate, and compensates for acoustic speed-of-sound variations using "
        "a DHT22 temperature sensor. Telemetry is transmitted over 1 to 5+ kilometers via 433 MHz LoRa radio (EBYTE E32) "
        "to a centralized 2.8-inch color touchscreen command base station inside the Barangay Hall. "
        "The system functions 100% off-grid without requiring commercial cellular service, Wi-Fi routers, or the AC power grid."
    )

    # --- SECTION 2: GEOGRAPHIC PROFILE & PROBLEM STATEMENT ---
    h1 = doc.add_heading("2. Local Background & Geographical Justification", level=1)
    h1.style.font.color.rgb = RGBColor(0x00, 0x33, 0x66)

    doc.add_paragraph(
        "Barangay Sico-sico is an interior rural barangay in Gigaquit, Surigao del Norte, connected to the provincial "
        "network via the San Isidro–Sico-Sico road. It sits at the foot of rugged mountain ranges and natural watersheds. "
        "Key challenges addressed by this project include:"
    )

    bullet_points = [
        ("Mountain Flash Flood Surges: ", "Rains in the high mountains cause downstream river levels to rise violently within 15–30 minutes, catching lowland farmers and residents unprepared."),
        ("Spillway / Low-Bridge Road Cut-Offs: ", "The San Isidro–Sico-Sico access road has culverts and low-lying bridge infrastructure that overflow, cutting off habal-habal transportation, tricycles, and school children, and posing severe drowning hazards."),
        ("Cellular Antenna Blackouts: ", "During typhoons (such as Super Typhoon Odette), commercial cell towers lose power or backhaul connections, making SMS alerts completely non-functional."),
        ("Absence of Power Infrastructure on the Bridge: ", "River bridges in Sico-sico have no AC electrical outlets. The bridge telemetry unit must generate its own power via solar energy and maintain multi-day battery autonomy during storms.")
    ]

    for title, desc in bullet_points:
        bp = doc.add_paragraph(style='List Bullet')
        r_bold = bp.add_run(title)
        r_bold.bold = True
        bp.add_run(desc)

    # --- SECTION 3: SYSTEM ARCHITECTURE ---
    h1 = doc.add_heading("3. System Architecture & Working Principle", level=1)
    h1.style.font.color.rgb = RGBColor(0x00, 0x33, 0x66)

    doc.add_paragraph(
        "The system operates as a 3-device Wireless Sensor Network (WSN) linked via LoRa wireless telemetry:"
    )

    bp1 = doc.add_paragraph(style='List Bullet')
    bp1.add_run("Node 1 - Upstream Headwater Sentry Node: ").bold = True
    bp1.add_run("Mounted in the mountain headwaters upstream of Barangay Sico-sico. Autonomous solar-powered station equipped with ESP32, JSN-SR04T waterproof ultrasonic level sensor, raindrop plate, and EBYTE E32 433 MHz LoRa transceiver. Provides early surge detection up to 30-45 minutes before water reaches residential areas.")

    bp2 = doc.add_paragraph(style='List Bullet')
    bp2.add_run("Node 2 - Midstream Bridge Sentry Node: ").bold = True
    bp2.add_run("Mounted on the Sico-sico river bridge/spillway beam. Autonomous solar-powered station equipped with ESP32, JSN-SR04T waterproof ultrasonic sensor, DHT22 climate sensor (for acoustic speed-of-sound calibration), raindrop sensor, and EBYTE E32 433 MHz LoRa transceiver. Monitors river clearance and rate-of-rise (cm/min).")

    bp3 = doc.add_paragraph(style='List Bullet')
    bp3.add_run("Central Base Station (Barangay Hall CYD Gateway): ").bold = True
    bp3.add_run("Located on the desk of barangay officials. Houses the ESP32-2432S028R 2.8\" color touchscreen, emergency siren engine, RGB warning strobe, and MicroSD card logging flood events to CSV.")

    # --- SECTION 4: MASTER BILL OF MATERIALS (BOM) ---
    h1 = doc.add_heading("4. Master Bill of Materials (BOM) & Order Summary", level=1)
    h1.style.font.color.rgb = RGBColor(0x00, 0x33, 0x66)

    doc.add_paragraph("Table 4.1: Core Electronics Subsystem (Pricing via Shopee / Lazada Philippines):")

    table = doc.add_table(rows=1, cols=6)
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    table.autofit = False

    headers = ["Item #", "Component Description", "Model / Spec", "Qty", "Unit Price (PHP)", "Total (PHP)"]
    hdr_cells = table.rows[0].cells
    for i, title in enumerate(headers):
        hdr_cells[i].text = title
        set_cell_background(hdr_cells[i], "003366")
        hdr_cells[i].paragraphs[0].runs[0].font.bold = True
        hdr_cells[i].paragraphs[0].runs[0].font.color.rgb = RGBColor(0xFF, 0xFF, 0xFF)

    bom_data = [
        ("1", "ESP32 Cheap Yellow Display", "ESP32-2432S028R (2.8\" TFT + Touch)", "1", "480.00", "480.00"),
        ("2", "ESP32 Dev Module", "ESP-WROOM-32 (30/38 pin)", "2", "160.00", "320.00"),
        ("3", "LoRa UART Transceiver", "EBYTE E32-433T20D (100mW)", "3", "260.00", "780.00"),
        ("4", "433 MHz Rubber Antenna", "SMA Male (2.5 - 3.0 dBi)", "3", "45.00", "135.00"),
        ("5", "Waterproof Ultrasonic Sensor", "JSN-SR04T (v2.0/v3.0)", "2", "280.00", "560.00"),
        ("6", "Raindrop Sensor Module", "Rain plate + LM393 module", "2", "55.00", "110.00"),
        ("7", "Digital Climate Sensor", "DHT22 / AM2302", "1", "120.00", "120.00"),
        ("8", "Pull-Up Resistor", "10 kΩ, 1/4W Metal Film", "1", "2.00", "2.00"),
        ("9", "MicroSD Card (Class 10)", "SanDisk / Kingston 16GB", "1", "160.00", "160.00"),
        ("10", "Prototyping Breadboard", "400-Point Solderless", "2", "40.00", "80.00"),
        ("11", "Dupont Jumper Wires", "Male-Female, Male-Male", "2 pk", "55.00", "110.00"),
        ("12", "IP65 Weatherproof Enclosure", "ABS Box (158x90x60mm)", "2", "140.00", "280.00"),
        ("13", "5V USB Power Supply & Cable", "5V 2A Adapter + Cable", "1", "150.00", "150.00")
    ]

    for row_idx, item in enumerate(bom_data):
        row_cells = table.add_row().cells
        for col_idx, text in enumerate(item):
            row_cells[col_idx].text = text
            if row_idx % 2 == 1:
                set_cell_background(row_cells[col_idx], "F2F5F8")

    tot_row = table.add_row().cells
    tot_row[1].text = "SUBTOTAL (Core Electronics Subsystem)"
    tot_row[1].paragraphs[0].runs[0].font.bold = True
    tot_row[5].text = "₱3,297.00"
    tot_row[5].paragraphs[0].runs[0].font.bold = True
    set_cell_background(tot_row[1], "E0E8F0")
    set_cell_background(tot_row[5], "E0E8F0")

    doc.add_paragraph().paragraph_format.space_after = Pt(8)

    doc.add_paragraph("Table 4.2: Field Nodes Off-Grid Solar Power Subsystem - Option A: 12V Industrial SLA/LiFePO4 (For Both Node 1 & Node 2):")
    t_sol = doc.add_table(rows=1, cols=6)
    t_sol.alignment = WD_TABLE_ALIGNMENT.CENTER
    hdr_s = t_sol.rows[0].cells
    for i, title in enumerate(headers):
        hdr_s[i].text = title
        set_cell_background(hdr_s[i], "003366")
        hdr_s[i].paragraphs[0].runs[0].font.bold = True
        hdr_s[i].paragraphs[0].runs[0].font.color.rgb = RGBColor(0xFF, 0xFF, 0xFF)

    solar_bom = [
        ("14A", "Monocrystalline Solar Panel", "10W to 18W 18V Panel", "2", "500.00", "1,000.00"),
        ("15A", "Solar Charge Controller", "12V 10A PWM Controller (LCD)", "2", "180.00", "360.00"),
        ("16A", "Deep Cycle SLA/LiFePO4 Battery", "12V 7.0Ah - 9.0Ah Sealed Battery", "2", "550.00", "1,100.00"),
        ("17A", "DC-DC Step-Down Buck Converter", "LM2596 / MP1584EN 3A", "2", "55.00", "110.00"),
        ("18A", "Solar Cabling & Waterproof Glands", "18AWG wire, fuse, glands", "2 sets", "75.00", "150.00")
    ]
    for row_idx, item in enumerate(solar_bom):
        row_cells = t_sol.add_row().cells
        for col_idx, text in enumerate(item):
            row_cells[col_idx].text = text
            if row_idx % 2 == 1:
                set_cell_background(row_cells[col_idx], "F2F5F8")

    tot_s = t_sol.add_row().cells
    tot_s[1].text = "SUBTOTAL (Solar Subsystem - Option A for 2 Nodes)"
    tot_s[1].paragraphs[0].runs[0].font.bold = True
    tot_s[5].text = "₱2,720.00"
    tot_s[5].paragraphs[0].runs[0].font.bold = True
    set_cell_background(tot_s[1], "E0E8F0")
    set_cell_background(tot_s[5], "E0E8F0")

    doc.add_paragraph().paragraph_format.space_after = Pt(4)
    p_grand = doc.add_paragraph()
    p_grand.add_run("GRAND TOTAL (Core Electronics + 12V Solar Option A): ").bold = True
    p_grand.add_run("₱6,017.00").bold = True
    p_note = doc.add_paragraph()
    p_note.add_run("Note: Alternatively, Option B (Compact 5V Solar Panels + Dual 18650 Battery Shields @ ₱1,400.00 total for 2 nodes) provides 2.2 days autonomy at a reduced total project cost of ₱4,697.00.").italic = True

    # --- SECTION 5: HARDWARE PINOUTS ---
    h1 = doc.add_heading("5. Hardware Interfacing & Pinout Schematics", level=1)
    h1.style.font.color.rgb = RGBColor(0x00, 0x33, 0x66)

    doc.add_paragraph("Table 5.1: Bridge Sentry Station (Node 1) Pin Mapping")
    t_pin = doc.add_table(rows=1, cols=4)
    t_pin.alignment = WD_TABLE_ALIGNMENT.CENTER
    hdr = t_pin.rows[0].cells
    for i, h in enumerate(["Component", "Pin", "ESP32 GPIO", "Description / Voltage"]):
        hdr[i].text = h
        set_cell_background(hdr[i], "003366")
        hdr[i].paragraphs[0].runs[0].font.bold = True
        hdr[i].paragraphs[0].runs[0].font.color.rgb = RGBColor(0xFF, 0xFF, 0xFF)

    b_pins = [
        ("JSN-SR04T", "VCC, GND", "5V / GND", "5.0V DC Power Supply"),
        ("JSN-SR04T", "TRIG", "GPIO 12", "10µs TTL Trigger Pulse"),
        ("JSN-SR04T", "ECHO", "GPIO 14", "Echo Pulse Width Input"),
        ("DHT22", "VCC, GND", "3.3V / GND", "3.3V DC Power Supply"),
        ("DHT22", "DATA", "GPIO 4", "Single-Bus Data with 10kΩ pull-up"),
        ("Raindrop Sensor", "VCC, GND", "3.3V / GND", "3.3V DC Power Supply"),
        ("Raindrop Sensor", "DO", "GPIO 34", "Digital Input (LOW = Rain Present)"),
        ("EBYTE E32 LoRa", "VCC, GND", "5V / GND", "Power supply (up to 5.2V for 100mW)"),
        ("EBYTE E32 LoRa", "TXD", "GPIO 16 (RX2)", "Hardware Serial2 RX"),
        ("EBYTE E32 LoRa", "RXD", "GPIO 17 (TX2)", "Hardware Serial2 TX"),
        ("EBYTE E32 LoRa", "M0, M1", "GND", "Tied to GND for Transparent Mode")
    ]
    for row_idx, r in enumerate(b_pins):
        row_cells = t_pin.add_row().cells
        for col_idx, txt in enumerate(r):
            row_cells[col_idx].text = txt
            if row_idx % 2 == 1:
                set_cell_background(row_cells[col_idx], "F2F5F8")

    doc.add_paragraph().paragraph_format.space_after = Pt(12)

    doc.add_paragraph("Table 5.2: Barangay Hall Command Station (CYD Base) Pin Mapping")
    t_cyd = doc.add_table(rows=1, cols=4)
    t_cyd.alignment = WD_TABLE_ALIGNMENT.CENTER
    hdr = t_cyd.rows[0].cells
    for i, h in enumerate(["Subsystem", "Signal", "CYD Pin / Header", "Description"]):
        hdr[i].text = h
        set_cell_background(hdr[i], "003366")
        hdr[i].paragraphs[0].runs[0].font.bold = True
        hdr[i].paragraphs[0].runs[0].font.color.rgb = RGBColor(0xFF, 0xFF, 0xFF)

    cyd_pins = [
        ("EBYTE E32 LoRa", "VCC, GND", "5V / GND", "Power from CYD 5V rail"),
        ("EBYTE E32 LoRa", "TXD", "GPIO 22 (RX2)", "Connects to CYD Serial2 RX (on CN1/P3)"),
        ("EBYTE E32 LoRa", "RXD", "GPIO 27 (TX2)", "Connects to CYD Serial2 TX (on CN1/P3)"),
        ("EBYTE E32 LoRa", "M0, M1", "GND", "Tied to GND for Transparent Mode"),
        ("TFT Display (ILI9341)", "SPI Pins", "Internal (13,12,14,15,2,21)", "Hardware HSPI Bus"),
        ("Touch Screen (XPT2046)", "Touch Pins", "Internal (25,32,39,33,36)", "Dedicated Software SPI Driver"),
        ("MicroSD Reader", "SD_CS", "Internal (GPIO 5)", "Hardware VSPI Bus (FAT32)"),
        ("Emergency Siren", "Sound Out", "Internal (GPIO 26)", "PWM Alarm Siren Engine"),
        ("Tri-Color LED", "RGB Pins", "Internal (GPIO 4,16,17)", "Active LOW Status Strobe")
    ]
    for row_idx, r in enumerate(cyd_pins):
        row_cells = t_cyd.add_row().cells
        for col_idx, txt in enumerate(r):
            row_cells[col_idx].text = txt
            if row_idx % 2 == 1:
                set_cell_background(row_cells[col_idx], "F2F5F8")

    # --- SECTION 6: POWER SYSTEM DESIGN & SOLAR BUDGET ---
    h1 = doc.add_heading("6. Bridge Power System Design & Solar Energy Budget", level=1)
    h1.style.font.color.rgb = RGBColor(0x00, 0x33, 0x66)

    doc.add_paragraph(
        "Because rural bridges in Barangay Sico-sico have no electrical outlets, the bridge station is engineered "
        "as a completely off-grid, self-sustaining solar power unit."
    )

    doc.add_paragraph("Table 6.1: Electrical Power Consumption Audit (Bridge Station)")
    t_pwr = doc.add_table(rows=1, cols=4)
    t_pwr.alignment = WD_TABLE_ALIGNMENT.CENTER
    hdr_p = t_pwr.rows[0].cells
    for i, h in enumerate(["Component", "Voltage", "Current Draw", "Average Current Contribution"]):
        hdr_p[i].text = h
        set_cell_background(hdr_p[i], "003366")
        hdr_p[i].paragraphs[0].runs[0].font.bold = True
        hdr_p[i].paragraphs[0].runs[0].font.color.rgb = RGBColor(0xFF, 0xFF, 0xFF)

    pwr_data = [
        ("ESP32 Microcontroller", "5.0 V", "45 mA (Wi-Fi/BT modems OFF)", "45.0 mA"),
        ("JSN-SR04T Ultrasonic", "5.0 V", "30 mA active pulse (5% duty)", "1.5 mA"),
        ("EBYTE E32-433T20D LoRa", "5.0 V", "14 mA idle / 110 mA TX (50ms burst)", "15.0 mA"),
        ("DHT22 Climate Sensor", "3.3 V", "1.5 mA sampled every 2.5s", "0.3 mA"),
        ("Raindrop Sensor (LM393)", "3.3 V", "10 mA comparator load", "10.0 mA"),
        ("Status LED Indicator", "3.3 V", "5 mA flash on TX only", "0.1 mA")
    ]
    for row_idx, r in enumerate(pwr_data):
        row_cells = t_pwr.add_row().cells
        for col_idx, txt in enumerate(r):
            row_cells[col_idx].text = txt
            if row_idx % 2 == 1:
                set_cell_background(row_cells[col_idx], "F2F5F8")

    tot_p = t_pwr.add_row().cells
    tot_p[0].text = "TOTAL AVERAGE OPERATING LOAD"
    tot_p[0].paragraphs[0].runs[0].font.bold = True
    tot_p[1].text = "5.0 V DC"
    tot_p[3].text = "~ 72 mA to 80 mA (Continuous)"
    tot_p[3].paragraphs[0].runs[0].font.bold = True
    set_cell_background(tot_p[0], "E0E8F0")
    set_cell_background(tot_p[3], "E0E8F0")

    doc.add_paragraph().paragraph_format.space_after = Pt(8)

    doc.add_paragraph(
        "Energy Calculations & Days of Autonomy:\n"
        "1. Daily Consumption: 80 mA × 24 hours = 1,920 mAh/day (~2.0 Ah/day at 5V). Total daily energy = 10.0 Watt-hours/day.\n"
        "2. Solar Panel Sizing: With 3.5 Peak Sun Hours (PSH) in Surigao del Norte and 85% converter efficiency, required power is ~3.4 Watts. A 10W–18W Monocrystalline Panel was selected, generating 40–50 Wh/day, fully replenishing the battery in under 2 hours of sunlight.\n"
        "3. Battery Storage & Autonomy: A 12V 7.0Ah battery stores 84 Watt-hours. Autonomy = 84 Wh / 10 Wh/day = 8.4 DAYS of continuous operation with zero sunlight!"
    )

    # --- SECTION 7: SCIENTIFIC FORMULAS ---
    h1 = doc.add_heading("7. Mathematical Formulations & Acoustic Compensation", level=1)
    h1.style.font.color.rgb = RGBColor(0x00, 0x33, 0x66)

    doc.add_paragraph(
        "A. Speed-of-Sound Temperature Compensation:\n"
        "Acoustic velocity in air depends on temperature. The firmware calculates velocity:\n"
        "c = 331.3 + (0.606 × Temperature_C) [m/s]\n"
        "Distance (cm) = (Echo Duration [µs] × c_cm/µs) / 2"
    )
    doc.add_paragraph(
        "B. True River Water Depth:\n"
        "River Depth (cm) = Bridge Height to Bed (cm) - Measured Distance to Water (cm)"
    )
    doc.add_paragraph(
        "C. Rate of Rise Velocity (Surge Index):\n"
        "Rise Velocity (cm/min) = (Current Depth - Previous Depth) / Elapsed Minutes\n"
        "A rise rate ≥ +5.0 cm/min triggers an immediate Flash Surge Risk alert and accelerates LoRa transmission to every 5s."
    )

    # --- SECTION 8: DISASTER ALERT LEVELS ---
    h1 = doc.add_heading("8. Disaster Risk Classification (BDRRMC Alert Levels)", level=1)
    h1.style.font.color.rgb = RGBColor(0x00, 0x33, 0x66)

    t_dis = doc.add_table(rows=1, cols=5)
    t_dis.alignment = WD_TABLE_ALIGNMENT.CENTER
    hdr = t_dis.rows[0].cells
    for i, h in enumerate(["Alert Stage", "Water Depth", "Screen Visual", "Audio Siren", "BDRRMC Community Protocol"]):
        hdr[i].text = h
        set_cell_background(hdr[i], "003366")
        hdr[i].paragraphs[0].runs[0].font.bold = True
        hdr[i].paragraphs[0].runs[0].font.color.rgb = RGBColor(0xFF, 0xFF, 0xFF)

    dis_data = [
        ("Stage 0: Normal", "< 120 cm", "Green Gauge", "Silent", "Normal river flow. All vehicles and pedestrians may cross."),
        ("Stage 1: Caution", "120 - 250 cm", "Yellow Gauge", "Beep every 8s", "River rising. Issue advisory; move riverside livestock to high ground."),
        ("Stage 2: Warning", "250 - 330 cm", "Orange Gauge", "Pulsing tone", "Spillway threat. Barricade bridge to motorcycles, tricycles, and students."),
        ("Stage 3: Critical", "≥ 330 cm", "Flashing Red", "Continuous Siren", "Flash flood overflow. Sound barangay siren; mandatory household evacuation!")
    ]
    for row_idx, r in enumerate(dis_data):
        row_cells = t_dis.add_row().cells
        for col_idx, txt in enumerate(r):
            row_cells[col_idx].text = txt
            if row_idx % 2 == 1:
                set_cell_background(row_cells[col_idx], "F2F5F8")

    # --- SECTION 9: SOFTWARE ARCHITECTURE & LORA PACKET ---
    h1 = doc.add_heading("9. Software & LoRa Binary Telemetry Packet", level=1)
    h1.style.font.color.rgb = RGBColor(0x00, 0x33, 0x66)

    doc.add_paragraph(
        "To maximize LoRa airtime efficiency and range, telemetry is broadcast as a packed 28-byte binary struct:\n"
        "• Magic Header: 0xAA | Station ID: 1\n"
        "• Packet Sequence: 32-bit incrementing counter\n"
        "• Water Distance: 32-bit IEEE float (cm)\n"
        "• River Depth: 32-bit float (cm)\n"
        "• Water Level %: 32-bit float (0-100%)\n"
        "• Rise Rate: 32-bit float (cm/min)\n"
        "• Temperature & Humidity: 32-bit floats\n"
        "• Rain State: 8-bit boolean\n"
        "• Alert Level: 8-bit integer (0, 1, 2, 3)\n"
        "• Checksum: 8-bit XOR CRC | Footer: 0x55"
    )

    # --- SECTION 10: USER MANUAL & DEFENSE PROTOCOL ---
    h1 = doc.add_heading("10. Touchscreen Operation & Oral Defense Protocol", level=1)
    h1.style.font.color.rgb = RGBColor(0x00, 0x33, 0x66)

    doc.add_paragraph(
        "Touch Controls on CYD Base Station:\n"
        "1. MUTE SIREN: Silences active alarms for 15 minutes. Automatically un-mutes if danger stage escalates.\n"
        "2. CALIBRATE BRIDGE: Opens an on-screen number pad to adjust physical bridge height in centimeters without recompiling.\n"
        "3. SET CLOCK: 5-step wizard to set the software RTC time with non-volatile EEPROM storage.\n"
        "4. VIEW LOGS: Displays recent disaster escalation events from /evacuation_alerts.csv."
    )

    doc.add_paragraph(
        "Oral Defense Pitcher Demonstration:\n"
        "1. Mount the Bridge Station over an empty tall bucket (simulating dry riverbed).\n"
        "2. Power both stations; CYD screen shows 'Stage 0: Normal (Green)'.\n"
        "3. Slowly pour water from a pitcher into the bucket:\n"
        "   - Past 30% -> Screen turns Yellow (Stage 1 Caution) with double beeps.\n"
        "   - Past 65% -> Screen turns Orange (Stage 2 Warning) with fast warning pulses.\n"
        "   - Nearing the top -> Screen flashes Red (Stage 3 Critical), buzzer screams like a police siren, and red LED strobes!\n"
        "4. Tap 'MUTE SIREN' on the touch screen to demonstrate operator acknowledgment.\n"
        "5. Spritz water on the rain sensor to demonstrate immediate 'RAIN AT BRIDGE: YES' detection.\n"
        "6. Insert MicroSD card into laptop to present timestamped Excel disaster logs."
    )

    output_path = r"c:\Users\Mark Anthony Alegre\Desktop\PROJECTS\Microprocessor Project\docs\Sico-Sico_River_Flood_Early_Warning_System_Full_Documentation.docx"
    doc.save(output_path)
    print("SUCCESS: Document updated at", output_path)

if __name__ == "__main__":
    create_document()
