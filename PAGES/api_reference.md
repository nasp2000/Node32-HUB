# API Reference — `/api-reference`

> Reference for the **API reference page**: purpose, layout, data source and filtering. Written for humans and AI agents.

---

## 1. Objective

Browsable catalog of the HTTP API endpoints that exist in the **built pack**. Each row shows the API name and a clickable route link (GET rows also fetch/expand the response inline). The list is pack-specific: only rows whose feature flags are enabled **and** whose `method + path` is actually registered in the current build are emitted (via `isRouteRegistered()`).

---

## 2. Access & routing

| Item | Value |
|---|---|
| Page URL | `GET /api-reference` |
| Feature flag | `ENABLE_API_REFERENCE_PAGE` (`chatgpt/src/config_defaults.h`, default `1`); enabled per-pack in `chatgpt/user_config.h` / pack headers as needed |
| WiFi server | `chatgpt/src/webpages/routes/web_routes_core.cpp` (`/api-reference`, `/api-reference/`, GET) |
| Ethernet (W5500) | `chatgpt/src/ethernet_bootstrap_routes.h` → `streamSharedApiReferencePage()` (`chatgpt/src/web_shared_pages.*`) |
| Renderer | `chatgpt/src/webpages/renderers/api_reference_renderer.h` (`streamApiReferencePage`) |
| Data matrix (single source) | `chatgpt/src/webpages/renderers/api_reference_data.h` (`ApiSec`/`ApiRow` + `apiFeatOn()`) |
| Page fragment | `chatgpt/src/webpages/assets/page_api_reference_asset.h` |
| Home link | `SYSTEM_SECTION_API_REF_BUTTON` in `chatgpt/src/webpages/renderers/home_page_renderer.h`, placed before Firmware Update (OTA); shown when `ENABLE_API_REFERENCE_PAGE==1` (including PACK_NODE32_TCP) |
| Auth | WiFi: `ensureBasicAuth` + `allowHtmlClient` |
| Caching | `Cache-Control: no-cache, no-store, must-revalidate`, no ETag |

Renderer order: shell (`streamPageShellStart`) → `<script>var _AR=[...]</script>` (pack-filtered by feature flags and registered-route presence) → `API_REFERENCE_PAGE` (HTML + inline JS) → auto-JS footer → shell end (`chatgpt/src/webpages/renderers/api_reference_renderer.h`).

---

## 3. Layout

```
div.page.api-reference > div.wrap
 ├ div.actions.nav-inicio > a.btn[href='/'][data-i18n='btnHome']  ← first child
 ├ H1 "🔍 API Reference"  [data-i18n='apiRefTitle']  (English fallback)
 ├ p#apiCount[data-i18n='apiRefCount']  (count follows board language)
 ├ div.api-tbs       (only when total rows > 12 — one compact .api-tb per section)
 ├ div.api-body       (one .api-panel per group; 'on' class = visible)
 │   └ div.api-list > div.api-row-wrap*  (one per endpoint)
 │       └ div.api-row
 │           ├ span.m.g|p|d     (GET|POST|DEL badge)
 │           ├ span.api-name    (i18n name, fallback English)
 │           └ a.api-route      (clickable /api/... or /cam/... link)
 └ <script>  (builds rows from window._AR; GET rows fetch pretty JSON inline)
```

The list is **vertical**: every line is one API — name plus a clickable endpoint link.
No tables, no `<details>`, no runtime `_F` feature hiding. The data is emitted by
`api_reference_renderer.h` from the single matrix in
`api_reference_data.h` (27 sections, 389 rows). Section counts match their row arrays
exactly — the renderer iterates by that count, so stale counts would silently drop
endpoints. Only rows whose feature flag is enabled in the built pack **and** whose
method+path is registered at runtime (`isRouteRegistered()` in
`route_registry_api.cpp`) are emitted into `window._AR`, and tab counts are computed
from those visible rows only.

When a pack has more than ~12 rows, groups are shown as tabs (`.api-tb` +
`.api-panel`), one tab per section (full label, wrapping, no chunking).

---

## 4. Inputs / buttons

No form inputs (`<input>`/`<select>`/submit). All interaction:

| Control | Behaviour |
|---|---|
| 🏠 Home link (`btnHome`) | link `/` — first child of `.wrap` |
| `.api-tb` button | switch visible `.api-panel` (only rendered when `total > 12`); compact TDK-style rectangular button (no pill), overrides core.css `!important` |
| `.api-route` link (GET) | `preventDefault` → `fetch(route,{cache:'no-store'})` → pretty-printed JSON (raw-text fallback) shown in `<pre class="api-pre">`; click again toggles; on network error opens route in new tab |
| `.api-route` link (POST/DEL) | shows a pretty-printed method/URL note inline (no accidental write) and keeps the route available |

---

## 5. Client-side logic (inline JS in `page_api_reference_asset.h`)

- **Source of truth** — `window._AR = [ {k,t,rows:[{m,p,k,n}]} ]`, injected by the
  renderer. `m` is `G`/`P`/`D`, `p` the route, `k` the i18n key, `n` the English name.
- **Row builder** — for each section, build `.api-row` with method badge, i18n name
  (`data-i18n`) and `<a class="api-route">`. No arrow functions (project rule).
- **Grouping** — `useTabs = total > 12`. When active, one compact tab button per
  section (all rows of that status/section together). Non-tab mode shows simple
  section headings.
- **i18n** — names/sections use `data-i18n`; count uses `apiRefCount` (`{n}`) and
  tab/heading labels are refreshed from `window._lang` on `data-i18n-ready`, so the
  page follows the board language setting.
- **Click-to-test** — GET links `fetch` with `{cache:'no-store'}` and render a
  pretty-printed JSON response (`JSON.stringify(JSON.parse(t),null,2)`, raw fallback)
  inline in a `<pre>`; errors fall back to `window.open`. POST/DEL show a pretty
  method/URL note (no accidental write).
- **auto.js exemption** — the firmware-version hard-reload check skips this page and
  `/status` (`chatgpt/src/webpages/auto_js.h`).

---

## 6. Server API

No dedicated JSON endpoint. The list comes from the static matrix in
`api_reference_data.h`, filtered at render time against the live registration
tables in `route_registry_api.cpp` (`s_routes`, `s_pageGet`, `s_presence`, plus the
six Ethernet bootstrap GETs when `ENABLE_ETHERNET==1`). Manual `server.on()` routes
in the matrix call `registerRoutePresence()` next to their registration.
Runtime fetch issued by the page: `GET <any GET route>` when its link is clicked
(no base-URL bootstrap anymore — links use the route directly).

---

## 7. Persistence

Stateless reference page: no saves, no NVS, no LittleFS, no config sections. GET
clicks are read-only probes; POST/DEL are links only.

---

## 8. Runtime engine (feature + registration filtering)

`streamApiReferencePage()` iterates `API_SECS` and `apiFeatOn(feat)` in
`api_reference_data.h`; each enabled section emits only rows passing both
`apiFeatOn(row.feat)` and `apiRowRegistered(row.method, row.route)` →
`isRouteRegistered()` (`route_registry_api.cpp`), as `var _AR=[...]`. Feature
helpers use the real firmware macros (IR/weather/CAN/dualfile/TDK/Touch7/
USB-server/Unikon/Bricon/buzzer/IPG/FTP plus RS232/sensor/SD/Modbus/GRBL/Camera/
Audio). Gates follow registration guards, not legacy assumptions: `/api/serial-monitor`
is `F_NONE` (monitor page, not `ENABLE_SNIFFER`); `apiRefSecSdcard` has gate `F_NONE`
so flash/PSRAM file APIs show without an SD card (only the 2 SD-hardware rows keep
`F_SDCARD`); `F_SENSORS` also opens for `ENABLE_BH1750` or `ENABLE_RS232_CHARTS`
so `/api/chart-caps` + sensor-chart session routes show in chart-only packs.
The renderer has no `PACK_NODE32_TCP` exclusion; the home button is emitted
for all packs when `ENABLE_API_REFERENCE_PAGE==1`.

Heap/PSRAM: `_AR` JSON is assembled into a PSRAM-backed `ApiRefPrintBuf`
(`heap_caps_malloc` SPIRAM, fallback heap, grows by realloc) and written in one
chunk, avoiding many tiny chunked `Print` writes. The page fragment itself stays in
PROGMEM.

---

## 9. i18n keys

`apiRefSec*` (section titles) and `apiRefDesc*` (row names) exist in both
`chatgpt/src/languages/lang_en_ui.h` and `lang_pt_ui.h` (EN/PT pairs). The matrix
carries the key on every section/row; the asset sets `data-i18n` on `.api-name` and
section headings and falls back to the English `n`/`t` text when a key is missing.
Home uses `btnHome`; title uses `apiRefTitle`. `audit_i18n.py` reports the full set
in sync (no new keys missing).

---

## 10. Tests & verification

`tests/web/test_api_reference.js` (jsdom) asserts RS232 excludes GRBL/camera/modbus/
radio/proximity/IR/weather/sniffer/TDK/Touch7, waveshare shows proximity+modbus,
CNC shows GRBL, radio shows radio, Node32-IR-like matrix shows
`/api/ir/*` + `/api/weather/*`, Node32-TCP-like shows `/api/net-sniffer/*`, tab
rendering for >12 rows, and a cam-m regression that parses the pack flags plus
`#if` guards around every registration and renders `_AR` with presence filtering
(no email/OEE/inactivity/proximity/GRBL/RS232 rows; enabled camera/FTP rows kept,
FTP rows in their own `apiRefSecFtp` section so no Email tab appears; 85 visible
rows / 9 tabs; `/api/serial-monitor` present; SD/file rows present without SD card;
tab counts equal visible rows). Native: `tests/native/test_route_registry.cpp`
covers presence dedup/cap/exact method+path. Full suite: `node tests/web/run_all.js`;
`python3 tests/web/audit_i18n.py` — exit 0.

---

## 11. Source map

| Concern | File |
|---|---|
| Page HTML/CSS/JS (PROGMEM) | `chatgpt/src/webpages/assets/page_api_reference_asset.h` |
| Renderer + feature/registration filter | `chatgpt/src/webpages/renderers/api_reference_renderer.h` |
| WiFi route | `chatgpt/src/webpages/routes/web_routes_core.cpp:273-292` |
| Ethernet route | `chatgpt/src/ethernet_bootstrap_routes.h:231-237` |
| Ethernet shared wrapper | `chatgpt/src/web_shared_pages.cpp:260`, `chatgpt/src/web_shared_pages.h:71` |
| Ground-truth endpoint registry | `chatgpt/src/webpages/routes/route_registry_api.{h,cpp}` (`registerApiRoute`, `registerPageGet`, `registerRoutePresence`, `isRouteRegistered`) |
| Flag default | `chatgpt/src/config_defaults.h:102-103` (local override `chatgpt/user_config.h:285`) |
| Home entry point | `chatgpt/src/webpages/renderers/home_page_renderer.h:412` |
| Manifests (self-test / test contract) | `chatgpt/src/webpages/handlers_unified/selftest_handler.cpp:160`, `.../test_manifest_handler.cpp:291` |
| i18n strings | `chatgpt/src/languages/lang_en_ui.h` + `lang_pt_ui.h` (`apiRef*` block, 209 keys each) |
| Flag sanity test | `tests/native/test_config_defaults.cpp:35` |

## Home button visibility (2026-12-24)
- The 🔌 API Reference button on the home page is **hidden by default**. Enable it in **Access → Home Page → Show API Reference button on the home page** (`system.api_reference_enabled`). The `/api-reference` route remains directly accessible.


## RTC config fields (2026-12-24)
- `GET /api/config?section=system` adds `rtc_configurable` (boolean capability of the build), `rtc_enabled` and `rtc_model` (`1` DS3231/KS0039, `2` DS1307, `3` PCF8563). `POST /api/config` accepts `rtc_enabled_present`/`rtc_enabled` and `rtc_model`; `POST /api/datetime-set` writes the enabled RTC. Pin wiring lives only in `PINOUT.html`.

## Sniffer daily CSV diagnostics (2026-12-26)
- `/api/net-sniffer/status`: adds `csv_daily_rule`, `csv_daily_symbol`, `csv_daily_throttled`, `csv_daily_clock_skip`, `csv_last_daily`.
- `/api/net-sniffer/values`: each row adds `re` (raw enabled), `ds` (0 none / 1 rule / 2 symbol), `rdy`/`ddy` (due flags), `rwt`/`dwt` (wait ms), and when daily: `dly`, `du`, `dsv`.
- `/api/net-sniffer/config`: `auto_rule_new_symbols` (bool, default false).
- `/api/net-sniffer/reset`: documented in the matrix (route existed since 2026-12-23).
