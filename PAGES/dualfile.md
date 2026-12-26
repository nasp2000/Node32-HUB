# Dual File Manager — `/dualfile`

> One-stop reference for the **two-panel file manager page**: purpose, layout, every
> button/input, client logic, API endpoints and the firmware-side SD/PSRAM/LittleFS access.
> Written for both humans and AI agents.


> Screenshot: `desktop/dualfile.png` (1440 × 900, **smoke capture** — no live board serves
> `/dualfile`: `ENABLE_DUALFILE` is 1 in every P4 pack with File Explorer, so the image is rendered
> from the shipped asset with `tests/web/build_desktop_shots.py` + `desktop_smoke_shot.js`,
> mock API seed, same HTML/CSS/JS the firmware streams). Left pane SD (`gcode`, `logs`,
> `photos`, `reports` + three files), right pane Flash (`config`, `charts`, `reports` + three
> files), F1–F10 bar and the command line. It also documents **DF-6** (fixed: selectors sync on load/swap). Index and proof in `desktop/README.md`
> §3.12.
---

## 1. Objective

A **Norton-Commander-style dual-pane file manager** (left + right panels) for copying,
moving, viewing, editing, renaming, creating, deleting, downloading and uploading files
across **SD**, **Flash (LittleFS)**, **PSRAM VFS** and the **USB pen** (`storage=usb`, FAT32 MSC; optional when mounted). Keyboard-first: F-keys, cursor
navigation, quick search, wildcard selection and a command line. Served as a standalone
page (no auto.js dependency — self-contained inline JS).

---

## 2. Access & routing

| Item | Value |
|---|---|
| Page URL | `GET /dualfile` |
| Feature flag | `ENABLE_DUALFILE` (`config_defaults.h:282`, **default `0`**; `1` in `PACK_P4_CNC`, `PACK_P4_USB_SERVER`, `PACK_NODE32_TCP`, `PACK_P4_CAM`) |
| WiFi server | `web_routes_dualfile.cpp:14` — `sendDualFilePageResponse` (PROGMEM `beginResponse_P`, `Cache-Control: no-cache`) |
| Ethernet (W5500) | not registered on Ethernet (page is WiFi/manual-route only) |
| Entry | File Explorer (`/files`) second header row "🗃️ Dual File Manager" button + description + tooltip (`files_page_handler.cpp`, `target='_blank'`), shown when `ENABLE_DUALFILE==1`; removed from the Home page |
| Auth | `ensureBasicAuth` + `allowHtmlClient` |
| Session exemption | ALWAYS exempt (included by decision; no `auto.js` on the page) — never kicked by time |

Page is a **single PROGMEM blob** `PAGE_DUALFILE` (`page_dualfile_asset.h`, ~1151 lines)
with all CSS + JS inline. `lang="pt"`, no `data-i18n` except tooltips (`dfTip*`).

---

## 3. Layout

```
body (flex column, full-height)
 ├ #toolbar
 │  ├ L: path input (#path-input-left) + refresh (#refresh-left-btn)
 │  ├ auto-refresh indicator (#auto-refresh-indicator, "⟳ AR")
 │  └ R: path input (#path-input-right) + refresh (#refresh-right-btn)
 ├ #panels
 │  ├ #panel-left.panel.active
 │  │   ├ header: path label, storage select #stor-left (sd/flash/psram), refresh
 │  │   ├ filter: #filter-left + clear
 │  │   ├ list #list-left (table: [sel] Name | Size | Date)
 │  │   └ footer #footer-left ("N dirs, M files" + free KB)
 │  └ #panel-right.panel  (mirror: #stor-right, #filter-right, #list-right, #footer-right)
 ├ #fkey-bar  → F1 Help | F2 Menu | F3 View | F4 Edit | F5 Copy | F6 RenMov | F7 MkDir | F8 Delete | F9 Menu | F10 Exit
 │   (mobile ≤600px: panels stack vertically; fkey-bar scrolls horizontally,
 │   table min-width 600px so key labels never wrap mid-word)
 ├ #cmd-line  → prompt ">" + #cmd-input
 ├ #menu-bar  → File | Command | Options | Right (dropdowns)
 ├ #toast, #loadingOverlay, #help-modal, #viewer-modal, #upload-progress
 ├ #op-overlay → centered operation status box (#op-box: title, from/to, state,
 │   progress bar + percent/bytes, result/error; auto-closes after done/failed)
 ├ #confirm-modal → inline confirm/prompt dialog (never native confirm/prompt)
 ├ #context-menu → right-click file/folder context menu (View/Edit/Download/Copy/Rename/Delete)
 └ hidden #file-upload-input (multiple)
```

Row content: `*` when selected, icon per extension (📁 dir, ⚙ gcode/nc/ngc, 📄 txt/log/csv/json,
📦 zip/gz/tar, ⚙ bin/hex, 📄 other), name, size (files), date `YYYY-MM-DD HH:MM`.

---

## 4. Inputs / buttons

| Element | ID | Behaviour |
|---|---|---|
| Panel path | `#path-input-left` / `-right` | Enter → navigate to typed path; Esc blurs |
| Panel storage | `#stor-left` / `#stor-right` | select sd/flash/psram → reset to `/` and reload |
| Panel refresh | `#refresh-left/right` + `#refresh-left-btn/-right-btn` | reload panel list |
| Panel filter | `#filter-left/right` | live name filter; Esc / ✕ clears |
| Command line | `#cmd-input` | Enter runs `processCommand`; ↑/↓ history (persisted in `localStorage['dualfile_cmd_history']`, max 50) |
| File upload | `#file-upload-input` | multiple files → `/api/dualfile/upload` with XHR progress bar + center status box (pt/en) |
| File menu → FTP Remote | `.md-item` (`menuDefs.file`) | opens the remote FTP directory **inside the active panel** (`storage=ftp`, `path=/`, no redirect/new tab). Uses the saved FTP Upload config (host/port/user/password/anonymous). Fully writable like FTP Upload: list/view (`LIST`/`RETR`), edit/upload (`STOR`, files buffered in PSRAM at 8 MB cap), mkdir (`MKD`), rename (`RNFR`/`RNTO`), delete (`DELE`/`RMD`), download (`/api/sd/download?storage=ftp`), copy local↔FTP (`STOR`/`RETR`; FTP↔FTP rejected). Selectable as `FTP` in the storage selector/cycle. Needs `ENABLE_FTP_CLIENT=1` (P4_USB_SERVER, NODE32_TCP, P4_CAM; on packs without FTP the panel reports `FTP client disabled`). |

### Function keys

| Key | Action |
|---|---|
| F1 | help modal |
| F2 / F9 | File menu |
| F3 | view file (text, 64 KB) |
| F4 | edit file (text ≤ 64 KB, Ctrl+S save) |
| F5 | copy selected → other panel |
| F6 | rename / move |
| F7 | new folder |
| F8 | delete selected |
| F10 | `window.close()` (exit) |

### Keyboard

`Tab` switch panel · `↑↓` cursor · `PgUp/PgDn` ±10 · `Home/End` · `Enter` open ·
`Backspace` parent · `Insert`/`Space` select · `+`/`-` wildcard select · `*` invert ·
`Ctrl+R` refresh · `Ctrl+L` left · `Ctrl+U` swap panels · `Alt+F1/F2` cycle storage ·
`Esc` close modal/menu · `[a-z0-9]` quick search (NC-style, 1 s window).

`F1`–`F10` are dispatched before the input-focus guard, so they work while the
autofocused command line or a filter field holds focus. The other navigation shortcuts
(`Tab`, arrows, quick search, …) apply only when focus is not in an input/textarea.

### Command line commands

`cd <path>` · `copy` · `move` · `del` · `mkdir` · `view` · `edit` · `help` · `exit`.

---

## 5. Client-side logic

- **State**: `state.{left,right}` each `{path,storage,entries[],selected{},sortBy,sortAsc,cursor,filter,storageInfo}` + `active` (left/right) + `cmdHistory` + `quickSearch`.
- **`loadPanel(side)`**: `GET /api/dualfile/list?path=&storage=` (+`filter=`), guards stale responses with a per-side request id; shows error via `customAlert` (toast).
- **`renderPanel(side)`**: builds table; dirs first, sort by name/size/time/ext (`toggleSort`); highlights cursor + selection rows.
- **Selection**: `toggleSort`, `onRowClick`, `onRowDblClick` (dir → enter, file → `viewFile`), `onRowContextMenu` / `openContextMenu` (right-click row selects it, opens `#context-menu`: View/Edit/Download for files, Copy when a file is selected, Rename/Move and Delete; labels follow the active PT/EN language; closes on action/outside click/Escape).
- **`viewFile` / `openEditor`**: `GET /api/dualfile/view?mode=text&limit=65536`; editor refuses >64 KB; `saveEditorFile` → `POST /api/dualfile/write`.
- **`_dfJsonFetch(url, opts)`**: wraps `fetch` + JSON parse and retries HTTP 429 (SD 1 s throttle) up to 4 times, 1.2 s apart; used by list/view/write/copy/rename/mkdir/delete.
- **`showOperation` / `updateOperation` / `finishOperation`**: center status box during copy, rename/move, delete, mkdir and upload (op title, from→to, state, optional progress %, result/error); result stays 1.2 s on success / 3 s on error then auto-closes and refreshes panels. Inline dictionary `DF_STATUS_I18N` (EN/PT, chosen via `localStorage.ui_lang_code` or `navigator.language`).
- **`customConfirm` / `customPrompt`**: inline `#confirm-modal` (OK/Cancel + optional text input), used by delete, rename, mkdir and wildcard selection — no native `confirm()`/`prompt()`.
- **`copySelected` (F5)**: copies selected/cursor files **sequentially** via `_copyEntry`: local storage uses `POST /api/dualfile/copy-start` then polls `GET /api/dualfile/copy-status` every 250 ms while updating the center box (`File i of n · done / total (pct%)` + bar width); FTP pairs use the sync copy. Falls back to sync `POST /api/dualfile/copy` on `HTTP 404` (older firmware). Reports `Copied N file(s)` or partial failures with the last error; refreshes both panels after close.
- **`renameFile` (F6)**: `customPrompt` → `POST /api/sd/rename` (`json=1`, absolute src/dst) with center status box.
- **`createDir` (F7)**: `customPrompt` → `POST /api/sd/create-dir` (`json=1`) with center status box.
- **`deleteSelected` (F8)**: `customConfirm` → `POST /api/sd/delete` (`json=1`) **sequentially** per item with center status box.
- **`uploadFile`**: XHR `POST /api/dualfile/upload?path=&storage=` per file, sequential with progress bar + center status box.
- **`swapPanels` (Ctrl+U)**: exchanges both panels' full state.
- **`cycleStorage` (Alt+F1/F2)**: rotates sd→flash→psram.
- **Auto-refresh** (Options menu): `setInterval` reload of both panels every 30 s + `⟳ AR` indicator.
- Menus via `menuDefs` + `openMenu`/`closeMenu`; help modal with key reference. The dropdown is `position:fixed`, clamped horizontally and opens above the bottom menu bar when it would overflow the viewport.
- i18n via `t(k,fb)` helper (window._t → localStorage cache → fallback) for the few `dfTip*` titles; **most UI strings are hardcoded EN** ("Loading...", "Filter...", "Delete N item(s)?", etc.); dialogs use native `prompt()`/`confirm()` (project-rule divergence — finding DF-2).

---

## 6. Server API

Routes in `web_routes_dualfile.cpp`; handlers in `handlers_unified/dualfile_handler.cpp`
(guarded `ENABLE_DUALFILE`; 404 stubs when off). All responses `{success:…, error?}`.

| Endpoint | Method | Purpose |
|---|---|---|
| `/api/dualfile/list?path&storage&filter` | GET | list dir → `{success,path,parent,separator,entries:[{n,d,s,t}],total_kb,used_kb,free_kb}`; PSRAM listing returns `"PSRAM VFS listing not supported"` (Phase 1); path-safe via `SDSecurity`; 429 rate limit (1 s) / 503 SD busy |
| `/api/dualfile/copy` | POST | `src&src_storage&dst&dst_storage` → synchronous stream copy (32 KB buffer, watchdog yield every 512 KB; rejects same src/dst); verifies every read/write, removes partial destination on failure; `{success:true,copied,path}` |
| `/api/dualfile/copy-start` | POST | starts the single local copy job in a FreeRTOS task (`dfCopy`, stack 6 KB) → `{success:true,state:"running"}`; `409` if busy, `429` SD throttle, rejects FTP (sync copy) |
| `/api/dualfile/copy-status` | GET | snapshot of the copy job → `{success,state:"idle|running|done|failed",done,total,path,error?}`; polling keeps the HTTP server responsive during the copy |
| `/api/dualfile/view?path&storage&mode=text|hex&offset&limit` | GET | read file (default limit 4096, max 65536) → `{content,hex,ascii,total_size,truncated}`; errors `ENOENT`/`EISDIR`/`OOM` |
| `/api/dualfile/write` | POST | `path&storage&content` (urlencoded) → write ≤ 64 KB (`413` over) |
| `/api/dualfile/upload?path&storage` | POST | body accumulator (manual route) → streaming write with progress; verifies every chunk write and final `written == total` (`Write failed` / `Incomplete upload`); SD/Flash/USB/FTP |
| `/api/sd/rename` | POST | reused for rename (F6), `json=1`; accepts absolute `src`/`dst` with `cwd`, returns `{success:false,error:"rename_failed"}` when the FS rename fails |
| `/api/sd/create-dir` | POST | reused for mkdir (F7), `json=1` |
| `/api/sd/delete` | POST | reused for delete (F8), `json=1` |

`isSdOperationAllowed()` rate-limits SD operations to 1/s (429 otherwise); SD access uses
`acquireSDAccess`/`releaseSDAccess`; Flash writes increment the flash write counter.

---

## 7. Persistence

- **Command history** persisted in browser `localStorage['dualfile_cmd_history']`.
- File operations read/write the active storage directly (SD / LittleFS / PSRAM); no config
  files are written by this page.

---

## 8. Runtime engine

- **Storage resolution** — `resolveStorageType(req)` / `getFileSystem(req)`: prefers the
  requested storage, falls back to SD (mounted) → PSRAM → Flash depending on flags.
- **SD access** — guarded by `acquireSDAccess` (8 s) + 1-op-per-second rate limit; PSRAM
  mode short-circuits SD requests when `currentStorageMode == STORAGE_MODE_PSRAM`.
- **Flash writes** — counted via `flashIncrementWriteCount`.
- **Path safety** — `SDSecurity::normalizePath` + `isPathSafe` on every read/write/list
  (traversal blocked).
- **Upload streaming** — `DualFileUploadCtx` accumulates body in chunks straight to the open
  `fs::File` (no RAM copy), closes + releases the SD lock on completion.
- **Copy streaming** — local copy uses a 32 KB heap buffer (2 KB stack fallback) and yields
  once per 512 KB; >8 MB files are supported (FTP remote copy still keeps its 8 MB cap in
  `ftp_client.cpp`). Same-storage same-path copies are rejected before opening the destination.
  The page uses the async task (`copy-start`/`copy-status`, job progress updated per chunk and
  snapshotted under a spinlock) so the HTTP server stays responsive and the center box shows a
  real percentage; `/api/dualfile/copy` remains as the sync endpoint and FTP/old-firmware fallback.

---

## 9. i18n keys

`dfTipRefresh`, `dfTipStorage`, `dfTipFilter`, `dfTipFilterClear`, `dfTipFKey`, `dfTipUpload`,
`dfTipCmd` (tooltips only). The center status box and inline confirm/prompt modal carry their
own EN/PT dictionary (`DF_STATUS_I18N` in the page script; language from
`localStorage.ui_lang_code`, else `navigator.language`). **Remaining static labels/menus are
hardcoded EN**; no native `prompt`/`confirm` remains — see findings.

---

## 10. Review findings & improvement ideas

| # | Finding | Severity | Suggested fix |
|---|---|---|---|
| 1 | **`/api/dualfile/list` on PSRAM returns "PSRAM VFS listing not supported"** but the UI offers a PSRAM storage option and cycles into it — dead/broken option. | Medium | Implement PSRAM listing (mirror `psramVFSListFiles` like `/files`) or hide the option. |
| 2 | **Native `prompt()`/`confirm()` used** (rename, mkdir, delete, wildcard, command help) — violates the `customAlert`/`customConfirm` project rule (page has its own toast-based `customAlert`/`customConfirm` but the native ones bypass it). | Medium | **fixed:** inline `#confirm-modal` (`customConfirm` + `customPrompt`), all call sites migrated. |
| 3 | Page is `lang="pt"` but **all UI text is hardcoded EN** — **fixed:** `lang="en"`. | Low | **fixed** |
| 4 | **Command history and menus are English-only** with no i18n keys; `menuDefs` labels are raw strings. | Low | Add i18n keys if translations are desired. |
| 5 | `customConfirm` is defined but delete uses the **native** `confirm()` path (only `deleteSelected`); the overlay `customConfirm` is effectively unused. | Low | **fixed:** `deleteSelected` uses inline modal. |
| 6 | Copy is limited to **8 MB** with no UI hint; >8 MB files silently fail per file. | Info | **fixed:** limit removed, 32 KB streaming + write verification + same-path guard; >8 MB verified by tests awaiting firmware OTA to board. |
| 7 | Page not registered on Ethernet; `registerDualFileRoutes` only adds the WiFi manual route. | Info | Note: dual-file is WiFi-only by design. |
| 8 | **F1–F10 dead while command line/filter input focused** (keydown returned early on `INPUT`/`TEXTAREA` before the function-key switch). | High | **fixed:** F-keys dispatch through `doFKey()` before the input-focus guard. |
| 9 | **File/Command/Options/Right menus appeared to do nothing** (absolute dropdown positioned at `rect.bottom` of the bottom bar, off the bottom of the viewport). | High | **fixed:** fixed positioning, viewport clamp, opens above when needed. |
| 11 | **DF-6 storage selector mismatch on load/swap** — selectors now sync to `state[side].storage` in `loadPanel()` and `swapPanels()`; `usb` added to cycle. | Low | fixed |
| 10 | **FTP remote directory could only be inspected on `/ftp`, not from DualFile** (DualFile is a full-screen manager). | Medium | **fixed:** `FTP Remote` menu / `FTP` storage opens the remote directory in the active panel using the FTP Upload config; writable PASV list/STOR/RETR/MKD/RMD/RNFR/RNTO; no redirect. |
| 12 | FTP remote write operations (first pass was read-only; corrected because the P4 already writes via FTP Upload). | Info | **fixed:** edit/upload/mkdir/rename/delete/download/copy local↔FTP enabled; uploads buffered in PSRAM ≤8 MB (larger uploads rejected with clear error); FTP↔FTP copy rejected. |
| 13 | **Multi-file copy/delete fired all requests in parallel**, ignored directories in the copy total (progress stuck) and showed only a toast; SD 1 s throttle returned 429 on the refresh right after every action. | High | **fixed:** sequential copy/delete with per-item center status box; 429 retry (4×, 1.2 s) in `_dfJsonFetch` for list/view/write/copy/rename/mkdir/delete; panel refresh after box close. |
| 14 | **Rename/move in a subdirectory did not rename** (page sent absolute `src`/`dst` + `cwd`, handler prefixed `cwd` again) and the endpoint still answered `{"success":true}` because `fs::rename()` result was ignored. | High | **fixed:** `files_handler.cpp` accepts absolute `src`/`dst`, checks `rename()` return and returns `{success:false,error:"rename_failed"}`; page shows failure in center box. |
| 15 | **Copy ignored destination write errors and reported success** with a short file; 10 ms delay per 4 KB made 6 MB take 27 s (~232 KB/s) and blocked HTTP for the whole copy. | High | **fixed (firmware entry, awaits OTA):** 32 KB buffer + yield every 512 KB, read/write verification, partial destination removed on failure, same-path guard; page copy now runs in a FreeRTOS task (`copy-start`/`copy-status`) so HTTP stays responsive. |
| 16 | **Upload accepted short writes as success** (`written < total` still returned 200). | Medium | **fixed:** every chunk write checked (`Write failed`), final completeness checked (`Incomplete upload`). |
| 17 | **No operation status during copies/actions**; user saw only a toast after completion. | Medium | **fixed:** centered `#op-overlay` box (operation, source→dest, state, progress, result/error, closes at end) with EN/PT inline dictionary; jsdom coverage in `tests/web/test_dualfile.js`. |
| 18 | **Board validation 2026-12-26 (v1.123, ESP32-P4, 192.168.1.11):** 10.47 MB USB→SD copy rejected (`>8MB`), 625 KB copy verified (sha256), 3× 6 MB stress copies verified/heap stable, rename subdir bug + 429 confirmed. Full numbers in local `docs/dualfile-testes.md` (git-ignored by rule). | Info | Firmware fixes in this commit await explicit OTA order to reach the board. |
| 19 | **Copy progress was an empty static bar** — the center box could not show how far the copy was. | Medium | **fixed:** async copy task exposes `done/total` via `copy-status`; page polls and shows `done / total (pct%)` + bar width; sync fallback kept for old firmware/FTP. jsdom tests for polling/progress. |
| 20 | **No right-click context menu on panel files** — every action needed F-keys/menus. | Medium | **fixed:** `#context-menu` with View/Edit/Download/Copy/Rename-Move/Delete (PT/EN labels), selects the clicked row and clamps inside the viewport; closes on action/click-away/Escape/scroll. jsdom tests for file/dir/PT menus. |

---

## 11. Source map

| Concern | File |
|---|---|
| Page HTML/CSS/JS (PROGMEM) | `chatgpt/src/webpages/assets/page_dualfile_asset.h` |
| Renderer | `chatgpt/src/webpages/renderers/dualfile_page_renderer.{h,cpp}` |
| Routes | `chatgpt/src/webpages/routes/web_routes_dualfile.{h,cpp}` |
| API handlers | `chatgpt/src/webpages/handlers_unified/dualfile_handler.{h,cpp}` |
| SD access / safety | `chatgpt/src/sdcard.{h,cpp}`, `sd_security.h` |
| Flash (LittleFS) | `chatgpt/src/littlefs_manager.{h,cpp}` |
| PSRAM VFS | `chatgpt/src/psram_vfs.{h,cpp}` |
| Home entry | `chatgpt/src/webpages/renderers/home_page_renderer.h:277` |
| Self-test manifest | `test_manifest_handler.cpp:293`, `selftest_handler.cpp:90,162` |