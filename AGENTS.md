# Node32-HUB — Agent Guide (short)

ESP32-S3/P4 industrial communication hub: RS232, LPT/DB25, Modbus RTU/TCP, CAN, GRBL, sensors (AHT20, MQ135, HX711, INA226, MAX31865, sound, proximity), email, scheduler, camera, radio, audio, web over WiFi or Ethernet (W5500). Packs (`packs/pack_*.h`) reconfigure per board (N16R8 class, Waveshare 8DI8DO, S3 TouchLCD-7, P4 CNC / USB-Server / CAM).

Design: modules independent (disabled at compile time = zero RAM), heap frugal (PSRAM + PROGMEM), no bloat.

## Build (owner runs, NOT agent)
- **Agents NEVER run local builds and NEVER set `TAREFAS_BUILD_OK` / `TAREFAS_OTA_OK`** (the
  `pio` wrapper only honours them from an interactive terminal — a no-TTY agent shell cannot
  self-authorize). Before a push only **acceptance tests** run (native + jsdom). The firmware is
  compiled by **CI**; an **OTA uses the CI artifact of the pushed commit** (download the
  `firmware-<env>-<PACK>` artifact and flash it with `tests/hw/test_ota_upgrade.sh full --ota`).
  Build folders (`.pio*`, `build/`, native artifacts) are deleted after use — they are not
  evidence and do not belong in the tree.
```bash
cd chatgpt
pio run -e n16r8              # S3 N16R8
pio run -e waveshare_8di8do   # Waveshare 8DI8DO
pio run -e esp32p4            # P4 (RISC-V, ~5 min)
pio run -e esp32p4cam         # P4 CAM only (Arduino 3.3.12 dual-platform, see platformio.ini)
pio run -e s3cam -DSELECTED_PACK=PACK_S3_CNC   # S3 CAM board (SD 1-bit 38/39/40) + any S3 pack
```

**Board = env, use-case = `-DSELECTED_PACK`**: `[env:s3cam]` (extends n16r8 + `TARGET_BOARD_S3_CAM=1`)
is the only way to get the CAM board's pins/SD without editing `user_config.h` STEP 1;
`build_firmware.sh -b s3cam -p S3_CNC` does it. A board-agnostic pack (S3_CNC) then compiles
SD on a board that has it and PSRAM/LittleFS on one that does not.

## Repo quirks (read before touching build/source layout)
- `src_dir = .` — project root IS the source tree. Unwanted dirs (`.pio/`, `.pio-linux/`, `.pio-p4cam/`, `build/`, some `managed_components/`) excluded via `build_src_filter` + pre-scripts. **`build/` must stay excluded**: it holds the `rename_firmware.py` output tree AND the generated LGPL bundle `build/third-party/lgpl-sources/**` (real `.cpp` — ESPAsyncWebServer examples, AsyncTCP, arduino-esp32); without `-<build/**>` PlatformIO compiles them and the build dies with `redefinition of 'class fs::File'`.
- `managed_components/` is auto-generated (IDF Component Manager), NOT in git.
- Pre-scripts run on every `pio run`: i18n validation, feature-flag validation, pack validation/injection, third-party + version validation, native tests (S3 envs), ccache, `fix_includes.py`. Post: `rename_firmware.py`. Manual: `scripts/format_check.py`, `scan_secrets.py`, etc.

## Feature flags
- Edit `chatgpt/user_config.h`. `src/feature_flags.h` is a relay — never add flags there.
- `#define ENABLE_X 1` (numeric), never `#ifdef`. Packs override per use-case (`SELECTED_PACK`).
- Every `.cpp` module needs `#if ENABLE_X==1` guard at top (`||` for deps). Core files (log/config/network) exempt.

## Packs
- `pack_*.h` define `PACK_SYSTEM_NAME`, `PACK_EMAIL_SUBJECT`, `PACK_EMOJI`, `PACK_BRAND_NAME`. Used by `ConfigManager.cpp` and `auto_js.h` (no if-else chains).
- Build-time validation: Sniffer+RS232, Sniffer+DB25, ModbusRTU+DB25 → error (UART1). Dependencies: USBIP→USB_HOST, MODBUS_*→MODBUS, etc.
- Telemetry/storage standard (all packs, present + future): `ARCHITECTURE.md` §6.1 — dual-sink identical paths, configured cadence, always-on PSRAM ring, merged API serving, cleanup-covered, email reads both. Consult it when adding any source/pack that writes files.
- **PINOUT.html at repo root is the single hardware truth** (boards, packs, GPIOs, buses, conflicts, wiring, 100% EN, short descriptions). Must be reviewed/updated in the same commit as any GPIO, bus, feature-flag or pack change.

### Hardware changes: PINOUT.html and the site are part of the change

**Rule: any change that touches a pin, a bus, a board, a module, a connector or a pack's
feature set updates `PINOUT.html` and the matching site pages in the SAME commit.** A
change that leaves the documents behind is incomplete, even when it builds.

Triggers (non-exhaustive): a `#define …_PIN`/`GPIO_*` added, moved or removed; a new
board block in `board_pins.h`; a new/renamed/removed pack; any `ENABLE_*` flip that changes
what the pack can do (RS232, USB_HOST, LCD, SD, MODBUS, CAN, sensors, SMTP); a new module or
connector on the bench; a new default login/AP credential; a new mDNS/system name.

What "update" means, all of it:

1. **`PINOUT.html`** — the board tab, the pack section (Enables/Disables line, GPIO table,
   notes) and, when wiring changed, the "Quick wiring reference" ASCII diagram and the
   conflict table. Every chip button must resolve to a section (`showPack('tab','pack')` →
   `id="pck-<tab>-<pack>"`), no duplicate `id`s, and the "last updated" date moves.
2. **Site** — `site/packs/<pack>/reference.html` (hardware, BOM, pinout, assembly) and
   `site/packs/<pack>.html` (board/interface bullets), plus `site/compare.html` when the
   board, network or storage line changes. The site copy of the pinout is generated from
   `PINOUT.html` at build time — never edit `_site/`.
3. **Facts come from the code, not from memory**: `chatgpt/src/board_pins.h` (per-board
   block), `chatgpt/packs/pack_<pack>.h` (flags), `chatgpt/src/config_defaults.h`
   (defaults), the module header that owns the pins (`sdcard.h`, `eth_w5500.h`,
   `audio_dac_uda1334a.h`, `sensor_*.h`), and `ConfigManager.cpp` `initDefaults()` for
   credentials and names. If the document and the code disagree, the code wins and the
   document changes.
4. **Verify before committing**: the Enables/Disables line of each pack matches its
   `pack_*.h`; every pin in the table matches its `#define`; the pinout renders (tabs and
   pack chips open, no duplicate ids); the site pages have no leftover claim about a pin,
   a pack or a credential that the firmware no longer has.
5. **Never document a feature as active because the board can do it.** Separate "wired on
   the board" from "enabled in this pack" — that distinction is the one readers act on.

`.github/workflows/pages.yml` lists `PINOUT.html` in its `paths`, so a pinout-only commit
still redeploys the site. Keep it there.

## New module — MANDATORY standard (page, CSV, RX, chart, EMAILDAY)

The **S7 module (`/s7`) is the reference implementation** for anything new (protocol, sensor,
printer, PSU…). A module is not done when it polls or compiles; it is done when it ships the
same five surfaces, in this order, and the full checklist in
`.github/instructions/new-module.instructions.md` is green:

1. **Own page** at `/<name>` (`page_<name>_asset.h`, `buildPageFrame`/`core.css`,
   `.page>.wrap` shell, Home pill as first child, compact editor metrics with the same
   `!important` weight, **a `title` on every control**, EN+PT keys, impeccable 0 findings,
   `PAGES/<name>.md`, desktop screenshot).
2. **One data path, one sink**: day CSV `/<sys>/<sys>_<TAG>_DD-MM-YYYY.csv` through the shared
   writer (USB → SD → LittleFS mirror, `_PENDING` before the clock, 1 MB floor). Never a
   private file writer.
3. **RX buffer**: every reading in the shared `[<device>] <label>: <value> <unit>` line,
   injected through `snifferInjectLine()` (text/PLC lines) or `injectDataToRXBuffer()`
   (sensors); both hand the line to `rxRecipientIngest()`, so recipients and alerts see it
   from the first poll and the alert leaves inside the 5 s window. Alerts read that line and
   never write the CSV: one sink, one append.
4. **Own chart source**: id + `_<TAG>_` path + keys `<tag>_<id>_<label>` (≤15 chars), meta
   recovered from the file when RAM is empty, `/api/<src>-chart-*`, a boolean in
   `/api/chart-caps`, and one row in `CHSRC` + one `<select>` on `/sensor-charts`.
5. **EMAILDAY section** `<name>_report.h` (min/med/max per label) that **reads** that CSV — no
   second sink; hooked in `_emailDayAppendSources()`; the `.csv` is attached, the `.chart` is
   never.

Tests for the new logic are part of the change (native doctest + jsdom, ≥2 variations), and
the session goes into `HISTORIC/<Pack>/HISTORICO.md`. If a row does not apply, write **why**
in `PAGES/<page>.md` — a silent exception is how the next module becomes a one-off.

## Display / screen (`chatgpt/src/screen/` views, core in `chatgpt/src/`)
- 3 layers: `display_profiles.h` (one profile per panel: geometry, VCC mode, pins, timings; `DISPLAY_*` registry + `activeDisplayProfile()`) → `screen.cpp` core in `chatgpt/src/` (`ScreenManager`: begin/update/scroll/blink/popups, pack-agnostic) → `view_*.h` (one status layout per pack) picked by `view_selector.h` via `ScreenStatusContext`.
- `screen.h` keeps the public API stable — external callers never include `screen/*` directly. All view/animation headers are header-only (`static inline`, no new build units).
- New panel: add a profile (+ a view only if the layout differs). New pack screen: add `view_<pack>.h` guarded by its `SELECTED_PACK` (same compile exposure as the old `#if` branch had) + one branch in `view_selector.h`.
- Never put pack `#if`s back into `screen.cpp` core; never add `.cpp` under `src/screen/` (headers only, so `build_src_filter` needs no changes).
- **Line 3 is a rotating card list** (`screen/screen_cards.h`): `ScreenCard{text, compact, weight, stale}`. Line 1 (network) and line 2 (uptime/heap/storage) are core; **every module card is composed in `screen/screen_cards_pack.h`** — a new module adds one builder there, never an `#if` in `screen.cpp`. The core rotates, gives card 0 two turns, picks `compact` when the row is narrow and prefixes `~` when the card is `stale`.
- `activeDisplayProfile()` is the single source for panel geometry in the status path: `fitForPanel()` and the compact/full choice read `widthPx` + `textSize` from it. Every status row goes through `fitForPanel()` — it strips accents (the 0.96" font has none) and marks a cut with `~`; never `substring(0, 21)` or a hardcoded width. `textSize` is the size the **status rows** really draw at (0.96" = 2 → 10 chars, 2.42" = 1 → 21 chars), not the maximum.
- The card builders print with `snprintf` into fixed buffers and pass `activeLang->x` straight through (`FPSTR()` returns `__FlashStringHelper*` on ESP32, not `char*`; flash is memory-mapped so the raw PROGMEM pointer is readable) — no `String` per card, no heap churn in the 6 s rotation.
- `stale` is the "old data" flag: the renderer prefixes `~`. Set it whenever the module has a timestamp to prove the reading stopped (environment >5 min, TDK >3 poll intervals, Modbus `lastPollMs` >3 intervals). A module without a timestamp cannot claim freshness — add one before showing its counter as live.
- Views with their own fixed layout (`view_rambox.h`, `view_environment.h`) do not print line 3; they get the urgent card through `ScreenStatusContext::priorityLine` (the first card when it starts with `!`) and must show it — otherwise an alarm is invisible on that pack. `screenViewConsumesCards()` (view_selector.h) says so at compile time and the core then skips building the list for them (only the network/GRBL urgent card is added).
- Card order is meaning: `! OFFLINE` (core, no Wi-Fi/Ethernet, AP excepted) → `! ALARM` (GRBL packs, `grblIsAlarmActive()`) → the pack's main instrument (TDK) → the rest → scheduler summary. Labels that both PT and EN builds render come from `languages/lang_screen.h` (own struct, not the positional `lang_active.cpp` tables).

## Web architecture
- 4 layers: `assets/` (PROGMEM) → `renderers/` → `handlers_unified/` (shared WiFi+Ethernet via `HttpRequest`/`HttpResponse`) → `routes/`.
- Register routes via `registerApiRoute("GET", "/api/foo", handleFoo)` — auto-registers WiFi+Ethernet. Do NOT edit `ethernet_bootstrap_routes.h` unless it's a streaming/body-accumulation route. MAX_API_ROUTES=256.
- `/api/configs` is frozen. New pages: dedicated endpoints, responses <4KB.
- UI: `customAlert`/`customConfirm` (never native), `d.success` not `d.ok`, no arrow functions (ESP32 browser compat), use `.key` not `.keyCode`. Home button = first child of `.wrap`.

### Page layout is a RULE — every page, same construction

`core.css` does `body{display:flex}` from 768 px up and `.page{max-width:1000px}`. A page asset
that opens neither `.page` nor `.wrap` becomes a row of flex children of `<body>`: every block
side by side, shrunk, headings all at the same height (`/tdk-lambda` shipped like that once).

Every page asset MUST open the shared shell, as in `page_ipg_laser_asset.cpp`:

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

- Sections = `.section-box` + `.section-title`; buttons = `class='btn'` (core styles); inputs
  and selects inherit the global core.css styling.
- Acceptable variants (declared, not assumed): self-contained `<body>` documents, kiosk
  dashboards using `<main class='page'>`, the full-screen player (`#app`), fragments
  (`fragments_*`) and mobile assets (`*_mobile*`, `mobile_*`).
- **Enforced**: `chatgpt/scripts/validate_pages.py` runs as a `pio run` pre-script (warnings)
  and as a `--strict` step in `release_check.sh` (a finding blocks a release).
- Any page change still updates `PAGES/<page>.md` (and the cross-page table) in the same change.

### Design pass — the `impeccable` skill is MANDATORY on any page change

**Every new page and every page edit (desktop or mobile) is designed with the `impeccable`
skill loaded.** It is the design authority for this repo: load it before touching a page, and
follow its craft floor. A page is finished when it has been **looked at** at the size it ships
at, not when the code compiles.

1. **Load the skill** (`impeccable`) before editing a page asset; the mode is *Operate* for
   every firmware page (the visitor completes a task) — precision and restraint, not decoration.
2. **Run the detector on the rendered page** (not on the `.cpp`): build the harness page
   (`tests/web/build_desktop_shots.py <name>` or `tests/web/build_m_served.py`) and run
   `/home/nasp/.config/opencode/skills/impeccable/scripts/impeccable detect --json <page>.html`.
   Fix what it reports **in the same change**; if a finding is a deliberate exception, say so
   in the page doc's review table (`PAGES/<page>.md` §12).
   **Whole-firmware answer:** `python3 tests/web/impeccable_audit.py` rebuilds every harness,
   runs the detector over all of them and writes `PAGES/IMPECCABLE_AUDIT.md` (per-page pass /
   open / deliberate, plus the pages with no offline artifact). `--strict` exits 1 on an open
   finding; `release_check.sh` runs it (blocking only with `--strict`).
3. **Floors** — body text ≥ 12 px (functional UI text ≥ 11 px, never 7–10 px labels); contrast
   ≥ 4.5:1 for body text and ≥ 3:1 for large text/UI; on a saturated surface tint the text
   toward the surface hue (e.g. `#dbeafe` on navy) instead of neutral gray; one accent colour.
4. **Look at the result**: 390 × 844 for `/m` (CDP device emulation, `tests/web/cdp_shot.js` or
   Chromium `--window-size`), 1440 × 900 for desktop. A change that alters a page refreshes its
   image in `PAGES/mobile/` or `PAGES/desktop/` (same change).
5. **`core.css` fights page-level controls**: it sets `button`, `h1..h3` and `input` with
   `!important`. A page with compact controls must re-declare those properties **with the same
   weight** (see `/tdk-lambda`, `.tdk-lambda button{…!important}`), and a wide table uses
   `table-layout:auto;width:max-content` inside an `overflow-x:auto` wrapper — never the fixed
   percentage widths of a 6-column table on a 9-column one.
6. **Mobile never loads `core.css`** (`streamMobileShellStart()`): the phone pages are
   self-contained. Do not add the link back, and do not rely on a core.css class on `/m`.
7. Tests: any behaviour change on a page gets its jsdom/native assertion (≥ 2 variations) and
   the suite is run before the commit; the page doc records the pass.

## Page docs (`PAGES/`) — MANDATORY on any page change
- One file per web page: `PAGES/<page_name>.md` (English snake_case: `inactivity_alerts.md`, `email.md`, `proximity_sensors.md`). Central fix backlog: `PAGES/BACKLOG.md`.
- **Cross-page reference table** (`PAGES/WEB_PAGES_REFERENCE.md`): ONE table with every page — what it does, local-processing vs static (poll intervals), access rules per IP / per open page (session engine), which pages never kick by time, feature flags. **Consult it when wiring pages/access; keep it in sync on any page/route/poll/flag/access change** (same change, alongside `PAGES/<page>.md`).
- Fixed doc structure (all pages identical order): objective → access/routing → layout → inputs → buttons → client logic → server API → persistence → runtime engine → i18n keys → review findings table → source map.
- **RULE: any code change to a page (layout, buttons, inputs, handlers, routes, config schema) requires updating its `PAGES/<page>.md` in the same change.** New page ⇒ new doc.
- Issues found while auditing go to `PAGES/BACKLOG.md`; fixing a backlog item updates both code and the page doc.

## Mobile pages (`/m`) — MANDATORY
- **`/m` is the default page on a phone** for every pack: the pack's desktop entry (`/grbl-controller`, `/camera`, `/rambox`, …) answers **302 → `/m`** on a phone User-Agent (`ua_classify.h`); `?desk=1` forces the desktop page. **Never change the desktop page** for mobile work.
- **Shared blocks, no duplication**: `assets/mobile_common_asset.cpp` (root column, strip, tiles, lists, actions, nav, chips, option rows, `.mp` CSS + `window.MU` with the **250 ms tap guard**, strip and swipe) and `assets/mobile_system_asset.cpp` (**System** screen: summary/OTA/log/restart, `window.MPSystem`). A pack page only writes its own screens and prints, in this order: `PACK_NAME → MOBILE_COMMON_CSS → pack_HEAD → MOBILE_SYSTEM_HTML → pack_TAIL → MOBILE_COMMON_JS → MOBILE_SYSTEM_JS`.
- **Model** (same in every pack): one action per screen, **no page scroll**, content **vertically centred**; top strip is **lines only** (one big tappable rail per page, no labels — the page name is the title), current = bright blue, visited = blue; arrows + **swipe** + tap a rail; navigation never blocked by missing data; OTA/restart ask **OK/Cancel**, HOME/ZERO/RESET/jog `0,0` arm on a second tap; the tap guard cancels only on a **drag** (>14 px), never on a fast tap; `window._noBottomNav` keeps `auto.js`'s Home/Back footer off `/m`.
- **Screenshots live in `PAGES/mobile/`** (versioned): **exactly ONE image per screen, always the most recent** — `common_system_*` once for the shared block, `<pack>_*.png` one per pack screen. **Any change that alters a screen (layout, buttons, text, state) must refresh its image in the same change**, and `PAGES/mobile/README.md` (model + image index + pack checklist) must be updated when a screen is added or removed.
- Docs per pack: `PAGES/<pack>_mobile.md` + a `/m` row in `PAGES/WEB_PAGES_REFERENCE.md`. Tests: `tests/web/test_m_<pack>.js` with its fixture builder `tests/web/build_m_<pack>.py` (jsdom, run with `~/.local/bin/node`). Log the work in `HISTORIC/<pack>/HISTORICO.md`.

## Desktop page screenshots (`PAGES/desktop/`) — prepared, same convention
- **One image per desktop page, always the most recent**, at `PAGES/desktop/<route_snake_case>.png` (e.g. `grbl_controller.png`, `camera.png`, `status.png`). No `_v2`, no dates, no per-state copies.
- The desktop pages are the **PC view** of every page (`?desk=1`); phone pages go to `PAGES/mobile/` instead — never mix the two folders.
- Capture at **1440 × 900** (full page if it scrolls), English UI, realistic data and no personal content.
- The index to fill lives in `PAGES/desktop/README.md` (§3): mark rows **pending → done** as each page gets its image, and add a row when a page is created.
- **RULE: a change that alters a desktop page (layout, buttons, text, state) must refresh its image in `PAGES/desktop/` in the same change**, together with `PAGES/<page>.md` and the cross-page table.

## Language (code, not translations)
- Everything in code in English: identifiers, comments, logs, filenames, commits.
- Translations exempt: `lang_pt_ui.h`/`lang_en_ui.h` (full JSON PROGMEM, validated in sync at build). Firmware strings via `L(activeLang->field)`.
- HTML fallback text in English.

## Config & persistence
- ALL config via `ConfigManager` — never raw NVS. NVS only for boot-critical and secrets that must survive LittleFS issues (`cfg_wifi`, `cfg_saved_net`, SMTP password, plus segmented section mirrors). LittleFS for the rest (per-section files + independent sensor files, path `/config/<stem>.json`).
- **Atomic write** (all config): write `.tmp` → validate bytes>0 → remove original → rename. Never write final path directly.
- `littlefsBegin()` always (never `littlefsMounted()`). `saveAllConfigs()` is dead code. Prefer `markDirtyAndScheduleSave()`.
- Adding a config section: new stem → defaults in `initDefaults()` + backfill in `ensureAllFieldsExist()` + save via `saveSection(stem)` (save & load); files at `/config/<stem>.json`.

## Logging
- `sendVirtualMessage(F("msg"), LEVEL)` → Serial + Telnet + Web monitor.
- **RULE: every user-facing/status/log message MUST reach the Web Serial Monitor** (`/monitor`/`/serial-monitor`, reads `pushLogToPsram`). Prefer `sendVirtualMessage` for all of them.
- Do NOT call `sendVirtualMessage` in ways that drop the message from the monitor: never pass `level=DEBUG` for important messages, and when a message can repeat identically (e.g. a failing config save) pass `bypassDedup=true` so the monitor still shows each occurrence. Suppression/dedup in `logger_impl.h` (data-activity suppression + identical-message dedup) otherwise silently discards them.
- New error/status messages must be verified to appear on BOTH Serial and the Web Monitor, not just one.

## USB Host lessons (P4 + S3) — CRITICAL
- **Never add delays, power cycles, or openFailCount restarts to `usbHostBegin()`.** Regressed boards between v1.06 and HEAD; keep it simple (v1.06). Test on ALL available boards before changing.
- **S3 GPIO20 is NOT a strapping pin.** ~170ms power-up glitch pulls it HIGH, corrupting USB PHY with OTG connected. Hardware fix: 10kΩ GPIO20→GND. **Never use eFuse** (`DIS_USB_SERIAL_JTAG` bricks some S3 — ESP-IDF #13946). S3 has no root port power cycle support.

## Firmware versioning (MANDATORY on commit/push)
- NEVER bump during implementation. Only at commit/push.
- `FIRMWARE_VERSION_STR` in `chatgpt/src/smtp_core_impl.h` (currently v1.120) + `_hreg[HR_FW_VERSION]` in `chatgpt/src/modbus_slave.cpp` (numeric, no dots: 1120). Commit message includes version.

## Release gate (`release_check.sh`) — run before publishing
- One command, fail-fast, for the whole pre-release check: `./release_check.sh` (bench only) or `./release_check.sh --host <ip> [--packs waveshare,homee32] [--build] [--package] [--strict]`.
- Steps: **version** consistency (`validate_version.py`: `FIRMWARE_VERSION_STR` == `_hreg[HR_FW_VERSION]`) → **native** tests → **web** tests (jsdom, needs `node`; skipped if absent) → **i18n** audit (`audit_i18n.py`, non-fatal unless `--strict`) → **third-party** compliance (`validate_third_party.py --strict`) → optional **smoke build** (`smoke_build.py`) → optional **device audit** (`scripts/audit_device.py`, needs `--host`) → optional **pack persistence regression** (`tests/hw/run_pack_regression.sh`) → optional **package** (`package_release.py`).
- A FAIL means **do not publish** (and never OTA after a failed pack regression). SKIPs are honest gaps (no `node`, no `--host`, no `--build`) — review them.
- Version is bumped **manually, only on request**, at commit/push time (see "Firmware versioning"). The gate only *checks* it is consistent.
- Upgrade safety: `tests/hw/test_ota_upgrade.sh snapshot` (before) / `verify` (after) / `full --ota <bin>` checks that config + alert/OEE/shift schema survives an OTA from the previous version. Run it when the config schema changed.
- `validate_version.py`, `validate_third_party.py` also run automatically as `pio run` pre-scripts.

## Release notes (MANDATORY — short and generic)
- Every release body is **at most five one-line items**, no `### Features/Fixes` sections, no
  commit chatter, no technical detail. One generic sentence per change is the ceiling.
- Keep the footer `_Firmware + compliance bundle attached · built from \`<sha>\`._` — the
  next release reads that commit as its notes base.
- `chatgpt/scripts/release_notes.py` enforces the shape (truncates each item, caps at five,
  drops `(no fw bump)`); do not hand-write long notes on top of it.
- The site (`site/packs/*.html`) carries the detail; the release is a changelog line.

## Third-party licensing / compliance (MANDATORY on dependency or platform change)
- First-party code is **MIT** (`LICENSE`). The firmware **statically links LGPL-2.1/3.0** (arduino-esp32 core, AsyncTCP, ESPAsyncWebServer, CircularBuffer) plus MIT/BSD/Apache-2.0 libraries. LGPL requires shipping the library **source + relinkable objects + license texts**; MIT/BSD/Apache require their copyright/license notices. Nothing goes inside the `.bin` — the compliance material travels with the build folder.
- **Source of truth:** `SBOM.md` + `THIRD_PARTY_NOTICES` (library versions + licenses) and the generated `chatgpt/build/third-party/` bundle (git-ignored). The public release repo `REPOS/Node32-HUB/` keeps synced copies of `SBOM.md` + `THIRD_PARTY_NOTICES`.
- **Pin every `lib_deps` to an exact version — never `^` / `~`.** A caret range lets a fresh install or `pio pkg update` silently pull a newer release; ReadyMail did exactly that (`^0.4.0` resolved to 0.4.2, which switched MIT → CC-BY-NC-4.0 non-commercial). Git deps must carry a tag (`#vX.Y.Z`). ReadyMail is pinned to **0.4.0 (MIT)**; 0.4.1+ require a paid commercial licence.
- **Whenever a build changes** a library version, a `lib_deps` entry, the platform/core (arduino-esp32 / ESP-IDF), or a pack's feature set (which pulls new libraries), you MUST do all of this **in the same change**:
  1. Update the version/license rows in `SBOM.md` and `THIRD_PARTY_NOTICES` (and sync `REPOS/Node32-HUB/`).
  2. Regenerate the bundle after a successful build: `python chatgpt/scripts/package_third_party.py --env <board>` — repeat for **every** distributed board (objects are per architecture/env: S3 xtensa vs P4 RISC-V). (`rename_firmware.py` also refreshes it automatically per board during the build.)
  3. Verify sync: `python chatgpt/scripts/validate_third_party.py` (also runs automatically as a `pio run` pre-script; warnings are non-fatal, `--strict` fails).
- `chatgpt/rename_firmware.py` copies `LICENSE` + `THIRD_PARTY_NOTICES` + `SBOM.md` + `README_DISTRIBUTION.txt` into every build folder and packs `chatgpt/build/third-party/` into `<build>/third-party.zip` (removing the loose tree), so each build is distributable/sellable as-is (`DIST_LGPL_MATERIALS=0` skips the heavy LGPL trees). The bundle is **opt-in**: `build_firmware.sh` asks "Include third-party .zip" (default **N**) and only sets `DIST_THIRD_PARTY=1` on `y`/`--thirdparty`; without it no `third-party.zip` is written (so dev builds stay small — but you MUST include it before redistributing/selling a `.bin`).
- **Never** ship a `.bin` without the matching compliance bundle; never remove a library from the notices while it is still linked. Selling is allowed — LGPL permits commercial distribution with the obligations above; for high-stakes releases get a legal review (esp. LGPL relinking scope).

## Native tests (`tests/native/`, doctest, run before every build)
- Adding a suite: create `test_<name>.cpp` with `#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN`; register in BOTH `tests/native/Makefile` (TEST_SRCS + rule) and `chatgpt/scripts/run_native_tests.py` (TEST_BINS).
- 3 strategies: standalone reimpl (deep ESP32 deps), compile prod source (stubs cover deps — preferred, catches real bugs), extract header.
- Mocks available: `MockConfigStore`, `MockEmailService`, `MockLogger`, `stubs/Arduino.h`, `stubs/ArduinoJson.h`, `stubs/LittleFS.h`.
- Skip: `SKIP_NATIVE_TESTS=1`. Run: `python chatgpt/scripts/run_native_tests.py`.
- **Parallelism (MANDATORY):** `run_native_tests.py` builds with `make -j $(nproc)` (all cores) and `pio.sh` builds firmware with `-j $(nproc)`. NEVER limit to a fixed `-j4` or lower — use ALL available cores, otherwise builds/tests take forever on the Pi. Override only with `NATIVE_TEST_JOBS=N` / `PIO_JOBS=N` if RAM pressure causes OOM.

## Dev workflow (mandatory)
1. **Implement**: minimum change, match existing patterns, no new libraries.
2. **Logic tests always**: native C++ (doctest) + web JS tests, each with ≥2 variations. Test only what changed.
3. **Canvas/visual tests if UI changed**: projection math, rendering, view transforms, ≥2 variations.
4. **Full suite only on request**: `cd tests/web && node run_all.js` (node lives at `~/.local/bin/node` — absent from non-login PATH, use full path or `bash -lc`).
5. **Update the page doc** in `PAGES/` if the change touched a web page (see "Page docs").
6. **Log the work**: investigations, fixes, discoveries, decisions and HW findings go into `HISTORIC/<pack>/HISTORICO.md` (short entry, same session — see "Pack history" below).
7. **NO pull requests unless the owner asks**: close the work with commit + push to the main branch. Never open a PR on your own initiative (`gh pr create` is blocked by the guard without `TAREFAS_PR_OK=1`).
8. **NO attribution trailers**: never add `Co-authored-by` / `Signed-off-by` / "Generated with ..." lines naming an AI (Claude, GPT, etc.) to commit messages — the owner does not want AI listed as contributor.
9. **`docs/` is LOCAL-ONLY**: never `git add`/`git add -f` anything under `docs/` — it is git-ignored and the remote must stay without it; reports stay on disk only.

## Agent artifacts layout (MANDATORY — no exceptions)
To keep the repo root clean, every agent-produced artifact goes in a dedicated folder. Never leave files in the repo root.
- **Agent briefs** (`_OPENCE_*.md`, instructions for opencode/big-pickle/other models): `agents/briefs/` (repo root). When launching `opencode run @_OPENCE_x.md`, point the path at `agents/briefs/_OPENCE_x.md`.
- **Agent process docs / specs** (e.g. `self-test.md` MASTER SPEC for HW/web testing): `agents/docs/` (repo root).
- **Pack history**: `HISTORIC/` (repo root, **git-ignored**, kept local) is the single source of truth for per-pack history: discoveries, issues, key decisions and relevant findings. One subfolder per pack, file `HISTORIC/<pack>/HISTORICO.md` (e.g. `HISTORIC/P4-CNC/HISTORICO.md`, `HISTORIC/Waveshare/HISTORICO.md`; folder names match the pack names, e.g. `P4-CNC`, `Waveshare`, `HomeE32`, `Pack Radio` — create the folder if a pack has no history yet). **MANDATORY: any agent work on a pack — investigations, fixes, new discoveries, decisions, HW findings — must be logged there by the LLM at session end** (short entry, same change/session, not later). Keep entries short: date, symptom, root cause, fix applied, binary/commit, revert instructions; drop stale detail on revision. Do NOT create history files in `agents/docs/`, `SHARE/` or other repo folders.
- **HW / integration tests**: `tests/hw/` (repo root). Shared lib: `tests/hw/lib_persist.sh`. Per-pack real tests live in `tests/packs/<pack>/test_real_<pack>.sh` (e.g. `waveshare/`, `homee32/`, `p4/`, `harmonica/`, `cam/`; `sim_*` are run_pack_regression keys, not folders). Each folder also holds that pack's API test scripts, `TESTE_API_*.md`, plans, and results (migrated from `SHARE/`). Do NOT duplicate tests into `SHARE/` — SHARE is for Nuno's working docs only.
- **Pack regression runner**: `tests/hw/run_pack_regression.sh` (runs all `tests/packs/*/test_real_*.sh` after a build; exits 1 if any pack loses persistence → "do NOT OTA"). Per-pack folders (`cam/`, `harmonica/`, `homee32/`, `p4/`, `waveshare/`) hold `test_real_<pack>.sh` plus that pack's API test scripts, `TESTE_API_*.md`, plans and results (consolidated here from the old `agent_docs/pack_tests/`).
- **Hardware / board guides** for humans (e.g. `px_8di8do.md`): `docs/` (repo root), not agent folders.
- Native tests stay in `tests/native/` (see "Native tests" section).
- Do NOT write test scripts, briefs, specs, or board guides anywhere else in the repo root.

## Docs (detail lives here)
`ARCHITECTURE.md`, `CONTRIBUTING.md`, `SECURITY.md`, `CHANGELOG.md`, `.github/instructions/`, `.github/prompts/`, `.github/copilot-instructions.md` (reconcile conflicts with this file).
