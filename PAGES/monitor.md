# Monitor / Serial Monitor — `/monitor` + `/serial-monitor`

> One-stop reference for the **Data Reception (RX Monitor)** and **Serial Monitor (log
> terminal)** pages: purpose, layout, every button/input, client logic, API endpoints and
> the firmware-side buffers/log pipeline they surface. Written for both humans and AI agents.

> Screenshot: `desktop/monitor.png` (1440 × 1038 — `/monitor`: Actions, Send Command and the
> live RX buffer with proximity telemetry) and `desktop/serial_monitor.png` (1440 × 900 —
> `/serial-monitor` with 500/500 messages; captured with `--anon` so the device MAC/IPs are
> placeholders). **That image predates MON-8** (it was taken with `--wait 95000` because the
> old first poll asked 500 messages and took ≈90 s — `BACKLOG.md` MON-7); the page now
> paints 60 messages and backfills to **300/300**, so the screenshot has to be recaptured on
> the first build that ships MON-8. `desktop/buffer_viewer.png` (1440 × 900) covers the
> full-screen **Buffer Viewer** opened from `/monitor` → Open RX Viewer. Index and proof in
> `desktop/README.md`.

---

## 1. Objective

Two companion pages under `ENABLE_PAGE_MONITOR`:

- **`/monitor`** — "📥 Data Reception": live view of the **received data buffer** (last 100
  lines), plus a quick command sender (System / RS232 / Modbus). It opens the same buffer in
  a full-screen **Buffer Viewer** (`/buffer-viewer`) for local processing on the PC.
- **`/serial-monitor`** — "Serial Monitor": a full-screen debug terminal that tails the
  **virtual log** (all `sendVirtualMessage` output, module-tagged), with search, filters,
  pause, copy/export and an inline command box. This is the web counterpart of
  `logger_impl.h` / `pushLogToPsram`.

All three count as **concurrent web sessions** (`allowHtmlClient`) but are
**ALWAYS exempt** — local-processing pages never kick by time, Access option not needed
(flag in `<head>` before `auto.js`, `web_monitor_pages.cpp`).

---

## 2. Access & routing

| Item | Value |
|---|---|
| Page URLs | `GET /monitor`, `GET /serial-monitor`, `GET /buffer-viewer` |
| Feature flag | `ENABLE_PAGE_MONITOR` (page + routes compiled out when `0`; both share the flag) |
| WiFi server | `web_routes_monitor.cpp:467` (`/monitor`), `:526` (`/serial-monitor`), `:508` (`/buffer-viewer`) |
| Ethernet (W5500) | `ethernet_bootstrap_routes.h:183` (`/monitor`), `:196` (`/serial-monitor`) |
| Shared streamer | `web_monitor_pages.cpp` — `streamSharedMonitorPage` (`:7`), `streamSharedSerialMonitorPage` (`:345`), `streamSharedBufferViewerPage` (`:337`) |
| Home entry | Home page "📊 Data Reception" + "📺 Serial Monitor" buttons (`home_page_renderer.h`) |
| Auth / session | `ensureBasicAuth` + `allowHtmlClient`; `ETag` + `private, max-age=15, must-revalidate` |
| Session exemption | ALWAYS exempt (local processing) — never kicked by time, no option needed |

---

## 3. Layout — `/monitor`

```
main.page > div.wrap
 ├ [🏠 Home]                     (#rx_btn_home)
 ├ H1 "📥 Data Reception"        (#rx_page_heading)
 ├ ⚙️ Actions card
 │  ├ info box (Refresh / Clear / Open RX Viewer explanations)
 │  └ buttons: #btn_refresh | #btn_clear | #btn_open_viewer
 ├ 📤 Send Command card
 │  ├ info box (select destination, type, Enter or Send)
 │  ├ select #cmd_dest (options: System=sys [RS232|Modbus if flags on])
 │  ├ input #cmd            (text, "Enter command")
 │  └ button #btn_send
 └ 📊 RX Buffer Content card
    ├ #rx_buffer_desc  ("Real-time view of received data (last 100 lines)")
    └ pre #rx_text      (monospace, left-aligned, max-height auto-sized to line count)
```

Every visible text is a **`data-i18n` / `data-i18n-html` / `data-i18n-placeholder`**
target resolved from `/api/lang` by `auto.js` (same mechanism as every other page); the
runtime status strings (sending/sent/failed) go through `window._t`. Page opens with a
fire-and-forget `POST /api/monitor-open` and closes with `POST /api/monitor-close`
(`sendBeacon`) on unload.

---

## 4. Layout — `/serial-monitor`

```
body (monospace, full-height, no scroll on body)
 ├ #toolbar
 │  ├ #srch-wrap → input #srch (search) + #srch-x (clear)
 │  ├ select #ftype (All/INFO/WARN/ERROR/DEBUG/CRITICAL_EVENT/COMMAND_RESPONSE/TELNET_EVENT)
 │  ├ select #ftag (All modules / [TAG] (count) — dynamic)
 │  ├ buttons: #btn-pause, #btn-clear, #btn-copy, #btn-export
 ├ #optbar
 │  ├ checkboxes #optAuto (auto-refresh 3 s), #optScroll (auto-scroll), #optWrap (wrap), #optRegex (regex search)
 │  └ select #ctype (System/RS232/Modbus) + input #cmd + button "📤 Send"
 ├ #statbar
 │  ├ #sMsgs (filtered count), #sTotal (total), #sPaused (visible when paused),
 │  ├ #sHeap (free heap KB), #sTime (now), #sStatus (coloured status dot)
 └ #buf  (message list: timestamp [TYPE] [tag] text; empty-state "No messages found")
```

Message rendering: colored left border per type (`typeColors`), module tag colored from a
14-color palette (`modColor`), `<mark>` highlight for search terms, click on a tag filters
by that module (`filterTag`).

---

## 5. Inputs / buttons

### `/monitor`

| Element | ID | Behaviour |
|---|---|---|
| Refresh | `#btn_refresh` | `loadRxText(100)` — refetch buffer |
| Clear | `#btn_clear` | `POST /api/clear-buffer` then refresh; disabled + dimmed while running |
| Open RX Viewer | `#btn_open_viewer` | `window.open('/buffer-viewer', '_blank')` |
| Destination | `#cmd_dest` | `sys` (default) / `rs232` / `modbus` (options gated by flags) |
| Command | `#cmd` | text; Enter or `#btn_send` triggers `send()` |
| Send | `#btn_send` | `send()` → route per target (see §7) |

### `/serial-monitor`

| Element | ID / fn | Behaviour |
|---|---|---|
| Search | `#srch` | filters `allMsgs` (plain or regex via `#optRegex`) |
| Clear search | `#srch-x` / `clearSearch()` | reset term |
| Type filter | `#ftype` | exact `m.type` match |
| Module filter | `#ftag` | exact `[tag]` match; rebuilt from seen tags |
| Pause/Resume | `#btn-pause` → `togglePause()` | stops polling; button turns red `tb-paused`; shows `#sPaused` |
| Clear | `#btn-clear` → `clearFilter()` | clears search + both filters |
| Copy all | `#btn-copy` → `copyAll()` | clipboard (`navigator.clipboard` w/ fallback), lines `ts [TYPE] text` |
| Export | `#btn-export` → `exportTxt()` | downloads `serial_monitor_<ts>.txt` |
| Auto-refresh | `#optAuto` | `setInterval(load, 3000)` |
| Auto-scroll | `#optScroll` | scrolls `#buf` to bottom on render |
| Wrap | `#optWrap` | `.wr` vs `.nw` class on messages |
| Regex | `#optRegex` | search term treated as regex (case-insensitive) |
| Command type | `#ctype` | system / rs232 / modbus |
| Command box | `#cmd` | Enter or Send → `sendCmd()` |

---

## 6. Client-side logic

### `/monitor` (`web_monitor_pages.cpp:37-435`)

- **Poll**: `setInterval(_pollRxActivity, 900)` → `GET /api/monitor-status`; if
  `buffer_seq` changed → schedule a throttled refresh (min 3 s apart,
  `_scheduleIdleRefresh`). Skipped when `document.hidden`.
- **`loadRxText(limit=100)`**: `GET /api/received-text?limit=100&t=<now>`, collapses
  blank lines, sets `#rx_text` and auto-sizes max-height via `_setRxHeightForLines`.
- **`send()`**: trims `#cmd`, picks URL from `#cmd_dest` (`/api/system-command`,
  `/api/rs232-command`, `/api/modbus-command`), `POST` JSON `{command}`; on success shows
  `✅ <response>` in the placeholder (3 s), error `❌ <response>` (4 s); clears input,
  re-enables, refocuses. Uses `e.key==='Enter'` (project rule). **MON-4:** the reply is read
  with `window._readApiReply` (auto.js), which reads the body as text and parses it only when
  possible — a non-JSON reply (503 text/HTML, truncated body) shows
  `❌ Error: HTTP <status> — <body excerpt>` instead of a generic failure or "network error".
- i18n via `data-i18n*` + `/api/lang` (auto.js); the runtime placeholder uses `_t()`.

### `/serial-monitor` (`web_monitor_pages.cpp` — `streamSharedSerialMonitorPage`)

- **State**: `allMsgs[]` (capped **`MSG_CAP=300`**), `_msgCount` (last server total),
  `_oldestSeq` (absolute seq of `allMsgs[0]`) + `_hasOlder` (older messages still in the
  ring), `isLoading`, `isPaused`, `knownTags{}` (module counts).
- **`load()`**: `GET /api/serial-monitor?limit_msgs=<PAGE_MSGS 60 | 200>&since=<count>&t=<now>`
  — first paint asks **one short page (60)** instead of the whole buffer (**MON-8**). If the
  reply's `window_start` is not exactly `_msgCount` (a hole, or the list is empty) the
  response is a reset: `allMsgs` is replaced and the anchor is rebuilt from `window_start`.
  Growth appends only the new rows through `appendNewRows()` (one `DocumentFragment`
  insertion, and it removes exactly the rows the 300-message cap dropped); a reset or an
  active filter/search falls back to the full render. Whenever rows leave the top,
  `_oldestSeq` moves with them. 429 → retry up to 2× (1.2 s backoff).
- **Backwards backfill (MON-8)**: the newest page renders first, then
  `scheduleOlder()`/`loadOlder()` asks for the page **below** the oldest message held —
  `GET /api/serial-monitor?limit_msgs=60&until=<_oldestSeq>&no_cmds=1` — and
  `prependOlderRows()` puts it **on top** until the 300-message cap or
  `window_start <= oldest_seq`. One request in flight; the poll re-arms the walk; pause
  stops it. `#buf` carries `overflow-anchor:none` so the page owns the scroll position:
  with **Scroll** on the view stays at the newest message, with Scroll off the prepend
  compensates `scrollTop` by the inserted height and a reader keeps their place.
- **Adaptive poll (MON-3)**: `schedulePoll(nextPollDelay(_pollDelay, grew))` — 3 s while
  `total` advances, doubling to a **15 s cap** while it stalls, snapping back to 3 s on
  the first new message (also on Refresh/Resume). Pause and the Auto checkbox stop/restart
  the chain; there is no fixed `setInterval` any more.
- **`renderMsgs()` / `msgHtml()`**: applies type/module/search filters, builds the rows
  (one row builder shared with the incremental append), shows filtered vs total counts,
  highlights matches.
- **Search wiring (MON-5, verified):** `#srch` carries `oninput='renderMsgs()'`, so the list
  re-filters on every keystroke — no poll and no request is needed; `#srch-x` →
  `clearSearch()` empties the field and re-renders. `#ftype`/`#ftag` re-render on `change`
  and `filterTag()` sets the module select then re-renders. Pinned by
  `tests/web/test_serial_monitor_render.js` (input handler present, typing filters with no
  fetch, clear restores the full list).
- **`sendCmd()`**: `POST` `{command}` JSON to `/api/system-command`|`/api/rs232-command`|
  `/api/modbus-command`; appends a local `COMMAND_RESPONSE` line `➜ cmd → resp` unless
  `streamed`; re-schedules a load. **MON-4:** the reply is read with `window._readApiReply`;
  when it carries no JSON (503 text/HTML, truncated body) the line becomes
  `➜ cmd → HTTP <status> — <body excerpt>` and is typed `ERROR` so it stands out.
- Full-screen terminal (no nav bar), keybind-friendly.

---

## 7. Server API

| Endpoint | Method | Purpose |
|---|---|---|
| `/api/monitor-open` | POST | acknowledgement only → `{status:"ok"}` (the old counter/override state was dead — MON-2) |
| `/api/monitor-close` | POST | acknowledgement only → `{status:"ok"}` |
| `/api/clear-buffer` | POST | `sharedWebClearReceivedBuffer`; 503 `{status:busy}` if locked |
| `/api/monitor-status` | GET | `sharedWebBuildMonitorStatusJson` (`web_shared_logic.cpp:533`): `{status,isReceiving,bufferUsage,bufferSize,buffer_seq,last_rx_ms,now_ms}` |
| `/api/received-text` | GET | `sharedWebBuildReceivedText` (`web_shared_logic.cpp:566`): params `limit` (100), `max_bytes` (4096), `include_partial`, `download`; streamed with `HeavyApiRequestGuard` 400 ms |
| `/api/serial-monitor` | GET | `sharedWebStreamSerialMonitorJson` — params `limit_msgs`, `since`, `until` (exclusive upper bound, the page walks backwards), `no_cmds`, `last_seq`, `max_bytes`, `limit_lines`, `debug`; window math in `serial_monitor_window.h` (`oldestAbs`/`since`/`until`, capped to the newest `limit_msgs`); the payload carries `total`, `window_start` (absolute seq of the first message emitted) and `oldest_seq` (oldest retained). 500 ms guard. WiFi handler opens the response stream with a **16 KB initial buffer** (up from 1460 B) and the serializer feeds `esp_task_wdt_reset()` every 32 messages / 512 raw buffer bytes — prevents a **task-WDT reboot** when `/serial-monitor` is the first page opened right after boot (WiFi `async_tcp` is subscribed to TWDT and used to spend >5 s building the JSON, see `PAGES/BACKLOG.md` MON-6) |
| `/api/system-command` | POST | `command_api_handler.cpp:270` — form or JSON `{command}`; `status`/`help` inline, else queued via `enqueueRS232Command` |
| `/api/rs232-command` | POST | same file `:303` — form or JSON `{command, template?}` → RS232 queue |
| `/api/modbus-command` | POST | same file — sends command to Modbus engine |

Routes: `/api/monitor-open|close|clear-buffer` via `registerApiRoute` in
`web_routes_monitor.cpp:436-438`; `/api/monitor-status|received-text|serial-monitor` via
`monitor_buffer_handler.cpp:36,50,78`; command endpoints via `registerCommandApiRoutes`.

---

## 8. Persistence

None of these pages write persistent config. They are read-only views of runtime state:

- **RX buffer**: in-RAM `bufferDados` (captured RS232/LPT/sensor lines), protected by
  `bufferDadosSpinlock`; capacity/size/seq exposed by `/api/monitor-status`.
- **Virtual log**: in-RAM PSRAM ring (module-tagged `sendVirtualMessage` entries); cleared
  on reboot; `/api/serial-monitor` reads with sequence-based delta (`since`).

---

## 9. Runtime engine

- **Buffer capture** — every received line is timestamped and appended to `bufferDados`
  (with `buffer_seq` monotonic counter); the monitor page only reads a window of the tail.
- **Log pipeline** — `logger_impl.h`: `sendVirtualMessage(F("..."), LEVEL, bypassDedup)`
  → Serial + Telnet + **Web Serial Monitor** (pushed to PSRAM ring). Type tags come from the
  message level; module tags from the `[TAG]` prefix. The `/api/system-command` endpoint can
  return a real reply (buffered reply in `logger_impl.h:116`).
- **Session acknowledgement** — `/monitor` POSTs `monitor-open`/`monitor-close` on load/unload;
  both are plain acknowledgements. The old counter/`autoEmailMonitorOverrideActive` flag
  gated nothing (its only reader ignored it), so it was removed (MON-2).

---

## 10. i18n keys

`/monitor` keys (EN+PT, `data-i18n*`): `homeDataRecv`, `btnHome`, `loading`,
`monActionsTitle`, `monActionsInfo` (html), `monRefresh`, `monClear`, `monOpenViewer`,
`monSendTitle`, `monSendInfo` (html), `monSystem`, `monEnterCommand` (placeholder),
`monSend`, `monBufferTitle`, `monBufferDesc`; runtime: `monSending`, `monSent`,
`monError`, `monFailed`, `monNetError`.
`/serial-monitor` has **no i18n** — all strings hardcoded English.

---

## 11. Review findings & improvement ideas

| # | Finding | Severity | Suggested fix |
|---|---|---|---|
| 1 | `/monitor` i18n was done by `_rxT(key, pt, en)` with a **PT fallback selected by `_rxLangCode()`** (browser-language heuristic), bypassing `data-i18n`/`/api/lang` and able to show PT to EN browsers. **Fixed (MON-1):** the ad-hoc helpers are gone; the page uses `data-i18n`/`data-i18n-html`/`data-i18n-placeholder` + `/api/lang` like every other page, and the runtime status strings use `window._t` (new `data-i18n-placeholder` support in `auto.js`). Tests: `test_monitor_i18n.js` (EN and PT dictionaries applied to the real markup). | Medium | **fixed** |
| 2 | `/monitor` opened/closed a session via `POST /api/monitor-open|close`; the counters only fed an `override` flag. **Investigated and removed (MON-2):** `monitorOpenClients` was never read, `autoEmailMonitorOverrideActive` was set to false on both open and close and its only reader (`manage_email_impl.h:170`) explicitly ignored it; no status payload exposed them and the page never read `override`. The module is deleted, the handlers answer `{status:"ok"}`, and the stale include in `ethernet.cpp` is gone. Tests: `test_monitor_session_dead_state` (3 cases / 17 assertions). | Low | **fixed** |
| 3 | `/serial-monitor` re-rendered up to 500 rows every 3 s regardless of activity. **Fixed (MON-3):** an unchanged `total` (buffer_seq) performs no DOM work; growth appends only the new rows in one `DocumentFragment` and trims exactly the rows the cap drops; the poll backs off 3 s → 6 s → 12 s → 15 s while the log is idle and resets to 3 s on new data (self-scheduled `setTimeout`, no fixed interval). Tests: `test_serial_monitor_render` (native contract) + `tests/web/test_serial_monitor_render.js` (stall keeps the same nodes, backoff/cap/reset, cap trim, filtered fallback). | Low | **fixed** |
| 4 | `sendCmd`/`send()` relied on `r.json()` — the command endpoints can return non-JSON (e.g. 503 text/HTML) and the `.catch` then masked the real cause as a network error. **Fixed (MON-4):** both read the reply with the shared `window._readApiReply` / `_apiReplyText` helpers in `auto.js` (body read as text, parsed only when possible; tags stripped and the excerpt capped at 120 chars). A non-JSON reply shows `HTTP <status> — <body excerpt>` — as `❌ Error:` in the `/monitor` placeholder and as an `ERROR` line in `/serial-monitor`; the JSON happy path is unchanged. Tests: `test_cmd_reply_nonjson` (native contract, 2 cases / 18 assertions), `test_serial_monitor.js` +4 cases (503 HTML, 503 text, truncated 200, JSON unchanged), `test_monitor_send_reply.js` (2 cases). | Low | **fixed** |
| 5 | `#srch-x` and search rely on `document.getElementById('srch').value` at render time; the finding claimed the input had no `input` listener, so the list would only re-filter on the next poll. **Verified already implemented (MON-5):** the markup has carried `oninput='renderMsgs()'` since the initial import (same for `#ftype`/`#ftag` `onchange`), so typing re-filters immediately with no request; `#srch-x` calls `clearSearch()`. No page code was needed — a regression test now pins it: `tests/web/test_serial_monitor_render.js` (handler present, typing filters 6→3 rows without a fetch and without disturbing the poll, clear restores all 6). | Low | **already fixed** |
| 6 | `/serial-monitor` first paint waited on the **whole 500-message buffer** in one blocking response (~90 s on a full log, MON-7). **Fixed (MON-8):** the first request asks 60 messages, the newest render immediately, and the page walks backwards with `until=<absolute seq>` until the **300-message cap** or the oldest retained message; each older page is prepended without rebuilding the list and without moving a reader who scrolled up. The server gained `until` plus `window_start`/`oldest_seq` anchors (`serial_monitor_window.h`), and a reply that does not continue the list (a gap) is a reset instead of a silent hole. Tests: `test_serial_monitor_window` (6 cases / 24 assertions), `test_serial_monitor_render` (MON-8 contract), `tests/web/test_serial_monitor_render.js` (first paint 60 + `until` walk + cap + prepend overflow + anchor move + stop at the oldest), plus a real-browser run of the page: 5 requests (1×60 + 4×60) → 300 rows 900–1199, autoscroll at the bottom, and a scrolled-up reader keeps their offset (`scrollTop` 200 → 1616 for a 1416 px page). | High | **fixed** |

---

## 12. Source map

| Concern | File |
|---|---|
| Shared HTML/JS (both pages) | `chatgpt/src/web_monitor_pages.{h,cpp}` |
| Routes (WiFi) | `chatgpt/src/webpages/routes/web_routes_monitor.cpp` |
| Buffer/status/serial handlers | `chatgpt/src/webpages/handlers/monitor_buffer_handler.cpp` |
| Open/close/clear handlers | `chatgpt/src/webpages/handlers_unified/monitor_handler.cpp` |
| Command send handlers | `chatgpt/src/webpages/handlers/command_api_handler.cpp` |
| Buffer + log JSON builders | `chatgpt/src/web_shared_logic.cpp` (`:533`,`:566`) |
| `/api/serial-monitor` window math (`since`/`until`/cap) | `chatgpt/src/serial_monitor_window.h` |
| Tests | `tests/native/test_serial_monitor_render.cpp`, `tests/native/test_serial_monitor_window.cpp`, `tests/web/test_serial_monitor_render.js`, `tests/web/test_serial_monitor.js` |
| Session state | `chatgpt/src/monitor_session_state.{h,cpp}` |
| Log pipeline (source of serial-monitor data) | `chatgpt/src/logger_impl.h` |
| Ethernet routes | `ethernet_bootstrap_routes.h:183,196` |
| Self-test manifest | `test_manifest_handler.cpp` (`PAGE("/monitor"...)`), `selftest_handler.cpp` |