# `/protocols` — Protocol modules (Node32-TCP)

## 1. Objective
Pick **one** active module at a time on Node32-TCP: **Modbus TCP**, **S7 /
Siemens**, **Omron / FINS** or the **Ethernet Network Sniffer**. Activating
one module deactivates the others: saved PLC devices stay in
`/config/modbus.json` but do not poll, and an active PLC protocol stops the
sniffer (freeing its PSRAM pools and worker stack); an active sniffer stops
PLC polling and its CSV sink flush. Home shows the **Protocols** button
followed by the active-module button (including Network Sniffer when active).

## 2. Access & routing
| Item | Value |
|---|---|
| Page URL | `GET /protocols` (PACK_NODE32_TCP only, `ENABLE_MODBUS==1`) |
| Feature flag | compile-time `TCP_MODULES_ACTIVE_BUILD` (`ENABLE_MODBUS && PACK_NODE32_TCP`) |
| API | `GET /api/tcp-modules` → `{active, any, modules:[{id,label,profile,page,active}]}`; `POST /api/tcp-modules` (`action=activate|deactivate`, `module=modbus_tcp|s7|omron|sniffer`) |
| Registry | `chatgpt/src/tcp_modules.{h,cpp}` (`tcpModulesActive/Activate/Deactivate/Begin`, `tcpModuleAllowsProtocol`) |
| Persistence | `modbus.module_active` in `/config/modbus.json` (`"modbus_tcp"`, `"s7"`, `"omron"`, `"none"`); missing/empty migrates from enabled devices (priority Modbus → S7 → Omron). |
| Home | `home_page_renderer.h` Node32-TCP block — Protocols button, active module button, Network Sniffer; ETag includes active key. |

## 3. Behaviour
- Activate Modbus TCP: sets `module_active=modbus_tcp`, `modbus.enabled=true`, `tcp_enabled=true`; starts poll only for enabled `protocol=0` devices (if any); Modbus slave may start per `slave_enabled`.
- Activate S7: sets `module_active=s7`, `modbus.enabled=false`, `tcp_enabled=false`; stops Modbus slave; starts poll only for enabled `protocol=1` devices.
- Activate Omron: same as S7 with `module_active=omron` and enabled `protocol=2` devices.
- `modbus_poll.cpp` double-gates devices by `enabled` and `tcpModuleAllowsProtocol(dev.protocol)`; `modbusShouldRunPollTask()` / `modbusShouldRunSlave()` live in `modbus_runtime.cpp`.
- `tcpModulesActivate()` saves and calls `modbusRuntimeApplyActiveProtocol()` (stop/restart poll and slave, reload devices), no reboot.
- Network Sniffer: a registry member (`module=sniffer`, key `"sniffer"`, page `/net-sniffer`); activating it sets `sniffer.enabled=true` and Modbus flags false, stopping PLC polling; activating any PLC protocol sets `sniffer.enabled=false`, flushes and stops the sniffer to free PSRAM/heap. `/net-sniffer` enable/config handlers route through the same registry.
- Buffered CSV policy (RS232/TDK rule): sniffer raw/daily use 256 KB PSRAM buffers with a 192 KB flush watermark (75%) (plus `sdcard.flush_interval` 30m); Modbus/S7/Omron share one 256 KB PSRAM buffer flushed at 192 KB (75%), 30m or module stop. Every sink rotates day files at `STORAGE_ROTATED_FILE_MAX_SIZE_BYTES` (1 MB): base file, then `_001`, `_002`...; USB/SD/LittleFS parts all keep the day string for EMAILDAY. Exception: the passive sniffer raw `SNIFFER` CSV rotates at `MODBUS_CSV_RAW_SNIFFER_ROTATE_BYTES` (10 MB) since it never rides EMAILDAY; appends remain 256 KB-PSRAM buffered (no heap proportional to file size).

## 4. Tests
- `tests/native/test_storage_settings.cpp` — source contract for registry, page, API, Home, poll gate and config preservation.
- Existing i18n validator (`chatgpt/scripts/validate_i18n.py`) covers the new EN/PT keys and gzip assets.
- `tests/web/test_protocols_page.js` — jsdom render of the three cards, active row link, Activate POST + re-render (two variations).
- CI: `test` (static/native/jsdom) and P4 builds (`NODE32_TCP`, `P4_USB_SERVER`).

Network Sniffer note: the passive worker runs on an 8 KB stack because CSV/RX line formatting with float `snprintf` overflowed 4 KB under continuous decoded traffic (respawning in `net_sniffer`).
