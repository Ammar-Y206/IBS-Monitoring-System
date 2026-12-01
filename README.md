
# Xcelero Care

<p align="center">
  <strong>ESP32 wearable prototype for heart-rate and skin-temperature monitoring</strong>
</p>

<p align="center">
  <img alt="Compile firmware" src="https://github.com/Ammar-Y206/IBS-Monitoring-System/actions/workflows/compile.yml/badge.svg" />
  <img alt="Language: C++" src="https://img.shields.io/badge/Language-C%2B%2B-00599C?style=flat&logo=cplusplus&logoColor=white" />
  <img alt="Platform: ESP32" src="https://img.shields.io/badge/Platform-ESP32-E7352C?style=flat&logo=espressif&logoColor=white" />
  <img alt="Framework: Arduino" src="https://img.shields.io/badge/Framework-Arduino-00979D?style=flat&logo=arduino&logoColor=white" />
  <img alt="Domain: IoT" src="https://img.shields.io/badge/Domain-IoT-1E88E5?style=flat" />
  <img alt="Cloud: ThingSpeak" src="https://img.shields.io/badge/Cloud-ThingSpeak-2E7D32?style=flat" />
  <img alt="Alerts: WhatsApp" src="https://img.shields.io/badge/Alerts-WhatsApp%20(CallMeBot)-25D366?style=flat&logo=whatsapp&logoColor=white" />
</p>

Xcelero Care is an educational IoT wearable prototype written in C++ that measures heart rate using a MAX30102 sensor and skin temperature using a DS18B20. Readings are streamed to ThingSpeak, and the device triggers WhatsApp notifications through CallMeBot when configured thresholds are reached.

Originally developed as a stress-monitoring concept related to IBS flare-ups.

> **Disclaimer:** This is an educational prototype, not a medical device. It is not intended to diagnose, treat, or monitor any medical condition.

## Tech Stack

- **Microcontroller:** ESP32 (DevKit / NodeMCU-32S)
- **Language & Framework:** C++ / Arduino Framework
- **Sensors & Protocols:** MAX30102 (I²C), DS18B20 (1-Wire)
- **IoT Cloud & Logging:** ThingSpeak
- **Notifications:** WhatsApp via CallMeBot REST API
- **CI/CD:** GitHub Actions (automated firmware compilation)

## Features

- Heart-rate readings from the MAX30102
- Skin-temperature readings from the DS18B20
- Resting heart-rate baseline learned from the first 60 valid beats
- ThingSpeak cloud logging
- WhatsApp notifications through CallMeBot
- Alert cooldown to reduce repeated notifications

## Hardware

| Component | Purpose |
| --- | --- |
| ESP32 DevKit / NodeMCU-32S | Main controller |
| MAX30102 | Heart-rate sensing |
| DS18B20 waterproof temperature probe | Skin-temperature measurement |
| 4.7 kΩ resistor | DS18B20 data-line pull-up |
| Breadboard and jumper wires | Prototyping |
| LiPo battery (optional) | Portable power |

## Wiring

| Sensor | Pin | ESP32 |
| --- | --- | --- |
| MAX30102 | VIN | 3V3 |
| MAX30102 | GND | GND |
| MAX30102 | SDA | GPIO 21 |
| MAX30102 | SCL | GPIO 22 |
| DS18B20 | VCC (red) | 3V3 |
| DS18B20 | GND (black) | GND |
| DS18B20 | DATA (yellow) | GPIO 17 |
| DS18B20 DATA | Pull-up resistor | 4.7 kΩ to 3V3 |

## Alert logic

- **Heart rate:** alert when the averaged BPM is at least **23 BPM above the learned baseline**.
- **Baseline:** the firmware uses the first **60 valid beats** to estimate resting heart rate.
- **Temperature:** alert when the configured sensor temperature reaches **37.5 °C** by default.
- **Cooldown:** alerts are limited to one every **5 minutes**.

These thresholds are configurable in the firmware. Skin-temperature readings vary by sensor placement and environment, so calibrate the temperature offset and threshold for your setup.

## Getting started

### 1. Install Arduino IDE and libraries

Install the ESP32 board support package from Espressif's Boards Manager, then install:

- SparkFun MAX3010x Pulse and Proximity Sensor Library
- OneWire
- DallasTemperature
- ThingSpeak
- UrlEncode

### 2. Configure cloud services

- Create a ThingSpeak channel with **Field 1: Temperature** and **Field 2: Average BPM**. Copy the Channel ID and Write API Key.
- Follow [CallMeBot's WhatsApp setup guide](https://www.callmebot.com/blog/free-api-whatsapp-messages/) to obtain a personal API key.

### 3. Add credentials

Copy `firmware/xcelero_care/secrets.example.h` to `firmware/xcelero_care/secrets.h`, then fill in your Wi-Fi, ThingSpeak, and CallMeBot credentials.

**Do not commit `secrets.h` or real credentials.**

### 4. Upload firmware

Open `firmware/xcelero_care/xcelero_care.ino` in Arduino IDE, select your ESP32 board and port, upload, then open Serial Monitor at **115200 baud**. Keep your finger steady on the MAX30102 while the baseline is being collected (about one minute).

## Temperature calibration

A skin-contact sensor typically reads differently from core body temperature. Compare the sensor against a reference thermometer in your intended placement, then adjust `TEMP_OFFSET_C` and `TEMP_ALERT_C` in the sketch. The defaults are not calibrated for your device or placement.

## Repository structure

```text
.
├── firmware/
│   └── xcelero_care/
│       ├── xcelero_care.ino
│       └── secrets.example.h
└── .github/
    └── workflows/
        └── compile.yml

```

## Limitations

* Finger-based PPG readings are sensitive to movement and sensor pressure.
* The current firmware does not calculate SpO₂.
* Skin temperature is not core body temperature and requires calibration.
* WhatsApp delivery depends on a third-party CallMeBot service.

## Demo

* **Video Demonstration:** [Watch on YouTube](https://youtu.be/VnljZ26TkT4?si=D5mID2lvdnEeYX9B)

## Team

Developed by **Ammar Yasser, Macarius Emad, and Yamen Samer** — STEM Egypt (6th of October), 2023–2024.

## License

MIT License. See [LICENSE](https://www.google.com/search?q=LICENSE).
