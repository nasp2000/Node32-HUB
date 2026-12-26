# Web Pages Reference — Node32-HUB

> One table with every page: what it does, local vs static (poll), access, never-kick, flag.
> Keep in sync on any page/route/poll/flag/access change (same change as `PAGES/<page>.md`).

Legend: `local` = polls continuously in the browser; `static` = config page (one GET + buttons);
`stream` = data stream; `hybrid` = real-time-ish. Auth: `B` = Basic, `V` = viewer account may open
(`/`, `/status`, `/sensor-charts`, `/data-reception`, `/files` — rest → 403).
Never kick: `A` = **never closes by time**; `no` = static page (see rules below).
Session engine (multi-client): every request from a tracked IP is activity — a page that only
polls APIs keeps its slot (the 30 s stale reset needs real silence, `web_session_tracker.h`).

## Page layout rule (every page, same construction)

`core.css` sets `body{display:flex}` from 768 px up and `.page{max-width:1000px}`. A page asset
that opens neither `.page` nor `.wrap` becomes a **row of flex children of `<body>`** — blocks
side by side, shrunk, headings aligned (this is how `/tdk-lambda` shipped once). Every page asset
must open the shared shell (`page_ipg_laser_asset.cpp` is the reference):

```html
<div class='page <name>'>
  <div class='wrap'>
    <style> .section-box{...} .section-title{...} </style>
    <div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome'>Home</a></div>
    <h1>Title</h1>
    <div class='section-box'><h3 class='section-title'>1) Section</h3> … </div>
  </div>
</div>
```

Sections are `.section-box` + `.section-title`; buttons are `class='btn'`; inputs/selects use the
global styling. Declared variants (not silent exceptions): self-contained `<body>` documents,
kiosk dashboards (`<main class='page'>`), the full-screen player (`#app`), fragments
(`fragments_*`) and mobile assets (`*_mobile*`, `mobile_*`).

Enforced by `chatgpt/scripts/validate_pages.py` (pre-script on every build, warnings; `--strict`
in `release_check.sh` fails a release).

## Never-kick rules (essential)

**ALWAYS exempt — kick-off never exists** (local pages carry `_localPagesNeverExpire`
unconditionally via `streamNeverExpireFlag()`, `<head>` inject, or route prefix;
`*` = no `auto.js` at all; `~` = stream, no HTML session):

`/data-reception`, `/serial-monitor`, `/grbl-controller`, `/camera`, `/hub`,
`/cam/snapshot`, `/cam/stream`, `/cam/raw`, `/cam/playback`, `/cam/motion/diff` (~),
`/proximity`, `/proximity-dashboard`, `/modbus-rtu`, `/modbus-tcp`, `/modbus-live`,
`/can`, `/radio-ui`, `/ipg-laser`, `/tdk-lambda`, `/unikon`, `/ecra`, `/usb-server`,
`/sensor-charts` (*), `/dualfile` (*), `/networks` (*), `/access` (*).

**Non-local (all `static` pages) — governed by the Access option** (`/access` →
`charts_exempt_sessions`, default ON): browser still redirects to `/` after 10 idle min;
single-client server timeouts (503) apply unless the option is ON. The option does
nothing to local pages.

Session engine: multi-client (default) counts **IPs, not tabs** (new IP at cap → 429,
never time-kicks); single-client kicks idle/abs unless the option is ON.

## Master table

| Page (`GET`) | What it does | Proc. | Poll / loop | Auth | Kick | Flag |
|---|---|---|---|---|---|---|
| `/` | Home dashboard, links + status cards | static | one GET | B | no | — |
| `/status` | Firmware/network **/ modules / storage / heap** in **3 tabs** (System — includes storage — · Modules & I/O · Heap/DRAM, sections routed by their localized header; the heap panel is static) | static | 1 fetch + manual | B + V | no | `ENABLE_PAGE_MONITOR` |
| `/data-reception` | **Data Reception** (merged 2026-12-05, replaces `/monitor` + `/buffer-viewer`): live RX buffer view (local search/stats/export/copy) + send command (sys/RS232/Modbus) + clear buffer + live seq refresh (~900 ms status poll, 5 s fallback) | local | ~900 ms seq poll + 5 s fallback | B | **A** | `ENABLE_PAGE_MONITOR` |
| `/serial-monitor` | Serial monitor variant — first paint is one 60-message page, then a backwards `until` backfill to a 300-message cap | local | 3 s (backoff to 15 s) + 1-shot backfill | B | **A** | `ENABLE_PAGE_MONITOR` |
| `/sensor-charts` | Not registered in **PACK_WAVESHARE (Node32-OEE)** — that pack uses `/proximity-dashboard`; elsewhere: real-time sensor charts + buffers; after reboot/late `from`, merges SD day `.chart` head with live ring (`streamMergedWindow`); pre-reboot gaps bridged from the RTC RAM tail (`sensor_rtc_tail.h`); **no-sources banner** when the pack has nothing to plot (no sensors/Modbus/proximity and RS232 `cols:0`); a compiled **TDK-Lambda** module auto-configures the three charts in **dual line** (V + A, then W and A) from the module ring, 30 s refresh | local | hb 45 s + 1 s | B + V | **A** (*) | charts enable + sensor flags (**2 viewer slots, and with `charts_exempt_sessions` ON they never expire — abandoned tabs wedge the page until reboot, `BACKLOG.md` SC-9; cleared by a reboot on 2026-11-17, capture in `PAGES/desktop/sensor_charts.png`)** |
| `/grbl-controller` | CNC/GRBL: jog, MDI, files, height map; **S3 CNC starts the USB OTG host on the visit** (boot leaves it off, session-only). **Phones are redirected to `/m`** (UA-based, `?desk=1` forces this page) | hybrid | WS 100 ms / REST 800 ms | B | **A** | `ENABLE_GRBL` (S3 CNC: `pack_s3_cnc_usb.h`; P4 CNC: `pack_p4_cnc.h`; the desktop image is a harness render, `PAGES/desktop/README.md` §3.12) |
| `/m` (phone default) | Mobile wizard **Send · Preview(+FRAME) · Play · Jog · System**, own screens (SD list, preview canvas, jog cross, OTA/log/self-test/restart); vertical, no page scroll, content centred, arrows+swipe always navigate, tap guard cancels only on a drag (>14 px, no duration gate). **S3 CNC: the load also starts the USB OTG host** (⚡ starts it while off) | hybrid | on load: token/psram-file/status/SD list (+ OTG start on S3 CNC); status 1 s on Play/Jog; summary+log 2 s only while the System tab is open; self-test manual | B | no | `ENABLE_GRBL` + CNC packs |
| `/camera` | Live camera + motion/playback (MJPG). **Two viewers** (`/cam/stream` admits 2; the 3rd gets an immediate 503 `Stream busy` — P6/CAM-102, rollback `CAM_MAX_MJPEG_CLIENTS 1`), MIPI `resList` = the measured modes (1920x1080/1280x960/800x800/800x640), `fpsMax` = **25** at 800x800/800x640 in source (P7/CAM-111, needs OTA — .18 still reports 12), 12 at 1280x960, 8 at 1920x1080 (1-viewer mode); `usbDiag`/`usbDump` = USB failure token + compact descriptor summary (endpoint kind, alt payload, probe/commit wLengths — CAM-112, API only) | local | **WS push `/ws/cam`** (fallback poll 30 s; 5 s while the socket is down) | B | **A** | `ENABLE_CAMERA` + `ENABLE_SDCARD` |
| `/m` (camera packs) | Camera phone page: **Live (MJPEG, PHOTO, REC, full screen) · Files (play, download ⬇, delete) · Camera (mode/res/fps/quality/image/motion/timelapse) · FTP (status, send now, test) · System (shared: summary/self-test/OTA/log/restart)**; `GET /camera` from a phone → 302 here (`?desk=1` keeps the desktop page) | hybrid | status 2 s only on Live; System 2 s while its tab is open; self-test manual | B | no | `ENABLE_CAMERA` + Cam-M/Cam-P4 |
| `/hub` | Camera hub/aggregator | local | 10 s | B | **A** | `ENABLE_CAMERA` |
| `/cam/snapshot` · `/cam/stream` · `/cam/raw` · `/cam/playback` · `/cam/motion/diff` | JPEG/MJPEG/raw/motion/playback streams | stream | on demand / long-lived; raw +10 s status watchdog (CAM-63) | B | **A** (~) | `ENABLE_CAMERA` |
| `/proximity` | Proximity config + OEE shift/day | local | 2 s | B | **A** | `ENABLE_PROXIMITY` |
| `/proximity-dashboard` | OEE dashboard, donuts + shift table + 10-min stop strip | local | 2 s + 3 s hist + 2 min stops | B | **A** | `ENABLE_PROXIMITY` |
| `/modbus-rtu` · `/modbus-tcp` · `/modbus-live` | Modbus scan/monitor/live-viewer | local | 800 ms / 3–5 s | B | **A** | `ENABLE_MODBUS` (+RTU/TCP) — per-page flags `ENABLE_MODBUS_RTU` / `ENABLE_MODBUS_TCP`; only Cam-P4 (`.18`) and NODE32_TCP have TCP on among the live boards, so `/modbus-rtu` is 404 there and **`/modbus-live` answers 302 → `/`** until Modbus is active in config (`web_routes_modbus.cpp:254-262`) (**desktop images are harness renders: `/modbus-tcp` is live on `.18`, `/modbus-rtu` is 404 everywhere (its script is alive — `test_modbus_rtu_page.js`), `/modbus-live` 302s to `/` unless Modbus is active (`MODBUS-8` for its write dropdown), `PAGES/desktop/README.md` §3.12**). Both editors open with a **tab bar** (Config / Devices / Scan), found by section id. The Storage tab of `/printer` shows a **USB-pen support** toggle only on packs compiled with `ENABLE_USB_MSC_STORAGE` (NODE32_TCP and P4_USB_SERVER); off stops the USB host to free heap, on remounts `/usb`, and the mounted pen appears as **USB Pen** storage in `/files` |
| `/can` | CAN bus monitor/trace | local | 2 s + 1 s frames | B | **A** | `ENABLE_CAN` |
| `/s7` | Siemens S7comm client: up to 4 CPUs (rack/slot/area), per-word read **and write**, live values; 2 tabs (PLCs / Live); per-card enable badge + *Activate all / Deactivate all*; shares the Modbus section (`protocol=1`), own `_S7_` CSV/chart + EMAILDAY section | local | 60 s poll / 2 s live | B | **A** | `ENABLE_S7_CLIENT` (Node32-TCP) |
| `/omron` | Omron FINS/TCP client: up to 4 CPUs (node/area DM·CIO·W·H, FINS/UDP option), read **and write**, BOOL per bit, symbol import, live values; 2 tabs; per-PLC state badge + *Activar/Desactivar todos*; shares the Modbus section (`protocol=2`), own `_OMRON_` CSV/chart + EMAILDAY section | local | 60 s poll / 2 s live | B | **A** | `ENABLE_OMRON_CLIENT` (Node32-TCP) |
| `/radio-ui` | Radio/audio player (full-screen player, `#app` capped at 780 px; 9 panels behind a rotating bottom nav) | hybrid | setInterval | B | **A** | `ENABLE_UDA1334A` (**desktop image is a harness render — the Harmonica Box is offline and only `pack_radio.h` enables the flag; `PAGES/desktop/README.md` §3.12**) |
| `/uda1334a` | Audio DAC/PCM test | static | manual | B | no | `ENABLE_UDA1334A` (**desktop image is a harness render: only `pack_radio.h` enables the flag, and its three cards never become tabs — the injected tab script runs before the body, `PAGES/uda1334a.md` UDA-6; `PAGES/desktop/README.md` §3.12**) |
| `/ipg-laser` | IPG laser control/monitor; 3 tabs (Connection / Console / Catalog), the console carries the TX/RX responses | local | 3 setInterval | B | **A** | `ENABLE_IPG_LASER` (**1 in `pack_rs232` since 2026-11-30**, 0 elsewhere; the page opens only while IPG owns UART2 — otherwise a blocked card with Activate; as shipped the inline script is now valid, so the page runs) |
| `/tdk-lambda` | TDK-Lambda/Genesys SCPI console in **6 tabs** (`Live · Program · Console · CSV · Setup · Commands`): live V/I + trend, **program sequencer** (steps with linear ramps, hold, I/V end conditions, repeat, hard V/I/P/Wh limits, steppers only — no typed values, runs in firmware, dashed target overlay on the chart; `GET/POST /api/tdk-program`, `POST /api/tdk-program-start/-stop`), SCPI console with TX/RX log, CSV state (SD→LittleFS) + the last 8 polls, profile/limits/unit rating, **Test the line** (`POST /api/tdk-lambda-selftest`: `IDN? REV? SN? DVC? MODE?` one at a time → `ok/partial/no reply`), **module switch** (`enabled`, saved), **Save configuration** at the end of the page (one POST with every choice) and **apply RS232 defaults** (9600 8N1, no flow, 1.5 s → `POST /api/tdk-lambda-rs232-defaults`), 61-command catalogue with a **dropdown to send a command** (queries) or load it into the console; every control has a `title` (EN/PT keys) | local | status 5 s, log 3 s, trend **= poll (60–300 s)**, line test 0.8 s while it runs; background browser tab fetches nothing | B | **A** | `ENABLE_TDK_LAMBDA` (**ON in `pack_rs232`**, off elsewhere; **desktop image is a harness render** — that board is offline) |
| `/rambox` | Unified RAMBOX page: device selector (Unikon RAMBOX / Bricon) + 5 tabs (Config/Arrivals/Pigeons/Race/Status); first status load adopts `activeModule`; shared poll interval in minutes (1/3/5/10/15/30/60, default 3); bench mode (`manual_serial`) switches the module to the RS232 page settings | local | 5 s (arrivals/status tabs only) | B | **A** | `ENABLE_UNIKON` \|\| `ENABLE_BRICON` (**only with `ENABLE_UNIKON`/`ENABLE_BRICON` — the Rambox board is offline, so the desktop image is a harness render, `PAGES/desktop/README.md` §3.12**) |
| `/m` (Rambox32) | Clock phone page: **Status (fancier/race/arrivals/RS232) · Arrivals (Pombal/Races tabs) · Config (Bricon/Unikon, polling on-off+interval, RS232 baud/parity) · System (shared)**; `GET /rambox` from a phone → 302 here (`?desk=1` escape) | hybrid | status 3 s only on Status | B | no | `ENABLE_UNIKON`/`ENABLE_BRICON` |
| `/unikon` | Unikon device page — **302** to `/rambox?dev=unikon` | local | 5 s | B | **A** | `ENABLE_UNIKON` |
| `/bricon` | Bricon module page — **302** to `/rambox?dev=bricon` (wire driver implemented from REA; exclusive with Unikon — the choice sets the RS232 profile: Bricon 9600 8N2, Unikon 9600 8N1) | local | 5 s | B | **A** | `ENABLE_BRICON` |
| `/ecra` | Touch7 exact LCD framebuffer mirror + weather/location/status (**desktop image is a harness render** — Touch7-only route, board offline; the 768 KB frame is answered 304 so the canvas stays black; `PAGES/BACKLOG.md` T7-41 stays open) | hybrid | conditional RGB565 frame 0.25–2 fps; weather status on load and 1 s while updating | B | **A** | `PACK_S3_TOUCH7` |
| `/falas` | Local WAV phrases (list/play/delete) + peers JSON — desktop image is a harness render (`PACK_S3_TOUCH7` only, board offline). Fixed 2026-12-12 (**T7-38** the page never wired up: `$` undefined and both loaders tested a `success` field no API sends; **T7-39** bare `/files` link at 1.36:1 → themed `#9fd0ff` in `core.css`) — `PAGES/BACKLOG.md` T7-38/T7-39 | static | manual | B | no | `PACK_S3_TOUCH7` |
| `/dualfile` | Copy/write SD/Flash/PSRAM/USB pen + writable remote FTP panel; copies any size (>8 MB fixed) with centered status box during copy/move/delete/mkdir/upload; inline confirm/prompt (no native dialogs) | static | 30 s poll | B | **A** (*) | `ENABLE_DUALFILE` (**1 in every P4 pack with File Explorer**: `PACK_P4_CNC`, `PACK_P4_USB_SERVER`, `PACK_NODE32_TCP`, `PACK_P4_CAM`; button + description on `/files`, removed from Home; runs local copy/move/view/edit over SD/Flash/PSRAM/USB pen and writable remote FTP panel (FTP Upload config, `FTP` storage / File→FTP Remote; list/view/edit/upload/mkdir/rename/delete/download/copy local↔FTP); desktop image is a harness render of the shipped asset, `PAGES/desktop/README.md` §3.12) |
| `/usb-server` | USB/IP status + clients (active import IP/busid) + client IP/CIDR allowlist + Disconnect clients button; cards `.usb-card` left-aligned (**desktop image is a harness render** — the page and its four APIs need `ENABLE_USBIP_SERVER`, only `pack_p4_usb_server.h` sets it and that board is offline; `PAGES/BACKLOG.md` USB-7) | local | 6 s | B | **A** | `ENABLE_USBIP_SERVER` |
| `/ethernet` | Ethernet + DHCP config | static | 6 s + 8 s | B | no | `ENABLE_ETHERNET` |
| `/networks` | Other Networks — **Telnet only** (enable/disable + password; not an overview of Wi-Fi/Ethernet) | static | manual | B | **A** (*) | — (**page compiled only with `ENABLE_TELNET==1`, and that is 0 in `user_config.h:291` and in every pack → 404 on all live boards; the desktop image is a harness render, `PAGES/desktop/README.md` §3.12**) |
| `/wifi` | WiFi AP/STA + scan | static | scan 5 s | B | no | — |
| `/google-script` | Google Apps Script setup | static | manual | B | no | `ENABLE_PAGE_GOOGLE_SCRIPT` (**never defined** — commented out in `user_config.h`, no pack enables it → 404 on every board; desktop image is a harness render, `PAGES/BACKLOG.md` GS-7) |
| `/access` | Sessions/users/access control + live session list (`/api/session-history`, terminate-all) | static + on demand | one GET on load; session list reloaded by the Refresh button and after a kick | B | **A** (*) | `ENABLE_PAGE_ACCESS` |
| `/alerts-config` | Inactivity/OEE alert rules + live state per slot (sent/cap today, sent-this-period) | static + live state | `/api/status` 30 s (skipped while the tab is hidden) | B | no | `ENABLE_PAGE_ALERTS` + `ENABLE_PROXIMITY` |
| `/email` | SMTP config + test | static | manual | B | no | `ENABLE_SMTP` |
| `/recipients` | Email recipient groups (3 tabs; the rules table opens with **3 rows**, growing only for rules that exist) | static | manual | B | no | `ENABLE_PAGE_RECIPIENTS` |
| `/ftp` | FTP upload client + test + last-sends history (persisted `/config/ftp_status.json`, loaded once on page open) | static | manual | B | no | `ENABLE_FTP_CLIENT` + `ENABLE_PAGE_FTP` |
| `/net-sniffer` | Passive network sniffer page (linked from `PACK_NODE32_TCP` Home Modules with `ENABLE_NET_SNIFFER==1`), four tabs: Status (runtime sniffer toggle; no heap), Observed values (filter+pagination), CSV logging (raw `SNIFFER` CSV + daily `MODBUS` report CSV toggles), Match rules (orderable row editor with priority, hit counters/GET /api/net-sniffer/hits, max 32, value-free protocol+peer/unit/area+DB/offset/address match incl. S7 byte/word unit, scale/bias/label/unit; JSON backup with dated filename + load preview). Symbols tab: S7/Modbus/Omron dictionary (max 32, typed decode, log_daily auto-log, JSON/CSV import/export, → Rule, From devices, Rules for all, +sym from values); rules reference symbols + direction filters; endpoint dictionary (PLC/HMI/Eng + roles) and Flows tab HMI↔PLC with frames/bytes + click filter; values/raw/daily CSV show both sides; direct PSRAM CSV sink; Worker pps. PSRAM-buffered raw/daily CSVs flushed at sdcard.flush_interval (30m default)/full/reboot/disable; enabled persisted; separate raw/daily/flush status counters. APIs: `GET /api/net-sniffer/status`, `GET /api/net-sniffer/values`, `POST /api/net-sniffer/enable`, `GET/POST /api/net-sniffer/config`; persistent `/config/sniffer.json`; snapshot < 4 KB, no raw payload/credentials | static + config | manual Refresh/Prev/Next, runtime toggle, config/rules save | B | no | `ENABLE_NET_SNIFFER` (`pack_node32_tcp` only; Omron FINS decoded (read/write/error, SID correlation); no promiscuous mode yet; desktop image is a harness render, `PAGES/desktop/README.md` §3.12) |
| `/structures` | Amada ISQ20 welding page, two top tabs / two pages (Overview + Configuration; Diagnostics + Errors; Save inside Configuration) | static | manual | B | no | `ENABLE_STRUCTURES_PAGE` (**1 in `pack_rs232` since 2026-11-30**, 0 elsewhere; opens only while Amada owns UART2 — otherwise a blocked card with Activate; desktop image is a harness render) |
| `/rs232` · `/lpt-db25` | RS232/LPT-DB25 config + pins; always shows the values **in force** (live runtime values, so a Rambox clock profile appears here) and stays editable — `active_module` / `active_module_manual` from `GET /api/config?section=rs232`. **First tab Modules** lists only the device modules compiled in this pack (TDK/Amada/IPG/RAMBOX): at most one active, activating applies its default link, the other two go inactive, **Deactivate all** frees the port for manual use; **Show on Home** is a positive checkbox (checked = visible) and invalidates the Home ETag; saving Configuration overrides the active profile. `GET/POST /api/rs232-modules` | static | manual | B | no | `ENABLE_RS232` / `ENABLE_DB25` (**the `/rs232` page is registered even when `ENABLE_RS232==0` while `/api/rs232-*` are not — `BACKLOG.md` RS232-8**) (**the `/lpt-db25` desktop image is a harness render — `ENABLE_DB25` is 0 in `user_config.h:423`, `PAGES/desktop/README.md` §3.12**) |
| `/printer` · `/buzzer` · `/do` | **System Settings** (tabs: System = name/mDNS, Language+NTP, Storage = SD/Flash/PSRAM, Display* = brightness/rotation/lines/cards + text preview; *only `ENABLE_LCD_SCREEN==1` — not a printer form) / buzzer config + pattern test / digital outputs | static | manual | B | no | — / `ENABLE_BUZZER` (route only exists when 1; forced 0 in `pack_waveshare.h:74-75`, undefined in the S3/cam builds → 404 on every live board; desktop image is a harness render, `PAGES/desktop/README.md` §3.12) / `BOARD_HAS_TCA9554_DO` |
| `/sdcard` · `/files` | `/sdcard` → **302 `/printer#storage`** (Storage is the 4th tab of System Settings) / browser, default+selector order SD → LittleFS → PSRAM; on P4 packs with `ENABLE_DUALFILE==1` `/files` also has a **Dual File** button opening `/dualfile` in a new tab | static | manual (estado imediato no load: `/api/sd-status` + `/api/sdcard-config`, ambos <20 ms) | B (+V files) | no | `ENABLE_PAGE_SDCARD` (gates tab + redirect) / `ENABLE_PAGE_FILES`; the SD half of each page only when the build has `ENABLE_SDCARD=1` (board profile: N16R8 = 0) |
| `/mq135-config` · `/hx711` · `/ina226` · `/sound` · `/max31865` | Sensor measure + calibration | static | manual POST | B | no | sensor flags (each route only exists in the pack that owns the sensor — `/mq135-config` 404 on Waveshare, 200 on HomeE32) (**`/mq135-config` is live on HomeE32 `.24`; `/hx711`, `/ina226`, `/sound` and `/max31865` are 404 everywhere — their desktop images are harness renders, `PAGES/desktop/README.md` §3.12**) |
| `/sensor-config` | Sensor channel/caps config | static | manual POST | B | no | `ENABLE_SENSOR_CONFIG_PAGE` |
| `/commands` · `/commands-by-datetime` | Scheduled commands (`/commands` = interval, `/commands-by-datetime` = date/time, 16 slots each side of the API) | static | manual (1× `/api/scheduled-command-slots`; templates só se `chart-caps.rs232`) | B | no | `ENABLE_PAGE_COMMANDS` (both pages) + `ENABLE_PAGE_COMMANDS_INTERVAL` (`/commands` only; `=0` keeps datetime alone, e.g. Waveshare). API `/api/daily-reboot` also with `ENABLE_DAILY_REBOOT` alone — no page |
| `/ota` | OTA upload + apply | static | post-reboot poll | B | no | `ENABLE_OTA` |
| `/api-reference` | API reference | static (feature + registered-route filter) | one GET | B | no | `ENABLE_API_REFERENCE_PAGE` (`1` in `user_config.h:314` and in the packs; lists only rows whose feature flag is on and `isRouteRegistered()` matches) |

## Language (i18n) — applies to every page

Every page is bilingual (PT/EN). The default is **English**.

| Piece | Where | Notes |
|---|---|---|
| Pack EN | `chatgpt/src/languages/lang_en_ui.h` | 2765 keys, `R"JSON(...)JSON"` PROGMEM |
| Pack PT | `chatgpt/src/languages/lang_pt_ui.h` | 2765 keys, byte-for-byte key parity |
| Selection | `system_language` config (`"en"` default) | `ConfigManager`, applied by `setupLanguage()` |
| Delivery | `GET /api/lang` (ETag) → `window._t(key, fallback)` | `web_routes_core.cpp`, `auto_js.h`; the gzip path counts declared vs sent at client close (WARN + `/api/health` `lang_gzip`, SD-11) |
| Markup | `data-i18n` · `data-i18n-title` · `data-i18n-html` | inner text = **English** fallback |
| OLED screen | `LangStrings` struct + `L(activeLang->…)` | `lang_types.h`, `lang_active.cpp`, `screen.cpp` |
| TouchMeteo-7 OLED | same pack (`touch7*` fields) | `touch7_display.cpp`, `touch7_weather.cpp` |
| API JSON messages | same pack (`api*` fields) | every `handlers*/` file |
| Ethernet bootstrap pages | same pack (`eth*` fields) | `ethernet_bootstrap_response.h`, `ethernet_bootstrap_handlers.h` |
| Page `<title>` | same pack (`pageTitle*` fields) | each `renderers/*_page_renderer.cpp` |
| Validation | `chatgpt/scripts/validate_i18n.py` (pre-build) | fails on pack drift or undefined `data-i18n` key; warns on PT outside `data-i18n` |

Rules:

- Adding a visible string ⇒ add the key to **both** packs and put English in the HTML fallback. The pre-build
  validator fails the build otherwise.
- **Two different mechanisms, one selection.** Anything the *browser* shows is translated in the **UI packs**
  (`lang_*_ui.h`, served by `/api/lang`, read through `data-i18n` / `window._t`). Anything the *firmware*
  renders or returns — OLED labels, API `message`/`msg` fields, `<title>` — is translated in the **firmware
  pack** (`LangStrings` in `lang_types.h` / `lang_active.cpp`, read through `L(activeLang->…)`). The UI packs
  never reach the firmware side, so a JSON error message cannot be fixed by adding a `lang_*_ui.h` key.
- The firmware pack is `PROGMEM` (`const LangStrings LANG_PT PROGMEM`): adding fields costs flash, not heap.
- Bilingual labels that intentionally show both languages on purpose (`Modbus Ativo / Active`) are not a gap
  and are exempt from the PT-fallback warning.
- Page/LCD tab names rendered verbatim (`Receção de Dados`, `AGORA`, `PREVISÃO`, `Pombal`) are identity strings —
  never translated, and exempt from the same warning.
- Protocol sentinels (`(não alterado)`, `Padrão`, `Genérico`) are exchanged with the browser or stored in
  config byte-for-byte — never translate them.
- Diagnostic `Serial.println` strings are plain English literals (code is English); they do not go through
  the packs.
- Shared non-page assets: `config_manager_js_asset.cpp` (`cfgSaveErr`, `cfgRecipientsRequired`),
  `fragments_system_asset.cpp` (`navApiRef`), `auto_js.h` (`t7RefPlaceholder`, `t7EmailsHint`).

Key files: `webpage_state.cpp:236` (sessions) · `auto_js.h:99-138` (10-min watchdog) ·
`page_render_common.h` (`streamNeverExpireFlag`) · `web_monitor_pages.cpp` (monitor heads) ·
`routes/web_routes_*.cpp` · per-page detail in `PAGES/<page>.md` · backlog in `PAGES/BACKLOG.md`.

## Endpoints transversais (2026-11-10)

| Endpoint | Uso | Notas |
|---|---|---|
| `GET /api/version` | cache-buster de firmware em `auto.js` | ~64 B; substitui `/api/status` no load de cada página |
| `GET /api/status-basic` | pollers/dashboards | ~116 B (`version`, `uptime`, `free_heap`, `rssi`, `ip`) |
| `GET /api/status` | página Status | deixou de bloquear (47-100 ms; era 1,0-20 s) |
| `GET /vendor/chart*.js` | Chart.js local | gzip pré-gerado, cache `immutable` |
| `POST /api/sensor-history-compact` | manutenção: deduplica `.chart`/`.csv` de um dia (`date=YYYY-MM-DD`) | mantém a 1.ª ocorrência; só admins |
