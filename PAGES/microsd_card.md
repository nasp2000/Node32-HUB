# Storage — tab of `/printer` (`/printer#storage`)

> One-stop reference for the **Storage tab** of System Settings (microSD / Flash
> LittleFS / PSRAM): purpose, layout, every button/input, client logic, API
> endpoints, persistence and the firmware storage engine. Written for both humans
> and AI agents. The old standalone page (`/sdcard`) now redirects here; its body
> is unchanged apart from shorter descriptions.

> Screenshot: `desktop/printer.png` (1440 × 940, harness render — the page with the
> Storage tab selected: status card, save-data and auto-cleanup tables; the
> EMAILDAY/LOGDAY recipient lists live on `/recipients`, not here). Index and proof
> in `desktop/README.md`.

---

## 1. Objective

Configure how received data is saved: **microSD** (persistent when mounted),
**Flash LittleFS** (persistent fallback when no SD card, quota + auto-cleanup, never
touches `/config`) or **PSRAM** (volatile, temporary only — G-code, buffers). Buffer write
interval, on/off switch, file format, email report, auto-cleanup (always active: only
threshold % + keep days, applied to SD, mounted USB pen and LittleFS with the same policy),
optional USB-pen support (`#sd_usb_pen` — shown only when
`/api/sdcard-config` reports `usb_pen_enabled`; off frees heap by stopping the USB host,
on remounts `/usb`), the default status line shows **USB Pen | Mounted=Yes | Total/Used/Free**
when `/api/sd-status` reports `usb_pen_mounted` (managed generically by auto.js), and
mount/unmount/refresh of the card. The page is **always
available** — on SD-less boards it doubles as the Flash/PSRAM storage status/config page.
Whether the SD backend exists at all is a **build decision of the board profile**
(`ENABLE_SDCARD`), not a page setting: the N16R8 builds (RAMBOX, RS232, ENVIRONMENT,
S3 CNC) ship with `0`, so the card buttons only answer on boards that have a TF
socket. The page never promises SD when the firmware was built without it
(§9 "Storage profile").

---

## 2. Access & routing

| Item | Value |
|---|---|
| Page URL | `GET /printer` → Storage tab (`#storage`, deep link `/printer#storage`) |
| Old URL | `GET /sdcard` → **302 `/printer#storage`** on both transports (`web_routes_storage.cpp`, `ethernet_bootstrap_routes.h`) |
| Feature flag | `ENABLE_PAGE_SDCARD` (`config_defaults.h:308`, default `1`) — gates the tab **and** the `/sdcard` redirect |
| Storage backend | `ENABLE_SDCARD` — **build profile of the board**, not this page: `1` = SD compiled, `0` = stubs only (LittleFS + PSRAM). N16R8 devkit = 0; 8DI8DO/CAM/Touch7/P4 = 1. See §9 and `ARCHITECTURE.md` §6.2. |
| Panel renderer | `printer_page_renderer.cpp` — `#sec-storage` + `PAGE_STORAGE_SETTINGS` inside `#if ENABLE_PAGE_SDCARD==1` |
| Ethernet (W5500) | `ethernet_bootstrap_routes.h` (`/printer` streams the same page) |
| Entry point | Home → **System Settings** → Storage tab (the separate Home tile was removed; `/sdcard` still redirects) |
| Auth | Basic auth (`ensureBasicAuth`) + HTML clients only (`allowHtmlClient`) on `/printer` |
| Caching | `ETag` = `FIRMWARE_BUILD`, `Cache-Control: private, max-age=15, must-revalidate` (the page) |

Renderer order (`printer_page_renderer.cpp`): head → body (tab bar + system form)
→ storage panel (`PAGE_STORAGE_SETTINGS`) → tab engine → page script → footer.
`/auto.js` initialises the storage widgets (`initSdcardPage()`) on load.

---

## 3. Layout

```
#printer > main.page > div.wrap
  ├ [🏠 Home]
  ├ H1 "⚙️ System Settings"
  ├ Tab bar #sett-tabs (System | Language | NTP | Storage)
  └ section#sec-storage (panel, hidden until selected)
     ├ Status card (blue, #3b82f6)
     │  ├ #sd_info   (mono status line left-aligned: "storage_mode | Mounted=Yes | Total=X MB | Used=X MB | Flash=used/total",
     │  │             or "SD disabled" when the payload says disabled)
     │  ├ buttons: #sd_mount | #sd_unmount | #sd_refresh   (3-col grid, max-width 400px)
     │  └ #sd_msg    (action feedback: "Action mount OK" / "Failed: mount"; role=status, aria-live=polite)
     ├ "⚙️ Save received data" card (all descriptions left-aligned)
     │  ├ info box: buffer write / active / format / email / 💾 where-it-saves (SD·Flash·PSRAM, PSRAM volatile) / folder name — one short line each
     │  └ table: #sd_write_pause_ms | #sd_active | #sd_format | #sd_email
     ├ "🗑️ Auto Cleanup" card (always active — no on/off toggle)
     │  ├ table: #sd_cleanup_threshold | #sd_keep_days
     │  └ note: "deletes the oldest folders above the limit; keep_days = never delete newer than N days"
     ├ [💾 Save]  (#sd_save)
     └ #sd_config_msg   (result line under the button)
```

The panel is `PAGE_STORAGE_SETTINGS` (`assets/fragments_storage_asset.cpp`): status
card → save-data card → cleanup card → Save block. It carries no shell, H1, nav or
script — `/printer` owns those, and `initSdcardPage()` in `auto.js` owns the
behaviour. The system Save (`#sett-save-row`) is hidden while this tab is active;
the storage fields sit outside `#printer-form`, so Enter cannot post them to
`/api/config`. The day-command card that used to sit in between was removed on
request (2026-11-28) — its examples are recipient commands and live on
`/recipients`. `tests/native/test_storage_settings.cpp` renders the fragment and
pins the order, the ids auto.js needs and the one-line descriptions.

---

## 4. Inputs

All inputs are `<select>` elements (no text/number fields on this page).

| Column | ID | Options | Server key | Default |
|---|---|---|---|---|
| Buffer write | `sd_write_pause_ms` | `10m,30m,60m` (values in ms; minimum 10m, default 30m) | `flush_interval` (string) | `30m` |
| Active | `sd_active` | `Yes(1)` / `No(0)` | `enabled` | `Yes` |
| Format | `sd_format` | `.txt` / `.csv` / `.bin` | `format` | `.csv` |
| Email | `sd_email` | `Yes(1)` / `No(0)` | `email_send` | `Yes` |
| Auto Cleanup | _(removed — always active)_ | — | `auto_cleanup` forced `true` | always on |
| Clean when > | `sd_cleanup_threshold` | `50,60,70,80,85,90,95` % | `cleanup_threshold` | `80` |
| Keep (days) | `sd_keep_days` | `∞(0),30,90,180,360` | `keep_days` | `∞ (0)` |
| USB pen support | `sd_usb_pen` (`#sd_usb_pen_row`) | checkbox; shown only when `usb_pen_enabled` is in GET JSON (`ENABLE_USB_MSC_STORAGE=1`) | `usb_pen_enabled` | `Yes` (`true`) |

Server accepts exactly what the UI offers: `flush_interval ∈ {10m,30m,60m}`;
`format ∈ {txt,csv,bin}`; `max_size_mb 1..32` (see findings — max_size is
**not exposed** on this page).

---

## 5. Buttons

| Button | ID / handler | Behaviour |
|---|---|---|
| 🏠 Home | link `/` | first child of `.wrap` |
| 📂 Mount | `#sd_mount` → `act('mount')` | `POST /api/sd-action` `action=mount` → `sdcardBeginAsync()` (background) |
| 🗃️ Unmount | `#sd_unmount` → `act('unmount')` | `POST /api/sd-action` `action=unmount` → `sdcardUnmount()` |
| 🔄 Refresh | `#sd_refresh` → `act('refresh')` | `POST /api/sd-action` `action=refresh` → re-mounts if not mounted, else OK |
| 💾 Save | `#sd_save` → `saveConfig()` | collects selects → `POST /api/sdcard-config-save`; button disabled while saving |

Mount/unmount/refresh all trigger a `load()` status refresh afterwards, and the action
result is written to `#sd_msg` (present since SD-4, under the buttons: "Action mount OK" /
"Failed: mount", `role=status aria-live=polite`).

---

## 6. Client-side logic (auto.js — the LIVE `initSdcardPage()`)

`auto_js.h:716` is the authoritative implementation (the renderer loads `/auto.js` after the
inline asset script, so the auto.js definition wins the global name). Logic:

1. **Init guard** `if(window.sdcardPageInitialized) return;` then grab elements
   (`sd_info`, `sd_msg`, `sd_config_msg`, selects, `sd_save`). If `sd_info` missing →
   abort; if `sd_save` missing → page becomes read-only (warn).
2. **`load()`** — `GET /api/sd-status` → `render(j)`:
    - `j.status!=='ok'` → `"No SD data"` (EN fallback);
    - `j.disabled` → `"SD disabled"`, set by `/api/sd-status` when the build has no SD backend
      or data saving is off (`sd_status_flags.h`; a missing card is `Mounted=No`);
    - else line = `storage_mode | Mounted=Yes/No | Total=X MB | Used=X MB | Flash=used/total`
      (`flash_total_bytes/flash_used_bytes` shown whenever LittleFS is mounted,
      with or without SD), and tracks `isPsramMode = (j.is_psram===true)`.
    - Polled **every 10 s** (`setInterval`), paused on `visibilitychange` hidden.
3. **`loadConfig()`** — `GET /api/sdcard-config`, maps `flush_interval` string → ms value
    for `sd_write_pause_ms`, then sets `enabled`/`format`/`email_send`/
    `cleanup_threshold` (default `80`)/`keep_days` onto the selects. No
    `sd_auto_cleanup` element exists anymore (cleanup is always active).
4. **`act(a)`** — `POST /api/sd-action` (FormData `action` + `_html`), then `load()`.
5. **`saveConfig()`** — validates required selects exist, builds FormData with
   `flush_interval` (ms→string map, default `30m`), `enabled`, `format`, `email_send`,
   `auto_cleanup`, `cleanup_threshold`, `keep_days` → `POST /api/sdcard-config-save`.
   - `status==='ok'` → `customAlert` + `showSavedCard()` + config msg
     `"✅ Configuration saved!"` (EN fallback);
   - else → error `customAlert`; clears msg + re-enables button after 2 s.
6. **UI-invisible fields are preserved** (`sdExtra` cached from
   `GET /api/sdcard-config`): `structured`, `email_from_sd`, `max_size_mb`,
   `emailday_extra_emails` are re-sent on every save (SD-1 fix).

Project rules: `customAlert`/`showSavedCard` (auto.js), no arrow functions, i18n via
`window._t(k, fallback)` — **but the fallbacks here are hardcoded PT** (rule violation,
finding SD-5).

### Only one initialiser ships

`PAGE_SDCARD_PART2` is markup only. The duplicate inline `initSdcardPage()` it used to carry
(undefined `bindClick`/`apiGet`/`apiPost`, mount/unmount posted to the config-save endpoint)
was removed (SD-2): the renderer calls the auto.js `initSdcardPage()` after the `/auto.js`
footer, and the native test asserts no `<script>` survives in the body.

---

## 7. Server API

All handlers in `handlers_unified/storage_handler.cpp`; response JSON uses
`{"status":"ok"}` / `{"status":"error"}` (access page uses `success`, this page does not).

| Endpoint | Method | Purpose |
|---|---|---|
| `/api/sd-status` | GET | `handleSdStatusGet` → `sharedWebBuildSdStatusJson()`: `{status,mounted,sd_status,storage_mode,is_psram,disabled,total_bytes,used_bytes,mutex:{owner,depth,held_ms}}` (sizes only when mounted) + `{flash_total_bytes,flash_used_bytes}` whenever LittleFS is mounted. `disabled` = no SD backend in this build **or** data saving switched off (`sd_status_flags.h`); a missing card is `mounted:false`, not disabled. `mutex` names the FreeRTOS task that owns the SD lock and how long it has held it — a name that stays put for minutes is a leaked lock (`/files` then answers 503 "SD Busy") |
| `/api/sdcard-config` | GET | `handleSdcardConfigGet` → `sharedWebBuildSdcardConfigJson()`: `{status,enabled,flush_interval,format,structured,email_send,email_from_sd,max_size_mb,emailday_extra_emails,auto_cleanup,cleanup_threshold,keep_days}` (`auto_cleanup` always `true`, kept for API compat) |
| `/api/sdcard-config-save` | POST | `handleSdcardConfigSavePost` (guarded `ENABLE_SDCARD`) — form fields → `SharedSdcardConfigInput` (pre-seeded from current config; only **present** fields override) → `sharedWebApplySdcardConfig()` → `saveSection("sdcard")` |
| `/api/sd-action` | POST | manual route (`web_routes_storage.cpp:52`, Ethernet `:783`) → `handleSdActionPost` → `sharedWebApplySdAction(action)` |
| `/api/storage-retry-sd` | POST | registered, **not used** by this page (retry SD storage) |
| `/api/sd/mutex-reset` | POST | `handleSdMutexResetPost`: rebuilds the recursive SD mutex after a leak (same path as the loop watchdog and the serial `SDMUTEXRESET`). Answers `{status:ok|failed,was_held,owner,depth,held_ms,message}` — 200 when rebuilt, 409 when refused (caller is the owner or throttled to 1 per 10 s) |
| `/api/sd-buffers` | GET | registered (streamed, HeavyApiRequestGuard), **not used** by this page |
| `/api/sd/reset-write-counter` | POST | registered, **not used** by this page (PT messages) |

### `POST /api/sdcard-config-save` field mapping & validation

```
enabled=1|0  structured=1|0  email_send=1|0  email_from_sd=1|0
flush_interval=10m|30m|60m    (minimum 10m; legacy sub-10m coerced to 10m, unknown → 400)
format=txt|csv|bin
max_size_mb=1..32          (absent → 4)
emailday_extra_emails=…    (sent by the page since the SD-1 fix)
cleanup_threshold=50..95   (absent/invalid → 400; default 80)
keep_days=∞(0)|30|90|180|360 (absent/≤0 → 0; 0 = infinity: no age limit, files stay
                              until usage crosses the threshold, then oldest goes)
```

Writes happen at `flush_interval` (default 30m, all packs) or earlier when the
capture buffer fills (`SDCARD_BUFFER_THRESHOLD_FLUSH` notifies the writer task).

`auto_cleanup` from POST is ignored — cleanup is always active (`storage_handler.cpp`).
Validation in `sharedWebApplySdcardConfig` (`web_shared_logic.cpp:469`): invalid
`flush_interval`/`format`/`max_size_mb`/`cleanup_threshold` → 400 with **EN** `msg` codes
(`invalid_flush_interval`, `invalid_format`, `invalid_max_size`,
`invalid_cleanup_threshold`). Success → `{"status":"ok","msg":"Config saved"}` (EN).

### `POST /api/sd-action` (`sharedWebApplySdAction`, `web_shared_logic.cpp:500`)

| action | effect | success message (EN) |
|---|---|---|
| `mount` | `sdcardBeginAsync()` (background) | `Mount started in background` |
| `unmount` | `sdcardUnmount()` | `Unmounted` / `Unmount failed` |
| `refresh` | mounted → OK `Updated`; else `sdcardBeginAsync()` | `Updated` / `Mount started in background` |

---

## 8. Persistence

Config section **`sdcard`** in the global config document, saved atomically via
`saveSection("sdcard")` → `/config/sdcard.json` (`ConfigManager.cpp`, 4096 B budget).

```json
{
  "sdcard": {
    "enabled": true, "flush_interval": "30m", "format": "csv",
    "structured": true, "email_send": true, "email_from_sd": true,
    "emailday_extra_emails": "", "logday_extra_emails": "",
    "auto_cleanup": true, "cleanup_threshold": 80, "keep_days": 0
  }
}
```

Defaults created in `ensureAllFieldsExist()` (`ConfigManager.cpp:120-136`). Note that
`emailday_extra_emails`/`logday_extra_emails` live **in the sdcard
section** but are edited on the **Recipients** page (Day Commands tab) — so a save from this
page can clobber them — but the SD-1 fix preserves them across saves. `keep_days` defaults
to ∞ (0): no age limit — files stay until usage crosses the threshold, then the oldest
goes whatever its age. With 30/90/180/360, files older than N days also go below threshold.

### Standard SD layout (all packs — `chatgpt/src/sd_layout.h`)

Single convention enforced by central helpers (`sd_layout::sysDir/dayFile/dayDir`),
so future packs get it by construction instead of hand-building paths:

```
/
{sys}/                                system folder (getSdcardName(), e.g. /Equip15/)
  PROXIMITY_DD-MM-YYYY.csv            single-file-per-day sources (FLAT)
  RS232_DD-MM-YYYY/…                  rotated multi-file sources (SUBFOLDER)
  wkNN-oee.csv, *.chart               cross-day aggregates (FLAT, never auto-deleted)
```

Rules: one file per day → `dayFile()` (flat); rotation with several files per day →
`dayDir()` (subfolder); aggregates → plain names under `sysDir()`. Email senders
(SMTP + Google) attach an explicit file path directly (single-file mode) and
date-filter flat files in `/{sys}@date` listings (`wk*-oee.csv` always attached,
as before). Auto-cleanup candidates are dated subfolders **plus** flat day-files
(`isDayFile()`); aggregates are never candidates. Readers use flat paths only
(no legacy fallback — old `PROXIMITY_<date>/` subfolders stay readable in `/files`
but are no longer written).

---

## 9. Runtime engine

- **Storage profile (build-time, owned by the board)** — `ENABLE_SDCARD` selects the
  whole backend: `1` compiles `sdcard.cpp` + `sd_*_impl.h` (SDMMC or SPI driver, mount
  and write tasks, retry timer, card pins); `0` compiles only the stubs in `sdcard.h`
  and `runtime_storage.cpp`, so no SD driver/task/pin is linked. Defaults come from
  `user_config.h` board A (N16R8 devkit = 0, no socket) and `board_pins.h` blocks
  (8DI8DO, S3 CAM, Touch7 SPI, P4 = 1); `user_config.h` STEP 1 can override, and packs
  only force it where the profile needs the library (RADIO local playback). Runtime
  order afterwards: SD when `sdcardShouldUseSD()`, else LittleFS at the same path, else
  the PSRAM VFS. Full matrix + A/B job: `ARCHITECTURE.md` §6.2. Measured static cost of
  compiling SD on a no-socket profile: **+10,208 B DRAM, +196,608 B PSRAM bss,
  +186,560 B .bin** (CI run 46718291907); the 64 KB internal reserve is unchanged.
- **Data capture + buffered flush** — `runtime_storage.cpp`: per-source double buffers
  (`activeBuffer`/`flushBuffer`) swap and a dedicated `sdCardWriteTask` flush data at the
  configured `flush_interval`; everything short-circuits when `getSdcardEnabled()` is false
  (data is used for email/alerts/recipients only, not stored).
- **SD mount management** — `sdcard.{h,cpp}`: `sdcardBeginAsync()` (background mount),
  `sdcardUnmount()`, `sdcardIsMounted()`, `sdcardTotalBytes()`/`UsedBytes()`,
  `sdcardStatus()`.
- **PSRAM fallback VFS** — `psram_vfs.cpp`: when SD unavailable, `currentStorageMode`
  becomes `STORAGE_MODE_PSRAM` and data is stored in volatile PSRAM (lost on reboot).
  PSRAM holds only temporaries (G-code blob, buffers, stream staging).
- **Flash LittleFS unload (no-SD only)** — `flash_fallback_store.h` (writers),
  `flash_fallback_cleanup.h` (cleanup): PSRAM unloads to SD or LittleFS at the
  configured `flush_interval` (minimum 10m, default 30m all packs), earlier when
  the capture buffer fills (64KB coalesced), and always before reboot/OTA
  (`safeReboot()` flushes all slots — same guarantee as the SD path). Single
  funnel: pipeline entry points + MODBUS direct (same TU as the pre-reboot
  flush, one slot instance). Layout: `/data/<sys>/<SOURCE>_<DD-MM-YYYY>[_<idx>].<ext>`
  (o espelho LittleFS é a árvore do SD sob `/data` — `storage_paths.h`; `/data_fallback` e `/oee` desapareceram)
  (256KB/file rotation), `/oee/PROXIMITY_<DD-MM-YYYY>.csv` + `/oee/wk<NN>-oee.csv`
  (OEE mirrors, same bytes/layout as SD), `/sensor_history/<YYYY-MM-DD>/` (`.csv` +
  `.chart`, identical paths), `/logs/...` (log mirror, identical paths).
  Only `.csv`/`.txt`/`.log`/`.chart` ever reach LittleFS; G-code, AVI, photos and
  other blobs stay in PSRAM (or SD when present). Every write is skipped when
  free flash < 1MB (`/config` reserve); pre-NTP data stays in VFS.
- **Read order is always SD first, then LittleFS** (PSRAM stays the hot tier in
  between: sub-flush-interval data lives only there). `storageListFiles` /
  `storageReadFile` merge SD → VFS → Flash (bulk overlap skipped once the hot tier
  hits; `/oee` + `/sensor_history` never overlap and always merge). Day-email
  senders (SMTP + Google: listing, streaming, partial ranges, scan queue) and the
  charts/OEE pages (`chartHistoryReadSensorJson`, shift-history, hourly breakdown)
  all resolve the three tiers. EMAILDAY accepts an explicit date without SD
  via the Flash mirror (VFS only ever holds today).
- **Flash LittleFS mirror (no-SD only)** — `log.cpp:mirrorLogToLittleFS()`: event log +
  30min buffer flush are mirrored best-effort to `/logs/...` on LittleFS (primary stays
  PSRAM VFS, readers unchanged). Skips when free flash < 1MB so `/config` space is
  never starved. Sporadic events + 4KB/30min cap → negligible wear.
- **Auto-cleanup (always active, no toggle)** — `data_sd_pipeline_impl.h:sdAutoCleanupIfNeeded()`
  for SD; `flash_fallback_cleanup.h:flashAutoCleanupIfNeeded()` for Flash (allowlist
  `/data` (uma raiz: `<sys>`, `logs`, `sensor_history`, `DEBUG`); `/config`, `pages.reg`, `/falas`,
  `/playlists`, `/library` never candidates; aggregates/`PENDING`/`nodate` skipped).
  Two tiers, same on SD/Flash/PSRAM-VFS: HARD (usage > threshold %) deletes the oldest
  entry whatever its age; SOFT (at/below threshold) deletes only entries older than
  `keep_days` (default 30, no forever). One entry per 6h (SD/Flash) or per write (VFS),
  oldest first; PSRAM VFS keeps a 95% OOM backstop. GRBL files: `grbl_handler.cpp`
  same policy.
- **Email reports** — `manage_email_impl.h` / `runtime_email.cpp`: `getSdcardEmailSend()`
  gates sending data by email; `getSdcardStructured()` adds attachments when set;
  `getEmaildayExtraEmails()` feeds the EMAILDAY command (`command_executor.cpp:550`).
- **File format** — `log.cpp:1059` and `proximity_manager.cpp` flush CSV at the configured
  flush interval; folder name = `SystemName_DD-MM-YYYY`.
- **Waveshare clock-aligned flush** — `sensors/proximity_manager.cpp:1271`: on the Waveshare pack,
  when the flush interval is `30m`, CSV writes align to fixed clock boundaries (00:00, 00:30, …) so
  proximity rows land on predictable timestamps. Between boundaries, the buffer may still flush
  early when full to prevent data loss; the next scheduled boundary write still fires on time.
  The interval parser (`stringToInterval`/`intervalToMs`) lives in `sd_rotation_manager.h`
  (legacy `SDRotationManager` object removed — the data_*.txt /logs fan-out it performed had no callers).

---

## 10. i18n keys

**Added (full PT/EN coverage, `lang_en_ui.h` + `lang_pt_ui.h`):** 1 key(s) — `storageVolatile`. HTML fallback text is English; PT is served from the packs.

`settTabStorage`, `sdMountBtn`, `sdTipMount`, `sdUnmountBtn`, `sdTipUnmount`,
`sdRefreshBtn`, `sdTipRefresh`, `sdSavingTitle`, `sdInfoBuf`, `sdInfoActive`, `sdInfoModes`,
`sdInfoFormat`, `sdInfoEmail`, `sdInfoFolder`, `sdThBuffer/Active/Format/Email`,
`sdTipWritePause`, `sdTipActive`, `sdTipFormat`, `sdTipEmailReport`, `sdAutoCleanupTitle`,
`sdThCleanupThreshold`, `sdThKeepDays`,
`sdTipCleanupThreshold`, `sdTipKeepDays`, `sdAutoCleanupNote`, `btnSave`, `sdTipSave`,
`sdCommandsTitle`, `sdCommandsHint`, `sdCmdEmaildayDesc`, `sdCmdEmaildayDateDesc`,
`sdCmdLogdayDesc`, `sdCmdLogdayDateDesc`, `sdCmdSensordayDesc`, `sdCmdSensordayDateDesc`,
plus runtime strings `alertSaved`, `alertSaveError`, `alertConnError`, `sdStatusNoData`,
`sdStatusDisabled`, `sdStatusMounted`, `sdStatusUsed`, `sdStatusFlash`, `sdStatusFailure`,
`opYes`, `opNo`,
and `sdGettingStatus` (initial "Getting status..." cell), `sdUnmountConfirm`
("Unmount the SD card?" confirm dialog).

> The HTML fallbacks are English (good) but the auto.js **runtime fallbacks are PT**
> (now English: `"No SD data"`, `"Mounted"`, `"Configuration saved!"` … — SD-5 fix).

---

## 11. Review findings & improvement ideas

| # | Finding | Severity | Status |
|---|---|---|---|
| 1 | **Save no longer wipes fields not exposed on this page.** `saveConfig()` now preserves and re-sends `structured`, `email_from_sd`, `max_size_mb`, `emailday_extra_emails` (cached from `GET /api/sdcard-config`), so a save here no longer erases EMAILDAY extra emails or resets those settings. | High | **fixed** (auto.js + client) |
| 2 | **Dead duplicate `initSdcardPage()`** — shadowed by the auto.js version, undefined helpers, wrong endpoint. **Fixed:** removed with the inline script (5.8 KB); the renderer's footer call still uses the auto.js version, and `test_storage_settings.cpp (was test_sdcard_page_body.cpp, T54)` asserts no `<script>`/`bindClick`/`apiGet`/`apiPost` remains in the body. | Medium | fixed |
| 3 | **Commands card never rendered.** `SDCARD_COMMANDS_SECTION` (EMAILDAY/LOGDAY/SENSORDAY help) was defined but not printed. It was later rendered, then **removed for good on 2026-11-28**: those are e-mail recipient commands and the examples stay on `/recipients` only. The asset constant and its 8 i18n keys are gone; a native test asserts `/sdcard` no longer carries it. | Medium | **closed (by design)** |
| 4 | **`#sd_msg` element missing + dead `j.disabled` branch.** **Fixed:** the feedback element is back under the mount/unmount/refresh buttons and `/api/sd-status` carries `disabled` (no SD backend, or data saving off). Proven by `test_sdcard_feedback.js` (mount/unmount feedback lands in `#sd_msg`; `disabled:true` renders "SD disabled") and the native flag/markup cases. | Low | fixed |
| 5 | **PT runtime fallbacks in auto.js + server fixed.** Runtime fallbacks and server codes/messages are now English (`No SD data`, `Mounted`, `Configuration saved!`, `invalid_flush_interval`, `Config saved`, `Mount started in background`, `Counter reset`). | Low | **fixed** |
| 6 | **`keep_days` "∞" semantics.** The option is back as default (0 = infinity): no age limit — files stay until usage crosses the threshold, then the oldest goes whatever its age to hold it. With 30/90/180/360, older files also go below threshold. | Medium | **fixed** |
| 7 | Page shows status of buffer only via `/api/sd-buffers` (exists but unused here); no buffer-usage widget on the page. | Info | open |
| 8 | **Storage page unified (Flash + always-on cleanup).** Title/button renamed to "Configurar Armazenamento"; descriptions left-aligned with SD·Flash·PSRAM modes box (`sdInfoModes`, PT+EN); autoclean toggle removed (always active, only threshold % default 70 + keep days); `/api/sd-status` + status line show LittleFS usage; Flash cleanup allowlist never touches `/config`; no-SD logs mirrored best-effort to LittleFS. Follow-up: full no-SD unload (`/data_fallback`, `/oee`, sensor `.chart`), read order SD → PSRAM → Flash in day-emails + charts/OEE pages, buffer-write minimum 10 m (default 30 m all packs), explicit EMAILDAY/SENSORDAY dates via the Flash mirror. | — | **fixed** |
| 9 | **Storage page merged into System Settings (T54).** The body became the fourth tab; `/sdcard` redirects, the system Save hides on this tab, and the seven paragraph descriptions became six one-line labels (`sdInfoPsram` folded into `sdInfoModes`). T59 removed the separate Home shortcut — storage is reached through System Settings. Tests: `test_printer_tabs.js` (9 cases) + `test_storage_settings.cpp` (9 cases / 149 asserts, including the EN/PT pack text and the one-tile Home). | High | **fixed** |

---

## 12. Source map

| Concern | File |
|---|---|
| Renderer | `chatgpt/src/webpages/renderers/printer_page_renderer.{h,cpp}` (tab + panel) |
| HTML assets (PROGMEM) | `chatgpt/src/webpages/assets/fragments_storage_asset.{h,cpp}` |
| Routes (WiFi + Ethernet) | `chatgpt/src/webpages/routes/web_routes_storage.cpp` (`/sdcard` 302), `ethernet_bootstrap_routes.h` |
| HTTP handlers | `chatgpt/src/webpages/handlers_unified/storage_handler.cpp` |
| Shared JSON builders / actions | `chatgpt/src/web_shared_logic.{h,cpp}` |
| Live client JS | `chatgpt/src/webpages/auto_js.h` (`initSdcardPage`) |
| Tests | `tests/native/test_storage_settings.cpp`, `tests/web/test_printer_tabs.js`, `tests/web/test_sdcard_feedback.js` |
| Config storage | `chatgpt/src/ConfigManager.{h,cpp}` (`sdcard` section) |
| Storage engine / PSRAM / cleanup | `chatgpt/src/runtime_storage.cpp`, `psram_vfs.cpp`, `flash_fallback_cleanup.h`, `log.cpp` (LittleFS mirror), `sdcard.{h,cpp}` |
| Email / day commands | `manage_email_impl.h`, `runtime_email.cpp`, `command_executor.cpp:550` |
| Self-test manifest | `test_manifest_handler.cpp:264` (`PAGE("/sdcard", ENABLE_PAGE_SDCARD)`) |
## System folder created at mount (2026-12-27)
- On every successful SD mount (boot or 30 s hot-plug auto-mount), `sdcardBegin()` now creates `/<sys>` immediately (`configManager.getSdcardName()`, fallback system name / `SD_LOG`) instead of waiting for the first CSV write — so `/files` shows the system folder at boot even with no USB pen and before any telemetry arrives. Logs `SD: system folder /<sys> created` only when newly created.
