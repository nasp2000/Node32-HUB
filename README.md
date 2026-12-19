# Node32-HUB

**Node32-HUB** is a modular, multi-protocol firmware framework for ESP32-S3 and ESP32-P4 microcontrollers. It turns a single board into a versatile industrial communication hub, data logger, automation controller, or IoT gateway. Thanks to compile-time feature flags, it can be tailored to fit absolutely any use case.

> **Visit the site:** [Node32-HUB](https://nasp2000.github.io/Node32-HUB/)

## Architecture

The firmware is organized around a **pack-based module system**, where each "pack" defines a specific device personality by enabling relevant features. Because these modules are independent, a single codebase can generate firmware for completely different use cases, allowing you to mix and match features in endless configurations. 

## Why Node32-HUB?

* **One codebase, many devices** — Build tailored firmware for each board without maintaining separate forks.
* **Optimized footprint** — Only compile the specific features and modules your hardware actually needs.
* **Production-ready & Fail-safe** — Built-in WDT, crash recovery, PSRAM management, and brownout detection.
* **Dual-network redundancy** — Wi-Fi and wired Ethernet side by side on the boards that carry both.
* **Web-based management** — Full configuration, live monitoring, file uploads, and event scheduling directly from any browser.

## Feature Modules

* **Serial:** RS232, RS232 charts, dual-RX line sniffing, parallel port (DB25).
* **Networking:** Wi-Fi, Ethernet (W5500), mDNS, NTP, FTP client, and a passive TCP sniffer for Modbus TCP, S7comm and Omron FINS.
* **Industrial:** Modbus RTU/TCP master and slave, Siemens S7comm, Omron FINS/TCP, CAN bus, proximity inputs, digital outputs, OEE tracking.
* **Storage:** SD card, LittleFS, PSRAM filesystem, USB pen.
* **Web UI:** dashboards, configuration, file manager, charts, scheduler, signed OTA updates.
* **Email:** SMTP reports with CSV/HTML; one day-CSV sink per source (USB → SD → LittleFS).
* **Audio:** I2S DAC, MP3/FLAC/AAC/OGG-Opus/WAV, UPnP, internet radio.
* **Camera:** DVP and MIPI CSI-2 — MJPEG stream, snapshots, AVI recording, timelapse, motion.
* **CNC:** GRBL and diode lasers over USB Host (ESP32-P4 hub port 0) or USB-OTG (ESP32-S3); toolpath preview, heatmap, USB/IP.
* **Sensors:** temperature, humidity, pressure, air quality, load cell, current/voltage, RTD, sound.
* **IR:** infrared climate control for air conditioners — learning, schedules, temperature control — and a weather station.
* **Display:** OLED, LCD, TFT touch status screens.

## Releases

Pre-built firmware lives in this repository, one release per build (`v1.122-cam-s3`,
`v1.122-rambox`, …). Each release holds the flashable build folder and a separate
`_third-party.zip` with the LGPL sources and relinkable objects.

| Pack | Board | What it does | Download |
|---|---|---|---|
| [**Cam-M**](https://nasp2000.github.io/Node32-HUB/packs/cam-m.html) | ESP32-S3 N16R8 | Camera companion: MJPEG stream, snapshots, AVI, motion. | [releases](https://github.com/nasp2000/Node32-HUB/releases?q=cam-s3) |
| [**Rambox32**](https://nasp2000.github.io/Node32-HUB/packs/rambox32.html) | ESP32-S3 N16R8 | Pigeon-racing timing terminal: Unikon and Bricon clocks over RS232, email alerts. | [releases](https://github.com/nasp2000/Node32-HUB/releases?q=rambox) |
| [**Harmonica Box**](https://nasp2000.github.io/Node32-HUB/packs/harmonica.html) | ESP32-S3 N16R8 | Internet radio and music streaming: I2S DAC, UPnP, alarm clock. | [releases](https://github.com/nasp2000/Node32-HUB/releases?q=radio) |
| [**GcodeSender**](https://nasp2000.github.io/Node32-HUB/packs/gcodesender.html) | ESP32-P4 | G-code sender: USB Host on hub port 0, toolpath preview, SD/PSRAM. | [releases](https://github.com/nasp2000/Node32-HUB/releases?q=p4cnc) |
| [**GcodeSender S3**](https://nasp2000.github.io/Node32-HUB/packs/gcodesender.html) | ESP32-S3 CAM | Same sender over USB-OTG; microSD on the CAM board. | [releases](https://github.com/nasp2000/Node32-HUB/releases?q=s3cnc) |
| [**Node32-OEE**](https://nasp2000.github.io/Node32-HUB/packs/node32-oee.html) | ESP32-S3 8DI8DO | Production counting and OEE: 8DI8DO, shifts, CSV, email. | [releases](https://github.com/nasp2000/Node32-HUB/releases?q=oee) |

Each build folder contains `firmware.bin` (OTA-signed), `bootloader.bin`, `partitions.bin`,
`flash_command.txt` and the licence notices; flash over USB (WebFlasher/esptool) or upload
`firmware.bin` at `http://<device-ip>/ota`. Sources for any release are the commit recorded in
its notes ([`RELEASES.md`](RELEASES.md)).

## License

This project is licensed under the **MIT License** — you may freely use, copy, modify, merge, publish, distribute, sublicense, and sell the software (source code and pre-compiled binaries) for any purpose, commercial or non-commercial, provided the copyright notice is retained. Complete pre-built binaries are published as releases in this repository (see the Releases section).

See [LICENSE](LICENSE) for the full terms, and [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES) for the open-source libraries this firmware links (LGPL-2.1/LGPL-3.0 compliance materials are generated by `scripts/package_third_party.py`).
