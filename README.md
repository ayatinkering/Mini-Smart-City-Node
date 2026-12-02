# Mini-Smart-City-Node

An ESP32-based Wokwi simulation combining automatic streetlighting with single-slot parking availability monitoring. A photoresistor controls a white streetlight LED; an HC-SR04 ultrasonic sensor drives red/green parking indicators. An I²C LCD and Serial Monitor show local status, with optional periodic telemetry to ThingSpeak.

- **Simulation:** [Open the Wokwi project](https://wokwi.com/projects/479248906971871233)
- **Report:** [Mini Smart City Node (PDF)](docs/Mini_Smart_City_Node_Report%20%281%29.pdf)
- **Author:** Ayati Rauthan, Manipal Institute of Technology, Manipal
- **Course:** ICT3129 — Fundamentals of Internet of Things, Assignment 2

## Repository contents

| File | Purpose |
| --- | --- |
| `sketch.ino` | Arduino C++ firmware retrieved from Wokwi; write key replaced with a placeholder |
| `diagram.json` | Wokwi components and wiring, retrieved unchanged |
| `libraries.txt` | Wokwi library dependencies, retrieved unchanged |
| `docs/Mini_Smart_City_Node_Report (1).pdf` | Original uploaded report, unchanged |

The description below is based on the report and cross-checked against the retrieved source. The report still contains placeholders for circuit/scenario/cloud screenshots and its project URL. The working project link is provided above; those placeholders are not evidence of completed tests.

## Architecture and behavior

The report classifies this as **IoT Level 2**: one ESP32 handles sensing, local analysis and actuation, while ThingSpeak supplies cloud storage and visualization. The three layers are perception (sensors/outputs), network (Wi-Fi/IP/TCP), and application (HTTP uploads and dashboard).

Local readings update approximately every 250 ms. A separate FreeRTOS task uploads the latest snapshot approximately every 20 seconds when configured and connected, retrying disconnected Wi-Fi every 15 seconds. Local control continues independently of uploads; offline samples are not buffered.

| Input | Condition | Output |
| --- | --- | --- |
| Light ADC | ≥ 2500 | Streetlight ON |
| Light ADC | ≤ 2000 | Streetlight OFF |
| Light ADC | Between thresholds | Retain previous state |
| Distance | ≤ 50 cm | OCCUPIED; red LED ON |
| Distance | ≥ 60 cm | FREE; green LED ON |
| Distance | Between thresholds | Retain previous state |
| Distance | Timeout or outside 2–400.5 cm | UNKNOWN; both parking LEDs OFF |

Hysteresis limits switching near boundaries. The first light reading uses 2250 ADC counts; the first valid distance reading (including after UNKNOWN) uses 55 cm. Higher ADC readings indicate darker conditions. LCD label `A` is the raw 12-bit ADC value (0–4095), **not lux**. Distance is estimated as echo duration in microseconds divided by 58, with a 30 ms echo timeout.

## Components and wiring

ESP32 DevKit v1, photoresistor module, HC-SR04, white/green/red LEDs, three 220 Ω resistors, and an LCD1602 with I²C address `0x27`.

| ESP32 pin | Connection |
| --- | --- |
| GPIO34 | Photoresistor AO (DO unused) |
| GPIO5 / GPIO18 | HC-SR04 TRIG / ECHO |
| GPIO25 | White streetlight LED through 220 Ω |
| GPIO26 / GPIO27 | Green FREE / red OCCUPIED LEDs through 220 Ω |
| GPIO21 / GPIO22 | LCD SDA / SCL |
| 3V3 | Photoresistor VCC |
| VIN | HC-SR04 and LCD VCC |
| GND | Common module grounds and LED cathodes |

These connections describe the simulation; a physical build needs separate electrical validation.

## Run the simulation

1. Open the linked Wokwi project to inspect the original, or create your own ESP32 Wokwi project and copy in `sketch.ino`, `diagram.json`, and `libraries.txt` from this repository.
2. Start the simulation. The repository sketch uses `PASTE_YOUR_WRITE_API_KEY`, so it runs in local mode without cloud credentials. The original linked project may have a different cloud configuration.
3. Adjust the photoresistor illumination and ultrasonic distance. Observe the LEDs, LCD, and Serial Monitor at 115200 baud.
4. Try the report's scenarios below. These are expected outcomes from the documented logic, not newly executed test results.

| Illumination | Distance | Streetlight | Parking |
| --- | --- | --- | --- |
| 1000 lux | 100 cm | OFF | FREE; green ON |
| 1000 lux | 25 cm | OFF | OCCUPIED; red ON |
| 10 lux | 25 cm | ON | OCCUPIED; red ON |
| 10 lux | 100 cm | ON | FREE; green ON |

Also inspect behavior near the hysteresis boundaries and with invalid distance readings.

## Optional ThingSpeak monitoring

Create a ThingSpeak channel with six fields. In a private working copy only, replace `PASTE_YOUR_WRITE_API_KEY` with your channel's write key and leave `ENABLE_CLOUD = true`. Never commit or publish that configured copy. Set `ENABLE_CLOUD = false` to explicitly disable uploads. The simulation uses `Wokwi-GUEST` with an empty Wi-Fi password.

| Field | Value |
| --- | --- |
| 1 | Light ADC count |
| 2 | Distance in cm; −1 if invalid |
| 3 | Streetlight: 0 OFF, 1 ON |
| 4 | Parking: −1 UNKNOWN, 0 FREE, 1 OCCUPIED |
| 5 | Distance validity: 0 invalid, 1 valid |
| 6 | Device uptime in seconds |

The firmware posts to `http://api.thingspeak.com/update`. It treats HTTP 200 with a positive entry ID as success. `WiFi=UP` alone confirms connectivity, not successful storage.

**Credential handling:** The retrieved public Wokwi source contained a write key. It was removed from this repository copy before committing. The owner should rotate that exposed key and remove it from public Wokwi copies. The supplied PDF contains no matching key in its extracted text. HTTP transport remains unencrypted, including the write key; use validated HTTPS before handling real deployment credentials.

## Scope and limitations

This is a simulated, single-slot prototype. Distance indicates occupancy but does not identify vehicles; the streetlight is represented by an LED. Cloud updates are periodic and there is no offline history buffer. The report proposes multiple slots, HTTPS, offline buffering, and a validated physical prototype as future work.

The imported files have been checked structurally and reviewed against the report. No new firmware compilation, interactive simulation run, or live ThingSpeak upload was performed as part of this repository import.
