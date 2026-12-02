# Mini Smart City Node

![ESP32](https://img.shields.io/badge/ESP32-Controller-E7352C?logo=espressif&logoColor=white)
![Arduino](https://img.shields.io/badge/Arduino-C%2B%2B-00979D?logo=arduino&logoColor=white)
![Wokwi](https://img.shields.io/badge/Wokwi-Simulation-7B61FF)
![ThingSpeak](https://img.shields.io/badge/ThingSpeak-IoT%20Monitoring-0076A8)

**An ESP32-based IoT node for automatic streetlighting and single-slot parking availability monitoring.**

Built for **ICT3129 Fundamentals of Internet of Things**, Manipal Institute of Technology.

**[Try the simulation on Wokwi →](https://wokwi.com/projects/479248906971871233)**
<img width="1600" height="930" alt="image" src="https://github.com/user-attachments/assets/62b6571a-d10b-4e08-bbfe-89ce4beb18e8" />


## The Problem

Manually operated streetlights can waste electricity during daylight, while drivers need a clear indication of available parking. A small roadside or campus parking area can benefit from a single node that handles both tasks.

## The Solution

Mini Smart City Node uses a photoresistor to control a simulated streetlight and an ultrasonic sensor to detect parking occupancy. LEDs and an LCD provide immediate feedback, while ThingSpeak supports remote monitoring.

- **Automatic lighting:** switches the white LED based on ambient light.
- **Parking status:** green for FREE, red for OCCUPIED, and both OFF for UNKNOWN.
- **Stable switching:** separate ON/OFF thresholds prevent flickering near boundaries.
- **Independent local control:** a FreeRTOS task handles cloud uploads without blocking sensor processing.

## System Architecture

```mermaid
flowchart TD
    A[Photoresistor: ambient light] --> C
    B[HC-SR04: distance] --> C
    subgraph Node[ESP32 DevKit v1]
        C[Sample sensors every 250 ms] --> D[Thresholds and hysteresis]
        D --> E[Update local outputs]
        D --> F[Latest telemetry snapshot]
        F --> G[Independent FreeRTOS cloud task]
    end
    E --> H[White streetlight LED]
    E --> I[Red and green parking LEDs]
    E --> J[LCD and Serial Monitor]
    G -->|Wi-Fi / HTTP every 20 s| K[ThingSpeak dashboard]
```

An **IoT Level 2** design: one ESP32 performs sensing, analysis, and actuation locally, with cloud storage and visualization through ThingSpeak. Disconnected Wi-Fi is retried every 15 seconds.

## Control Logic

| Input | Condition | Action |
| --- | --- | --- |
| Light ADC | ≥ 2500 | Streetlight ON |
| Light ADC | ≤ 2000 | Streetlight OFF |
| Distance | ≤ 50 cm | OCCUPIED; red LED ON |
| Distance | ≥ 60 cm | FREE; green LED ON |
| Distance | Timeout or outside 2–400.5 cm | UNKNOWN; both parking LEDs OFF |

Between thresholds, the previous state is retained. Initial classification uses 2250 ADC counts for lighting and 55 cm for parking. The parking midpoint also applies after an invalid reading.

Higher ADC values indicate darker conditions. The LCD's `A` value is a raw 12-bit reading (0–4095), not lux. Distance is calculated from echo duration with a 30 ms timeout.

## Hardware and Wiring

The simulation uses an **ESP32 DevKit v1**, photoresistor, **HC-SR04**, three LEDs with **220 Ω resistors**, and an **I²C LCD1602** at address `0x27`.

| ESP32 pin | Component |
| --- | --- |
| GPIO34 | Photoresistor AO |
| GPIO5 / GPIO18 | HC-SR04 TRIG / ECHO |
| GPIO25 | White streetlight LED |
| GPIO26 / GPIO27 | Green FREE / red OCCUPIED LEDs |
| GPIO21 / GPIO22 | LCD SDA / SCL |
| 3V3 | Photoresistor VCC |
| VIN | HC-SR04 and LCD VCC |
| GND | Common ground |

## Quick Start

1. Open the [Wokwi simulation](https://wokwi.com/projects/479248906971871233), or copy the repository's three project files into a new ESP32 Wokwi project.
2. Start the simulation and open the Serial Monitor at **115200 baud**.
3. Adjust the photoresistor illumination and ultrasonic distance to explore the scenarios below.

### Demo Scenarios

| Illumination | Distance | Expected streetlight | Expected parking |
| --- | --- | --- | --- |
| 1000 lux | 100 cm | OFF | FREE; green ON |
| 1000 lux | 25 cm | OFF | OCCUPIED; red ON |
| 10 lux | 25 cm | ON | OCCUPIED; red ON |
| 10 lux | 100 cm | ON | FREE; green ON |

### Cloud Monitoring

Local control works without a cloud key. To enable uploads, create a ThingSpeak channel with six fields, set `WRITE_API_KEY` in a private copy of `sketch.ino`, and keep `ENABLE_CLOUD = true`. The simulation connects to `Wokwi-GUEST` with an empty Wi-Fi password. Keep API keys out of public files.

| Field | Measurement |
| --- | --- |
| 1 | Light ADC count |
| 2 | Distance in cm; −1 if invalid |
| 3 | Streetlight: 0 OFF, 1 ON |
| 4 | Parking: −1 UNKNOWN, 0 FREE, 1 OCCUPIED |
| 5 | Distance validity: 0 invalid, 1 valid |
| 6 | Device uptime in seconds |

Uploads run approximately every **20 seconds**. A successful upload requires HTTP 200 and a positive ThingSpeak entry ID.

## Repository Guide

| File | Purpose |
| --- | --- |
| [`sketch.ino`](sketch.ino) | Sensor processing, LED/LCD control, and cloud task |
| [`diagram.json`](diagram.json) | Wokwi circuit components and connections |
| [`libraries.txt`](libraries.txt) | LiquidCrystal I2C dependency |

## Limitations and Future Work

The prototype monitors one simulated parking slot and infers occupancy from distance. Cloud communication uses unencrypted HTTP, and offline readings are not buffered. Future improvements include HTTPS, offline buffering, multiple parking slots, and a physical prototype with validated electrical connections.
