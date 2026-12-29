# `/net-sniffer` — Passive network sniffer (status/values + runtime enable/disable)

## 1. Objective
Passive observer of mirrored Ethernet traffic (Modbus TCP and S7comm over TCP;
FINS detection only), exposed as a read-only desktop page. Phases 1–3 built the
flag, capture hook in the existing Ethernet input chain, PSRAM ring, worker,
IPv4/TCP filter, passive TCP flow/reassembly layer, Modbus TCP and S7comm
decoders, FINS detection stub, bounded PSRAM value store and API endpoints.
Phase 4 adds the `/net-sniffer` page, the paginated values API and the web tests.
No configuration writes, raw payload, credentials or CSV sink exist on this page.

## 2. Access / routing
- Page: `GET /net-sniffer` — registered via `registerPageGet()` in
  `web_routes_sniffer.cpp`, under Basic auth (`ensureBasicAuth`), HTML client
  check, ETag cache (`FIRMWARE_BUILD`) and `ENABLE_NET_SNIFFER == 1` only.
- API: `GET /api/net-sniffer/status` and `GET /api/net-sniffer/values` share the
  same feature guard and registry (WiFi + Ethernet).
- Flag: `ENABLE_NET_SNIFFER` defaults to `0` (`config_defaults.h`); enabled only in
  `pack_node32_tcp.h`. Validator requires `ENABLE_ETHERNET == 1` and
  `TARGET_BOARD_P4 == 1`.
- Static page, manual refresh only (no background polling, no `auto.js` writes).

## 3. Layout
- Shell: `<main class='page net-sniffer'><div class='wrap'>`, Home button first,
  `h1` + short read-only description, two `.section-box` cards.
- **Capture Status** card: grid of counters (`ready`, `worker_running`,
  `promiscuous`, `parse_version`, queue depth/capacity, queue drops, worker
  frames/bytes, flows active/capacity, last refresh time).
- **Observed Values** card: protocol filter select, manual Refresh button, status
  message, responsive horizontal-scroll table (Protocol, Peer, Kind, Unit/FC,
  Area/DB, Address/Offset, Value, Quality, Count, Last seen) and Previous/Next
  pagination with `from–to / total` indicator. Table cells are built with
  `textContent`; server strings are never injected as HTML.
- Page-local CSS keeps body/table text ≥ 12 px, labels ≥ 12 px and contrast on
  the dark surface; `impeccable detect` on the harness page reports 0 findings.

## 4. Inputs
- Protocol filter `<select id='snifferProtocol'>`: All (0), Modbus TCP (1),
  S7comm (2), Omron FINS (3). No editable text or config inputs.

## 5. Buttons
- Home link (`/`, first child), Refresh (`GET status + GET values`), Previous and
  Next page buttons (disabled at bounds). Refresh/prev/next use GET only; no form
  and no POST anywhere on the page.

## 6. Client logic
- On `window.load`: bind filter/refresh/pager and load status + first values page.
- `snifferLoadStatus()` fetches `/api/net-sniffer/status` and fills the status
  grid; failures show a scoped message without clearing values.
- `snifferLoadValues()` fetches
  `/api/net-sniffer/values?protocol=<p>&offset=<o>&limit=10`, renders rows (hex
  + decimal address/value, area/DB, quality badge with `q-ok`/`q-partial`/
  `q-desync`), updates `from–to / total` and disables Previous/Next at bounds.
- Changing the protocol filter resets offset to 0 and reloads; pagination moves
  by fixed page size 10; empty results render the i18n empty row.
- Dynamic labels use the standard page-local `snifferT(key, fallback)` helper with
  `data-i18n`/`data-i18n-title` attributes for static strings.

## 7. Server API
- `GET /api/net-sniffer/status` (read-only, unchanged contract): `ready`,
  `worker_running`, `promiscuous` (actual `ETH_CMD_S_PROMISCUOUS` state; true while enabled and MAC ioctl accepted), `parse_version` (2), `queue_capacity`
  (256), capture counters, worker counters and flow state.
- `GET /api/net-sniffer/values?protocol=&offset=&limit=` (Phase 4):
  - `protocol`: empty/`0`/`all`/`any` = all; `1`/`modbus`/`modbus_tcp`;
    `2`/`s7`/`s7comm`; `3`/`fins`. Unknown value → HTTP 400
    `{"error":"invalid protocol"}`.
  - `offset`: unsigned offset, default 0, negative clamps to 0.
  - `limit`: default 10, clamped to 1..16.
  - Response JSON: `protocol`, `offset`, `limit`, `total` (matching entries),
    `count` (returned entries) and `values[]` with compact keys:
    `p` protocol, `k` observation kind, `ip`/`pp` peer IP/port, `u` unit,
    `f` function code, `a` area, `db` DB number, `o` byte offset, `ad` address,
    `v` value, `v32` 32-bit value, `dl` data length, `q` quality, `c` count,
    `t0`/`t1` first/last ms, `e` exception code, `ec` error class.
  - Snapshot is copied under the store's short critical section and bounded:
    max 16 entries with a 4000-byte buffer; no raw payload, credentials, MACs or
    configuration values are returned and the body stays < 4 KB.

## 8. Persistence
None in this phase: no config, no CSV/chart sink; observed values live in PSRAM
`NetSnifferStore` until TTL expiry/reboot.

## 9. Runtime engine
- Capture hook in `ethernet.cpp` (`ethernetCountRx`): reads the lwIP pbuf before
  lwIP and always returns the previous input result unchanged.
- SPSC PSRAM ring (64 slots × 2048 B) drops new frames on overflow; worker drains
  the ring, feeds passive TCP flows, probes Modbus/S7/FINS by port+prefix and
  stores normalized observations in `NetSnifferStore` (1024 entries, LRU/TTL).
- Omron FINS/TCP (port 9600 / `"FINS"` magic) is decoded passively by `net_sniffer_fins.h`: FINS/TCP stream reassembly, FINS 10-byte header, Memory Area Read (0x0101) request/response SID correlation and Memory Area Write (0x0102), word and bit items, end-code errors;
  MAC promiscuous receive is enabled by `ethernetSetPromiscuous()` (`esp_eth_ioctl(ETH.handle(), ETH_CMD_S_PROMISCUOUS, &true)`) when `netSnifferBegin()` succeeds, re-applied by `netSnifferNotifyEthernetReady()` after every `ethernetBegin()`/reinit, disabled by `netSnifferStop()`, and the actual result is reported in `status.promiscuous` (no longer hardcoded false).

## 10. i18n keys
- English + Portuguese keys for the page live in `lang_en_ui.h` / `lang_pt_ui.h`;
  firmware shell title uses `activeLang->pageTitleNetSniffer` (PT/EN in
  `lang_active.cpp`). Keys cover status labels, table headers, filter options,
  kind labels, quality badges, buttons and error/loading states; technical terms
  (protocol names, S7 operation names) are intentionally identical in both packs.

## 11. Review findings
| Date | Finding | Disposition |
|---|---|---|
| 2026-12-16 | Read-only page must never carry raw payload/credentials or writes | API returns only compact numeric/value metadata; page has no form/POST; web test asserts zero POST bodies |
| 2026-12-16 | Snapshot body must stay < 4 KB with pagination | default limit 10, max 16, compact JSON keys, 4000-byte buffer guard; tested rows/pagination in jsdom |
| 2026-12-16 | FINS parser intentionally absent | `net_sniffer_fins.h` returns unsupported; page still lists FINS filter with no invented values |
| 2026-12-16 | `impeccable detect` on desktop harness | 0 findings after adding table-wrap inset |
| 2026-12-16 | Phase 6: hostile lengths/flood could stall or grow buffers | Bounded rings/flow/store and resync counters proven by native flood/LRU/truncation tests; no send sockets by static contract; hardware bench remains pending |

## 12. Source map
- `chatgpt/src/net_sniffer.h/.cpp` — public API, worker, parser/store wiring,
  snapshot.
- `chatgpt/src/net_sniffer_capture.h/.cpp` — hook contract, IPv4/TCP filter, ring,
  capture counters.
- `chatgpt/src/net_sniffer_proto.h` — parser contract and normalized observation.
- `chatgpt/src/net_sniffer_tcp.h/.cpp` — passive TCP header/flow/reassembly/quality.
- `chatgpt/src/net_sniffer_modbus_tcp.h/.cpp` — MBAP framing, PDU decode/correlation.
- `chatgpt/src/net_sniffer_s7.h/.cpp` — TPKT/COTP/S7 decode, items and correlation.
- `chatgpt/src/net_sniffer_fins.h/.cpp` — Omron FINS/TCP decoder, PSRAM context pool, stream reassembly, read/write values and errors.
- `chatgpt/src/net_sniffer_store.h/.cpp` — bounded PSRAM observed-value table and
  filtered/paginated query.
- `chatgpt/src/webpages/assets/page_net_sniffer_asset.h` — read-only page asset.
- `chatgpt/src/webpages/renderers/net_sniffer_page_renderer.h/.cpp` — shell wrapper.
- `chatgpt/src/webpages/handlers_unified/net_sniffer_handler.h/.cpp` — status and
  paginated values JSON.
- `chatgpt/src/webpages/routes/web_routes_sniffer.cpp` — API + page route
  registration.
- `tests/native/test_net_sniffer.cpp` — phases 1–3 fixtures, store query test and
  Phase 6 load/flood/truncation/invalid-length/LRU eviction tests.
- `tests/native/test_net_sniffer_contract.cpp` — static Phase 6 contract: no send
  sockets/TX APIs, pbuf hook read-only + previous-input result, GET-only
  routes/handlers.
- `tests/web/test_net_sniffer.js` + `tests/web/pages/net_sniffer.html` — jsdom
  render/pagination/filter/refresh/read-only/i18n tests.
- `PAGES/desktop/net_sniffer.png` — 1440 px harness screenshot (smoke capture).

## 13. Phase 6 verification (software-only)
- Native load/flood tests (`test_net_sniffer`, CI job `native`):
  - ring flood of 500 frames on 4 slots: exactly 4 accepted, 496 drops counted,
    after draining the queue accepts again; 100 oversize frames drop/count and
    leave queued frames intact.
  - TCP flow flood/LRU: 4-flow table touched to prove LRU (not just oldest
    created), fifth flow evicts the untouched LRU (expired +1), 200 new flows
    keep `active` capped at 4 and count every eviction.
  - store flood: 2000 observations into 8 entries keep active bounded, count
    evictions and expire all entries by TTL.
  - invalid MBAP lengths (0, 255) and 512-byte garbage resync with no invented
    observations, then split valid request/response still parses; direct
    malformed frame length increments `framesMalformed`.
  - invalid TPKT lengths (6, 1025, bad version), 512-byte garbage and 200
    malformed S7 PDUs count/resynchronize without observations; a truncated
    Setup TPKT buffers without values until the rest arrives, then completes.
- Static contract (`test_net_sniffer_contract`, same `native` job):
  - all module sources contain no send-socket/TX API tokens or network client
    headers (no `WiFiClient`/`EthernetClient`/`sendto`/`connect`/`write`/socket
    include, no `esp_eth_transmit`/`esp_netif_transmit`).
  - `ethernetCountRx` still increments `_ethRxFrames`, taps via
    `netSnifferTapThenPrev` and returns `_ethPrevInput(p, n)` unchanged; it never
    writes pbuf fields and never frees/refs the pbuf; `netSnifferTapFrame` takes
    `const uint8_t*`.
  - routes/handlers are GET-only (`/api/net-sniffer/status`,
    `/api/net-sniffer/values`, page `/net-sniffer`), with no POST/config save,
    Serial/virtual log or mutation path.
- Regression: full CI matrix (including NODE32_TCP build, native host/jsdom, static
  and Analyze) must be green on the Phase 6 commit; no merge/OTA performed.
- **Bench measurement still pending (Phase 0 load):** sustained pps/drop/latency
  under flood and Ethernet reinit regression on the switch mirror. Promiscuous MAC
  setup (`ETH_CMD_S_PROMISCUOUS`) is implemented in firmware; software tests above
  do not replace the bench load proof.


## 14. Pack Modbus-TCP integration (UID 385)
- **Observed values -> standard CSV:** `netSnifferIntegrationSetRxInject()` and
  `netSnifferSetIntegrationCallbacks()` are registered at boot in
  `applyRS232Config()` before device-count checks. Each non-FINS observation
  calls `modbusCsvAppendRows(rows, "MODBUS")` with the same 13-column layout
  (`timestamp,device,unit_id,fc,address,type,bit,label,value,unit,scale,offset,ok`)
  as `modbus_poll.cpp`, so it lands in `/{sys}/{sys}_MODBUS_DD-MM-YYYY.csv`
  through the shared SD/LittleFS/USB sink. `modbusCsvWriteCount()` increments
  only after a successful append/copy.
- **Observed values -> RX/recipient rules:** each non-FINS observation also
  builds a compact `[SNIFF ...]` line and calls `snifferInjectLine(line, len)`
  (buffer + `rxRecipientIngest`), counted by `netSnifferRxInjects()`.
- **Diagnostics/toggle:** `/api/net-sniffer/status` exposes `free_heap`,
  `min_free_heap`, `csv_writes` and `rx_injects` (page shows `csv_writes`/
  `rx_injects`; heap rows removed 2026-12-17 per request). The page has an
  `Activate/Deactivate sniffer` button wired to `POST /api/net-sniffer/enable`. Static PSRAM budget (struct sizes): ring 131 584 B +
  TCP flows 219 392 B + Modbus ctx 51 456 B + S7 ctx 188 928 B + store
  45 056 B = **636 416 B (~621.5 KiB)** plus 4 KiB worker stack. Live readings
  are taken from the board API; bench/OTA measurement remains pending.
- **Ethernet/MAC behaviour:** the module is compile-time (`ENABLE_NET_SNIFFER`,
  `pack_node32_tcp`); runtime enable/disable stops/starts the capture worker. The
  lwIP input wrapper is installed idempotently at Ethernet begin and re-applied
  after every netif reinit; it only reads pbuf copies and returns
  `_ethPrevInput(p, n)`. Promiscuous mode is set with `ETH_CMD_S_PROMISCUOUS` when
  the sniffer begins, re-applied after Ethernet reinit, cleared on stop, and the
  effective MAC state is exposed as `promiscuous`.
  See `docs/net-sniffer-integracao-modbus-tcp.md` for the full report.

### 2026-12-17 request changes
- Heap lines removed from `/net-sniffer` status grid/JS/i18n (API fields kept).
- Runtime `Activate sniffer` / `Deactivate sniffer` button added (`POST /api/net-sniffer/enable`).
- S7 `/s7` Live values fix is tracked in `PAGES/s7.md` (undefined `di` in `renderLive` map callback).


## 15. CSV logging + match rules + tabs (2026-12-17)

- **Tabs:** `/net-sniffer` is split into four tabs (`Status`, `Observed values`,
  `CSV logging`, `Match rules`) so the page no longer grows vertically; all labels,
  hints and tooltips have EN + PT keys (`snifferTab*`, `snifferLogging*`,
  `snifferRules*`, `snifferTipRule*`, etc.).
- **Raw CSV toggle:** `raw_csv` (persisted in `/config/sniffer.json`) writes one
  line per observation to `/{sys}/{sys}_SNIFFER_DD-MM-YYYY.csv` with header
  `timestamp,protocol,peer_ip,peer_port,kind,function_code,unit_id,area,db,offset,address,data_len,value,value32,quality,correlated,error_class`
  through the standard SD/LittleFS/USB sink (`modbusCsvAppendRowsWithHeader`).
- **Daily report toggle:** `daily_csv` writes only matched lines to the standard
  `/{sys}/{sys}_MODBUS_DD-MM-YYYY.csv` used by the daily report
  (`modbusCsvAppendRows`), with `label`, scaled `value`, `unit`, `scale` and
  `bias`; unmatched observations are not appended.
- **Match rules:** persisted array `rules` (max 32) edited row-by-row on the
  Match rules tab (Add rule / Remove / Save). Fields: `protocol` (1 Modbus TCP,
  2 S7comm), `db` (S7 DB; ignored for Modbus), `addr` (Modbus register or S7
  byte offset), `label`, `unit`, `scale`, `bias` (`scaled = raw * scale + bias`).
  Matching is by **protocol + DB/offset or address, never by value**; only
  `NET_SNIFFER_QUALITY_OK` value observations (S7 Read/Write Var or Modbus
  operation kinds) match. Example: S7 DB 14000 offset 0, label `temp`, scale
  `0.1` -> raw 140 writes `temp,14.000,C` to the daily CSV. Pure host-testable
  logic lives in `chatgpt/src/net_sniffer_match.h` (native test included).
- **API:** `GET /api/net-sniffer/config` returns `{raw_csv, daily_csv, rules}`
  (read-only); `POST /api/net-sniffer/config` validates (<=32 rules, protocol
  1/2, non-empty label, CSV-safe label/unit, <=4 KB), replaces `/config/sniffer.json`
  via `ConfigManager::replaceSnifferSectionJson`, saves the section and reloads
  the integration cache. Invalid JSON/rules -> 400; save failure -> 500.
- **Persistence:** ConfigManager owns `/config/sniffer.json` (`STEM_SNIFFER`,
  4 KB file, 8 KB PSRAM doc) with defaults `raw_csv=false`, `daily_csv=true`,
  `rules=[]`; boot loads it and `ensureAllFieldsExist` backfills old boards.
- **Page:** heap rows remain removed; the `Activate/Deactivate sniffer` runtime
  toggle still lives on the Status tab.


## 16. Backup and restore of sniffer config (2026-12-17)

- **Backup:** the Match rules tab has `Backup` (`snifferBackupCfg`): exports the
  current CSV toggles + rule rows as JSON `{ "sniffer": { raw_csv, daily_csv, rules } }`
  to `net_sniffer_config.json` via a client-side data-URI download (same shape as
  `/config/sniffer.json`). No server endpoint needed.
- **Load:** `Load from file` (`snifferLoadCfg` + hidden `snifferLoadFile` input
  accepting `.json,application/json`) reads a saved backup with `FileReader`,
  accepts either the wrapped `{sniffer:{...}}` or flat `{raw_csv,daily_csv,rules}`
  shape, validates <=32 rules, protocol 1/2 and non-empty labels, fills the
  checkboxes/rule rows, then auto-saves through `POST /api/net-sniffer/config`
  (`snifferLoaded` message). Invalid JSON/rejected rules show `snifferLoadError`.
- Helpers are exposed on the page (`snifferExportConfig`, `snifferParseConfigText`)
  and covered by `tests/web/test_net_sniffer.js` (wrapped/flat/invalid fixtures);
  all new labels/tooltips have EN + PT keys (`snifferBtnBackup`, `snifferTipBackup`,
  `snifferBtnLoad`, `snifferTipLoad`, `snifferBackupOk`, `snifferLoadError`,
  `snifferLoaded`).


## 17. Match granularity, PSRAM CSV buffering, persisted enable and audit (2026-12-17)

- **Match rules v2 (max 32):** fields `protocol`, `peer` (optional IPv4, empty =
  any), `db` (S7 DB), `addr` (Modbus register / S7 byte offset), `unit_id`
  (optional Modbus unit, 0 = any), `area` (optional S7 area: 0 any, 0x81 I,
  0x82 Q, 0x83 M, 0x84 DB), `label`, `unit`, `scale`, `bias`. Matching remains
  value-free; optional peer/unit/area only narrow protocol+address. Parser
  `netSnifferParseIpv4` and matching are pure host-tested (`net_sniffer_match.h`).
- **PSRAM CSV buffer:** raw and daily streams each use double PSRAM buffers
  (`heap_caps_malloc(... MALLOC_CAP_SPIRAM)`, 2 x 8 KB per stream = 32 KB total).
  Observations append lines under a spinlock; flush happens on buffer full, on
  the configured `sdcard.flush_interval` (10m / 30m default / 60m, via
  `getSdcardFlushInterval()`), on reboot (`safeReboot` hook), on sniffer disable
  and on config save. Sink order stays USB pen -> SD -> LittleFS via
  `modbusCsvAppendRows*`; failures keep the pending buffer and set
  `csv_last_ok=false`.
- **Persisted runtime enable:** `/config/sniffer.json` now has `enabled`
  (default true). `POST /api/net-sniffer/enable` stops/starts and saves it; boot
  (`loop_impl.h`) only starts the sniffer when `enabled` is true. `GET/POST
  /api/net-sniffer/config` include it; backup/load includes it; saving config
  applies runtime enable changes.
- **Race safety:** active rule set is double-buffered (`RuleSet s_ruleSets[2]`)
  with reload mutex and spinlock swap; observation path snapshots flags/matched
  rule under the spinlock and never reads a partially written rule array. Buffer
  append/flush swap uses its own spinlock; sink writes happen outside the lock.
- **CSV status/UX:** status API adds `enabled`, `csv_raw_lines`,
  `csv_daily_lines`, `csv_buffered`, `csv_dropped`, `csv_last_ok`, `csv_last_ms`;
  page Status shows raw/daily lines and last flush/buffer state. Backup filename
  includes date; Load from file now previews (`snifferLoadedPreview`) instead of
  auto-saving, with specific errors (`snifferErrJson/Rules/TooMany/Protocol/Label/
  Peer/UnitId/Area`). All EN/PT keys + tooltips added.
- **Conditional footprint:** `snifferDoc` is 16 KB PSRAM only when
  `ENABLE_NET_SNIFFER==1` (256 B otherwise); `sniffer.json` load/save/addPage
  are compiled only for the sniffer flag. PSRAM budget adds 32 KB CSV buffers
  to the existing ~636 KB capture/store pools.


## 18. Audit fixes round 1-5 (2026-12-17)

- **Day rollover:** each PSRAM buffer keeps its own `DD-MM-YYYY` day (`activeDay`/
  `pendingDay`); a new-day observation flushes the old-day buffer first, and
  `modbusCsvAppendRowsForDay` routes the flush to the exact day file even after
  midnight.
- **Rule priority + hit counters:** rules are ordered (Move up/down buttons; first
  match wins). Integration counts hits per active rule (`RuleSet::hits`); new
  `GET /api/net-sniffer/hits` + Rules tab Hits column/Refresh button shows them;
  reload/reset starts at zero.
- **S7 offset unit:** new `addr_word` field/select (`Bytes` / `Words`); when
  `Words`, S7 matching compares `obs->offset == addr * 2` (DBW → byte offset).
  Modbus ignores both DB/Area/offset unit.
- **Buffer under burst:** PSRAM double buffers raised to 32 KB each (4 × 32 KB =
  128 KB PSRAM); full/flush failures retain pending buffer, retry after 30 s,
  drop counter only when active + pending cannot accept. Flush still follows
  `sdcard.flush_interval`, reboot, disable, config save and day change.
- **Protocol-aware rule UI/API:** Modbus rows disable DB, S7 Area and S7 Unit;
  S7 rows disable Unit ID; server normalizes Modbus `db=0`, `area=0`,
  `addr_word=false` and S7 `unit_id=0`.
- **Global UI:** `core.css` now carries the TDK-style compact button/tab/input/
  checkbox definitions for every page; explicit preserved exceptions: Home page
  (original pill/menu buttons), GcodeSender (`.page.grbl-controller`) and radio/Harmonica
  player (`#app` controls).
  Net-sniffer page retains its compact TDK look; screenshot refreshed.


## 19. Symbol dictionary (S7 / Modbus / Omron) + direct CSV sink + pps (2026-12-18)

- **Symbols tab:** new `Symbols` tab lists up to 32 dictionary entries with
  protocol (Modbus TCP / S7comm / Omron FINS), DB, address/offset, S7 byte/word
  unit, optional unit id/area, type (`RAW`, `BOOL`, `BYTE`, `INT16`, `UINT16`,
  `INT32`, `UINT32`, `REAL`), name, engineering unit, scale, bias and comment.
  Rows can be added/removed, saved, exported/imported as JSON or CSV
  (header `protocol,db,addr,addr_word,unit_id,area,type,name,unit,scale,bias,comment`),
  and each row has `→ Rule` to create a pre-filled match rule.
- **Persistence:** `/config/sniffer.json` now stores `symbols` alongside rules
  and toggles (ConfigManager `snifferDoc` 32 KB PSRAM / 16 KB file, backfills
  `symbols` on old boards); config backup/load includes symbols.
- **Resolution:** `net_sniffer_symbols.h` (pure, host-tested) matches symbols by
  protocol + DB/offset or address (never by value) and decodes type/scale/bias.
  The raw CSV gains `symbol,scaled,unit` columns; `/api/net-sniffer/values`
  entries add `sym/su/sv` and the Values table appends `· name: value unit`
  when a symbol resolves. Modbus uses unit_id/address; S7 uses DB/offset/area
  (byte or word); Omron entries are preloaded by area/address for the FINS
  parser (`net_sniffer_fins.h/.cpp` implements FINS/TCP read/write memory words/bits with SID correlation and end-code errors).
- **Direct CSV sink:** `modbusCsvAppendBufferForDay(const char*, size_t, ...)`
  writes the PSRAM buffer straight to SD/LittleFS/USB without building a
  temporary `String`; existing string callers use the same path.
- **Metrics:** page Status adds `Worker pps` (worker frames/s since previous
  status refresh, with tooltip) besides existing flow/queue/drop counters.
- **Tooltips:** every new Symbols control/header/button has EN+PT `title` keys.


## 20. Match rules table alignment fix (2026-12-18)

- The Values table thead was accidentally replaced by the wider rule header
  block while adding columns (10 vs 13 headers); restored to its 10 columns.
- Match rules thead now has the matching 13 columns (Protocol, Peer IP, DB,
  Address/Offset, S7 Unit, Unit ID, S7 Area, Label, Unit, Scale, Bias, Hits,
  actions) and the global `table-layout:fixed` is overridden with
  `table-layout:auto;width:max-content` for rules/symbols tables, so each
  header aligns with its input cells inside the existing horizontal-scroll
  `.table-wrap`. Measured with Chromium: 13 header and 13 cell rectangles have
  identical x/width; 168/168 web tests green.

- Global control exception (2026-12-18): primary **Home** button keeps the
  original large blue pill at the top (`.wrap .actions.nav-inicio .btn`, 85% /
  max 360 px / 52 px height) and primary **Save** buttons keep the original large
  pill at the bottom (flex order last, 100% / max 420 px / 48 px desktop); other
  buttons stay compact TDK style. Home page, GcodeSender and Harmonica player
  remain visually intact.


## 21. Automatic identification, endpoints, direction and flows (2026-12-18)

- **Symbol-referenced rules:** rules accept optional `symbol` (name in the
  dictionary) and `direction` (0 any / 1 client→server / 2 server→client).
  When `symbol` is set the server copies protocol/DB/offset/addr_word/unit_id/
  area/label/unit/scale/bias from the referenced symbol on every config reload,
  so editing the dictionary updates all referencing rules. Symbols have
  `log_daily`: decoded values are auto-written to the daily CSV even without a
  rule.
- **Two sides on the wire:** `NetSnifferObservation`/store key now carry
  `clientIp`, `clientPort`, `direction` (0 request, 1 response) plus the existing
  server `peerIp/peerPort`; Modbus/S7 emitters fill them from the TCP tuple.
  Values API returns `ci/cp/dir/cn/sn/cr/sr`, raw CSV appends
  `client_ip,client_port,direction,client_name,server_name`, and daily CSV uses
  `Client>Server` as device when endpoint names resolve.
- **Endpoint dictionary:** `endpoints[]` in `/config/sniffer.json` (max 16:
  IP, name, role PLC/HMI/Eng/Other/Auto, optional MAC label). Values API and
  flows resolve IPs to names/roles; endpoint editor lives in the new **Flows**
  tab with add/remove/save and tooltips.
- **Flows tab (HMI ↔ PLC):** TCP flow table tracks per-flow frames, bytes,
  request/response frame counts, first/last ms; status snapshot exposed via
  `GET /api/net-sniffer/flows` (up to 16 active flows with endpoint names/roles).
  Clicking a flow filters Observed values by `client`, `server`, `protocol`
  (`GET /api/net-sniffer/values?...&client=&server=&dir=`), with visible filter
  chip and Clear flow button. Store query supports client/server/direction
  filters.
- **Learn helpers:** `GET /api/net-sniffer/learn` derives up to 32 symbols from
  the enabled S7/Modbus/Omron device registers already in `/config/modbus`
  (name `device.label`, type map, S7 DB/area/word offset, Modbus unit/address,
  Omron area); Symbols tab **From devices** merges without duplicates and
  previews. **Rules for all** builds symbol-referenced rules (with `→ Rule`
  per symbol). Values rows have `+sym` to create a dictionary symbol prefilled
  from the observed address. All new controls/labels have EN/PT tooltips/hints.


## 22. Omron FINS parser closed (2026-12-18)

- Replaced the FINS detection stub with `net_sniffer_fins.h/.cpp`:
  FINS/TCP framing (`FINS` magic, length, command, error header), handshake skip,
  per-direction stream reassembly/resync, FINS 10-byte header, Memory Area Read
  `0x0101` request/response correlation by SID + opposite direction, Memory Area
  Write `0x0102` request values, word and bit areas, end-code errors mapped to
  `FINS_ERROR`, bounded 32 words/frame/8 pending/512 B frame, PSRAM context pool
  per flow slot; runtime begin/end/reset wired into `net_niffer_begin/stop/reset`.
- Observations carry protocol FINS, area, word/bit address, value, quality,
  client/server sides + direction; dictionary Omron matching (area + address),
  raw/daily CSV, RX injection and values/flows paths all handle FINS now.
- Page filter shows Omron FINS; kind labels FINS read/write/error have EN+PT.
- Tests: native FINS fixtures cover split read request/response (2 words),
  write request (2 words), error end-code, handshake skip and garbage bounds;
  contract checks FINS sources have no send sockets.


## 23. Thinner controls + white Home module outline (2026-12-18)

- All compact buttons thinned vertically: base/TDK/S7/Omron/falas/net-sniffer
  buttons `padding:3px 10px`, `min-height:26px`, line-height 1.15; compact table
  action buttons `22px`; tabs `padding:6px 10px`, `min-height:28px` (mobile
  26 px); desktop/mobile media mirrored.
- Home page buttons thinned while keeping pill shape/width: base `6px 20px`
  min-height 32, desktop `7px 26px` min-height 36, mobile `5px 16px` min-height 30.
- **Home Modules buttons:** `.page.home .home-hero + .home-section .btn` gets
  `border-color:#ffffff!important` (2 px white outline) while the rest of the
  home sections keep their existing border colour.
- Home top Home pill (`10px 32px`, 18 px, min-height 40) and Save pill
  (`6px 18px` min-height 32; desktop `8px 26px` min-height 36; mobile
  `6px 16px` min-height 32) also slightly thinner; preserved pages
  (Harmonica `#app`, GcodeSender `.grbl-controller`) remain untouched.
- Net-sniffer screenshot refreshed (1440×940, 61 323 B); 192/192 web tests.


## 20. Sniffer inside /protocols (exclusive) + 256 KB/192 KB/1 MB CSV policy (2026-12-23)

- `/protocols` now lists **four** mutually exclusive modules: Modbus TCP, S7 /
  Siemens, Omron / FINS and **Network Sniffer** (`module=sniffer`, key
  `"sniffer"`, page `/net-sniffer`). Activating Sniffer sets `sniffer.enabled=true`
  and disables Modbus flags/poll/slave; activating a PLC protocol sets
  `sniffer.enabled=false`, flushes and stops the sniffer (freeing its PSRAM
  pools and 8 KB worker stack). `/api/net-sniffer/enable` and config POST route
  through the registry; boot migration keeps the stored protocol or picks
  Sniffer when no PLC devices are enabled.
- Home shows Protocols + the active module button (Network Sniffer when active)
  instead of a duplicate standalone Sniffer button.
- Sniffer raw/daily CSV buffers: 256 KB PSRAM each (double-buffered = 1 MB),
  flush watermark 192 KB (75%, same ratio as RS232/TDK), periodic 30 minutes
  (`sdcard.flush_interval`), rotation at 1 MB (`_001`, `_002`...).
- Modbus / S7 / Omron poll CSV (and IR sink) share one 256 KB PSRAM buffer,
  flushed at 192 KB (75%), every 30m, or on module switch/poll stop/reboot/EMAILDAY,
  with the same 1 MB part rotation; USB new files now get the CSV header too.


## 21. Auto-learn, optional CSV sampling, green RX matches, tooltips (2026-12-23)

- **Auto-learn:** on boot (`rs232_config_impl.h`) and after a successful `/api/modbus/config` save (`modbus_handler.cpp`), `netSnifferAutoLearnFromDevices()` derives symbols from every enabled S7/Modbus/Omron register in `/config/modbus` (same fields as `/api/net-sniffer/learn`) and merges **missing** entries into `/config/sniffer.json` with `log_daily: true`. Existing symbols are preserved (user edits and explicit `log_daily` values); max 32; save + reload only when something was added. With `log_daily` symbols, the daily CSV fills automatically without creating Match rules.
- **Optional CSV sampling:** new `sniffer.sample_interval_s` (0..86400 s, default 0 = every observation) exposed in the CSV Logging tab. Per observation key (protocol, peer IP, DB/area, address/offset, unit, kind/function/direction), raw and daily each log at most one line per interval; intermediate samples are skipped, like polling. RX buffer still shows every decoded observation. Sample timestamps live in a 512-slot PSRAM table reset by config reload.
- **Rule quality:** `netSnifferObsIsValue` accepts `QUALITY_PARTIAL` as well as `QUALITY_OK` (rejects `DESYNCED`), so Match rules work on already-open HMI/PLC connections first seen mid-stream after a sniffer restart; previously only `OK` matched and those persistent sessions produced 0 rule hits.
- **Green RX match lines:** `netSnifferCsvLogObservation` records whether an observation matched a rule or `log_daily` symbol; `netSnifferRxInjectObservation` prefixes that injected RX line with `[MATCH] `. The Data Reception page colours matching lines green (`rx-match`) and explains the legend in the footer.
- **RX line limit bug fixed:** `/api/received-text` no longer caps by a 4096-byte window by default; `max_bytes=0` scans the RX ring and the backward scan returns the newest `limit` lines (`limit=500` now really shows the last 500 lines).
- **Tooltips/descriptions:** CSV Logging adds the sampling field + hints; Status, Observed values, Symbols, Rules, Logging now have plain-language hints and a quick-start guide under the page title; every static button/input/select carries a `title`/`data-i18n-title`, dynamic rule/symbol/endpoint inputs keep per-field tooltips. EN/PT keys synced and gzip assets regenerated.


## 22. Match-rule quality + RX CRLF rendering fix (2026-12-23)

- Live S7-1200/HMI simulation on `.11` kept persistent TCP sessions open across sniffer restarts; P4 captured them without SYN → `QUALITY_PARTIAL`, so `netSnifferObsIsValue` rejected every observation and Match rules showed 0 hits while symbols (`log_daily`) still wrote. Fixed: rules accept `OK` and `PARTIAL`, reject only `DESYNCED`; native test updated.
- Data Reception green spans wrapped each line including its trailing `\r` from CRLF lines, so `span + \r` became an extra blank row (`white-space:pre`). `snifferMarkLines` and `loadBuffer` now strip `\r`; two input lines render as two rows (jsdom regression assertion added).
- Five example S7 Match rules saved on `.11` (peer 10.10.10.2, DB1 area 0x84, bytes=words, direction=2 reads / 1 write): Temperatura Forno °C ×0.1 word0; Pressao Linha bar ×0.01 word1; symbol-linked S7 Sim.Word 2 word2; Producao pcs word3; Setpoint HMI °C ×0.1 word0 write.

## 24. Reset button, unknown-flow protocol guess, parser diagnostics (2026-12-23)

- **Confirmed Reset** on `/net-sniffer` status pager (`#snifferReset`,
  `customConfirm`): `POST /api/net-sniffer/reset` flushes CSV, deactivates the
  Sniffer module if active (or stops runtime), clears observed values/flows/
  parser contexts/capture counters/RX buffer/CSV counters, then replaces the
  `sniffer` config section with defaults (`enabled=false`, `raw_csv=false`,
  `daily_csv=true`, `sample_interval_s=0`, empty rules/symbols/endpoints) and
  reloads integration. Recorded CSV files are kept. Auto-learn may re-add symbols
  from enabled devices on the next Modbus config save/boot (normal behavior).
  Result message survives the follow-up status refresh via `statusKeep`.
- **Unknown-flow protocol hint** (`net_sniffer_guess.h`): each TCP flow keeps up
  to 16 first payload bytes per direction (never returned raw); Flows `Proto`
  shows decoded protocol and `→ guess` when content/port magic differs (TLS on
  102 → `S7comm → TLS/encrypted`, port 22 → `Unknown → SSH`, HTTP, OPC UA,
  EtherNet/IP, DNP3, IEC-104, MC/SLMP, SMB, MQTT, Telnet, FTP, SMTP, USB/IP).
  `flows.unknown` counts flows with both ports non-service; no decryption.
- **Content protocol probe**: Modbus MBAP/TCPT+COTP+S7 `0x32`/`FINS` detected on
  non-standard ports (gateways/NAT) and fed to the matching parser with canonical
  service port on the server side.
- **Diagnostics**: status JSON adds `parse_malformed`, `parse_unsupported`,
  `parse_unmatched`, `tcp_malformed` and `flows.unknown`; status card
  `#snifferDiag` shows `malformed / unsupported / unmatched · unknown flows`.
- Native tests: protocol guess magic/port ordering + content probe + reset route
  contract; jsdom: diag value, reset confirm/POST, flow guess arrow, i18n sync.

## 25. Independent raw/daily CSV intervals + EMAILDAY daily-only/USB staging (2026-12-23)

- **Independent intervals:** config now uses `raw_sample_interval_s` and
  `daily_sample_interval_s` (both 0..86400 s, default 0 = no throttling). Legacy
  `sample_interval_s` is read as fallback/migrated into both when the new keys
  are absent. Each observation key has separate `lastRawMs`/`lastDailyMs`
  timestamps and `seenMask` bits via `netSnifferSampleDue()`; a raw throttle event
  never consumes a daily slot (or vice-versa). UI shows two inputs on CSV Logging;
  reset defaults set both to 0.
- **EMAILDAY attachment rule:** both SMTP and Google senders skip raw `SNIFFER`
  CSV (`_sniffer_` / `sniffer_` filename) so EMAILDAY carries only the daily
  `MODBUS` (and other daily) files.
- **EMAILDAY root cause fixed (live .11):** with USB pen mounted the CSV sink is
  USB-first while EMAILDAY/report readers only read SD; 2026-12-23 23:36 email
  logged `skipped 8 unsupported file(s)` / `No files found in: /Node32-TCP`.
  `_emailDayAppendSources()` now flushes `netSnifferCsvFlushNow()` and stages the
  day's non-raw USB `.csv` files to the SD folder before report/body/attachment
  listing (`usbMscLock/Unlock`, SD mutex, size skip).


## 26. Raw SNIFFER rotation raised to 10 MB (2026-12-24)

- `MODBUS_CSV_RAW_SNIFFER_ROTATE_BYTES = 10 MB` applies only to source `SNIFFER`
  (raw CSV, never emailed); daily `MODBUS`/S7/Omron/etc parts stay at 1 MB for
  EMAILDAY. Rotation is a size check on the open part (stat only), appends use
  the fixed 256 KB PSRAM buffer and USB/SD streaming, so file size does not
  grow heap usage. `_001`, `_002` naming/day string unchanged.

## 27. Daily CSV UX, diagnostics, auto-rules and sanitization (2026-12-26)

- **CSV Logging** now has a visible "How the daily CSV works" box: rule OR `log_daily=true` symbol → daily interval → `/sys/sys_MODBUS_DD-MM-YYYY.csv`; shows the 13-column header, last daily row (`csv_last_daily`) and live diagnostic counters (`csv_daily_rule`, `csv_daily_symbol`, `csv_daily_throttled`, `csv_daily_clock_skip`). Raw is separate and never emailed.
- **Observed values** adds **CSV dest.** and **Interval** columns driven by `netSnifferIntegrationClassify()`: `RAW`, `DAILY (rule)`, `DAILY (symbol)`, daily label/unit/scaled value, and `due` vs `throttled Ns` (independent raw/daily sample timestamps). `+rule` prefills a Match Rule from the observed address (Modbus/S7).
- **Match Rules** shows a louder "rules are optional" note (log_daily symbols already write automatically; rules win and allow custom label/unit/scale/filter; hits since boot).
- **Symbols** shows `daily ON/total` and **Daily all ON/OFF** bulk buttons; `log_daily` checkbox changes update the counter.
- **Auto rules:** new optional `sniffer.auto_rule_new_symbols` (default false, checkbox in CSV Logging) makes auto-learn append an editable Match Rule for each newly learned S7/Modbus symbol (avoiding duplicates, capped at 32 rules). Existing symbols/log_daily behavior unchanged.
- **CSV sanitization:** rule labels/units and symbol/endpoint names strip `,`, `"`, `\`, CR and LF when loaded; daily/raw separator stays `,` with no quoting.
- API Reference updated in the same commit: `/api/net-sniffer/status` and `/values` field notes, `/api/net-sniffer/config` auto flag, and the previously missing `/api/net-sniffer/reset` row.

## 28. S7 diagnostics on the page + S7CommPlus header decoder (2026-12-28)

- **Status JSON** now carries two extra objects: `s7diag` (`reject[11]` per check: TPKT, COTP, PDU, HDRLEN, LENMATCH, JOB, JOB_READ, JOB_WRITE, ACK, ACK_READ, ACK_WRITE + `sample` hex of the first rejected frame head, max 32 B) and `s7p` (S7CommPlus 0x72 header stats: `t`, `v1/v2/v3/oth`, `ka`, `cont`, `mal`, `rq`, `rs`, `nt`, `fnunk`, `fn` "CODE:count,..." list, `sample`, `sample_len`).
- **Page**: two new status tiles: `#snifferS7Diag` (TPKT/COTP/PDU/HDR/LEN/JOB/JR/JW/ACK/AR/AW counts + sample hex) and `#snifferS7p` (frames, versions, keep-alive/continuation/malformed, req/resp/notif, per-function counts + sample). Both stay `--` on old firmware (fields absent).
- **S7CommPlus**: TPKT/COTP frames whose S7 payload starts with `0x72` go to `netSnifferS7PlusHandleFrame()` instead of being counted as classic-S7 rejects. It decodes only the header (version, V3 digest skip, opcode 0x31/0x32/0x02/0x33, function, seq): S7-1500 HMIs (TP900 ↔ CPU 1510SP) speak this, so a live S7 run now shows `s7p` counters instead of thousands of `malformed`.
- **Body/values of S7CommPlus are still not decoded** (the address/attribute TLV tree is not parsed) — observed values for S7-1500 HMI traffic remain empty for now.
- Tests: native `test_net_sniffer` 28/28 (S7Plus header fixtures), contract 14/14, jsdom 225/225.

### 28b. S7CommPlus values (notifications) — 2026-12-28

- `netSnifferS7pDecodeValue()` + value-list parser decode **notification (opcode 0x33)** value lists (rc 0x92 item = ntohl32, rc 0x9b item = varuint32; flags/datatype TLV) for scalar types (Bool/USInt/UInt/UDInt/Ulint/SInt/Int/DInt/Lint/Byte/Word/DWord/Lword/Real/Lreal/Timestamp/Timespan/RID/AID); arrays/sparse/strings/blob/variant/struct bail out (no observation).
- Each decoded value emits a normal observation (protocol S7comm, kind READ_VAR, offset = item/symbol id, transportSize = datatype, dataLength = value bytes) so it lands in **Observed values** and the RX buffer/CSV like any S7 value. `s7p.val` counts decoded values.
- Header variants: `unknown2 == 0x0400` (HMI 1500) with subscr id ≥ 0x70000000 → credit tick + varuint seq + change counter (0 ⇒ 8-byte timestamp); subscr < 0x70000000 → seq u8 + counter u8; other → credit+varuint seq variant.
- Still NOT decoded: SetVariable/SetMultiVariables request bodies and GetMultiVariables responses (only notifications emit values).

### 28c. S7CommPlus writes and GetMultiVariables responses — 2026-12-28

- **Request SetVariable (0x04F2)**: objId(4) → varuint item count → ids (varuint; 0 = followed by varuint raw length) → one value TLV → observation kind `S7_WRITE_VAR`, offset = first item id.
- **Response GetMultiVariables (0x054C)**: return value (varuint64) → item-number value list (varuint item, value TLV, 0 = end) → observations kind `S7_READ_VAR`, offset = item number.
- Still skipped: `SetMultiVariables` (0x0542) and `GetMultiVariables` request bodies (address lists not decoded).
- Tests: native 30/30 (SetVariable + GetMultiVariables response fixtures).

### 28d. S7CommPlus: captura de strings (nomes) no corpo — 2026-12-28

- `netSnifferS7pScanStrings()`: corre sobre o corpo dos frames 0x31/0x32 e guarda até 4 runs ASCII (≥4 chars, máx 23) por slot de fluxo → `s7p.names` (até 16 únicos) no `/api/net-sniffer/status`.
- Serve para apanhar os nomes simbólicos que o HMI troca no `Explore`/`GetVarSubStreamed` **quando a sessão inicia** (é preciso reiniciar o HMI com o sniffer ligado). O mapeamento automático nome→item id ainda não está feito.

### 28e. S7CommPlus SetMultiVariables + GetMultiVariables request — 2026-12-28

- `netSnifferS7pSkipItemAddress()`: skip de um item address TLV (crc, area/id, lid_nest_depth, sub-id, LIDs; ramo ClassicBlob com accesstype 3 → offset/bytecount/(bitoffset)); varuint com até 5 octetos (o id de DB `0x8A0Exxxx` precisa de 5).
- **Request SetMultiVariables (0x31 / 0x0542)**: link-id(4) → item_count → n_fields → N item addresses → item_count × (varuint itemnumber + value TLV) → observações kind `S7_WRITE_VAR`. Variante com link-id ≠ 0 (session): lista de data id numbers em vez de item addresses.
- **Request GetMultiVariables (0x31 / 0x054C)**: link-id → item_count → n_fields (+ addresses) / data ids — só consumido (não emite valores; as respostas já o fazem).
- Testes: native 32/32.

### 28f. Persistência automática dos nomes S7CommPlus — 2026-12-28

- `netSnifferS7pPersistNames()` (chamado em `netSnifferCsvLoop` a cada 10 s): lê `NetSnifferS7PlusDiag.names` e, para cada nome novo, acrescenta `ts,name` a um CSV diário com **source `S7NAMES`** (header `ts,name`) via `modbusCsvAppendBufferForDay` (SD → LittleFS mirror, mesmo caminho dos outros CSVs do sniffer).
- Assim os nomes que o HMI envia no `Explore`/`GetVarSubStreamed` ao ligar ficam gravados (sobrevivem a reboots) — não se perdem quando a sessão acaba.

### 28g. Amostra do corpo do pedido GetMultiVariables (`s7p.rsample`) — 2026-12-28

- `netSnifferS7pHandleRequestMultiVar` guarda os primeiros 64 bytes do corpo (após cabeçalho/sessão/flags) na primeira ocorrência por slot → `NetSnifferS7PlusDiag.reqSample` → `/api/net-sniffer/status` em `s7p.rsample` (hex) + `rsample_len`.
- Serve para descodificar os *item addresses* (crc / id_value / lid_nest_depth / LIDs) e mapear item number → DB/offset/nome.
- Status JSON buffer PSRAM subiu para 4096 (entra o rsample de 129 chars).

### 28h. Item address descodificado → DB + LID nas observações — 2026-12-29

- `netSnifferS7pDecodeItemAddress()` devolve DB (id 0x8A0Exxxx & 0xFFFF) e LID (1.º LID do par simbólico; no ClassicBlob accesstype 3 = offset inicial).
- O pedido `GetMultiVariables` guarda o mapa item number → (DB, LID) no contexto do fluxo (64 itens); a resposta usa esse mapa: observações saem com **area 0x84 (DB), dbNumber=DB, offset=LID** em vez de offset=item number.
- Clientes sem pedido visto antes (mapa vazio) mantêm offset=item number (compatível).
