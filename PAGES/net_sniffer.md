# `/net-sniffer` — Passive network sniffer (Phase 1 skeleton)

## 1. Objective
Passive observer of mirrored Ethernet traffic (Modbus TCP / S7comm in later phases).
Phase 1 ships the module skeleton only: flag, capture hook reading the lwIP pbuf in
the existing Ethernet input chain, PSRAM ring, worker draining it, IPv4/TCP filter,
counters, an empty flow table and the read-only status endpoint. No parsers yet.

## 2. Access / routing
- API: `GET /api/net-sniffer/status` — registered through the shared API registry
  (WiFi + Ethernet), under Basic auth, `ENABLE_NET_SNIFFER == 1` only.
- Page route `/net-sniffer` is **not registered in Phase 1** (deferred to Phase 4).
- Flag: `ENABLE_NET_SNIFFER` defaults to `0` (`config_defaults.h`); enabled only in
  `pack_p4_modbus.h`. Validator requires `ENABLE_ETHERNET == 1` and
  `TARGET_BOARD_P4 == 1`.

## 3. Layout
No page asset in Phase 1.

## 4. Inputs
None (read-only status API).

## 5. Buttons
None.

## 6. Client logic
No page JS in Phase 1.

## 7. Server API
`GET /api/net-sniffer/status` returns a JSON snapshot (< 1 KB): `ready`,
`worker_running`, `promiscuous` (currently `false`), `parse_version` (0 — no parser
yet), `queue_capacity` (64), `capture` counters (`frames_seen`, `frames_ipv4_tcp`,
`frames_unsupported`, `frames_queued`, `bytes_queued`, `queue_drops`, `queue_depth`),
`worker` counters (`frames_processed`, `bytes_processed`) and empty flow state
(`flows.active`, `capacity`, `created`, `expired`). It never changes configuration
or process state.

## 8. Persistence
None in Phase 1 (no CSV/chart sink; parsers and store arrive in Phase 2–4).

## 9. Runtime engine
- Hook in `ethernet.cpp` (`ethernetCountRx`): tap runs before lwIP and the previous
  input callback result is always returned unchanged.
- `netSnifferTapFrame()` reads/copies the pbuf bytes only; never mutates the input
  buffer and never changes existing Ethernet RX counters.
- SPSC ring in PSRAM (`64` slots × `2048` bytes max frame); full queue drops the new
  frame and increments `queue_drops` — never blocks the tcpip thread.
- Worker task drains the ring, counts frames/bytes and keeps the flow table empty.
- IPv4/TCP filter runs before the ring; non-IPv4/TCP, fragmented and malformed frames
  are counted as unsupported.
- No promiscuous-mode installation in Phase 1 (Phase 0 hardware feasibility gate is
  separate and pending).

## 10. i18n keys
None (numeric JSON only).

## 11. Review findings
| Date | Finding | Disposition |
|---|---|---|
| 2026-12-16 | Phase 1 intentionally ships without parsers, flow entries, page asset, CSV sink or promiscuous mode | Declared scope of Phase 1 in `docs/plano-sniffer.md`; later phases own them |

## 12. Source map
- `chatgpt/src/net_sniffer.h/.cpp` — public API, worker, flow table (empty), snapshot.
- `chatgpt/src/net_sniffer_capture.h/.cpp` — hook contract, IPv4/TCP filter, ring,
  capture counters.
- `chatgpt/src/ethernet.cpp` — `ethernetCountRx` tap-before-input hook.
- `chatgpt/src/webpages/handlers_unified/net_sniffer_handler.cpp` — status JSON.
- `chatgpt/src/webpages/routes/web_routes_sniffer.cpp` — route registration.
- `tests/native/test_net_sniffer.cpp` — queue/drop/filter/hook contract.
- `docs/plano-sniffer.md` — plan and phases.
