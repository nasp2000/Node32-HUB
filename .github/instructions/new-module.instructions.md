# New module — the standard every module must ship with

The S7 module (`/s7`, `s7_client.*`, `s7_report.h`) is the **reference implementation** of
this checklist: it was built last and it is the shape the next module copies. A module is
not "done" because it polls or because it compiles — it is done when every row below is true.

Read this before writing the first line, and use it as the PR checklist.

## 0. Naming (pick once, use everywhere)

| Thing | Rule | S7 example |
|---|---|---|
| Source tag (files, log) | UPPERCASE, no spaces | `S7` |
| Chart key prefix | lowercase + `_` | `s7_` |
| Page route | `/` + lowercase name | `/s7` |
| Page asset | `page_<name>_asset.h` (header-only, PROGMEM) | `page_s7_asset.h` |
| Day CSV | `/<sys>/<sys>_<TAG>_DD-MM-YYYY.csv` | `…_S7_13-12-2026.csv` |
| Day chart | `/<sys>/<sys>_<TAG>_DD-MM-YYYY.chart` | `…_S7_13-12-2026.chart` |
| Report section | `<name>_report.h`, one function `...DayReportBuild` | `s7_report.h` |
| Page doc | `PAGES/<page_name>.md` | `PAGES/s7.md` |

The tag is a **parameter of the shared writers**, never a second writer:
`modbusCsvAppendRows(rows, "S7")`, `chartHistory…PathForDate(systemName, dateId)`.

## 1. One data path, one sink (never a private file writer)

- Day CSV through the shared day-file writer: **USB pen → SD → LittleFS mirror**, one sink at
  a time (`return` after each). Never write to two backends.
- Before the clock is valid: `…_<TAG>_PENDING.csv`, merged into the dated file on the first
  valid time. Never a `1970` file name (`sd_layout::clockReady`).
- LittleFS floor: don't write below the `/config` reserve (`littlefsFreeBytes() < 1 MB`).
- Config writes are atomic (`<file>.tmp` → validate → remove → rename). Data files append.
- Adding a config section: new stem → defaults in `initDefaults()` + backfill in
  `ensureAllFieldsExist()` + `saveSection(stem)`.

## 2. RX buffer (recipients / alerts) — from the first poll

Every reading that can matter is fed to the **same** RX line builder
(`modbusBuildRxLine()` shape: `[<device>] <label>: <value> <unit> | <label2>: …`), so
recipient matching and alert rules see it without new code. A module that only writes files
is invisible to alerts — that is a bug, not a scope decision.

The RX buffer alone is not enough: the rules run on **entry**, not on a periodic scan of the
ring. A module must feed its line through **both**:

- `snifferInjectLine(line, len)` — the "Receção de Dados" ring (`bufferDados`), and
- `rxRecipientIngest(tag, line, len)` — parks the line for the rule matcher; the main loop
  (`rxRecipientWindowTick()`) matches it and sends inside the **5 s window**.

Reference wiring: `rs232_config_impl.h` → `modbusPollSetCallbacks(addDataToSdcardDirectRaw,
[](tag,line,len){ snifferInjectLine(line,len); rxRecipientIngest(tag,line,len); })`.
Poll tasks must only hand the line over (no `String`, buffer or email work off the main
loop).

Rule names must be written like the RX text — `<label>: <threshold>` for numeric ops
(`DM100: 150`, `Word 0: 4000`). The legacy `key, threshold` form only matches streams whose
values are comma-separated (RS232 payloads); on the colon form it never fires.

**One CSV writer, one append.** The alert path reads the RX line and never writes data
files: a module appends its day CSV once (`modbus_csv.cpp` in the Modbus family) and the
matcher gets a copy of the line. Two sinks for the same reading = duplicate rows.

## 3. Chart (own source, own keys)

- One `CHART_HISTORY_SOURCE_<NAME>` id, one `.chart` path with the module tag.
- Keys `<tag>_<instance>_<label>`, **≤ 15 chars** (`ChartColumnDef::key` is 16 bytes): keep
  labels short and distinct or two series collide silently.
- The serve path must recover keys from the **file meta** when the RAM accumulator is empty
  (otherwise a day file opened after a reboot shows `col_1..N` and the page drops every
  line).
- Endpoints: `/api/<src>-chart-files`, `-cols`, `-data` — same JSON shape as
  `/api/modbus-chart-*` (`count`, `timestamps`, `labels`, one array per key).
- `/api/chart-caps` gets a boolean for the module, gated exactly like Modbus:
  `ENABLE_<MODULE>==1 && ENABLE_RS232_CHARTS==1 && ENABLE_SDCARD==1 && (ENABLE_SMTP==1 ||
  ENABLE_GOOGLE_EMAIL==1)`.
- `/sensor-charts`: one row in the `CHSRC` table in `page_sensor_charts_asset.h`
  (`{label, base, prefix, icon, colors}`) + one `<select id='<k>DailyFile'>` in the toolbar.
  `chsrcOf()` then wires `pickData`, the tooltip, the CSV export name, the day picker, the
  live poller and the "no sources" banner — no other page edits.

## 4. EMAILDAY (reads, never writes)

- `<name>_report.h` builds a `Registos: (<Module> DD-MM-YYYY)` block with min/med/max and N
  per label, **reading the day CSV the pipeline already wrote**. No second sink, no new
  retention: it survives reboots and matches the attachment.
- Skipping failed reads: the `ok` flag is the **13th** column — walk all of them.
- Hooked in `command_executor.cpp` → `_emailDayAppendSources()` inside the module's `#if`,
  before the footer so `_emailDayAppendSection()` can insert it.
- Attachments: the day folder is filtered by the `DD-MM-YYYY` token and by extension — `.csv`
  goes, `.chart` never does.

## 5. Page (own route + Home button)

- Route registered with `registerApiRoute`/`registerPageGet`; the page is served through
  `buildPageFrame` (`core.css`) and opens `<div class='page …'><div class='wrap'>` (the layout
  rule — a page that opens neither is a row of flex children).
- **Home button** as the first child, `class='btn'`, core pill (no width overrides).
- Dense editors re-declare the compact metrics with the **same `!important` weight**
  (`min-height:30px`, `padding:5px 12px`, `border-radius:6px`, `width:auto`), like
  `.mb-compact` / `.s7` — otherwise `core.css` turns every control into a 48 px pill.
- **Every** `<input>/<select>/<button>/<a>` carries a `title` (tooltip). No exceptions.
- Every label/description has EN + PT i18n keys (`data-i18n`), English fallback in the asset.
- Design pass: `impeccable` loaded, detector on the rendered page → **0 findings**.
- `PAGES/<page>.md` (fixed structure) + a row in `PAGES/WEB_PAGES_REFERENCE.md` in the same
  change; `PAGES/desktop/<route>.png` refreshed at 1440×900; mobile screens in
  `PAGES/mobile/` if the pack has `/m`.

## 6. Tests and gates

- **Native (doctest)** for pure logic: codec, parser, aggregation — ≥ 2 variations, wired in
  `tests/native/Makefile` **and** `chatgpt/scripts/run_native_tests.py`.
- **Web (jsdom)** for page logic — read the asset directly (`tests/web/test_*.js`).
- Before commit: `python3 chatgpt/scripts/validate_pages.py`,
  `validate_i18n.py`, `validate_version.py`, the jsdom suite, `impeccable` 0 findings.
- Version bump **only** when the owner (Nuno) explicitly orders it; default is no bump; `FIRMWARE_VERSION_STR` and
  `HR_FW_VERSION` must match.
- Log the session in `HISTORIC/<Pack>/HISTORICO.md` (date, symptom, cause, fix, commit).

## 7. Definition of done (grep it, don't trust memory)

```bash
# 1. no private writer: the module must not open its own storage backend
grep -rn "SD_MMC.begin\|LittleFS.open" chatgpt/src/<module>*          # expect: none
# 2. one sink, in order
grep -n "usbMscReady\|sdcardShouldUseSD\|AppendFlash" chatgpt/src/modbus_csv.cpp
# 3. chart source + keys
grep -rn "CHART_HISTORY_SOURCE_<NAME>\|<tag>_" chatgpt/src/chart_history.* chatgpt/src/data_sd_pipeline_impl.h
# 4. endpoints + caps
grep -rn "<src>-chart\|has<Name>" chatgpt/src/webpages/handlers*
# 5. page tab
grep -n "CHSRC\|<k>DailyFile" chatgpt/src/webpages/assets/page_sensor_charts_asset.h
# 6. emailday hook
grep -n "<name>DayReportBuild" chatgpt/src/command_executor.cpp
# 7. tooltips: every control has one
grep -oE "<(input|select|button|a)[^>]*>" chatgpt/src/webpages/assets/page_<name>_asset.h | grep -v "title="
# 8. no product names / no bump by accident
python3 chatgpt/scripts/validate_version.py
```

- **API Reference**: every new/changed/removed API endpoint and page route is added/updated
  in `renderers/api_reference_data.h` + `routes/route_registry_api.cpp` in the same commit;
  `tests/web/test_api_reference.js` must pass (API Reference stays 100% up to date).

If a row does not apply, say **why** in `PAGES/<page>.md` (§11 deliberate exceptions) — silence
is what turns the next module into a one-off.
