# /omron — Omron PLC module (FINS over Ethernet)

Status: **phase 1 + 2 implemented** (client, poll, page, CSV, EMAILDAY); the
own chart source and the bench validation are still open. Sibling modules: `/s7` (S7comm, reference
implementation), `/modbus-tcp`.

## 1. Objective

Read (phase 1) and write (phase 3) Omron PLC memory over Ethernet, with the same
five surfaces every module ships with (see `.github/instructions/new-module.instructions.md`):
own page, one data path with one sink, RX line, own chart source, EMAILDAY section.

Families in scope: **NJ/NX** (FINS/TCP, port 9600) and **CS/CJ/CP** (FINS/TCP, port 9600).
Serial Host Link is explicitly **out of scope** (UART belongs to the RS-232 modules).

## 2. Protocol (FINS/TCP)

```
[ "FINS" | length | command | error | client node ]     <- FINS/TCP header
[ ICF | RSV | GCT | DNA | DA1 | DA2 | SNA | SA1 | SA2 | SID | MRC | SRC | params ]
```

- Header: command `0x0000` = client node request (allocated by the PLC), `0x0002` = FINS frame.
- Memory Area Read: `MRC=0x01, SRC=0x01` + area code, word address (3 B), bit (1 B), count (2 B).
- Memory Area Write: `MRC=0x01, SRC=0x02`.
- Areas: **D (DM)**, **CIO**, **W**, **H**, bit and word variants. The exact area
  codes come from the W342 FINS manual during implementation — do **not** guess them
  into code.
- Addressing: `DA1` = destination node (FINS node number = last IP octet by default),
  `DA2` = unit (0 = CPU), `SA1` = our node. NJ/NX accept the same frame; route path is
  left at 0 (direct Ethernet) unless a bench PLC says otherwise.
- Max words per read: keep **32** (same as S7) so a response stays under one frame.

## 3. Firmware shape

| Piece | File | Notes |
|---|---|---|
| Codec + sockets | `chatgpt/src/omron_client.{h,cpp}` | Copy the *shape* of `s7_client`, not the code: TPKT→FINS header, `S7Client`→`OmronClient`, PSRAM frames, host-buildable |
| Device model | `protocol=2` in `modbus_core.h` | Reuses the proven poll tail (CSV/RX/chart/email) exactly like S7 |
| Config keys | `omronArea` (D/CIO/W/H), `omronNode`, `tcpHost`, `tcpPort=9600` | Parse/save in `modbus_runtime.cpp`, sanitiser in `modbus_handler.cpp` |
| Poll | `_pollDeviceOmron()` in `modbus_poll.cpp` | Same block batching; `_finishDevicePoll` tail |
| Files | source tag `OMRON` | `modbusCsvAppendRows(rows,"OMRON")` |
| Chart | source id **6** | `chart_history.*` + `_omronChart*` in `data_sd_pipeline_impl.h` + `/api/omron-chart-*` |
| EMAILDAY | `chatgpt/src/omron_report.h` | `Registos: (Omron DD-MM-YYYY)`, reads the CSV, `ok` column |
| Page | `page_omron_asset.h` + route in `web_routes_modbus.cpp` | 3 tabs: PLCs / Live / Ajuda |
| chart-caps + /sensor-charts | `sensor_handler.cpp` + `CHSRC` row | `omron` boolean, tab appears with data |

## 4. Page (`/omron`)

1. **PLCs** — up to 4: Host, Port (9600), Node, Família (NJ/NX | CS/CJ | CP), Área
   (D | CIO | W | H), Poll, registers (Word, Type WORD/INT/DWORD/DINT/REAL, Label, Unit,
   Scale, Log). "Família" only fills the node defaults; the protocol is the same.
2. **Live values** — polls/errors per PLC + values, same card as `/s7`.
3. **Ajuda** — FINS node number, area codes, "PLC: FINS/ETH enabled", port 9600,
   and the same VLAN/VPN note (FINS is plaintext).

Reuse `/s7`'s compact metrics, tooltips on every control, i18n EN+PT, impeccable 0 findings.

**Enable/disable:** each PLC card has an *enable* checkbox (ticking it saves; same format as
`/s7`). The toolbar checkbox *Omron active (all PLCs)* flips every Omron PLC at once, so a PLC
can be parked without deleting its registers. Each card has a **Test** button
(`POST /api/omron/test?host&port&node[&udp=1]`) that runs the FINS handshake and reads DM0 with
the values in the form (no save needed) and shows `OK node <n>` or the error.

## 5. Simulator (`Others/Simulator/Simulator.ino`)

- `finsBegin()` — TCP server on **9600**; FINS/TCP client-node handshake, Memory Area
  Read/Write over D (1024 words), CIO (256), W (256), H (256).
- Commands: `fins.start|stop|status|vals|set <area> <addr> <value>`; boot flag `boot.fins`
  (Ethernet, so it never fights the RS-232 ownership rule).
- Web panel "FINS (Omron)" with Start/Stop/Estado/Valores + area/address/value setters,
  same look as the S7 panel.
- Boot log line: `[FINS] Listening on port 9600`, plus a seeded pattern in D100.. for a
  quick read test.

## 5b. Implemented (keep this list honest)

| Piece | Where |
|---|---|
| FINS/TCP codec (handshake, Memory Area Read DM, MRES) | `chatgpt/src/omron_client.{h,cpp}` |
| Flag (off by default, on in PACK_NODE32_TCP) | `config_defaults.h`, `packs/pack_node32_tcp.h` |
| Device fields `omronNode`, `omronArea` | `modbus_core.h`, `modbus_runtime.cpp`, `modbus_handler.cpp` |
| Poll `protocol=2`, session reuse | `modbus_poll.cpp` (`_pollDeviceOmron`) |
| Day CSV tag `OMRON` | `_finishDevicePoll` |
| Page `/omron` (PLCs / Live / collapsible legend), Home button | `page_omron_asset.h`, `web_routes_modbus.cpp`, `home_page_renderer.h` |
| `chart-caps.omron` | `sensor_handler.cpp` |
| EMAILDAY block | `omron_report.h` + `command_executor.cpp` |
| Native tests | `tests/native/test_omron_client.cpp` (9 cases / 66 assertions, plus a live end-to-end case) |
| Simulator FINS server (9600, DM), `fins.*`, `boot.fins` | `Others/Simulator` (v0.71) |

Chart source (id 6) is now wired too: `chartHistoryOmron*` (path `_OMRON_`, writer, meta,
stream), the `_omronChart*` accumulator/ring/serve in the pipeline, the `OMRON` dispatch in
`addDataToSdcardDirectRaw`, `/api/omron-chart-{files,cols,data}`, the `CHSRC` row on
`/sensor-charts` and `chart-caps.omron`.

Also implemented: **Memory Area Write** (`/api/omron/write`, Write row in the Live card),
**BOOL (bit)** per register (word + bit 0-15), **FINS/UDP** per PLC (`omronUdp`, no handshake),
**symbol import** (`Name;Word;Type;Unit`), EN/PT dictionary + tooltips on every control, and the
simulator's **FINS panel** (Start/Stop/Status/Auto + DM setter) with the boot flag persisted.

Read/write is proven end to end over WiFi against the simulator (`192.168.1.6:9600`,
DM100..103 = 200..203). The FINS/TCP **command field is big-endian** (`00 00 00 02`, byte 11,
never byte 8) — the earlier byte order made the simulator read every request as a node
handshake, which is why the read timed out with client code 0xFFFF.

Still open: read/write against a real Omron CPU, UDP against a legacy PLC, and the desktop
capture (`PAGES/desktop/omron.png`).

## 6. Phases and acceptance

**Phase 1 — read path (client + simulator)**
- `omron_client` codec with native tests (build frame, parse response, error codes, 32 words).
- Simulator answers `fins.vals`.
- *Acceptance:* host test reads D100..D103 from the simulator; CI native suite green.

**Phase 2 — module end-to-end**
- Poll + config + CSV/chart/EMAILDAY/RX + page + docs (`PAGES/omron.md`) + harness shot.
- *Acceptance:* board (Ethernet) shows values in Live, day CSV grows, `/api/omron-chart-cols`
  lists keys, EMAILDAY body has the Omron block, impeccable 0 findings.

**Phase 3 — writes and conveniences**
- Memory Area Write from the page (set-point), symbol import (`Nome;Área;Endereço;Tipo`),
  per-device diagnostics (last error text, RTT).

**Phase 4 — bench**
- Validate against a real Omron (NJ or CJ): FINS enabled, node number, area read,
  then write. Until then the simulator is the only proof — say so in the release note.

## 7. Risks

- **Area codes and bit/word variants** must come from the manual, not memory; a wrong code
  reads garbage silently.
- NJ/NX route path differs from CS/CJ (network/unit fields); keep them 0 and expose
  `Node` only, until a bench PLC proves otherwise.
- FINS has no authentication or encryption: same VLAN/VPN note as S7.
- The simulator's FINS server will share the Ethernet interface with S7/Modbus TCP; the
  port (9600) is distinct, so no ownership conflict.
