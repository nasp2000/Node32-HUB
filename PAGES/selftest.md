# Self-test — `/api/selftest` (System screen)

> Non-destructive hardware self-test for the **P4 packs**, shown in the phone
> **System → Summary** pane. The shape is borrowed from the Olimex ESP32-P4-PC
> board demo: every check reports **PASS / WARN / FAIL / SKIP** and the overall is
> the worst level. Nothing is configured, recorded or persisted.
> Screenshot: `mobile/common_system_summary.png` (the Summary screen with the
> **Self-test** button and a sample result line).

---

## 1. Objective

Answer "is this board healthy?" without a PC: PSRAM, SD card, camera, USB and
network reachability, in one tap. It complements `scripts/audit_device.py`, which
stays the **network/API** audit from outside; this one runs on the device and
reports the local buses.

---

## 2. Access & routing

| Item | Value |
|---|---|
| Endpoint | `GET /api/selftest` (registered in `web_routes_core.cpp`, next to `/api/self-test`) |
| Auth | No explicit check on the route (same as `/api/self-test`); the `/m` page itself is Basic-auth protected |
| Availability | Compiles on every pack; **non-P4** answers `supported:false` and no checks run |
| UI | Shared mobile System screen (`MOBILE_SYSTEM_HTML/JS`), Summary pane |
| Rate | Manual only; the button is disabled while a run is in flight |

---

## 3. Layout (phone System → Summary)

```
tiles: Firmware · Uptime · Heap · PSRAM · SD card · WiFi
[ Self-test ]                  <- runs GET /api/selftest
PASS · PSRAM PASS · SD PASS · CSI SKIP · USB PASS · PING PASS
[ Restart ]                    <- unchanged
```

The result line starts with the overall level and then one `ID LEVEL` token per
check. `SKIP` means "nothing to test here" (no card, camera off, nothing plugged,
no IP) and never drags the overall down. No new screen and no page scroll.

---

## 4. Inputs / buttons

| Control | Action |
|---|---|
| **Self-test** (`#muSelfTest`) | Fetches `/api/selftest`, disables itself, prints the result, re-enables |

---

## 5. Client logic (`window.MPSystem.runSelfTest`)

1. `GET /api/selftest`.
2. `supported:false` → `gmSysSelfTestNa` ("Self-test is available on P4 packs.").
3. Otherwise build `overall · ID LEVEL · …` from `checks[]` and write it into
   `#muSelfTestOut`.
4. Errors → `FAIL` in the same line. The request is synchronous from the UI's
   point of view; the firmware bounds the run (~5 s worst case).

---

## 6. Server API

```json
{"success":true,"supported":true,"overall":"PASS","checks":[
  {"id":"psram","level":"PASS","detail":"1 MiB pattern ok"},
  {"id":"sd","level":"PASS","detail":"16 KiB write+read ok"},
  {"id":"csi","level":"SKIP","detail":"camera disabled"},
  {"id":"usb","level":"PASS","detail":"1 device(s)"},
  {"id":"ping","level":"WARN","detail":"0/2 replies from 192.168.1.1"}
]}
```

| Check | What it does | Levels |
|---|---|---|
| `psram` | Allocates 1 MiB from PSRAM, walks a 32-bit pattern, frees | PASS / FAIL / SKIP (no PSRAM) |
| `sd` | Writes **16 KiB** to `/SELFTEST.TMP`, reads it back, compares, removes | PASS / FAIL / WARN (busy/no buffer) / SKIP (no card) |
| `csi` | One JPEG frame via `cameraP4Capture()` (discarded) | PASS / FAIL / SKIP (camera off, or streaming/recording) |
| `usb` | Counts CDC devices (`usbHostGetDevice`) + a UVC camera (`cameraP4UsbPresent`) | PASS / SKIP (nothing plugged / USB host off) |
| `ping` | Two ICMP echoes to the active gateway (`esp_ping`) | PASS / WARN (no reply: ICMP is often filtered) / SKIP (no IP) |

`overall` = worst level of the checks (`selftest_result.h`; FAIL > WARN > PASS >
SKIP). The thresholds and the aggregation are unit-tested natively
(`tests/native/test_selftest_result.cpp`).

---

## 7. Persistence / side effects

- **None persisted**: no config write, no log entry, no file left behind (the SD
  check always removes `/SELFTEST.TMP`).
- SD access uses the shared `acquireSDAccess()`/`releaseSDAccess()` mutex.
- The camera capture is bounded (1.5 s) and refused (`SKIP`) while a stream or a
  recording is active, so it never disturbs video.
- The ping is bounded (~1.6 s); the whole run is ~5 s worst case, in the web
  handler task.

---

## 8. i18n keys

| Key | PT | EN |
|---|---|---|
| `gmSysSelfTest` | Auto-teste | Self-test |
| `gmSysSelfTestNa` | Auto-teste disponível nos packs P4. | Self-test is available on P4 packs. |

Check names/levels are technical tokens (PASS/WARN/FAIL/SKIP) in both languages.

---

## 9. Review findings

| # | Finding | Status |
|---|---|---|
| ST-1 | Blocking run (~5 s worst case) in the AsyncTCP task | Accepted for a manual self-test; every step is bounded |
| ST-2 | No explicit auth on `/api/selftest` (consistent with `/api/self-test`) | Accepted; the endpoint is non-destructive and P4-only |
| ST-3 | ICMP may be blocked by the gateway | Reported as **WARN**, not FAIL |
| ST-4 | USB absence is not a failure (nothing plugged is healthy) | Reported as **SKIP** |

---

## 10. Source map

| Piece | File |
|---|---|
| Levels / overall | `chatgpt/src/selftest_result.h` |
| Checks + JSON | `chatgpt/src/selftest.cpp` |
| Handler | `chatgpt/src/webpages/handlers_unified/selftest_run_handler.cpp` |
| Route | `chatgpt/src/webpages/routes/web_routes_core.cpp` |
| UI (HTML/JS) | `chatgpt/src/webpages/assets/mobile_system_asset.cpp` |
| i18n | `chatgpt/src/languages/lang_pt_ui.h`, `lang_en_ui.h` |
| Test | `tests/native/test_selftest_result.cpp`, `tests/web/test_m_cam.js` |
| Image | `PAGES/mobile/common_system_summary.png` |
