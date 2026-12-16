# `/net-sniffer` — Passive network sniffer (Phase 3: TCP + Modbus TCP + S7comm + FINS detect)

## 1. Objective
Passive observer of mirrored Ethernet traffic (Modbus TCP and S7comm over TCP;
FINS detection only). Phase 1 shipped the flag, capture hook reading the lwIP pbuf
in the existing Ethernet input chain, PSRAM ring, worker, IPv4/TCP filter, counters
and status API. Phase 2 added the pure passive TCP layer (header parse, flow
correlation, bounded out-of-order reassembly, retransmission/duplicate/gap quality),
the Modbus TCP decoder and the bounded PSRAM value store. Phase 3 adds the S7comm
decoder (TPKT/COTP, Setup Communication, Read Var/Write Var, Ack-Data, multiple
items with area/DB/offset/size, item/header errors, PDU-reference correlation and
TPKT reassembly across TCP chunks) and FINS detection (port 9600 or "FINS" magic
header) whose stub returns `unsupported` with no FINS parser. No S7/FINS values
route or page yet.

## 2. Access / routing
- API: `GET /api/net-sniffer/status` — registered through the shared API registry
  (WiFi + Ethernet), under Basic auth, `ENABLE_NET_SNIFFER == 1` only.
- Page route `/net-sniffer` is **not registered in Phase 3** (deferred to Phase 4).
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
`worker_running`, `promiscuous` (currently `false`), `parse_version` (2 — passive
TCP + Modbus TCP + S7comm parsers; FINS detect-only), `queue_capacity` (64), `capture` counters (`frames_seen`, `frames_ipv4_tcp`,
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
  timeout + LRU recycle). In-order stream chunks are probed by port/prefix and sent
  to the Modbus TCP parser (502), S7comm parser (102) or the FINS detection stub
  (9600 / "FINS" header, returns unsupported).
- Modbus TCP parser buffers MBAP frames per direction, decodes FC 1–4 reads, FC 5/6
  and FC 15/16 writes, and exception responses; requests/responses correlate by
  transaction id + unit id. Gaps/resync mark observations `partial`; incomplete or
  malformed frames never emit invented values.
- S7comm parser reassembles TPKT frames across TCP chunks, skips COTP CR/CC, handles
  Setup Communication (0xF0), Read Var (0x04) and Write Var (0x05) with up to 8
  items, area/DB/bit-offset/length, Ack-Data item return codes and S7 header
  error class/code; requests/responses correlate by PDU reference. Values are
  emitted in chunks of up to 4 bytes with offset/DB/area/transport metadata; gaps,
  truncation and resync mark observations `partial` and never invent values.
- FINS is detection-only in this phase (`net_sniffer_fins.h`): port 9600 or the
  `FINS` magic header produces an `unsupported` result; no FINS decode/store.
- The value store (1024 entries in PSRAM, short critical section) keeps key, last
  value, count, first/last seen and quality for each normalized observation; the
  key includes S7 area/DB/offset alongside the Modbus fields.
- IPv4/TCP filter runs before the ring; non-IPv4/TCP, fragmented and malformed frames
  are counted as unsupported.
- No promiscuous-mode installation in Phase 3 (Phase 0 hardware feasibility gate is
  separate and pending).

## 10. i18n keys
None (numeric JSON only).

## 11. Review findings
| Date | Finding | Disposition |
|---|---|---|
| 2026-12-16 | Phase 3 intentionally ships without FINS parser, values route/page, CSV sink or promiscuous mode | Declared scope of Phase 3/5 in `docs/plano-sniffer.md`; later phases own them |

## 12. Source map
- `chatgpt/src/net_sniffer.h/.cpp` — public API, worker, parser/store wiring, snapshot.
- `chatgpt/src/net_sniffer_capture.h/.cpp` — hook contract, IPv4/TCP filter, ring,
  capture counters.
- `chatgpt/src/net_sniffer_proto.h` — parser contract and normalized observation.
- `chatgpt/src/net_sniffer_tcp.h/.cpp` — passive TCP header/flow/reassembly/quality.
- `chatgpt/src/net_sniffer_modbus_tcp.h/.cpp` — MBAP framing, PDU decode/correlation.
- `chatgpt/src/net_sniffer_s7.h/.cpp` — TPKT/COTP/S7 decode, items and correlation.
- `chatgpt/src/net_sniffer_fins.h` — FINS detection-only stub (unsupported).
- `chatgpt/src/net_sniffer_store.h/.cpp` — bounded PSRAM observed-value table.
- `chatgpt/src/ethernet.cpp` — `ethernetCountRx` tap-before-input hook.
- `chatgpt/src/webpages/handlers_unified/net_sniffer_handler.cpp` — status JSON.
- `chatgpt/src/webpages/routes/web_routes_sniffer.cpp` — route registration.
- `tests/native/test_net_sniffer.cpp` — Phase 1 queue/drop/filter/hook + Phase 2
  inline TCP/Modbus TCP fixtures, gap/quality, store/end-to-end + Phase 3 inline
  TPKT/COTP/S7 fixtures (Setup/Read/Write/errors/split/truncated/resync) and FINS
  detection tests.
- `docs/plano-sniffer.md` — plan and phases.
