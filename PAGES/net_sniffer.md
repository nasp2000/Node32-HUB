# `/net-sniffer` — Passive network sniffer (Phase 2: TCP passive + Modbus TCP)

## 1. Objective
Passive observer of mirrored Ethernet traffic (Modbus TCP; S7comm arrives in a later
phase). Phase 1 shipped the flag, capture hook reading the lwIP pbuf in the existing
Ethernet input chain, PSRAM ring, worker, IPv4/TCP filter, counters and status API.
Phase 2 adds the pure passive TCP layer (header parse, flow correlation, bounded
out-of-order reassembly, retransmission/duplicate/gap quality), the Modbus TCP
decoder (reads/writes/exceptions, correlation by transaction id + unit) and the
bounded PSRAM value store. No S7 parser, values route or page yet.

## 2. Access / routing
- API: `GET /api/net-sniffer/status` — registered through the shared API registry
  (WiFi + Ethernet), under Basic auth, `ENABLE_NET_SNIFFER == 1` only.
- Page route `/net-sniffer` is **not registered in Phase 2** (deferred to Phase 4).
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
`worker_running`, `promiscuous` (currently `false`), `parse_version` (1 — passive
TCP + Modbus TCP parser), `queue_capacity` (64), `capture` counters (`frames_seen`, `frames_ipv4_tcp`,
`frames_unsupported`, `frames_queued`, `bytes_queued`, `queue_drops`, `queue_depth`),
`worker` counters (`frames_processed`, `bytes_processed`) and empty flow state
(`flows.active`, `capacity`, `created`, `expired`). It never changes configuration
or process state.

## 8. Persistence
None on disk in Phase 2 (no CSV/chart sink; the observed-value table is RAM/PSRAM only).

## 9. Runtime engine
- Hook in `ethernet.cpp` (`ethernetCountRx`): tap runs before lwIP and the previous
  input callback result is always returned unchanged.
- `netSnifferTapFrame()` reads/copies the pbuf bytes only; never mutates the input
  buffer and never changes existing Ethernet RX counters.
- SPSC ring in PSRAM (`64` slots × `2048` bytes max frame); full queue drops the new
  frame and increments `queue_drops` — never blocks the tcpip thread.
- Worker task drains the ring; each IPv4/TCP frame enters the passive TCP flow table
  (64 flows in PSRAM, bounded reorder window, retransmission/duplicate/gap detection,
  timeout + LRU recycle). In-order stream chunks go to the Modbus TCP parser.
- Modbus TCP parser buffers MBAP frames per direction, decodes FC 1–4 reads, FC 5/6
  and FC 15/16 writes, and exception responses; requests/responses correlate by
  transaction id + unit id. Gaps/resync mark observations `partial`; incomplete or
  malformed frames never emit invented values.
- The value store (1024 entries in PSRAM, short critical section) keeps key, last
  value, count, first/last seen and quality for each normalized observation.
- IPv4/TCP filter runs before the ring; non-IPv4/TCP, fragmented and malformed frames
  are counted as unsupported.
- No promiscuous-mode installation in Phase 2 (Phase 0 hardware feasibility gate is
  separate and pending).

## 10. i18n keys
None (numeric JSON only).

## 11. Review findings
| Date | Finding | Disposition |
|---|---|---|
| 2026-12-16 | Phase 2 intentionally ships without S7 parser, values route/page, CSV sink or promiscuous mode | Declared scope of Phase 2 in `docs/plano-sniffer.md`; later phases own them |

## 12. Source map
- `chatgpt/src/net_sniffer.h/.cpp` — public API, worker, parser/store wiring, snapshot.
- `chatgpt/src/net_sniffer_capture.h/.cpp` — hook contract, IPv4/TCP filter, ring,
  capture counters.
- `chatgpt/src/net_sniffer_proto.h` — parser contract and normalized observation.
- `chatgpt/src/net_sniffer_tcp.h/.cpp` — passive TCP header/flow/reassembly/quality.
- `chatgpt/src/net_sniffer_modbus_tcp.h/.cpp` — MBAP framing, PDU decode/correlation.
- `chatgpt/src/net_sniffer_store.h/.cpp` — bounded PSRAM observed-value table.
- `chatgpt/src/ethernet.cpp` — `ethernetCountRx` tap-before-input hook.
- `chatgpt/src/webpages/handlers_unified/net_sniffer_handler.cpp` — status JSON.
- `chatgpt/src/webpages/routes/web_routes_sniffer.cpp` — route registration.
- `tests/native/test_net_sniffer.cpp` — Phase 1 queue/drop/filter/hook + Phase 2
  inline TCP/Modbus TCP fixtures, gap/quality, store and end-to-end flow tests.
- `docs/plano-sniffer.md` — plan and phases.
