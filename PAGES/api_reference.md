# API Reference — `/api-reference`

> Reference for the **API reference page**: purpose, layout, data source and filtering. Written for humans and AI agents.

---

## 1. Objective

Browsable catalog of the HTTP API endpoints that exist in the **built pack**. Each row shows the API name and a clickable route link (GET rows also fetch/expand the response inline). The list is pack-specific: only endpoints whose feature flags are enabled for that pack are emitted.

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
| Home link | `SYSTEM_SECTION_API_REF_BUTTON` in `chatgpt/src/webpages/renderers/home_page_renderer.h`, placed before Firmware Update (OTA); shown when `ENABLE_API_REFERENCE_PAGE==1` (including PACK_P4_MODBUS) |
| Auth | WiFi: `ensureBasicAuth` + `allowHtmlClient` |
| Caching | `Cache-Control: no-cache, no-store, must-revalidate`, no ETag |

Renderer order: shell (`streamPageShellStart`) → `<script>var _AR=[...]</script>` (compile-time, pack-filtered) → `API_REFERENCE_PAGE` (HTML + inline JS) → auto-JS footer → shell end (`chatgpt/src/webpages/renderers/api_reference_renderer.h`).

---

## 3. Layout

```
div.page.api-reference > div.wrap
 ├ div.actions.nav-inicio > a.btn[href='/'][data-i18n='btnHome']  ← first child
 ├ H1 "🔍 API Reference"  [data-i18n='apiRefTitle']  (English fallback)
 ├ p#apiCount[data-i18n='apiRefCount']  (count follows board language)
 ├ div.api-tabs       (only when total rows > 12 — one compact .api-tab per group/chunk)
 ├ div.api-body       (one .api-panel per group; 'on' class = visible)
 │   └ div.api-list > div.api-row-wrap*  (one per endpoint)
 │       └ div.api-row
 │           ├ span.m.g|p|d     (GET|POST|DEL badge)
 │           ├ span.api-name    (i18n name, fallback English)
 │           └ a.api-route      (clickable /api/... or /cam/... link)
 └ <script>  (builds rows from window._AR; GET rows fetch pretty JSON inline)
```

The list is **vertical**: every line is one API — name plus a clickable endpoint link.
No tables, no `<details>`, no runtime `_F` feature hiding. The data is emitted at
compile time by `api_reference_renderer.h` from the single matrix in
`api_reference_data.h` (26 sections, 389 rows; all `/api` routes in
`route_registry_api.cpp` plus static routes such as `/api/status` and
`/api/firmware-upload`). Section counts match their row arrays exactly — the
renderer iterates by that count, so stale counts would silently drop endpoints. Only rows whose feature flag is enabled in the built pack
are emitted into `window._AR`.

When a pack has more than ~12 rows, groups are shown as tabs (`.api-tab` +
`.api-panel`). Any single section with more than 12 rows is split into 12-row chunks
named `Section (1)`, `Section (2)`, …; the rest stay one tab per section.

---

## 4. Inputs / buttons

No form inputs (`<input>`/`<select>`/submit). All interaction:

| Control | Behaviour |
|---|---|
| 🏠 Home link (`btnHome`) | link `/` — first child of `.wrap` |
| `.api-tab` button | switch visible `.api-panel` (only rendered when `total > 12`); compact TDK-style rectangular button (no pill), overrides core.css `!important` |
| `.api-route` link (GET) | `preventDefault` → `fetch(route,{cache:'no-store'})` → pretty-printed JSON (raw-text fallback) shown in `<pre class="api-pre">`; click again toggles; on network error opens route in new tab |
| `.api-route` link (POST/DEL) | shows a pretty-printed method/URL note inline (no accidental write) and keeps the route available |

---

## 5. Client-side logic (inline JS in `page_api_reference_asset.h`)

- **Source of truth** — `window._AR = [ {k,t,rows:[{m,p,k,n}]} ]`, injected by the
  renderer. `m` is `G`/`P`/`D`, `p` the route, `k` the i18n key, `n` the English name.
- **Row builder** — for each section, build `.api-row` with method badge, i18n name
  (`data-i18n`) and `<a class="api-route">`. No arrow functions (project rule).
- **Grouping** — `useTabs = total > 12`. Sections with >12 rows are chunked into
  12-row groups; tabs are created only in tab mode. Non-tab mode shows simple section
  headings.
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

No dedicated JSON endpoint. The list is compile-time data from
`api_reference_data.h`, not generated at runtime from `route_registry_api.cpp`.
Runtime fetch issued by the page: `GET <any GET route>` when its link is clicked
(no base-URL bootstrap anymore — links use the route directly).

---

## 7. Persistence

Stateless reference page: no saves, no NVS, no LittleFS, no config sections. GET
clicks are read-only probes; POST/DEL are links only.

---

## 8. Runtime engine (compile-time filtering)

`streamApiReferencePage()` iterates `API_SECS` and `apiFeatOn(feat)` in
`api_reference_data.h`; each enabled section emits only its enabled rows as
`var _AR=[...]`. Feature helpers use the real firmware macros (IR/weather/sniffer/
CAN/dualfile/TDK/Touch7/USB-server/Unikon/Bricon/buzzer/IPG/FTP plus
RS232/sensor/SD/Modbus/GRBL/Camera/Audio). The renderer has no `PACK_P4_MODBUS`
exclusion; the home button is emitted for all packs when
`ENABLE_API_REFERENCE_PAGE==1`.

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
`/api/ir/*` + `/api/weather/*`, P4_MODBUS-like shows `/api/net-sniffer/*`, and tab
rendering for >12 rows. Full suite: `node tests/web/run_all.js` — all green;
`python3 tests/web/audit_i18n.py` — exit 0.

---

## 11. Source map

| Concern | File |
|---|---|
| Page HTML/CSS/JS (PROGMEM) | `chatgpt/src/webpages/assets/page_api_reference_asset.h` |
| Renderer + `_F` injection | `chatgpt/src/webpages/renderers/api_reference_renderer.h` |
| WiFi route | `chatgpt/src/webpages/routes/web_routes_core.cpp:273-292` |
| Ethernet route | `chatgpt/src/ethernet_bootstrap_routes.h:231-237` |
| Ethernet shared wrapper | `chatgpt/src/web_shared_pages.cpp:260`, `chatgpt/src/web_shared_pages.h:71` |
| Ground-truth endpoint list | `chatgpt/src/webpages/routes/route_registry_api.cpp` (327 entries: 173 GET + 154 POST, 274 under `/api`) |
| Flag default | `chatgpt/src/config_defaults.h:102-103` (local override `chatgpt/user_config.h:285`) |
| Home entry point | `chatgpt/src/webpages/renderers/home_page_renderer.h:412` |
| Manifests (self-test / test contract) | `chatgpt/src/webpages/handlers_unified/selftest_handler.cpp:160`, `.../test_manifest_handler.cpp:291` |
| i18n strings | `chatgpt/src/languages/lang_en_ui.h` + `lang_pt_ui.h` (`apiRef*` block, 209 keys each) |
| Flag sanity test | `tests/native/test_config_defaults.cpp:35` |
