# Data Reception — `/data-reception`

> One-stop reference for the **Data Reception** page: purpose, layout, every button/input,
> client logic, API endpoints and the runtime buffers it surfaces. Written for both humans
> and AI agents.
>
> **Merged page (owner decision, 2026-12-05):** the old `/monitor` "Data Reception" and the
> `/buffer-viewer` "Buffer Viewer" are now ONE page at `/data-reception`. The Home button
> opens it directly; the old routes are gone (no redirect — full rename).

> Screenshot: `desktop/data_reception.png` (1440 × 900 — offline fixture render of the real
> page: header with Home + LIVE badge, Send-command bar, viewer toolbar, stats, options and
> a live RX buffer). Index and proof in `desktop/README.md`.

---

## 1. Objective

One page, two jobs (both **local-processing on the PC**):

- **Viewer** — live view of the **received data buffer** (`bufferDados`, the captured
  RS232/LPT/sensor lines) with local search (regex/case + highlight), stats, auto-refresh,
  auto-scroll, Copy and Export .TXT.
- **Reception actions** — send a command to System/RS232/Modbus, clear the buffer
  (confirm-gated), refresh, and the live sequence poll that reloads only when new data
  actually arrived.

It replaces the old two-step flow (Data Reception page → "Open RX Viewer" popup).

---

## 2. Access & routing

| Item | Value |
|---|---|
| Page URL | `GET /data-reception` |
| Feature flag | `ENABLE_PAGE_MONITOR` |
| WiFi server | `web_routes_monitor.cpp` (`registerPageGet("/data-reception")`) |
| Ethernet (W5500) | `ethernet_bootstrap_routes.h` (`/data-reception` branch) |
| Shared streamer | `web_monitor_pages.cpp` — `streamDataReceptionPage` |
| Home entry | Home "📥 Data Reception" button (`home_page_renderer.h`, `homeDataRecv`) |
| Auth / session | `ensureBasicAuth` + `allowHtmlClient`; `ETag` + `private, max-age=15, must-revalidate` |
| Session exemption | ALWAYS exempt (local processing) — never kicked by time, no option needed (`window._localPagesNeverExpire`) |

---

## 3. Layout

Self-contained `<body>` document (declared variant — ships its own CSS, no `/core.css`),
based on the former Buffer Viewer world:

```
body > .container
 ├ .header — [🏠 Home] · H1 "📥 Data Reception" + LIVE badge
 ├ .bar — search #search (regex supported) · [🔎 Search] · [✕ Clear] ·
 │        select #limit (50/100/200/500/1000 lines) · [🔄 Refresh] ·
 │        [💾 .TXT] · [📋 Copy]
 ├ .stats — Lines · Bytes · Last update · Status (● green / ⟳ amber / ✕ red)
 ├ .options — Auto-refresh ☑ · Auto-scroll ☑ · Regex Search ☐ · Case-sensitive ☐
 ├ #buffer — monospace <pre>, highlighted matches, empty-state
 ├ .bar.send (BOTTOM) — select #dest (System [RS232|Modbus if flags on]) · input #cmd ·
 │             [📤 Send] · (spacer) · [RX + TX toggle] · [🏷️ Prefix ON/OFF] ·
 │             [🧹 Clear buffer] (red, right-aligned)
 └ .status — "Local processing • Live reception • Data via WiFi"
```

Owner requests (2026-12-05): the **send-command box sits at the bottom** of the page (like
the Serial Monitor's command bar); every rendered line carries an **`RX> ` / `TX> ` prefix**
(tagged client-side from the raw buffer — RX lines are raw, TX lines start with `TX> ` in
`bufferDados`); the **RX/TX toggle** and a **prefix ON/OFF toggle** live in the bottom bar,
next to Clear buffer.

---

## 4. Inputs / buttons

| Element | ID | Behaviour |
|---|---|---|
| RX/TX toggle | `#btn-dir` (bottom bar) | cycles **RX + TX → RX only → TX only → RX + TX**; a TX line is one starting with `TX> ` (the echo `snifferInjectLine` writes when an RS232 command is sent, `loop_impl.h` — **all packs since 2026-12-06**, previously TDK-Lambda only); label per state from the page dict (`dirBoth`/`dirRx`/`dirTx`) |
| Prefix toggle | `#btn-prefix` (bottom bar, next to the RX/TX toggle) | **🏷️ Prefix ON/OFF** — ON tags every shown line (`RX> ` added to raw RX lines, `TX> ` normalized on TX lines); OFF strips the `TX> ` prefix so lines show raw; label from `pfxOn`/`pfxOff`, title `pfxTitle` |
| Destination | `#dest` | `sys` (default) / `rs232` / `modbus` (options gated by `ENABLE_RS232` / `ENABLE_MODBUS`); the whole send bar renders at the BOTTOM of the page |
| Command | `#cmd` | text; Enter or `#btn-send-cmd` triggers `sendCmd()` |
| Send | `#btn-send-cmd` | `sendCmd()` → route per destination (see §6) |
| Clear buffer | `#btn-clear-buffer` | `customConfirm` → `POST /api/clear-buffer` → reload + toast |
| Search | `#search` | local filter of the loaded text (Enter or `#btn-search`) |
| Clear search | `#btn-clear-search` | resets the term and re-renders |
| Limit | `#limit` | lines requested from `/api/received-text`; change reloads |
| Refresh | `#btn-refresh` | immediate `loadBuffer()` |
| Export | `#btn-export-txt` | downloads `buffer_<timestamp>.txt` (Blob, local) |
| Copy | `#btn-copy` | clipboard with `execCommand` fallback; `customAlert` feedback |
| Auto-refresh | `#opt-auto` | 5 s full reloads + (primary) seq-driven refresh (§6) |
| Auto-scroll | `#opt-scroll` | keeps the view pinned to the newest line |
| Regex / Case | `#opt-regex` / `#opt-case` | search mode for the highlighter |

---

## 5. Client-side logic

- **Lifecycle**: fire-and-forget `POST /api/monitor-open` on load; `POST /api/monitor-close`
  (`sendBeacon`) on `beforeunload`. Both are acknowledgements only (MON-2 history).
- **Live refresh (seq-driven)**: `setInterval(900 ms)` → `GET /api/monitor-status`; when
  `buffer_seq` changes the buffer reloads (throttled: min 3 s between loads; skipped when
  `document.hidden` or Auto-refresh off). The 5 s interval stays as the fallback full
  reload, so the page works even if `/api/monitor-status` is unavailable.
- **`loadBuffer()`**: `GET /api/received-text?limit=<n>&t=<now>` → collapses blank lines →
  render with highlight → update stats.
- **Highlighter**: escaped HTML + regex (plain term escaped automatically); matches get
  `.highlight` (amber). A bad regex falls back to plain text.
- **RX/TX view (local)**: `applyDirView(text, mode, pfx)` — one pass that filters by the
  `TX> ` prefix (per the dir toggle) and tags each shown line (`RX> ` / normalized `TX> `)
  when the prefix toggle is ON; runs on every render, so search + stats stay consistent
  with the screen. Copy/Export keep the FULL raw buffer regardless of both toggles.
- **`sendCmd()`**: trims `#cmd`, picks the URL from `#dest`, `POST` JSON `{command}`;
  reply read with `window._readApiReply` (auto.js) — success shows `✅ <response>` in the
  placeholder (3 s), a non-JSON reply (503 text/HTML) shows `❌ Error: HTTP <status> — <body
  excerpt>` (4 s); input cleared, re-enabled, refocused (MON-4 behaviour kept).
- **Clear buffer**: `customConfirm` first (destructive action — never native `confirm`).
- **i18n**: the page ships its own inline PT/EN dict (`t(key)`; language from
  `localStorage.ui_lang_code`, EN fallback) — self-contained, same approach the Buffer
  Viewer already used. `customAlert`/`customConfirm` come from `/auto.js`.
- **Compat**: no arrow functions, no `keyCode` (uses `e.key`), no native dialogs.

---

## 6. Server API

| Endpoint | Method | Purpose |
|---|---|---|
| `/api/monitor-open` | POST | acknowledgement only → `{status:"ok"}` |
| `/api/monitor-close` | POST | acknowledgement only → `{status:"ok"}` |
| `/api/clear-buffer` | POST | `sharedWebClearReceivedBuffer`; 503 `{status:busy}` if locked |
| `/api/monitor-status` | GET | `{status,isReceiving,bufferUsage,bufferSize,buffer_seq,last_rx_ms,now_ms}` (`web_shared_logic.cpp`) |
| `/api/received-text` | GET | params `limit` (100, most recent N lines), `max_bytes` (0 = whole RX ring), `include_partial`, `download`; streamed with `HeavyApiRequestGuard` 0 ms |
| `/api/system-command` | POST | `command_api_handler.cpp` — JSON `{command}`; `status`/`help` inline, else queued |
| `/api/rs232-command` | POST | JSON `{command, template?}` → RS232 queue |
| `/api/modbus-command` | POST | sends command to the Modbus engine |

Routes: `/data-reception` page in `web_routes_monitor.cpp` + `ethernet_bootstrap_routes.h`;
`/api/monitor-open|close|clear-buffer` via `registerApiRoute` in `web_routes_monitor.cpp`;
`/api/monitor-status|received-text` via `monitor_buffer_handler.cpp`.

---

## 7. Persistence

None. The page is a read-only view of runtime state: the RX buffer is the in-RAM
`bufferDados` (spinlock-protected, monotonic `buffer_seq`); nothing is written to config.

---

## 8. Runtime engine

- **Buffer capture** — every received line is timestamped and appended to `bufferDados`
  with a `buffer_seq` counter; the page reads a window of the tail.
- **Session acknowledgement** — open/close are plain acks (the old counter/override state
  gated nothing and was removed in MON-2).
- **Command send** — `/api/*-command` handlers return buffered replies (logger pipeline).

---

## 9. i18n keys

The page no longer uses the shared dictionary: all texts come from its inline PT/EN dict
(`title`, `docTitle`, `home`, `sendPh`, `sendBtn`, `clearBuf`, `confirmClear`, `sending`,
`sent`, `failed`, `err`, `netErr`, `sys`, `search`, `searchBtn`, `clearBtn`, `refreshBtn`,
`exportBtn`, `copyBtn`, `lines`, `bytes`, `updated`, `status`, `auto`, `scroll`, `regex`,
`caseSensitive`, `loading`, `empty`, `loadError`, `httpError`, `copyOk`, `copyError`,
`clearOk`, `footer`, `dirBoth`, `dirRx`, `dirTx`, `dirTitle`, `pfxOn`, `pfxOff`,
`pfxTitle`). The Home button label uses
the shared `homeDataRecv` key **on the
home page only**. The 17 orphaned `mon*` keys were removed from both language packs
(`homeDataRecv` kept).

---

## 10. Review findings & improvement ideas

| # | Finding | Severity | Suggested fix |
|---|---|---|---|
| 1 | Detector (impeccable) flagged low-contrast pairs on the first render: LIVE badge white-on-green 2.5:1, Refresh button 3.8:1, stats labels 4.1:1, empty-state 4.7:1, placeholders. **Fixed:** dark-green text on the badge (#052e16 on #10b981), Refresh background darkened (#047857), stats labels lightened (#93c5fd), empty-state and placeholders lightened (#94a3b8), `:focus-visible` outline added. | Medium | **fixed** |
| 2 | Detector still reports 2 low-contrast pairs (`#000000` text on `#1e3a8a` / `#1e293b`). **Deliberate exception:** those pairs only exist inside `@media print` (black-on-white) — the detector pairs the print text colour with screen backgrounds globally; the print layout itself is black on white and the hidden chrome is `display:none`. | Low | **deliberate** (print-media false pairing) |
| 3 | Clearing the buffer is destructive. **Fixed:** goes through `customConfirm` (repo rule: never native dialogs). | Medium | **fixed** |
| 4 | The old page reloaded blindly every 5 s; the merged page only reloads when `buffer_seq` advances (900 ms status poll, 3 s throttle), with the 5 s timer kept as fallback. | Low | **improved in the merge** |
| 6 | Owner requests (2026-12-05): send-command box moved to the **bottom** of the page and a header **RX/TX toggle** (3-state cycle) added. Both client-side only; `filterDirLines` is pure and pinned by tests. Detector re-run: same 2 deliberate print-media pairings, nothing new. | Low | **done** |
| 7 | Owner follow-up (2026-12-06): RX/TX toggle moved from the header into the **bottom bar** (next to Clear buffer); lines always carry an **`RX> `/`TX> ` prefix** (client-side tagging) so RX vs TX is readable; second toggle (**Prefix ON/OFF**) hides/shows the prefix per the chosen mode. `applyDirView` (filter+tag, pure) replaced `filterDirLines`; detector: same 2 deliberate print pairings, nothing new. | Low | **done** |
| 8 | Owner: TX> echo existed only under `ENABLE_TDK_LAMBDA` — the RX/TX toggles were useless on other packs. **Fixed:** the echo in the RS232 command path (`loop_impl.h`) is unconditional, so every pack that sends RS232 commands gets `TX> <command>` in Data Reception next to the reply, with the same timestamp/line-count/inactivity semantics as RX lines. | Low | **done** |
| 5 | Improvement idea (not done): stream incremental lines instead of full-text reloads (would need a `since_seq` delta endpoint on `/api/received-text`); worth it only if very-high-rate buffers make the 100-line reload feel heavy. | Low | **open idea** |

---

## 11. Source map

| Concern | File |
|---|---|
| Page HTML/CSS/JS | `chatgpt/src/web_monitor_pages.{h,cpp}` — `streamDataReceptionPage` |
| Routes (WiFi) | `chatgpt/src/webpages/routes/web_routes_monitor.cpp` |
| Route registry | `chatgpt/src/webpages/routes/route_registry_api.cpp` |
| Ethernet route | `chatgpt/src/ethernet_bootstrap_routes.h` (+ footer link in `ethernet_bootstrap_response.h`) |
| Home button | `chatgpt/src/webpages/renderers/home_page_renderer.h` |
| Buffer/status handlers | `chatgpt/src/webpages/handlers/monitor_buffer_handler.cpp` |
| Open/close/clear handlers | `chatgpt/src/webpages/handlers_unified/monitor_handler.cpp` |
| Command send handlers | `chatgpt/src/webpages/handlers/command_api_handler.cpp` |
| Buffer + status JSON builders | `chatgpt/src/web_shared_logic.cpp` |
| Self-test manifest | `test_manifest_handler.cpp` / `selftest_handler.cpp` (`PAGE("/data-reception")`) |
| Tests | `tests/web/test_data_reception.js` (18 cases: rename reach, integration, dict parity, EN/PT rendering, tooltips, green matched lines, send reply 503/JSON, dest routing) |
| Offline fixture + screenshot | `tests/web/shots/data_reception.html` (built from the real R"HTML()" blocks), `PAGES/desktop/data_reception.png` |


## 12. Decoded sniffer match colour + full line limit (2026-12-23)

- Sniffer observations injected into `bufferDados` are prefixed `[MATCH] ` when the same observation matched a Match rule or a `log_daily` symbol (written/eligible for the daily CSV). The Data Reception page wraps any line containing `[MATCH]` in `.rx-match` (green `#34d399`) and explains it in the footer; unmatched RX/TX lines stay the normal colour.
- `GET /api/received-text?limit=500` now returns the **latest** 500 lines: `max_bytes` defaults to 0 (whole RX ring) instead of the old 4096-byte window that capped the page at ~56 lines. The backward start scan honours `limit`, and String reserve is bounded (16 KB) so the API does not reserve a 128 KB internal-heap block.
- Tooltips (`title` on every button/input/select, PT/EN through the page dictionary) cover search, clear, limit, refresh, export, copy, auto-refresh/scroll/regex/case, destination, command, send, direction/prefix, and Clear buffer.


## 13. Green line double-spacing fix (2026-12-23)

The sniffer injects CRLF lines; wrapping each line in a `<span class='rx-match'>` left the trailing `\r` inside the span so `white-space:pre` rendered a blank row between green lines. Both `snifferMarkLines()` and `loadBuffer()` now strip `\r` before splitting/wrapping (regression test in `test_data_reception.js`).
