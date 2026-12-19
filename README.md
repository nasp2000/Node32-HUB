# Node32-HUB

![Node32-HUB — firmware packs for ESP32-S3 and ESP32-P4](site/assets/og.png)

**One firmware family for ESP32-S3 and ESP32-P4 boards.** A pack is one `pack_*.h`: it picks the modules the device needs and the build leaves everything else out.

**Latest:** v1.122 · MIT first-party, LGPL compliance bundle with every release · no cloud

> **Site:** [nasp2000.github.io/Node32-HUB](https://nasp2000.github.io/Node32-HUB/) — [Compare the packs](https://nasp2000.github.io/Node32-HUB/compare.html) · [Pinout](https://nasp2000.github.io/Node32-HUB/pinout.html) · [Releases](https://nasp2000.github.io/Node32-HUB/releases.html)

## Quick start

1. **Pick a pack** — [compare the packs](https://nasp2000.github.io/Node32-HUB/compare.html) or look at the table under [Releases](#releases).
2. **Flash** — the build folder has `firmware.bin`, `bootloader.bin`, `partitions.bin` and `flash_command.txt`; flash over USB with the [WebFlasher](https://github.com/nasp2000/webflasher_Node32-HUB) or `esptool`, or upload it at `http://<device-ip>/ota`. Guide: [how to flash](https://nasp2000.github.io/Node32-HUB/install.html).
3. **Wire it** — [PINOUT.html](PINOUT.html) has every board, pack and pin; each pack's reference lists its own bill of materials and wiring.

## Architecture

```
chatgpt/src/       modules (serial, network, sensors, audio, camera, PLC…)
chatgpt/packs/     one pack_*.h per device personality
tests/             native doctest and jsdom suites
site/              the GitHub Pages site (generated from PINOUT.html and the releases)
```

A module is behind an `ENABLE_*` flag: disabled at compile time means no code and no RAM. A pack defines the flags, name and branding; the same tree builds an RS232 terminal, a camera, a radio or a CNC sender. Details: [ARCHITECTURE.md](ARCHITECTURE.md), and [CONTRIBUTING.md](CONTRIBUTING.md) for adding a pack or a module.

## Why Node32-HUB?

* **One tree, every pack** — no forks: every board builds from the same source.
* **Compile-time modules** — `ENABLE_X 0` removes the module; heap goes to what the pack uses.
* **Signed OTA** — the image is checked against a built-in RSA-2048 key before it boots.
* **One web UI, Wi-Fi or Ethernet** — the same pages on both interfaces.

## Feature Modules

* **Serial:** RS232, RS232 charts, dual-RX line sniffing, parallel port (DB25) — [Rambox32](https://nasp2000.github.io/Node32-HUB/packs/rambox32.html).
* **Networking:** Wi-Fi, Ethernet (W5500), mDNS, NTP, FTP client, and a passive TCP sniffer for Modbus TCP, S7comm and Omron FINS.
* **Industrial:** Modbus RTU/TCP master and slave, Siemens S7comm, Omron FINS/TCP, CAN bus, proximity inputs, digital outputs, OEE tracking — [Node32-OEE](https://nasp2000.github.io/Node32-HUB/packs/node32-oee.html).
* **Storage:** SD card, LittleFS, PSRAM filesystem, USB pen.
* **Web UI:** dashboards, configuration, file manager, charts, scheduler, signed OTA updates — [shared pages](https://nasp2000.github.io/Node32-HUB/common/reference.html).
* **Email:** SMTP reports with CSV/HTML; one day-CSV sink per source (USB → SD → LittleFS).
* **Audio:** I2S DAC, MP3/FLAC/AAC/OGG-Opus/WAV, UPnP, internet radio — [Harmonica Box](https://nasp2000.github.io/Node32-HUB/packs/harmonica.html).
* **Camera:** DVP and MIPI CSI-2 — MJPEG stream, snapshots, AVI recording, timelapse, motion — [Cam-M](https://nasp2000.github.io/Node32-HUB/packs/cam-m.html).
* **CNC:** GRBL and diode lasers over USB Host (ESP32-P4 hub port 0) or USB-OTG (ESP32-S3); toolpath preview, heatmap, USB/IP — [GcodeSender](https://nasp2000.github.io/Node32-HUB/packs/gcodesender.html).
* **Sensors:** temperature, humidity, pressure, air quality, load cell, current/voltage, RTD, sound — [pinout](https://nasp2000.github.io/Node32-HUB/pinout.html).
* **IR:** infrared control — command learning, schedules, temperature control — and a weather station.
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

The code also carries packs that are not published yet (for example `P4_MODBUS`). Each build
folder contains the signed `firmware.bin`, `bootloader.bin`, `partitions.bin`,
`flash_command.txt` and the licence notices; the sources for a release are the commit recorded
in its notes ([`RELEASES.md`](RELEASES.md)). Flash with the WebFlasher over USB, or upload
`firmware.bin` at `http://<device-ip>/ota`.

## License

MIT for the first-party code: use, copy, modify and sell, keeping the copyright notice. The
firmware links LGPL libraries; their sources, relinkable objects and licence texts travel in
each release's `_third-party.zip`. See [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES).
