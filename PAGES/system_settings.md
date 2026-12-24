# System Settings — `/printer` (tabs: System / Language+NTP / Storage / Display*)

> One-stop reference for **System Settings**: device name, mDNS, language and
> timezone/NTP (one tab), **Storage** (the old `/sdcard` page) and **Display**
> (*only when the pack has a screen, `ENABLE_LCD_SCREEN==1`). The first three tabs post to
> `/api/config` with `section=system`; Storage posts to
> `/api/sdcard-config-save` (`/config/sdcard.json`); Display posts to
> `/api/display` and stores its keys in the same `system` section.

> Screenshot: `desktop/printer.png` (1440 × 940, harness render — four-tab bar
> with the System tab selected; Storage is `/printer#storage` and Display
> `/printer#display`, both captured by the same harness with that hash). Built
> from the shipped markup by `tests/web/build_desktop_shots.py printer`.
> Index and proof in `desktop/README.md`.

## 1. Objective

Device-level settings central to the hub identity, scheduling and data path,
edited from one page with up to five tabs: network name (`system_name`),
mDNS/Bonjour advertisement (`mdns_enabled`), UI/email language
(`system_language`), local timezone (`timezone`), NTP server (`ntp_server`),
the storage settings (active/format/email/buffer write, auto cleanup) and — on
packs with a panel — the display settings (brightness, rotation, lines,
content). All values must survive a reboot.

## 2. Access & routing

- Page: `GET /printer` (`web_routes_core.cpp` → `printer_page_renderer.h`).
- Tabs: **System** (`sec-system`), **Language+NTP** (`sec-language`: language
  selector, then the timezone/NTP block under a divider), **Storage**
  (`sec-storage`) and **Display** (`sec-display`, only printed when
  `ENABLE_LCD_SCREEN==1`; the engine hides a button whose panel is not in the
  DOM). The bar is real markup
  (`#sett-tabs`, `data-i18n='settTab*'`); the engine in
  `printer_page_renderer.cpp` only toggles `hidden` + `aria-selected` and mirrors
  the choice in the URL hash (`/printer#storage`). With `ENABLE_PAGE_SDCARD=0`
  the storage panel is not printed and the engine hides its button.
- The system form HTML lives in `page_printer_asset.cpp` (`#printer-form`). It
  POSTs to `/api/config` with a hidden `section=system`. The Storage panel is
  streamed from `fragments_storage_asset.cpp` **after** `</form>`, so its fields
  never ride the system POST and Enter in a storage field cannot save system
  settings.
- `/sdcard` (old URL) answers **302 → `/printer#storage`** on both transports
  (`web_routes_storage.cpp`, `ethernet_bootstrap_routes.h`). The Home section
  has a single **System Settings** tile — the separate "Configure Storage"
  shortcut was removed (T59).
- `/api/display` exists only in screen builds (`web_routes_display.cpp`); a
  no-screen build answers 404, like the tab.
- Read-back: `GET /api/config?section=system` (also present in the page's
  `loadCurrentConfig()` JS).
- Handler: `chatgpt/src/webpages/handlers_unified/config_handler.cpp`
  (`handleConfigPost` + the `section == "system"` GET branch).

## 3. Layout

Tab bar (`page_printer_asset.cpp`), then one panel per tab. The System and
Language panels both live inside `#printer-form`:

| Panel | Field | Control |
|---|---|---|
| System | `system_name` | text input (`id=system_name`), placeholder `Node32-HUB`, 100% width |
| System | `mdns_enabled` | checkbox `id=mdns_enabled` + hidden `mdns_enabled_present=1` |
| Language | `system_language` | select `id=system_language` (`pt`/`en`) |
| Language | `timezone` | select `id=timezone_select` |
| Language | `ntp_server` | select `id=ntp_server` — under the `settNtpTitle` divider, inside `#sec-language` (one tab, not two) |

Followed by the system Save row (`#sett-save-row`), hidden while the Storage or
Display tab is active (those panels carry their own Save). The Storage panel is the
former `/sdcard` body: status card (`#sd_info`, Mount/Unmount/Refresh,
`#sd_msg`), save-data table (`sd_active`, `sd_format`, `sd_email`,
`sd_write_pause_ms`), auto-cleanup table (`sd_cleanup_threshold`,
`sd_keep_days`) and `#sd_save` — documented in `microsd_card.md`.

### 3.1 Display tab (only with a screen)

Streamed from `fragments_display_asset.cpp` inside `#sec-display`. Two columns
(one on phones): controls on the left, the panel preview on the right.

| Control | id | Applies when |
|---|---|---|
| Brightness 10–100 % | `disp_brightness` | always (OLED contrast, Touch7 backlight) |
| Rotation 0° / 180° | `disp_rotation` | `SCREEN_TYPE != 3` (I2C OLED; the RGB panel is fixed) |
| Lines: Network / Uptime / Cards | `disp_line1..3` | `SCREEN_TYPE 1` (generic 3-line) and `SCREEN_TYPE 3` (Touch7 `showStatus`) |
| Content: all cards / primary card only | `disp_content` | when the view prints line 3 (`screenViewConsumesCards()`) |
| Line content: Line 1 / 2 / 3 source (multi-select, up to 4 fields) | `disp_src1..3` | every pack; `cards` only where the view prints line 3; fields join in option order with `" | "` |
| 24-hour clock | `disp_clock24` | every pack |
| Card rotation 5 / 10 / 20 s | `disp_cards_seconds` | every pack (the line-3 cycle) |
| Scroll long lines | `disp_scroll` | `SCREEN_TYPE != 3` (marquee exists on the line-based templates) |
| Night brightness: on, from/to hour, level | `disp_night_on` / `disp_night_start` / `disp_night_end` / `disp_night_brightness` | `SCREEN_TYPE != 3` (the 7" backlight is owned by BH1750/auto) |
| Theme (6) and clock style (5) | `disp_theme` / `disp_clock` | `SCREEN_TYPE 3` (Touch7 `touch7ConfigManager`) |

The capability flags come from the firmware (`screen_can_*()` in
`screen/screen_capabilities.h`), so the page never offers a dead switch; the
script hides a row whose cap is false. Rows are flex boxes, so the fragment
adds `#sec-display [hidden]{display:none!important}` — the UA `[hidden]` rule
alone loses to `display:flex` (T62: Theme/Clock showed on a 0.96" OLED). **A disabled line is blanked, not
removed** — the template keeps its row positions, so the layout stays balanced
(the same rule the 0.96" view already follows).

The preview is **text**: `GET /api/display` returns the last rendered line
1/2/3 (fixed buffers in `ScreenPreviewText`) and the page draws them in a
monospace panel with the profile's aspect ratio. No framebuffer, no bitmap, no
per-cycle allocation; brightness dims and rotation flips the panel in CSS, and
the line toggles hide rows locally. Defaults (100 %, 0°, all lines, all cards)
reproduce the previous fixed behaviour exactly.

Brightness is the panel contrast, not a software dimmer: 10 % = contrast 25,
100 % = 255 (`screenBrightnessToContrast()`). No `oled.dim()` is used — it
rewrites the same register and would cancel the value (T60 bug).

**Line content model.** Each line has a source: `auto` (the template's own
line) or a field — `clock`, `date`, `ip`, `ssid`, `signal`, `uptime`, `heap`,
`storage`, `cards`, plus the pack's own measurements: `temp`/`hum`/`press`
(AHT20+BMP280), `gas` (MQ135) and `tdk` (TDK-Lambda voltage/current). The status render computes the field set once per cycle into
fixed buffers (`screen/screen_fields.h`, `ScreenFieldValues`) and
`screenLineSourceValue()` swaps a line in place; `auto` keeps the template line.
`GET /api/display` ships the fields **and** the template lines (`preview.a1..a3`),
so the page previews a source change locally from the same values the device
uses (no extra request, no device rendering). To add a field: add an id to
`ScreenLineSource`, fill its buffer in `showStatusScreen()` (or
`screenFillPackFields()` for a module value), add an `<option>` and the
`dispSrc*` label. A build without the module leaves the buffer empty and the
page hides that option — no per-pack list to maintain.

Night brightness uses the night level as-is between the two hours (wrap
supported, end exclusive; `screenScheduledBrightness()`); it is re-evaluated at
boot and once a minute (`applyScheduledBrightness()`, NTP-synced clock only).
The preview refreshes only on demand (`#disp_refresh` → `GET /api/display`; no
automatic poll, no request unless the button is pressed). Cadence feeds the same
`ScreenManager` rotation tick used by the status screen, and the scroll toggle
drives `ScreenManager::setScrollEnabled()`.

The tab bar is compiled server-side: `Display` only with `ENABLE_LCD_SCREEN==1`
(`PAGE_PRINTER_TAB_DISPLAY`) and `Storage` only with `ENABLE_PAGE_SDCARD==1`
(`PAGE_PRINTER_TAB_STORAGE`), matching the panels. Packs without a display never
receive the Display button in the HTML.

## 4. Inputs

- `system_name` — free text, server strips control chars.
- `mdns_enabled` — checkbox value `1` when checked (absent when unchecked).
- `system_language` — `pt` or `en`; on change the page calls `setupLanguage()`.
- `timezone` — POSIX timezone string (e.g. `WET0WEST,M3.5.0/1,M10.5.0`).
- `ntp_server` — hostname (e.g. `pool.ntp.org`).
- `disp_brightness` — 10..100 (default 100).
- `disp_rotation` — `0` or `2` (0°/180°; other values are clamped to 0).
- `disp_line1/2/3` — booleans (default true).
- `disp_content` — `all` (default) or `primary`.
- `disp_cards_seconds` — `5` (default), `10` or `20`.
- `display_line1_source` / `display_line2_source` / `display_line3_source` —
  `auto` (default) or `clock`, `date`, `ip`, `ssid`, `signal`, `uptime`,
  `heap`, `storage`, `cards`.
- `display_clock_24h` — boolean (default true).
- `disp_scroll` — boolean (default true).
- `disp_night_enabled` — boolean (default false); `disp_night_start` 20,
  `disp_night_end` 8, `disp_night_brightness` 30 (10..100).
- Touch7 only: `theme` 0..5, `clock` 0..4 (written to `/config/touch7.json`).

## 5. Buttons

One **Save** action via the form submit (System/Language/NTP). Storage has its
own Save (`#sd_save`) and Display its own (`#disp_save`, `POST /api/display`);
the system Save is hidden while either of those tabs is active.

## 6. Client-side logic (inline JS in `page_printer_asset.cpp`)

- `loadCurrentConfig()`: `GET /api/config?section=system` fills
  `timezone_select`, `ntp_server`, `system_name`, `mdns_enabled` checkbox and
  `system_language`. mDNS read default: `true`.
- `updateMdnsAddr(name)`: live gadget mapping `system_name` → `.local` address.
- `DISPLAY_TAB_SCRIPT` (`printer_page_renderer.cpp`): `GET /api/display` on load,
  when the Display tab is opened and after a save; fills the controls, hides the
  rows the caps deny, draws the preview text and applies brightness/rotation/
  line visibility locally. `POST /api/display` sends `{brightness, rotation, l1,
  l2, l3, content}`; the response message lands in `#disp_msg`.

## 7. Server API — `/api/config`

### `GET /api/config?section=system`

`config_handler.cpp:184-187` returns:
`system_name`, `system_language`, `mdns_enabled` (from `getMdnsEnabled()`,
default `true` when unset) and an `ntp` object with `server`/`timezone`
(read from the NtpManager in-memory values).

### `GET`/`POST /api/display` (screen builds only)

- `GET` → `{ok, profile, w, h, textSize, brightness, rotation, lines:{l1,l2,l3},
  content, cardsSeconds, scroll, night:{on,start,end,brightness}, theme, clock,
  sources:{l1,l2,l3}, clock24h, fields:{clock,date,ip,ssid,signal,uptime,heap,
  storage,card,temp,hum,press,gas,tdk} (a field the build cannot measure is an
  empty string), caps:{rotation,lines,content,night,theme,scroll},
  preview:{valid,cards,l1,l2,l3,a1,a2,a3}}` (l1..l3 = resolved lines, a1..a3 =
  the template's own lines, so the page can preview `auto`).
  (`theme`/`clock` are the Touch7 values; `caps.night` is false on the RGB panel).
  Built in a stack buffer by `screenPreviewJson()` (`screen/screen_preview.h`);
  `"`/`\` escaped, control bytes flattened, always NUL-terminated.
- `POST` → partial save: `brightness` (int), `rotation` (0/2), `l1/l2/l3`
  (bool), `content` (`all`/`primary`), `cardsSeconds` (5/10/20), `scroll`
  (bool), `night:{on,start,end,brightness}`, `sources:{l1,l2,l3}` (comma
  separated ids, max 4; `auto` keeps the template line),
  `clock24h` (bool), `theme` (0..5) and `clock` (0..4, Touch7 only, validated
  by `touch7ThemeValid`/`touch7ClockValid`).
  Invalid JSON → 400 `apiJsonInvalid`;
  a non-int brightness/rotation → 400 naming the field. Applies
  `screenManager.applyDisplaySettings()` and `saveSection("system")`.

### `POST /api/config` (`section=system`)

Applies (only fields present in the body):

| Field | Setter | Notes / fixes |
|---|---|---|
| `system_name` | `setSystemName()` | control chars stripped |
| `mdns_enabled` | `setMdnsEnabled()` | **was gated on hidden marker `mdns_enabled_present`** — direct API calls without the marker silently lost the value (reboot → default `true`). **Fixed 2026-08-30:** the key `mdns_enabled` itself (or the legacy marker) triggers the branch; a marker-only body with no value no longer disables mDNS. `config_handler.cpp:245-255` |
| `system_language` | `setSystemLanguage()` + `setupLanguage()` | |
| `timezone`/`ntp_server` | `setNtpTimezone()`/`setNtpServer()` → `ntpManager.set…` | mark the NtpManager dirty only |
| `emulation|tput|…` | printer fields | |

After applying, the handler:
- calls `configTzTime(timezone, server)` when NTP was touched, and now also
  **`ntpManager.save()`** — before this fix no code ever called `save()`
  outside `begin()`, so timezone/server reverted to defaults after reboot.
- `saveSection("system")` for the section.
- if `telnet`/`unified_password` fields were present, also saves `telnet`/`wifi`.

## 8. Persistence (ConfigManager)

`/config/system.json` — written atomically by `saveSection("system")`, restored
in `loadFromLittleFS()` from `systemPageDoc` (kept in the final config-import
zone alongside the alerts import — see the pool-relocation note in
`inactivity_alerts.md`).

File format (top level):

```json
{
  "printer": { … },
  "system_name": "NASP-HUB",
  "system_language": "pt",
  "mdns_enabled": false,
  "system": {
    "serial_monitor_enabled": false,
    "heartbeat_enabled": true,
    "charts_page_enabled": true,
    …
  }
}
```

**Before 2026-08-30** `saveSection("system")` wrote only
`{printer, system_name, system_language}` and the load restored only those, so:
- `mdns_enabled` was never persisted (the `.29` failure `system.mdns_enabled`);
- the `config["system"]` subtree (`serial_monitor_enabled`, `heartbeat_*`,
  `charts_page_enabled`, `charts_exempt_sessions`) was only partially restored
  from `access.json`, so the system page fields did not survive.

**Fixed:** the save now adds `mdns_enabled` and a full `system` object
(filtered by `isSafeConfigJsonKey`), and the load restores both. Buffers for
this file follow the 2× worst-case rule: `sysDoc` and read-back
`systemPageDoc` are now 8192.

Display keys (screen builds only) live in the same file:
`config["system"]["display_brightness"]` (100), `display_rotation` (0),
`display_line1/2/3` (true) and `display_cards` (`all`). Defaults are written by
`initDefaults()` and backfilled by `ensureAllFieldsExist()`, so an OTA from a
build without the tab keeps the current behaviour.

Registers/DBs: getters read top-level `config["system_name"]`,
`config["mdns_enabled"]` (default `true`), `config["system_language"]`,
and the `config["system"]` subtree.

## 9. Runtime engine

- mDNS: `setupMdns()` registers `<system_name>.local` when `mdns_enabled`
  (default on).
- Timezone/NTP: `setupNtp()` on boot; `ntpManager.begin()` seeds
  `/config/ntp.json` on first boot; `NtpManager::save()` writes the same file
  atomically (`.tmp` → validate bytes>0 → rename) so page edits persist now.
- Language: `setupLanguage()` reloads the active language pack.
- Display: `screenManager.applyDisplaySettings()` runs at the end of
  `begin()` (after the panel is up) and again after the tab saves; it sets
  contrast/brightness and `oled.setRotation()` and loads the line/cards flags
  used by `showStatusScreen()`. Line toggles blank the strings before the
  template draws; `content=primary` calls `ScreenCardList::keepFirst()` before
  the rotation index, so the highest-priority card (OFFLINE/ALARM/main
  instrument) always stays.

## 10. i18n keys used on this page

**Added (full PT/EN coverage, `lang_en_ui.h` + `lang_pt_ui.h`):** the `disp*` family and `settTabDisplay` (T58), plus `settTabSystem/Language/Ntp/Storage` (T54). HTML fallback text is English; PT is served from the packs.

UI (`data-i18n`): `settTabSystem`, `settTabLanguage` ("Language / NTP"),
`dispSources`, `dispSrcLine1..3`, `dispSrcAuto/Clock/Date/Ip/Ssid/Signal/Uptime/Heap/Storage/Cards`,
`dispClock24`, `dispSrcTemp/Hum/Press/Gas/Tdk`,
`settTabStorage`, `settTabDisplay`, `dispTitle`, `dispBrightness`,
`dispRotation`, `dispLines`, `dispLine1..3`, `dispContent`,
`dispContentAll`, `dispContentPrimary`, `dispCadence`, `dispScroll`,
`dispNight`, `dispNightOn`, `dispNightFrom`, `dispNightTo`, `dispNightLevel`,
`dispTheme`, `dispTheme0..5`, `dispClock`, `dispClock0..4`,
`dispPreviewHint`, `dispSaving`,
`dispSaved`, `dispError`, `dispNetworkError`, `dispUnavailable`,
`settSysNameTitle`, `settMdnsLbl`, `printerTipSysName`,
`printerTipLang`, `printerTipTimezone`, `printerTipNtp`, plus the shared
`btnHome`/`loading`/save strings of the page. Runtime strings: `cfgSaved` family
from `config_handler.cpp`.

## 11. Review findings & improvement ideas

| # | Finding | Severity | Status |
|---|---|---|---|
| 1 | **mDNS toggle lost on direct API saves (`.29`).** Handler only read `mdns_enabled` when the hidden marker `mdns_enabled_present` was present; harness/direct calls without it lost the value. **Fixed:** key presence (or legacy marker) triggers the branch; value guarded so marker-only bodies don't force mDNS off. | High | **fixed** |
| 2 | **`mdns_enabled` never written to disk.** `saveSection("system")` wrote only printer/name/language; default `true` reappeared after reboot. **Fixed:** save+load now cover `mdns_enabled` + the full `config["system"]` subtree. | High | **fixed** |
| 3 | **Timezone/NTP never persisted (`.29`).** Setters only dirty the NtpManager; `ntpManager.save()` was never called outside `begin()`. **Fixed:** `handleConfigPost` calls `ntpManager.save()` when NTP touched; round-trip proven by `test_ntp_persist_real`. | High | **fixed** |
| 4 | **Save buffers < 2× worst case.** `sysDoc`/`systemPageDoc` were 4096 (now 8192); `recipDoc` 4096→8192, `schedDoc` 2048→4096, `saveSection("recipients"/"schedule")` write cap 4096→8192. | Medium | **fixed** |
| 5 | Checkbox loads mDNS read-only from the GET payload; a reboot with mDNS off and no POST leaves `mdns_enabled` unset → GET shows `true`. Expected as long as the toggle default is on. | Low | open |
| 6 | **The tab engine never ran.** `PRINTER_TABS_SCRIPT` was printed before the body and its IIFE looked for `#printer-form` at parse time (`null`), so `/printer` showed the three sections stacked; the labels were also hardcoded PT (`['Nome','Idioma','NTP']`) and the split relied on sniffing `border:2px solid #3b82f6` + an `h2`. **Fixed (T54):** explicit ids (`sec-system`/`sec-language`/`sec-ntp`/`sec-storage`), a markup tab bar with `data-i18n`, and an engine that waits for `DOMContentLoaded`, hides panels with `hidden`, hides the system Save on Storage and honours `#storage`. Tests: `tests/web/test_printer_tabs.js` (9 cases as of T59). | High | **fixed** |
| 7 | **Storage was a second page with its own shell** (`/sdcard`: nav, H1, same body), duplicating navigation and docs. **Fixed (T54):** one body (`fragments_storage_asset.cpp`) rendered as the Storage tab; `/sdcard` redirects. | Medium | **fixed** |
| 8 | **Storage descriptions were paragraphs** (7 lines, two of them repeating PSRAM volatility). **Fixed (T54):** one short line each (`sdInfoBuf`/`Active`/`Format`/`Email`/`Modes`/`Folder`), PSRAM folded into `sdInfoModes`; the native test pins "no `<br>`, under 120 visible chars". | Low | **fixed** |
| 9 | **No way to adjust the panel.** Brightness was fixed at `OLED_DEFAULT_BRIGHTNESS`, rotation had no control, and the status lines/cards could not be narrowed. **Fixed (T58):** Display tab with brightness/rotation/lines/content, applied at boot and on save; defaults reproduce the old behaviour. | High | **fixed** |
| 10 | **A pixel preview on the device would cost a framebuffer** (and LVGL already owns the Touch7 one). **Fixed (T58):** the preview is text — `ScreenManager` copies the last render into fixed buffers (`screen_preview.h`) and the page draws it; zero heap in the status loop, no bitmap. | Medium | **fixed** |
| 11 | **Per-pack options could become dead switches** (a fixed layout has no lines; the RGB panel cannot rotate). **Fixed (T58):** `screen/screen_capabilities.h` is the single compile-time answer used by the tab, the handler and the status core (`screenViewConsumesCards()` moved there). | Medium | **fixed** |
| 12 | **Language and NTP were two tabs for one form.** The language select and the timezone/NTP selects all post with `section=system` and share the same Save. **Fixed (T59):** the NTP block moved inside `#sec-language` under a divider; the `sec-ntp` panel and its `settTabNtp` button/key are gone (4 tabs). The Home "Configure Storage" tile was removed as well — storage is reached through System Settings; `/sdcard` still redirects. Tests: `test_printer_tabs.js` (9 cases, NTP inside the Language panel). | Low | **fixed** |
| 13 | **Brightness slider had no effect.** `setBrightness()` wrote `SSD1306_SETCONTRAST` and then called `oled.dim(brightness < 32)`, which rewrites the same register (0 or the library's 143) — every value >= 32 collapsed to 143 and low values went black. **Fixed (T60):** the contrast write is the only one; percent maps through `screenBrightnessToContrast()` (10 % = 25 … 100 % = 255). Tests: `test_display_preview` (mapping + the `dim()` call never returns). | High | **fixed** |
| 14 | **The panel had only a brightness slider.** **Added (T61):** card rotation cadence 5/10/20 s (the 6 s constant became `displayCardMs_`), scroll on/off (`setScrollEnabled`), night window (on + hours + level, applied once a minute from the NTP clock), Touch7 theme/clock exposed through the existing `touch7ConfigManager`, and the preview now refreshes every 5 s while the tab is visible only. Tests: `test_display_preview` (JSON fields + night window incl. midnight wrap), `test_display_tab` (controls, caps, save payload, 5 s poll only when visible). | Low | **fixed** |
| 15 | **Save answered "Invalid JSON" and nothing was stored** (the brightness looked dead for the same reason). The T61 body has ~21 members; `StaticJsonDocument<256>` returned NoMemory and the handler reported it as bad JSON. **Fixed (T62):** 768 bytes; a native guard pins the capacity. | High | **fixed** |
| 16 | **Capability rows stayed visible on the wrong panel.** `hidden=true` was set by the script, but the rows are `.disp-row{display:flex}` and a class rule beats the UA `[hidden]` rule — Theme/Clock appeared on the 0.96" OLED and the night block on the 7" panel. **Fixed (T62):** `#sec-display [hidden]{display:none!important}`; the web test asserts the computed `display` is `none`, not just the attribute. | Medium | **fixed** |
| 17 | **Lines were fixed to network/system/cards** — no clock, date or single field, and nothing pack-specific could be chosen. **Added (T63):** per-line source (`auto` or clock/date/ip/ssid/signal/uptime/heap/storage/cards), 24/12-hour clock, fields computed once per render and shipped to the page for a local preview; `cards` only where line 3 exists. Tests: `test_display_preview` (ids round-trip, resolution, JSON fields/a1..a3) and `test_display_tab` (source preview, auto restore, cards option capability). | Medium | **fixed** |
| 18 | **No pack measurements on a line.** **Added (T64):** `temp`/`hum`/`press` (AHT20+BMP280), `gas` (MQ135, corrected CO₂) and `tdk` (V/A) join the catalog, filled by `screenFillPackFields()` in `screen_cards_pack.h` next to the cards that already read the same values; stale sensor readings keep the `~` prefix. A field the build does not compile stays empty and the page hides its `<option>`, so HomeE32 sees the sensors, Node32-RS232 the PSU, and the others neither. Tests: `test_display_preview` (field values + resolver) and `test_display_tab` (option visible/hidden, pack field preview). | Medium | **fixed** |

## 12. Source map

| Concern | File |
|---|---|
| Page form + JS | `chatgpt/src/webpages/assets/page_printer_asset.cpp` |
| Storage panel | `chatgpt/src/webpages/assets/fragments_storage_asset.{h,cpp}` |
| Display panel | `chatgpt/src/webpages/assets/fragments_display_asset.{h,cpp}` |
| Display API | `chatgpt/src/webpages/handlers_unified/display_handler.{h,cpp}`, `web_routes_display.{h,cpp}` |
| Display options/caps | `chatgpt/src/screen/screen_capabilities.h`, `chatgpt/src/screen/screen_preview.h` |
| Page renderer + tab engine | `chatgpt/src/webpages/renderers/printer_page_renderer.{h,cpp}` |
| Config handlers | `chatgpt/src/webpages/handlers_unified/config_handler.cpp` |
| Routes | `web_routes_core.cpp` (`/printer`), shared `/api/config` registration |
| Config storage | `chatgpt/src/ConfigManager.{h,cpp}` (`saveSection("system")`, system import in `loadFromLittleFS`) |
| NTP persistence | `chatgpt/src/NtpManager.{h,cpp}` (`/config/ntp.json`) |
| Native tests | `tests/native/test_system_persist_real.cpp`, `tests/native/test_ntp_persist_real.cpp`, `tests/native/test_storage_settings.cpp`, `tests/native/test_display_preview.cpp` |
| Web tests | `tests/web/test_printer_tabs.js`, `tests/web/test_sdcard_feedback.js`, `tests/web/test_display_tab.js` |

| 9 | **Storage folder line described the pre-UID368 layout** ("System Name + date"), but a day file is now `<sys>/<sys>_<MODULE>_<DD-MM-YYYY>.<ext>` (LittleFS under `/data`). **Fixed (2026-12-02):** `sdInfoFolder` (EN+PT) and the fragment say `SystemName_MODULE_DD-MM-YYYY.ext in the system folder (/data on LittleFS)`, still one short line (<140 visible chars) so the T54 length test holds. | Low | **fixed** |

---

## Clock: manual date/time (2026-12-08)

The **Language / NTP** tab now has a **Data e hora** block (`#man_date`, `#man_time`, button
`applyManualClock()`), available **always** — with or without internet and with or without a
hardware RTC:

- `POST /api/datetime-set` `{date:"YYYY-MM-DD", time:"HH:MM"}` parses the fields as **local
  time in the configured timezone** (`mktime`), calls `settimeofday()` and, when the board has
  `BOARD_HAS_DS3231=1`, writes the UTC value to the battery RTC (`rtcWrite`) so it survives a
  power cut. The inputs prefill from the browser clock.
- This is what makes the day-file rule usable on an offline machine: with neither NTP nor a
  hardware RTC, the clock only lasts until the next reboot; with the DS3231 (e.g. Waveshare
  8DI8DO / Node32-OEE) the value persists.
- The rule for all **data files** (CSV/charts) is unchanged and uniform: written only when
  `sd_layout::clockReady()` is true — valid clock from **NTP or hardware RTC**, never a fake
  1970 date; config JSON and logs are not affected by this rule.


## External RTC (P4 packs, 2026-12-24)
- `/printer#language` has an **External RTC Clock (I2C)** block (hidden/disabled on native-RTC boards such as Waveshare 8DI8DO): checkbox `rtc_enabled` + `rtc_model` select, saved via the same `POST /api/config` (`section=system`) and stored in `system.json` as `system.rtc_enabled` / `system.rtc_model`. Default off.
- Models (`rtc_model.h`): `1` DS3231/ZS-042/KS0039 (0x68), `2` DS1307 (0x68), `3` PCF8563 (0x51). All are common 4-pin I2C modules sharing the board I2C header; no pins are shown on the page — wiring/pin table is in `PINOUT.html` only.
- Boot order: `applyRS232Config()` calls `rtcApplyConfig()` right after `configManager.loadConfig()`, before the NTP wait. A valid RTC time (year ≥ 2020) is applied to the system clock so CSV writers pass `sd_layout::clockReady()` even without internet/NTP; SNTP later syncs and writes back (callback no-op when disabled/absent). `POST /api/datetime-set` also writes the selected active RTC. Without a backup cell the time is lost on power-off.
- GET `/api/config?section=system` returns `rtc_configurable`, `rtc_enabled`, `rtc_model`; API Reference descriptions updated in the same commit.
