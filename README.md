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

* **Serial:** RS232, parallel port emulation, dual-RX line sniffing, and RS232 charts.
* **Networking:** Wi-Fi, wired Ethernet (W5500), mDNS, NTP, and FTP client (upload and download). A passive **TCP sniffer** taps the Ethernet frames and identifies Modbus TCP, S7comm and Omron FINS flows.
* **Industrial:** Modbus RTU/TCP (master and slave), **Siemens S7comm** (ISO-on-TCP, port 102: S7-1200/1500 data-block reads, the fallback for Modbus-TCP PLCs without MB_SERVER), **Omron FINS/TCP** (port 9600, DM word reads), CAN bus, proximity inputs, digital outputs and 8DI8DO relays, TDK-Lambda PSU monitoring (SCPI), IPG laser status, Amada structure lists, and OEE machine tracking with inactivity alerts.
* **Storage:** SD card, LittleFS, PSRAM-backed virtual filesystem, USB pen (TinyUSB MSC + FATFS), and FTP transfer.
* **Web UI:** Real-time dashboards, configuration portal, file manager, sensor charts, task scheduler, and OTA updates (Wi-Fi + Ethernet) with a signed image check.
* **Alerts & Notifications:** SMTP email with CSV/HTML reports; every source writes one day CSV through a shared sink (USB → SD → LittleFS).
* **Audio:** I2S DAC, MP3, FLAC, AAC, OGG/Opus and WAV playback, UPnP browsing, and internet radio streaming.
* **Camera:** DVP and MIPI CSI-2 camera support (MJPEG stream, snapshots, AVI recording, timelapse and motion detection).
* **CNC & Automation:** USB Host G-code sender for GRBL controllers and diode lasers — ESP32-P4 through hub port 0, or ESP32-S3 over USB-OTG — with toolpath preview, heatmap and USB/IP device sharing.
* **Sensors:** Temperature, humidity, pressure, air quality, load cells, current/voltage, RTD, and sound level monitoring.
* **Infrared (IR):** air-conditioner control for Haier and Beko units (own IR encoding, temperature hysteresis, minimum on/off times), raw IR command learning for any remote (up to 16 commands), schedules, and a weather-station page — the Node32-IR pack.
* **Display:** LCD / OLED / TFT touch data visualization and status screens.

## Releases

Pre-built firmware is published **in this repository**, one release per build: the tag names the
build (`v1.122-cam-s3`, `v1.122-rambox`, …) and every release carries the flashable build folder
plus a separate `_third-party.zip` with the LGPL sources and relinkable objects.

| Pack | Board | What it does | Download |
|---|---|---|---|
| [**Cam-M**](https://nasp2000.github.io/Node32-HUB/packs/cam-m.html) | ESP32-S3 N16R8 | Camera companion (MJPEG stream, snapshots, AVI/motion). | [releases](https://github.com/nasp2000/Node32-HUB/releases?q=cam-s3) |
| [**Rambox32**](https://nasp2000.github.io/Node32-HUB/packs/rambox32.html) | ESP32-S3 N16R8 | Pigeon-racing timing terminal (RS232: Unikon + Bricon, email alerts, OLED). | [releases](https://github.com/nasp2000/Node32-HUB/releases?q=rambox) |
| [**Harmonica Box**](https://nasp2000.github.io/Node32-HUB/packs/harmonica.html) | ESP32-S3 N16R8 | Internet radio and music streaming (I2S, UPnP, alarm clock). | [releases](https://github.com/nasp2000/Node32-HUB/releases?q=radio) |
| [**GcodeSender**](https://nasp2000.github.io/Node32-HUB/packs/gcodesender.html) | ESP32-P4 | G-code sender (USB Host on hub port 0, heatmap, web UI, SD/PSRAM). | [releases](https://github.com/nasp2000/Node32-HUB/releases?q=p4cnc) |
| [**GcodeSender S3**](https://nasp2000.github.io/Node32-HUB/packs/gcodesender.html) | ESP32-S3 CAM | The same sender over USB-OTG (two USB-C sockets; the OTG one is the host), microSD on the CAM board. | [releases](https://github.com/nasp2000/Node32-HUB/releases?q=s3cnc) |
| [**Node32-OEE**](https://nasp2000.github.io/Node32-HUB/packs/node32-oee.html) | ESP32-S3 8DI8DO | Production counting & OEE terminal (8DI8DO, shifts + CSV, A×P×Q, email). | [releases](https://github.com/nasp2000/Node32-HUB/releases?q=oee) |

Each build folder contains `firmware.bin` (OTA-signed), `bootloader.bin`, `partitions.bin`,
`flash_command.txt` and the licence notices; flash over USB (WebFlasher/esptool) or upload
`firmware.bin` at `http://<device-ip>/ota`. Sources for any release are the commit recorded in
its notes ([`RELEASES.md`](RELEASES.md)).

## License

This project is licensed under the **MIT License** — you may freely use, copy, modify, merge, publish, distribute, sublicense, and sell the software (source code and pre-compiled binaries) for any purpose, commercial or non-commercial, provided the copyright notice is retained. Complete pre-built binaries are published as releases in this repository (see the Releases section).

See [LICENSE](LICENSE) for the full terms, and [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES) for the open-source libraries this firmware links (LGPL-2.1/LGPL-3.0 compliance materials are generated by `scripts/package_third_party.py`).
