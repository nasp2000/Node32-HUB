# Modbus — `/modbus-rtu` · `/modbus-tcp` · `/modbus-live`

> Reference for the three Modbus pages: RTU master config + slave scan, TCP client
> register map, and the live values dashboard. Written for both humans and AI agents.

> Screenshot (`/modbus-rtu`): `desktop/modbus_rtu.png` (1440 × 971, **smoke capture** — no live
> board serves the RTU page; only Cam-P4 `.18` has Modbus compiled in and it runs TCP only).
> Rendered from the `PAGE_MODBUS_RTU` R-string with the page shell and the renderer's
> `initModbusRtuPage()` footer, `/api/modbus/config` seeded with two devices / five registers.
> **The image shows the page broken**: `page_modbus_asset.cpp:164` closes a single-quoted JS
> string on an inner `data-i18n='mbSlaveAddrLabel'`, the inline script never parses
> (`SyntaxError`), `initModbusRtuPage` stays undefined (`ReferenceError` from the footer) and the
> screen keeps its HTML defaults — 0/4 devices, 1200 baud, nothing checked. That is
> **`BACKLOG.md` MODBUS-7 (High)**. Index and proof in `desktop/README.md` §3.12.

> Screenshot (`/modbus-live`): `desktop/modbus_live.png` (1440 × 1031, **smoke capture**). The route
> hides itself — `web_routes_modbus.cpp:254-262` answers **302 → `/`** unless `modbus.enabled` with
> `rtu_enabled` or `tcp_enabled` — so the image is the page **as it renders in the only state where
> it exists**. `PAGE_MODBUS_LIVE` + the renderer's `initModbusLivePage()` footer, with
> `/api/modbus/live` seeded in the exact shape `handleModbusLiveGet()` emits: **Inversor**
> (`482 leituras ✗ 0 erros`: Tensao 229.7000 V, Corrente 4.3100 A, Frequencia 50.0200 Hz) and
> **Contador** (`120 leituras ✗ 2 erros`: Energia 12345.6000 kWh, Estado `N/A` ✗), plus the
> **Manual Write** card. Finding **MODBUS-8**: the write dropdown prints `d.slaveId`/`d.isTcp`,
> keys the live payload does not carry. All texts are PT-only (MODBUS-3 family). Index and proof in
> `desktop/README.md` §3.12.

> Screenshot: `desktop/modbus_tcp.png` (1440 × 1041, live **Cam-P4** board `.18` — the only
> live board with `ENABLE_MODBUS_TCP 1`: Live / RTU tabs, Global Configuration, the
> register-columns legend, TCP Devices with `+ Add TCP Device`, TCP Scan (subnet / start /
> end / timeout) and Save TCP). Captured with the harness `--anon` (nothing to mask). The
> image also documents two open defects: the scan description prints a broken attribute as
> text (`data-i18n='mbScanSubnet'>`, MODBUS-6) and the page keeps PT literals on an English
> build (MODBUS-3). Index and proof in `desktop/README.md`).

---

## 1. Objective

Configure and operate the **Modbus master**:

- `/modbus-rtu` — RS485/RTU global polling settings, up to 4 devices (slave id, function,
  address, type), plus a **bus scan** that auto-detects slaves.
- `/modbus-tcp` — Modbus/TCP client: server IP/port/unit-id and a register map (up to 16
  typed registers with byte-order selection).
- `/modbus-live` — read-only dashboard polling current values of all configured devices.

---

## 2. Access & routing

| Item | Value |
|---|---|
| Page URLs | `GET /modbus-rtu`, `GET /modbus-tcp`, `GET /modbus-live` |
| Entry point | `/modbus-tcp` button on the **home page**, Networks section, right below **FTP Upload** (`%%FTP_BUTTON%%` handler, `home_page_renderer.h`, gated `ENABLE_MODBUS_TCP`); `/networks` (Outras Redes) is Telnet-only |
| Feature flags | `ENABLE_MODBUS_RTU` / `ENABLE_MODBUS_TCP` / `ENABLE_MODBUS`; live additionally requires section active |
| WiFi routes | `web_routes_modbus.cpp:174` (RTU), `:211` (TCP), `:246` (live) → `streamModbusRtuPageToPrint()` etc. (`modbus_renderer.cpp`) |
| Ethernet mirrors | `ethernet_bootstrap_routes.h:252/259/266` (gate `ENABLE_MODBUS`) |
| Active guard | RTU page redirects to `/` unless `modbus.enabled && modbus.rtu_enabled`; live requires `enabled && (rtu_enabled \|\| tcp_enabled)` (`web_routes_modbus.cpp:249-255`) |
| Live streaming | live page served as **chunked PROGMEM** (~25 KB) via `buildPageFrame` + `serveThreeSegments` |
| Auth / caching | `ensureBasicAuth` + ETag `FIRMWARE_BUILD`, `private, max-age=15, must-revalidate` |
| Session exemption | all three pages ALWAYS exempt (local processing) — unconditional flag, never kicked by time |

---

## 3. Layout

### `/modbus-rtu`

```
main.page > div.wrap
├ nav home link · H1 "🔗 Modbus RTU" [modbusRtuTitle]
├ ℹ️ info card
├ ⚙️ Card "Configuração Global" [modbusGlobalTitle]   ← tab 1
│  ├ ☑ Enable Modbus RTU (#mb_enabled)
│  ├ Slave ID (#mb_slave_id 1–247) · Poll interval ms (#mb_poll_ms, def 1000)
│  ├ Timeout ms (#mb_timeout_ms, def 1000) · Retries (#mb_retries, def 2)
├ 🖥️ Card "Dispositivos" [modbusDevicesTitle]          ← tab 2
│  ├ div#dev-list device cards (function select 03/04…, address, count/type, name, remove)
│  └ ➕ button#add-dev "Adicionar Dispositivo" (client cap: alert at 4 devices)
├ 🔍 Card "Scan RTU — Detetar Escravos"                ← tab 3
│  ├ ▶ Start / ⏹ Stop scan buttons (#scan-start/#scan-stop)
│  ├ progress bar #scan-progress + status line
│  └ results table #scan-results (slave addr, best function, count) + per-row add button
└ 💾 "Guardar RTU" submit → POST /api/modbus/config (single JSON with all sections)
```

### `/modbus-tcp`

Same tab pattern; global card holds `tcp_enabled`, server IP, port (default 502), unit id;
devices card is a **register map**: function/address/type select with string options
`INT16, UINT16, INT32, UINT32, FLOAT32, INT64, UINT64, DOUBLE64` and byte-order select
`ABCD/BADC/CBAD/DCBA` (`page_modbus_asset.cpp:514-525`). Client caps registers at 16.

### `/modbus-live`

Standalone chunked document; `initModbusLivePage()` polls `GET /api/modbus/live`,
renders per-device cards with last value, timestamp, error state; auto-refresh toggle.

The TCP page opens with a tab bar (`Config` / `Devices` / `Scan`). The three section blocks carry
ids (`secTcpConfig`, `secTcpDevices`, `secTcpScan`) and the injected script builds the bar from those
ids — the earlier version looked the section up by its `h2` text and got a parent without the section
class, so the bar never rendered.

**Module switches** are plain checkboxes (Modbus active / TCP active / RTU active), same as the
enable checkboxes on `/s7` and `/omron`; the "all" checkbox on those pages toggles every PLC.

**USB-pen support** (`#mb_usb_pen_row` / `#mb_usb_pen`) is shown on `/modbus-tcp` only when
`GET /api/modbus/config` returns `usb_pen_enabled` (compiled with `ENABLE_USB_MSC_STORAGE=1`).
Off unmounts `/usb`, releases MSC and stops the USB host (frees internal heap); on restarts the
host and remounts on hot-plug. Saving writes it through the same `POST /api/modbus/config`.

**Only Modbus devices live here.** S7 (protocol 1) and Omron (protocol 2) are filtered out of the
RTU/TCP editors and of `/modbus-live` (`mbOwnDev`), and both are re-appended untouched on save —
each protocol has its own page.

**Links**: only the Charts link (`/sensor-charts`) stays at the top. **Hint**: the collapsed
"If it won't connect / Se não liga" block explains TCP 502, unit id, RTU wiring and FC/address.

---

## 4. Inputs (RTU page)

| Input | ID | Notes |
|---|---|---|
| Enable RTU | `mb_enabled` | checkbox |
| Slave ID | `mb_slave_id` | 1–247 |
| Poll interval | per-device `pollMs` (device card) / `mbSetPoll(minutes)` (Live page select) | **1 min floor**, ceiling 120 min (`modbusClampPollMs`), default 60000 ms. The device card field is now `min=60000 max=7200000 step=60000` (was locked at 60 s), so any value from 1 min to 2 h can be typed per device; the Live select still sets all devices at once |
| Timeout | `mb_timeout_ms` | default 1000 |
| Retries | `mb_retries` | default 2 |
| Device rows | dynamic | function code, start address, quantity/type, label |
| Scan range | scan form | optional start/end slave addresses for the bus scan |

TCP page adds: `tcp_ip`, `tcp_port`, `unit_id`, register `type` (**strings**) +
register `order` (**strings**) — see HIGH finding in §11; `mb_usb_pen` (USB-pen support,
visible only when the firmware reports `usb_pen_enabled`).

---

## 5. Buttons

| Button | Handler | Behaviour |
|---|---|---|
| 🏠 Home | link `/` | |
| 💾 Guardar RTU | form submit | collects global+devices(+scan additions) into one object → `POST /api/modbus/config`; success alert + `showSavedCard()` |
| ➕ Adicionar Dispositivo | `#add-dev` | appends empty device row; refuses beyond 4 |
| ▶/⏹ Scan | `#scan-start`/`#scan-stop` | POST `/api/modbus/scan-rtu`, poll `/api/modbus/scan-status` every ~1 s |
| *(row)* Add from scan | per result | creates device named `Escravo N` from detected slave |
| Tab buttons | injected | labels hardcoded PT (see findings) |
| Auto-refresh | live page | toggles polling of `/api/modbus/live` |
| 🔄 Poll Agora | `mbPollNow()` | `POST /api/modbus/poll-now` — immediate read of every device |
| Poll *(live page select)* | `mbSetPoll(minutes)` | `POST /api/modbus/poll-interval` — sets `pollMs` on **all** devices; options 1, 3, 5, 10, 15, 30, 60, 120 min, default **1 min**, floor/clamp server-side (`modbusClampPollMs`, 60 s–120 min) |

---

## 6. Client-side logic

- Tab engine (`MODBUS_RTU_TABS_JS` / `MODBUS_TCP_TABS_JS`) locates sections by matching
  **h2 text content lowercased** against PT strings (`'configuração global'`,
  `'dispositivos'`, `'scan rtu…'`) — translation would silently break tabs.
- Devices rendered as DOM nodes from a JS array; add/remove updates array then re-renders.
- Save serializes the whole model (global + devices) into JSON body.
- Scan flow: start → poll status → render found slaves → "add" converts a result row into
  a device entry.
- Live page: interval fetch, value formatting via `toFixed(4)` on numeric payloads.

---

## 6b. S7comm devices (Siemens fallback)

A device on `/modbus-tcp` can speak **S7comm (ISO-on-TCP, port 102)** instead of
Modbus TCP: `protocol=1`, plus `s7Rack`, `s7Slot` (TSAP) and `s7Db` (data
block). The registers keep the Modbus model — `addr` is the **word index** in the
DB (`DBWn`), `type`/`order`/`scale`/`offset` apply as usual — so a Siemens `Int`
at `DB1.DBW4` is `addr=4, type=INT16, order=ABCD`.

Why it exists: an S7-1200/1500 can only be read over Modbus TCP when the PLC
program runs Siemens' `MB_SERVER` **and** the CPU allows PUT/GET; S7comm needs
the CPU's *permit access with PUT/GET* and **non-optimised** DBs, but no
program change. The client is our own implementation (TPKT/COTP + S7 PDU,
`chatgpt/src/s7_client.cpp`) — no Siemens or snap7 code, and no new library.

Everything downstream is shared with Modbus: the same poll tail writes the day
CSV, feeds the chart with `mb_<slaveId>_<label>` keys, and injects the same RX
line, so **recipients, alerts, EMAILDAY, the chart page and the scheduled
commands see an S7 register exactly like a Modbus one**. Frames live in PSRAM
(allocated once, reused) to keep the internal heap free.

## 7. Server API

| Endpoint | Method | Handler | Purpose / shape |
|---|---|---|---|
| `/api/modbus/config` | GET | `modbus_handler.cpp` (`handleModbusConfigGet`) | full section incl. devices/registers arrays and `usb_pen_enabled` when USB pen is compiled |
| `/api/modbus/config` | POST | `handleModbusConfigPost` (registry `web_routes_modbus.cpp:102-107`) | replaces section; saves stem `modbus`. **No server-side device-count validation** (see findings); register `type` coerced via `r["type"] \| (uint8_t)0` (`modbus_handler.cpp:271-272`). `usb_pen_enabled` is preserved when the payload omits it; a change calls `usbMscSetEnabled()` (stops/starts USB host and logs heap) |
| `/api/modbus/scan-rtu` | POST | wrapper `web_routes_modbus.cpp:14-91` | starts background scan task (core 0, stack 4096/6144) |
| `/api/modbus/scan-status` | GET | registry | `{running,progress,found:[{slave,count,best_fn,…}]}` capped `MB_SCAN_MAX_FOUND=32` |
| `/api/modbus/scan-stop` | POST | registry | aborts scan task |
| `/api/modbus/poll-interval` | POST | registry (`handleModbusPollIntervalPost`) | `{minutes:N}` → `pollMs=modbusClampPollMs(N*60000)` on every device, saves the section, reloads the runtime; returns `{success,pollMs}` |
| `/api/modbus/live` | GET | registry | snapshot of last polled values per device/register |
| `/api/modbus/stats` | GET · `/reset-stats` POST | registry | poll counters/errors |

Limits live in `modbus_core.h:76-77`: `MODBUS_MAX_DEVICES = 4`,
`MODBUS_MAX_REGISTERS = 32` — the page refuses the 33rd register and the POST
handler rejects `regs.size() > MODBUS_MAX_REGISTERS`; the runtime also stops at
the cap (`modbus_runtime.cpp:32,52`).

---

## 8. Persistence

| Data | Where |
|---|---|
| Whole `modbus` section (global + devices/registers + `usb_pen_enabled`) | LittleFS `/config/modbus.json` (stem `MODBUS`) via `saveSection("modbus")`; default `usb_pen_enabled=true` when `ENABLE_USB_MSC_STORAGE=1` |
| Runtime cache | rebuilt from section at boot / after save (`modbus_runtime.*`) |
| Logged readings (`Log` tick per register) | `/{sys}/{sys}_MODBUS_DD-MM-YYYY.csv` on USB pen `/usb` when mounted, else SD, else LittleFS mirror `/data<path>` — written by `modbus_csv.cpp` |
| Chart (`/sensor-charts`) | `/{sys}/{sys}_MODBUS_DD-MM-YYYY.chart` (`_mbChartAddLine`, unchanged) |

CSV header and one row per logged register per poll:

```
timestamp,device,unit_id,fc,address,type,bit,label,value,unit,scale,offset,ok
```

- `ok=0` rows are kept (a dead PLC leaves evidence), `value` is the scaled value;
  `bit` is used by `BIT` tags; commas in names/labels are replaced by `;`.
- Before the clock is set no file is created (no fake 1970 dates): the guard is
  `sd_layout::clockReady(time(nullptr))`, which is true with **NTP or a battery RTC**
  (DS3231 applied at boot). The `/printer#language` tab has a manual date/time setter
  (`POST /api/datetime-set`) for machines with neither internet nor RTC. Same rule for TDK,
  IPG and proximity day files.
- The old `/{sys}/MODBUS_<date>/` folder writes were removed: this CSV is the only
  Modbus file. Because it is a normal day file in `/{sys}`, `EMAILDAY`/`LOGDAY`
  attach it automatically (the day folder is filtered by `DD-MM-YYYY`).

---

## 9. Runtime engine

- RTU master task polls configured devices round-robin honoring poll interval, timeout and
  retries; results stored per device for `/api/modbus/live`.
- **Contiguous block reads** (`modbus_block.h`, `modbus_poll.cpp`): registers sharing an
  FC and adjacent addresses are read in one request (32-bit tags take 2 words, overlapping
  tags merge, a gap starts a new request, a block never exceeds `MODBUS_MAX_REGISTERS`).
  32 tags = 1 request instead of 32 TCP connections.
- Scan runs as its own pinned task (core 0) probing slave ids/functions.
- TCP client connects per poll cycle when `tcp_enabled`; the MBAP **unit ID** is the
  device's `slaveId`, editable per TCP device in the page (1–255, default 1). For a
  S7-1200 `MB_SERVER`, `MB_UNIT_ID` in TIA must match it (TIA default is 255).
- Saving re-initializes the runtime cache; pages redirect to `/` while feature inactive.
- With `ENABLE_MODBUS_RTU=0` the `/modbus-rtu` route is not registered and the renderer
  hides the RTU nav links on the TCP/Live pages (no dead tab).
- Slave map: master readings are mirrored at `0x20 + device*16 + register` for the first
  16 registers per device (`modbus_slave.cpp`), so raising the tag cap does not move it.


---

### T48 impeccable (2026-11-30)

T48-6: the write-value button was white on `#d97706` (3.2:1) -> background `#b45309` (4.6:1).

### T48-13 — the RTU editor was dead (script parse error + init never called)

The `/modbus-rtu` device editor had **no working controls**: `Add device`, `Save RTU`, the
row `✕`, `Add Register` and the device list were all inert. Two causes in the same script:

1. **Syntax error** — `_renderDev()` built its HTML with `data-i18n='mbSlaveAddrLabel'`
   inside a single-quoted JS string, so the string ended at the first `'` and the whole
   `<script>` failed to parse (`SyntaxError: Unexpected identifier`). Every function of the
   page (`mbAddDev`, `mbSave`, `mbApplyCfg`, …) was therefore undefined.
2. **`initModbusRtuPage()` was defined and never called** (the TCP page below it registers
   `initModbusTcpPage` on `DOMContentLoaded`; the RTU one had no registration).

Fixed: the attribute uses double quotes, and the init is registered with the repo's usual
guard (`readyState === 'loading' ? addEventListener : call`). Verified in Chromium on the
harness page: 2 seeded devices render, Add → 3/4, `✕` → 2/4, Save POSTs
`/api/modbus/config`; 13 buttons, **0 without a handler**. New jsdom suite
`tests/web/test_modbus_rtu_page.js` (5/5) runs the **shipped** markup, so a parse error or a
missing init fails there. Cosmetic leftover: `core.css` still stretches the row `✕` to a
full-width pill (T48-14).

### T48-6 verified (2026-12-01)

The contrast pairs of the impeccable P1 table are closed in the shipped code:
detector **low-contrast 0** on can, modbus_live, modbus_rtu, ipg_laser,
recipients and structures. This page's share: the write button on
`#d97706` -> `#b45309` (modbus_live), the `<th>` tint `#eaf2ff`
(modbus_rtu), `#7dd3fc` on the recommendation box and `#eaf2ff` on the
catalogue headers (ipg_laser). BACKLOG T48-6 = fixed.

### T48-22 — the last P1 contrast pair (order §7 nº 3)

`/modbus-rtu` was the one page of the contrast table still carrying a failing pair:
the table headers used `#60a5fa` on `core.css`'s `th{background:#1e66c7}` — **2.2:1**.
All twelve `<th>` of the three config tables (RTU devices, help, TCP editor) now use
`#eaf2ff`, the same tint the IPG headers got in T48-6. Detector on the harness:
**1 → 0**. The remaining declared residues on the other pages of this order item are
copy (`em-dash-overuse` on `/recipients`) and the TDK chart stripes.

### T48-14 — the small controls stay small (core.css pill collision)

`core.css` styles **every** `<button>` as a full-width pill with `!important`
(`width:100%`, `max-width:420px`, `padding`, `min-height`, `border-radius:9999px`), so the
row ✕ and the "Add Device" / "Add Register" buttons rendered at **420 × 48** and the device
cards read as a column of red bars. A page-scoped rule fixes it without touching the shared
sheet:

```css
.mb-compact { width:auto!important; max-width:none!important; margin:0!important;
              padding:5px 12px!important; border-radius:6px!important;
              min-height:30px!important; display:inline-block!important; }
.mb-compact.mb-x { padding:3px 10px!important; }
```

Applied to both editors (RTU and TCP). Measured on the harness: row ✕ **420 × 48 → 32 × 30**,
register ✕ **32 × 30**, Add Register **420 × 48 → 135 × 30**, Add Device **420 × 48 →
125 × 30**; the page is **2 656 → 2 368 px** tall. The primary actions (Save RTU, Start Scan)
stay wide on purpose. The detector has no rule for button width, so it reads 0 before and
after — the proof is the measurement and the image.

## 10. i18n keys

**Firmware-side i18n (also added):** the API messages above are no longer hardcoded Portuguese in the handler — they now come from the firmware pack (`LangStrings`, `L(activeLang->…)`) and follow `system_language`. Page `<title>` and tab labels follow the same rule.

**Added (full PT/EN coverage, `lang_en_ui.h` + `lang_pt_ui.h`):** 9 key(s) — `mbBaudLabel`, `mbColAction`, `mbEngUnitHint`, `mbGlobalTitle`, `mbParityHint`, `mbParityOdd`, `mbSlaveAddrLabel`, `mbSlaveAutoHint`, `mbStartIdLabel`. HTML fallback text is English; PT is served from the packs.

Page headers/buttons use `data-i18n` keys (`modbusRtuTitle`, `modbusGlobalTitle`,
`modbusDevicesTitle`, scan labels, save button, …). However **most inline JS strings are
hardcoded PT** ("Guardar RTU", "Adicionar Dispositivo", "A varrer…", "A iniciar scan…",
"Remover dispositivo…", "Máximo 4 dispositivos", "Escravo N", …) and the raw HTML
fallbacks are PT as well — EN-fallback rule violated throughout (see findings).

---

## 11. Review findings & improvement ideas

| # | Finding | Pri | Suggestion |
|---|---|---|---|
| 1 | **TCP register types were corrupted on save** — the editor posts `type`/`order` as names (`"FLOAT32"`, `"CDAB"`), the handler did `r["type"] | (uint8_t)0` (a string cannot be converted, so it became `0`), and the runtime parses uint8, so any save from `/modbus-tcp` silently collapsed every register to UINT16/ABCD. **Fixed:** `modbus_reg_types.h` is the single mapping (UINT16=0...BIT=5, COIL/DISCRETE->BIT, ABCD=0...DCBA=3, case-insensitive); the POST accepts names **and** codes; the editor translates the stored code back to a name (`_mbTypeName`/`_mbOrderName`) and builds each row's selects from its own register (the old code used register 0 for every row). Storage stays numeric — `modbus_runtime.cpp` is unchanged. Tests: native `test_modbus_reg_types.cpp` (5 cases/46 assertions) + `test_modbus.js` (+10 assertions). | High | **fixed** |
| 0 | **S7comm fallback for PLCs that cannot run MB_SERVER.** Adds `protocol`/`s7Rack`/`s7Slot`/`s7Db` per TCP device and a from-scratch S7 client (TPKT/COTP/Read Var, ≤32 items per request, PDU-sized batches). Same registers, same poll tail: CSV/chart/EMAILDAY/recipients/alerts behave as Modbus. Validated against a snap7 server and against our PLC emulator in the simulator (families 300/400/1200/1500/200-SMART/LOGO, PUT/GET-off and optimised-DB failure paths). | High | **new** |
| 2 | `POST /api/modbus/config` now rejects `regs.size() > MODBUS_MAX_REGISTERS` with an explicit error; device count is still clamped by the runtime at 4. | Low | Validate device count too and return the error shape the page shows. |
| 3 | Hardcoded PT across HTML fallbacks, alerts/confirms and tab labels; tab engine matches h2 text (`'configuração global'`…) so translating headers breaks tab wiring. | Medium | English fallbacks + match sections by id/class, not translated text. |
| 4 | Live endpoint formats values with fixed `dtostrf(…,1,4)`/`toFixed(4)` — decimal-heavy noise for INT registers. The per-register `pretty` flag it referred to **was dead** (parsed and saved, never read) and has been removed from the model, the handler and both register editors. | Low | Format the live value by register type. |
| 5 | `mbWrSubmit` write-dialog falls through silently if `customConfirm` is undefined (dead branch — nothing executes). | Info | Call runWrite directly as fallback path. |
| 6 | Scan results capped at 32 without UI notice; dense buses truncate silently. | Info | Surface truncation hint. |
| 7 | Scan tasks pinned core 0 with modest stacks (4096/6144) — deep frames could starve other core-0 work. | Info | Document/monitor high-water mark. |

---

### USB-pen support toggle (2026-12-15)

- `#mb_usb_pen` on `/modbus-tcp` maps to `modbus.usb_pen_enabled` (default `true`).
- Off: `usbMscSetEnabled(false)` unmounts `/usb`, releases MSC, stops the USB host
  (heap freed, logged with free/min/PSRAM); Modbus CSV falls back to SD/LittleFS.
- On: restarts the USB host, pen re-enumerates and mounts at `/usb`; CSV returns to the pen.
- Startup honours the saved value before `usbHostBegin()`; other Modbus pages preserve the key.

---

## 12. Source map

| Concern | File |
|---|---|
| HTML/JS assets (PROGMEM fragments) | `chatgpt/src/webpages/assets/page_modbus_asset.cpp` (RTU/TCP/LIVE) |
| Renderer | `chatgpt/src/webpages/renderers/modbus_renderer.cpp` |
| WiFi routes | `chatgpt/src/webpages/routes/web_routes_modbus.cpp:174,211,246` (+ API wrappers `:14-107`) |
| Ethernet mirrors | `chatgpt/src/ethernet_bootstrap_routes.h:252,259,266` |
| Config handlers | `chatgpt/src/webpages/handlers_unified/modbus_handler.cpp` (748 lines) |
| Limits / enums | `chatgpt/src/modbus_core.h:76-77` |
| Runtime polling/scanning | `chatgpt/src/modbus_runtime.cpp` (cache build `:32`, reg parse `:56`, drop-extra `:60`) |
| Block grouping (pure) | `chatgpt/src/modbus_block.h` |
| CSV writer | `chatgpt/src/modbus_csv.{h,cpp}` |
| Persistence | `ConfigManager.cpp` stem `MODBUS` → `/config/modbus.json` |

---

### i18n audit (2026-12-08) — Modbus pages now translated

Every field/header/button/option on `/modbus-rtu`, `/modbus-tcp` and `/modbus-live`
carries a `data-i18n` key (81 new `mbT*` keys) and every JS-rendered label uses the
page-local `t(key, fallback)` helper (`window._t`), so an EN build shows English:

- `lang_en_ui.h` / `lang_pt_ui.h`: **3750 keys each, identical key sets**;
  `validate_i18n` OK after `gen_gzip_assets.py`.
- Bilingual controls: `mbUnitId` (Unit ID / ID Unitário), `mbUnitIdTip`,
  `mbPollMin` (Poll / Intervalo), `mbPollMinTip`, plus dynamic `mbColType`
  (Type/Tipo), `mbColUnit` (Unit/Unid.), `mbRegLabel` (Register/Registo),
  `mbActive`/`mbInactive`.
- `data-i18n` uses `textContent`, so the JSON values are plain unicode (no HTML
  entities); `&deg;`-style escapes belong to `data-i18n-html`.
- Still PT by design: alert/toast strings built inside `customAlert()` calls in the
  page scripts (they are messages, not fields) — a follow-up if wanted.
- Proof: `validate_pages` OK, `test_modbus_page_contract` 6/6, `test_modbus.js`
  48/48, `validate_i18n` 3750/3750 synchronized.

### MODBUS-2 (2026-12-07) — Siemens polling: unit ID, block reads, 32 tags, standard CSV

Driven by a S7-1200 polling setup (PLC holds the values, Node32 only reads):

- **TCP Unit ID field** — the TCP device row had no unit-id input and posted a hardcoded
  `slaveId:1`. New `Unit ID` input (1–255) feeding `slaveId`; `MB_SERVER`'s `MB_UNIT_ID`
  in TIA must match. Default stays 1, so existing configs do not change.
- **Block reads** — `modbus_poll.cpp` used one request per register (one TCP connection
  per tag, every retry). Now `modbus_block.h` groups adjacent same-FC tags and the poll
  loop issues one FC01–04 per block and slices the buffer. Result: 32 tags -> 1 request.
- **32 registers per device** — `MODBUS_MAX_REGISTERS` 16 -> 32 (page, handler, runtime and
  the TCP/RTU response buffers all derive from the constant). 4 devices stay.
- **Standard day CSV** — new `modbus_csv.cpp` writes
  `/{sys}/{sys}_MODBUS_DD-MM-YYYY.csv` (SD, LittleFS mirror) with every field the page
  knows (timestamp, device, unit id, fc, address, type, bit, label, value, unit, scale,
  offset, ok). The legacy `/{sys}/MODBUS_<date>/` folder writes were removed; the chart
  feed is unchanged. `EMAILDAY` picks the CSV up like any other day file (no email code
  change).
- **RTU tab** — with `ENABLE_MODBUS_RTU=0` the `/modbus-rtu` route does not exist; the
  renderer injects `.mb-rtu,.mb-rtu-sep{display:none!important}` and both the TCP and Live
  pages mark the RTU nav link, its separator and the live empty-state link with those
  classes, so no dead RTU entry is shown (a TCP-only pack like P4_MODBUS).
- **Charts get data for every logged register** — `_logToSd` always sends the minimal
  key line `mb_<id>_<label>, <value>` (a `[MODBUS] ...` line would be skipped by the
  parser), truncated to 15 chars because `ChartColumnDef::key` is 16 bytes. The
  per-register `pretty` flag that used to choose between the two was never read and is
  gone: the RX line is always the readable `[Dev] Label: value unit` built by
  `modbusBuildRxLine()`.
- **Weekly aggregate** — `/{sys}/{sys}_MODBUS_wk<NN>-<YYYY>.csv` (ISO week), one row per
  logged register per day: `date,device,unit_id,fc,address,type,label,value,min,max,delta,unit,ok,time,samples`
  (long format, so the column set follows the equipment). `value` = last OK sample of the day,
  `min`/`max` over the day, `delta` = last-first with a counter reset keeping `last`,
  `samples` = number of OK samples. Written once a day from the day CSV, idempotent (the file
  is scanned for the date, so reboots never duplicate), catch-up of the last 7 days, and it
  **skips the daily-reboot window** (±10 min around the configured slots) and the first
  120 s after boot. Retention is the normal automatic cleanup (by usage / keep_days);
  the week file being written is aged by its Sunday, so it is never the oldest candidate.
  Same sink rule (SD else LittleFS).
- **EMAILDAY section** — when Modbus has logged data for the day, the email body gets a
  `Registos: (Modbus DD-MM-YYYY)` block with one `min/med/max` line per analog tag (or
  `delta/ultima` for UINT counters, up to the 128 polled registers) and a 2-hour table for up to 4 metrics, inserted **before**
  the standard `------` footer (`buildEmailSignature()` is appended when the body has no footer,
  e.g. the sensor summary body).
- **CSV sink** — one at a time, same rule as TDK/IPG/proximity: SD while
  `sdcardShouldUseSD()`, otherwise the LittleFS mirror (`/data<path>`). Never both.
- **Live page poll selector** — the current value is shown next to the label (`mb_poll_cur`)
  and the `<select>` has fixed width/high-contrast `!important` values so the selected
  option is readable regardless of `core.css`.
- **Heap / poll-task stack (decisão 2026-12-08)** — o stack da tarefa de poll está em
  **16 KB internos** e fica assim: foi o valor que provou 5 ciclos sem reboot (o de 6 KB
  rebentava no 2.º poll, durante o flush do `.chart`). A tabela de dispositivos (9,7 KB) já
  saiu do `.bss` para PSRAM e o documento de 32 KB da secção é PSRAM, por isso o saldo face ao
  estado anterior é ≈ +0,3 KB. **Só quando houver pressão de heap**: (1) tirar o CSV (SD+LittleFS)
  e o flush do chart da tarefa de poll, passando-os à tarefa de SD; (2) e só depois pôr o stack
  do poll em PSRAM (`xTaskCreateStaticPinnedToCore` + `heap_caps_malloc(MALLOC_CAP_SPIRAM)`),
  libertando os 16 KB — nunca com I/O de flash a correr numa stack externa. Backlog: MODBUS-9.
- **Device table in PSRAM** — `g_modbusDevices` is 4 × `sizeof(ModbusDevice)` =
  **9728 B** with 32 registers/device, and it is plain data (no DMA, no ISR): it is
  now allocated once with `heap_caps_calloc(..., MALLOC_CAP_SPIRAM)` in
  `modbusDevicesInit()` (`modbus_runtime.cpp`), with a `calloc` fallback to internal
  RAM on a board without PSRAM, and it logs which sink it got. Every caller indexes
  the pointer, so no call site changed; the one `memset` uses
  `MODBUS_MAX_DEVICES * sizeof(ModbusDevice)`.
- **Bodies of POST routes** — the routes use the repo's established callback
  accumulator (`static String body`, clear on `index==0`, handle+send on
  `index+len==total`). A request-scoped `_tempObject` variant was tried and reverted:
  on this AsyncWebServer the final handler can run before the last chunk, which
  truncated large configs.
- **Big config saves** — the body-accum POST routes relied on `index/total` to know when a body
  was complete, so a split body (any config with more than ~4 registers) could never finish
  (curl timeout) or arrived truncated (`success:true` with `devices:[]` / 6 of 16 regs). All six
  routes now use the ESPAsyncWebServer pattern: each chunk is appended to a request-scoped
  `String` in `request->_tempObject` (capped at 32 KB), and the request handler parses it once
  the last chunk has arrived. No shared static, no completion guesswork.
- **Saved strings were dangling** — `POST /api/modbus/config` stored `const char*` values
  borrowed from the request JSON (`name`, `tcpHost`, `label`, `unit`, `rtu_parity`) into the
  persistent config document. The request document is freed before the deferred save, so the
  file came out with NUL/garbage (`tcpHost` empty after reboot, parity "\u0000"). All five are
  now copied through `String()`. This is why a saved device looked fine in RAM (pointer still
  alive) and broke after the next reboot.

Proof: `tests/native/test_modbus_block.cpp` (7 cases / 96 assertions, grouping, gaps,
overlap, 32-bit widths, per-FC split, cap).
