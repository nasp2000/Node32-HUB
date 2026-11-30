# Camera — `/camera`

> One-stop reference for the **Cam-M camera page**: purpose, layout, every
> button/input, client logic, API endpoints, persistence and the capture engine.
> Written for both humans and AI agents.

> Screenshot: `desktop/camera.png` (1440 × 900, live **Cam-P4** board `192.168.1.18` — the
> desktop page with the stream **stopped** (`Waiting for camera…`), which is the page's own
> initial state and avoids publishing a live view of the premises; the `<title>` still reads
> `📷 Câmara` in the PT pack, `BACKLOG.md` CAM-70. Index and proof in `desktop/README.md`).

> Screenshot (hub): `desktop/hub.png` (1440 × 900, same Cam-P4 board — `/hub` with its
> **empty state**, because the camera list is stored per browser in `localStorage['camHub']`
> and adding one would publish a live snapshot of the premises; captured with
> `--allow-empty` + `--anon`, the prefilled IP shown as `192.168.1.10`).

---

## 1. Objective

Live MJPEG view plus full control of the ESP32-S3 camera (OV2640/OV3660/OV5640):
stream start/stop, snapshot to SD, AVI recording to SD, dashcam auto-rotate,
timelapse capture, grayscale-diff motion detection with a configurable action
(record video / snap photo / email alert), and an auto-start mode selector that
boots the camera into the chosen mode (off/photo/video/motion/timelapse).
Resolution is bounded by the **detected sensor** — OV3660 (the 3MP module
actually fitted on device .17) up to 2048×1536, OV5640 up to 2592×1944 (5MP).
Home page of the Cam-M pack (`pack_cam.h`): Camera + Monitor buttons.

---

## 2. Access & routing

| Item | Value |
|---|---|
| Page URL | `GET /camera` |
| Feature flag | `ENABLE_CAMERA` (page + all routes compiled out when `0`) |
| WiFi server | `web_routes_camera.cpp:registerCameraRoutes` — chunked 3-segment HTML |
| Ethernet (W5500) | API via `registerApiRoute()` (shared); `/cam/stream` stays WiFi-only manual route + separate blocking `ethernetHandleCameraStreamGet` (`ethernet_bootstrap_handlers.h`) — single-client sequential by design |
| Auth | Basic auth + HTML-client check + ETag (`FIRMWARE_BUILD`) |
| Session exemption | `/camera` + `/hub` ALWAYS exempt (local processing) — unconditional flag, never kicked by time; `/cam/*` streams use no HTML session at all |

Renderer assembles: shell (`page_render_common.h` `buildPageFrame`) → body
(`CAMERA_PAGE`, PROGMEM, `page_camera_asset.cpp`) → `/auto.js`.
Pack Cam-M disables Ethernet, so the WiFi path is the production path.

---

## 3. Layout

Desktop ≥1024px — slim toolbar (26px, equal 84×22 buttons) + sidebar LEFT
(320px: 52px icon rail + titled panels) + stream CENTER (hero). Blue theme
(`--bg-0:#081226`, blue borders/accents). Layout concept inspired by
s60sc/ESP32-CAM_MJPEG2SD (icon rail + panels + status footer); all code
original — nothing copied (that project is AGPL-3.0, see `docs/camera.md`
§12.5):

```
div.wrap (column)
 ├ div.top (26px): [🧠 heap] [🌡️ temp] (left) + [▶ Start/■ Stop] [📷 Photo] [● Rec] [Hub] [Raw] (equal 84×22, centered; status pill same height)
 └ div.main (row)
    ├ div.side (LEFT: .rail + .panelwrap)
    │   ├ .rail: 4 vertical separators — each tab button fills 1/4 of the rail height with a large emoji (26px) +
    │   │         name rotated 90° in Title case (🎬 Camera / 🎨 Pictures / 📹 Recording / 📈 Motion);
    │   │         10px rounded corners, 1px border + inset bevel (3D), `writing-mode:vertical-rl`
    │   ├ #psecCam — phead "Camera Control" + presets + Res/Qual/FPS/…
    │   ├ #psecPic — phead "Picture Settings" + sliders + 7 checkboxes
    │   ├ #psecRec — phead "Record and Files" + actions + DashCam/Timelapse
    │   └ #psecMot — phead "Motion Detect" + sliders + Diff view link
    └ div.str (CENTER, bordered hero, object-fit:contain)
        ├ #recBadge (REC overlay only — FPS badge removed, lives in top status pill)
        ├ #camPh placeholder ("Waiting for camera..." + #phSub state line)
        └ #camImg (stream element)
 └ div.statusbar: #ftModel | #ftSd | #ftRec | #ftMot (always visible)
```

Mobile ≤1023px: `div.main` becomes column — stream on top (`min-height:32vh`),
controls below with page scroll. ≤480px: smaller buttons/labels.

Rules honoured: 🏠 is the first child of `.wrap`; no arrow functions in PROGMEM
JS; feedback via `customAlert`; `d.success` (never `d.ok`).

---

## 4. Inputs

| ID | Tab | Type / range | Backend key |
|---|---|---|---|
| `selFr` | Cam | select framesize. S3/legacy: values are the framework `framesize_t` enum ints: 320×240(6), 640×480(10), 800×600(11), 1024×768(12), 1280×720(13), 1280×1024(14), 1600×1200(15), 1920×1080(16), 2048×1536(19), 2592×1944(24). **Options above the detected sensor max are disabled** when known (see `applyMaxFrameSize`, §6). **P4 adaptive:** `resList` lists **only the modes measured to run** on this box, sorted by pixel count — `1920x1080`, `1280x960`, `800x800`, `800x640` (**CAM-91/CAM-92**; the first needs one viewer, fps cap 8). **CAM-78** dropped `1920x1080` (API-only now) and `1280x720` (CAM-62 stall) from the list, CAM-83 removed the `800x1280` portrait mode, and CAM-91 removed `2592x1944` (real sensor mode but no register profile: it was listed and could never start); a POST for any of them answers `success:false` with the reason — or (USB) the modes the webcam itself announced, largest first (CAM-83). MIPI selection posts `resolution=WxH`, persists as `p4_res_w/h`, and is hydrated from `p4_resolution`; live `width/height` takes precedence while capturing. | `framesize` (legacy) + `resolution=WxH` (P4 MIPI) |
| `slQ` / `vQ` | Cam | range 4–63, def 20 (lower = better) | `quality` |
| `selFps` / `vFps` | Cam | range **0–30**, def **0 = auto** (P7: the firmware then follows the sensor rate for the mode — QVGA 25, VGA 20, SVGA 15, XGA 10, UXGA+ 8 — and the label reads `Auto (N)` with the rate in use; 1–30 stays an explicit choice). **P4 adaptive:** status `fpsMax` caps the slider (MIPI: **CAM-79/CAM-91 measured rates** — 12 fps for 800x640/800x800/1280x960, 8 fps for the 1080p class; USB = negotiated, else 30); over-range value is clamped and posted. **Fase 4:** with the H.264 codec selected the cap is status `fpsMaxH264` (MIPI 30 = sensor rate); MJPEG keeps `fpsMax` (25/15, CAM-79) | `fps` (clamped per framesize, see §9; H.264 recording uses the 1–30 POST clamp instead)
| `slGc` | Cam | select 2x–128x | `gainceiling` |
| `selSfx` | Cam | select None/Neg/Gray/Red/Green/Blue/Sepia | `special_effect` |
| `selWb` | Cam | select Auto/Sun/Cloud/Off/Home | `wb_mode` |
| `selSrc` (`#rwSrc`) | Cam | select `Native` (0 = MIPI/CSI, e.g. OV5647) / `USB camera` (1). P4-only: always visible on Cam-P4 (status flag `p4src`), hidden on other boards. Changing posts `source=N` and takes effect on the next Start (source is read at `begin`). **Attached-camera list (P4):** every status poll rebuilds the two options from the presence fields (`detMipi`/`detUsb`/`usbId`) — e.g. `Native — OV5647 (CSI)` / `USB — 1b3f:1167`, or `no CSI camera` / `none detected` when absent — so plugged cameras are visible before any Start; the persisted choice is kept when still valid | `source` |
| `slBr/slCt/slSa` | Pic | range −2…+2 | `brightness/contrast/saturation` |
| `slAeL` | Pic | range −2…+2 | `ae_level` |
| `slAgcG` / `vAgcG` | Pic | range 0–30 (shown +1×) | `agc_gain` (manual-gain mode) |
| `slAecV` / `vAecV` | Pic | range 0–1200 | `aec_value` (manual-exposure mode) |
| `chkHM/chkVF/chkAWB/chkAEC/chkAec2/chkAGC/chkLenc` | Pic | checkboxes | `hmirror/vflip/awb/aec/aec2/agc/lenc` |
| `chkDash` + `slDash` / `vDash` | Rec | checkbox + range 1–30 min | `dashcam_mins` (0 = off) |
| `slTl` / `vTl` | Rec | range 0–600 s, 0 = off | `timelapse_secs` |
| `selAuto` | Rec | select Off/Photo/Video/Motion/Timelapse (0–4) | `auto_mode` (boot auto-start mode, see §9) |
| `selCodec` (`#codecBlock`) | Rec | select MJPEG (`.avi`, default) / H.264 (`.264`). **P4-only:** the whole block is hidden unless status `h264Avail` (P4 MIPI + esp_h264 core); S3 never sees it. Changing posts `rec_codec=0|1` (server clamps to MJPEG off-P4) | `rec_codec` |
| `slH264Br` / `vH264Br` + `#h264Est` | Rec | range 1–8 Mbps, def 4. Shown only when H.264 is selected. Posts `h264_bitrate` in kbps; the estimate line shows `~X MB/min` (`Mbps*60/8/1024`, same formula as `cameraH264MbPerMin()`) | `h264_bitrate` |
| `selH264Cont` (`#rwH264Cont`) | Rec | select Raw (`.264`, default) / AVI (`.avi`). Shown only when H.264 is selected (P4-only block). Posts `h264_container` (server clamps to raw off-P4) | `h264_container` |
| `selVisMode` | Vis (P4-only tab) | select Off/Count/Defect (0–2, placeholders). Posts `vision_mode` (forced Off off-P4) | `vision_mode` |
| `slVisTh` / `vVisTh` | Vis | range 0–100, def 50. Posts `vision_thresh` | `vision_thresh` |
| `slVisN` / `vVisN` + `inVisLabel` | Vis | burst plan: 1–50 photos + label (≤16, FAT-safe). One-shot `POST /api/camera/vision/burst` (`n` + `label`); progress in `#visBurstInfo` (status `visBurstLeft`) | — (one-shot, not persisted as plan) |
| `chkMot` | Mot | checkbox | `motion_enabled` |
| `slMot/slMotCf/slMotSf/slMotPs` | Mot | 1–100 / 1–20 / 2–30 / 0–30 | `motion_sensitivity/_confirm_frames/_stop_frames/_post_record_secs` |
| `slMotCd` | Mot | range 0–120 s (0=off) | `motion_cooldown_secs` (0–600) |
| `chkMotLamp` | Mot | checkbox | `motion_lamp_auto` (full lamp during event) |
| `slRoiX/slRoiY/slRoiW/slRoiH` | Mot | 0–39 / 0–29 / 0–40 / 0–30 (0 = full frame) | `motion_roi_*` |
| `selMotAct` | Mot | select Record video/Snap photo (+ Email alert 0–2 only when SMTP compiled) | `motion_action` (clamped 0–2, or 0–1 without SMTP; legacy 2 folds to 1) |

Read-only: `recInfo` (⏱ elapsed | frames), `photoInfo` (last saved path),
`sdInfo` (free/total MB), `tlInfo` (next timelapse capture countdown + last saved
path, shown only while timelapse is active), `motSc` (motion score %),
`stText/stInfo` (model/fps/REC, `Starting...` while `initInProgress`).

Config POSTs are debounced 400 ms (`pCfg`) as `application/x-www-form-urlencoded`.
`loadCfg()` hydrates every input above (including `aec2`, AGC/AEC values, FX/WB,
timelapse) on page load. The Mot tab also links `View diff` → `/cam/motion/diff`
(new tab, calibration visualisation).

Tooltips: every button carries a native `title` (+ `data-i18n-title`), and the
toolbar / action-row / preset buttons show an instant styled tooltip via
`:hover::after` fed by `attr(title)` (rail excluded — horizontal overflow would
clip; full names already live in `.phead`). The Mot tab shows a `camMotHint`
line (camera must be ON; detection pauses while streaming).

---

## 5. Buttons

| Button | Calls | Effect |
|---|---|---|
| `bToggle` (single button) | `camToggle()` → `POST /api/camera/start` / `stop` | Green "▶ Start" → red "■ Stop" → neutral "■ Starting…" (`initInProgress`); async init / full stop; toggles stream element |
| `bSnap` (top) + Photo (Rec tab) | `snapPhoto()` → `POST /api/camera/photo` | Saves `/CAM/PHOTOS/<ts>.jpg`; shows path in `photoInfo` |
| `bRecS` (top, shows REC timer) + Rec (tab) | `recStart()` → `POST /api/camera/recording/start` | MJPEG: opens `/CAM/<day>/<ts>_<RES>_<FPS>.avi` on `/CAM/YYYY-MM-DD/` (ISO naming, shared with sniffer/sensor_history); pre-NTP sync → staged in `/CAM/PENDING/NOSYNC_<uptime>.avi` and auto-migrated to `/CAM/YYYY-MM-DD/` once the clock is ready. **H.264 (P4 MIPI, Fase 1 Tarefa 5):** opens `<ts>_<RES>_<FPS>.264` (raw Annex B NALs, SPS/PPS on every IDR, no RIFF header); finish appends `_<DUR>s_<TAG>` the same way; empty sessions delete the file and report failure. **Fase 2 container:** `h264_container=1` opens `<ts>_<RES>_<FPS>.avi` instead — H.264-in-AVI (`H264` fccHandler/biCompression, SPS/PPS extradata in strf, fixed 480-byte header); `/cam/playback` only decodes MJPEG AVIs (H.264 AVI plays as garbage there — known limit, raw `.264` stays the fallback) |
| Stop (Rec tab) | `recStop()` → `POST /api/camera/recording/stop` | Finalises AVI (header rewrite); shows `Saved N fr → path` |
| Stop (Timelapse) | `tlStop()` → `POST /api/camera/config` `timelapse_secs=0` | Stops periodic capture, zeroes the interval slider |
| Collect (Vis tab) | `visBurst()` → `POST /api/camera/vision/burst` | Arms N-photo dataset burst (`/CAM/VISION/<label>/`); needs camera ready; answers `{"success":true,"n","label"}` or `Need n=1..50 and label` / `Burst busy or invalid` / `Camera not ready` |
| Reset (Vis tab) | `visReset()` → `POST /api/camera/vision/reset` | Zeroes RAM OK/NOK counters |
| Presets HD/VGA/**Sensor**/Fast/Night/Safe/Eco | `preset()` | Per-camera by design: **OV5647 (RPi v1.3)** posts an explicit `resolution=WxH` from `kP4CsiModes`; **USB-UVC** posts quality/fps/picture only (geometry is negotiated, so no `resolution` is sent). Both tables carry all six names, so the rail never has a dead button. Covered by `tests/web/test_camera.js` "preset coverage". One-shot config push (res/quality/fps/picture/AWB/AEC/AGC/gain). **Sensor (P11/CAM-107):** q12 at the current size with fps at the slider ceiling — frame rate first, no hidden quality floor (see the quality table in §9). **S3/legacy:** `framesize` enum push. **Safe = measured stable on OV3660+S3** (HD 1280×720, q12, 10 fps → ~8 fps real, ~2 Mbps, heap flat). **Eco = lowest-cost** (QVGA 320×240 `fr:6`, quality 24, 8 fps) — least CPU/PSRAM/TCP per frame for long monitoring. **P4/Cam-P4 (CAM-68, per detected sensor):** OV5647 (RPi v1.3) posts explicit `resolution=WxH` from the sensor mode table — **HD 1280×960/q10/6fps (largest mode measured working; 1080p fails init, CAM-78)**, VGA 800×640/q20/6fps, Fast 800×640/q35/6fps, Night 800×800/q15/4fps (+1 bright, AWB off), **Safe 800×800/q12/5fps (HW-verified)**, Eco 800×640/q24/4fps; never 1280×720 (stalls, CAM-62) nor 1920×1080 (CAM-78). USB-UVC posts quality/fps/picture only (geometry stays negotiated) and, since **CAM-93**, carries its own fps per preset (hd 10, vga 15, fast 25, night 10, safe 15, eco 12) instead of the MIPI budget — a UVC webcam encodes JPEG on-device, so there is no host encode to protect; `quality` stays in the body for the shared UI but a UVC device ignores it. fps clamped to status `fpsMax`. Tooltips follow the sensor (`applyPresetTitles()`); unknown/pre-start models keep the legacy path. |
| File select + Play/Delete (Rec tab) | `loadFiles()` / `playFile()` | Lists **both** containers, MJPEG `.avi` and raw H.264 `.264` (`/api/camera/files` accepts both extensions). `/cam/playback` only decodes MJPEG — a `.264` opens as garbage there and needs an external player (VLC). |
| Rail icons Cam/Pic/Rec/Mot | `showPsec()` | Switch settings panel (full name in `.phead`). Vision rail (`railVis`) appears only with P4 caps (`p4src`/`visMode` in status), and its panel must carry no inline `display:none` (the `.on` class drives visibility). Motion rail always visible (P4 motion via UYVY luma tap, S3 via scaled JPEG decode since P8) |

---

## 6. Client logic

- **Explicit start only.** No auto-start on page load (was the main freeze
  trigger: stream + 3 s poll + config fetch all at once). State arrives by
  **push** (P9/CAM-105): the page opens `/ws/cam` and feeds every message to
  `applyState(d)` — the same handler the fallback poll uses — so Ready/Stop/
  REC/viewers/attach-detach land instantly instead of up to 5 s late. `poll()`
  stays as the safety net: 5 s while the socket is down, **30 s** once it is up
  (a proxy that drops the socket without an event still heals). `wsConnect()`
  reconnects every 5 s and the poll cadence follows `WsUp`.
- **Stream element:** `<img src=/cam/stream>`; `#phSub` shows
  `Connecting to /cam/stream...`, then `Stream unreachable or busy (1 viewer max)
  — retrying...` on error, restored on load. `onerror` retries with 2 s
  backoff while `R`. `pagehide` detaches (`onerror=null`, `removeAttribute('src')`)
  so no zombie streams.
- **`upd(d)`:** Toggle button class/text (green/red/neutral), status pill (`model + fps`,
  `Starting...` while `initInProgress`), REC badge only, heap/temp pills
  (`🧠 134K`, `🌡️ 36.5°C`, `--` when unknown), motion score
  (always), SD free/total, REC timer (`mm:ss`) + frame count, timelapse
  countdown + last saved path.
  When recording stops the top REC button resets its label to `●` (a stale
  `● mm:ss` timer would otherwise linger forever).
- **Resolution limiting:** `applyMaxFrameSize()` (fed by `maxFrameSize` from
  `/api/camera/status`) disables every `selFr` option above the detected sensor
  max and auto-clamps a previously-selected out-of-range value back to the
  highest allowed (one-shot per detected max — guarded by `LastMaxFs`). So an
  OV3660 (max QXGA) never offers 5MP, and selecting one of the momentarily
  available larger values is impossible → no surprise server-side VGA/UXGA fallback.
- **Adaptive sizes/FPS (P4):** `applyResList()` rebuilds `selFr` to the
  `WxH` candidates; MIPI lists the three **measured** OV5647 video modes
  (1280x960, 800x800, 800x640 — CAM-91; 2592x1944 has no register profile,
  1280x720 stalls, 800x1280 is portrait) and USB lists its negotiated
  geometry. MIPI selection posts `resolution=WxH`, persists `p4_res_w/h`, and
  is hydrated from `p4_resolution`; live status `width/height` overrides the
  saved choice during capture. The runtime switch tries `VIDIOC_S_SENSOR_FMT`
  and then SCCB fallback with revert-on-failure. **Panic RCA (2026-09-29):**
  the custom sensor format and `isp_info` were stack locals, but
  `esp_cam_sensor_set_format()` retains the format pointer; CSI later
  dereferenced expired data in `csi_get_input_bayer_order` (`Addr=0x20`). They
  are now persistent static descriptors. This fix, FHD and the new 720p profile
  still need build, OTA and HW verification; the current FHD Start crashed
  before the lifetime fix. Photos and AVI use the active capture mode, so the
  validated 1280x720 profile will serve both.
  `fpsMax` is **12** for the measured MIPI video modes (800x640 11.4 fps, 800x800 ~11, 1280x960 10-12) and **8** for the 1080p class (8.01 measured) — CAM-79/CAM-91; the old 25/15 ceilings were ratings, not what this box delivers and `cameraClampFps()` uses the backend ceiling on P4 instead of the legacy enum. Absent `resList` (S3 or USB
  before negotiation), the legacy path applies unchanged.
- **Capture-stall guard (CAM-62, P4):** `VIDIOC_DQBUF` blocks inside the
  driver when the sensor stops delivering; a stalled 720p mode wedged the
  HTTP task inside a snapshot and rebooted the board via TASK_WDT (HW
  2026-09-29). Three layers now protect every capture path: (1) a 1.5 s
  driver DQBUF timeout set on the capture node when this core's esp_video
  supports `VIDIOC_S_DQBUF_TIMEOUT`; (2) a dequeue heartbeat with fast-fail
  (no good frame for 4 s → return 0 immediately, one recovery retry every
  3 s); (3) the loop task re-syncs a stalled MIPI session
  (stop/start capture, max once per 10 s). Status exposes `capStall` (1 =
  no frame for 4 s) and the page pill shows `[NO FRAMES]`, so a wedged
  sensor is diagnosed remotely instead of looking like a dead HTTP path.
- **Timelapse:** `tlCfg()` posts the interval (0 = off); `tlStop()` zeroes the
  slider and posts `timelapse_secs=0` in one tap; `upd()` renders `tlInfo`
  (`Next capture in Ns · <last path>`) while active.
- **Server-busy aware:** the third concurrent viewer gets HTTP 503
  (`Stream busy`) → img `onerror` retries until a slot frees (two viewers,
  P6/CAM-102). v1.120's single cache made even the 2nd viewer fatal (0.5-1 fps,
  `freeHeap` 37-43 KB, panic); the 3-slot ring (CAM-76) removed the shared-cache
  stall and CAM-91 kept one viewer while the frames were copied into it. Since
  P4 the S3 viewer holds a *reference* on the driver's buffer (no copy) and each
  viewer has its own mailbox, so the cap went back to 2.
- **View self-healing (CAM-63):** the live view must never need a full
  refresh. (1) The page only stops the img after 3 consecutive not-ready
  polls (15 s) — a single transient `ready:false` no longer kills the view;
  a later ready re-runs `strStart()` by itself. (2) The monotonic
  `streamFrames` counter is watched: unchanged across 3 polls (15 s) while
  the stream is wanted forces an in-page `/cam/stream` reconnect (frozen
  MJPEG fires no img event). (3) `/cam/raw` has the same watchdog on a 10 s
  status poll plus its `onerror` retry. (4) Server-side zombie eviction:
  dead TCP without FIN leaks the single viewer slot and every retry 503s
  forever; since a live stream always moves bytes (fresh or re-sent
  frames), no bytes for 20 s resets the counter and admits the newcomer
  (live response objects keep working).
- **Stream ACK timeout (CAM-67):** `AsyncClient` aborts a connection whose
  sent data goes unacknowledged for 5 s (`CONFIG_ASYNC_TCP_MAX_ACK_TIME`
  default) — any WiFi TX stall longer than that silently kills an
  actively-transferring stream every few minutes (HW-proven: a Pi probe
  died at 168 s mid-transfer with 4.3 MB flowing). `/cam/stream` and
  `/cam/playback` now set 30 s per viewer (`setAckTimeout`); genuinely dead
  clients are still reaped by the 20 s zombie eviction, so slots cannot
  leak. WiFi modem-sleep is already off (`WIFI_PS_NONE`), and RSSI/link
  were healthy during the deaths, pointing at TX stalls, not signal.
- **Source selector (P4 only):** `#rwSrc` shows when the status model is
  `OV5647`/`USB-UVC` **or** the status carries `p4src` (sent by Cam-P4 on every
  poll) — so on the P4 the row is always visible, even with `model: "Not
  detected"` before the first successful start. `srcCfg()` posts `source=0|1`;
  the backend reads it at the next `begin`, so Stop → Start (or Start) is
  needed to apply.
- **Attached cameras before Start (P4):** `cameraP4DetectSources()` runs on
  every status poll while idle (throttled to 10 s, never touches a live
  pipeline) — MIPI presence via SCCB ACK at `0x36`, USB presence via a quiet
  bus walk for a UVC VideoStreaming interface (`0x0E/0x02`, so CDC adapters
  never pose as cameras), VID/PID remembered from the scan or the last begin.
  Status carries `detMipi`/`detUsb`/`usbId`; `applySrcList()` rebuilds the
  Source options (`Native — OV5647 (CSI)` / `USB — 1b3f:1167`, honest
  `no CSI camera` / `none detected` labels when absent) and keeps the
  persisted choice when still valid. New log `[CAM-P4] detected: …` fires
  only on change (no 5 s poll spam); status doc grew 768→1024 B PSRAM.
- **Per-sensor presets (CAM-68, P4):** `preset()` reads `CurModel`/`CurIsP4`/`CurFpsMax`
  (latched from every status poll). OV5647 posts `resolution=WxH` + quality/fps/picture;
  USB-UVC posts quality/fps/picture only (no `resolution`, no `framesize` — the negotiated
  geometry is kept). Legacy enum presets apply only on S3 or pre-start unknown models.

---

## 7. Server API

| Method | Endpoint | Handler | Notes |
|---|---|---|---|
| `GET` | `/cam/stream` | `web_routes_camera.cpp` MJPEG state machine | `multipart/x-mixed-replace;boundary=--frame`; **two clients** (P6/CAM-102 — the 3rd gets an immediate 503 `Stream busy`; `CAM_MAX_MJPEG_CLIENTS` in `camera_stream_policy.h` = 2, must stay < `CAM_STREAM_SLOTS`, rollback = 1); **zero-copy** — each viewer `cameraStreamFramePin()`s the published frame (`CamStreamPin{slot,gen,len}`) and sends straight from it: on S3 that is the driver's own buffer (refcount, CAM-99), on P4 a ring slot; the previous pin is held until a new frame actually arrives, so the pass is never a bare `RESPONSE_TRY_AGAIN` (CAM-36) and the old frame is re-sent to keep the ACK clock alive; **non-blocking** phase-0 (**30 ms** wait, P5a — the old 250 ms blocked a whole frame period and pushed `/api/camera/status` to p50 267 ms / p95 311 ms while streaming); the held frame is re-sent only when the producer is provably stopped (≥ 2 frame periods) or as a keepalive capped at 250 ms — never faster than one per period, because between data pushes only AsyncTCP's 500 ms poll re-drives the response (CAM-36); `TCP_NODELAY` disabled-Nagle on the viewer socket; `onDisconnect` unpins, decrements count and calls `cameraStreamStop()` when zero |
| `GET` | `/cam/raw` | `web_routes_camera.cpp` (PROGMEM one-liner) | Zero-chrome fullscreen `<img src=/cam/stream>` for a second PC — no auto.js, no polls; same pump cost as a stream viewer, counts toward the single-viewer limit. **Local-processing page by construction**: no inactivity script (nothing to redirect), no session slot taken, inline `onerror` retry revives the img after hiccups — never closes by time (no session, no watchdog). |
| `GET` | `/cam/snapshot` | `handleCameraSnapshotGet` | Cache frame when streaming, else single direct capture; **never auto-starts** the stream (leak fix). While streaming it prefers a fresh frame but falls back to the latest cached JPEG younger than 5 s (CAM-64) — a slow viewer link pin-blocks the pump, so "fresh only" 503d every photo; older than 5 s still fails honestly |
| `GET` (WS upgrade) | `/ws/cam` | `ws_camera.h` (`initCameraWs`) | **P9 push:** the same JSON `cameraBuildStatusJson()` serves over HTTP (one builder, two transports), sent on connect, on any change of ready/fps/recording/clients/auto-fps, and at **1 Hz while `streamFrames` moves** (the frozen-stream watchdog needs that counter). Only exists with `ENABLE_ASYNC_WEBSOCKET=1` — set in `pack_cam.h`; the desktop and `/m` pages fall back to the poll otherwise. The GRBL endpoint stays gated on `ENABLE_GRBL`, so the flag does not pull the GRBL stack into this pack. |
| `GET` | `/api/camera/status` | `handleCameraStatusGet` | Existing runtime/recording/SD state + P4-only `p4src`, `resList`, `width`, `height`, `fpsMax`, `capStall`, `detMipi`, `detUsb`, `usbId`; the geometry fields drive resolution options/highlight, presence fields drive the pre-Start Source selector, `capStall` drives the `[NO FRAMES]` pill. **P7:** `fps` = the rate in use (effective) and `fpsAuto` = the stored preference is 0, so the page renders `Auto (N)`. **P1 (sensor XCLK):** `xclk` = saved preference (10/16/20), `xclkActive` = the clock the driver is really running (0 while stopped, always 0 on P4), `xclkAvail` = false on P4 (MIPI/UVC carry their own clock) so the page can hide the control instead of showing a dead one. **P2 (DMA buffers):** `fbCount` = buffers the driver was opened with (`cameraFbCountActive()`, 0 while stopped / on P4), `fbNull` = lifetime `fb_get()==NULL` count (`cameraFbNullCount()`), `fbHeld` = driver buffers held right now (P4 refcount: 0 idle, 1-3 streaming, a rising number = leaked reference), `psramFree` = PSRAM free at poll time — the before/after proof for the 4-buffer change (the .9 bench showed the old 2-3/1-2 config was capture-starved at VGA; see CAM-97). **P3 (capture cadence):** `capIntervalMs` = mean interval between captured frames, `capJitterMs` = its population stddev, `capIntervalN` = samples in the 32-frame window (all 0 while nothing was captured) — measured at capture time, so network jitter is excluded. **P10 (instrumentation, same numbers the reference build logs):** `fbNullCount` (canonical name for the P2 counter, `fbNull` kept as alias), `capIntervalP95Ms` (tail of the same window — the mean hides a stall every few seconds), `memcpyUs` (average µs copying a frame into its recorder packet — the stream path is zero-copy since P4, this is the remaining per-frame copy), `sdWriteMs` (average ms of SD write per appended frame), plus the parity block `recOpenMs`/`recCloseMs` (oTime/cTime), `motionUs` (dTime), `recFpsReal` and `busyPct` ((copy+motion+SD)/frame period, capped at 100 — SD is async, so near 100 means the card is the limit, not a stalled capture). All of them ride the `/ws/cam` push too: it uses this same builder. **Fase 1:** `h264Avail` (HW encoder present → Codec block visible) + `recCodec` (0=AVI, 1=H.264 while recording). **Fase 2:** `recContainer` (0=raw `.264`, 1=H.264-in-AVI while recording). **Fase 4:** `fpsMaxH264` (MIPI 30, USB negotiated/else 30) — slider cap when H.264 is selected. **Follow-up:** `resList` is sorted by pixel count and now excludes the modes that cannot run (CAM-78); `ispDiag`/`sensorFmt` = ISP colour pipeline state and the driver's own sensor-format descriptor (CAM-84); `usbDiag` = why the USB source failed (`bulk-only` = no isochronous VS endpoint (CAM-83), `nodata:WxH`, `nodata:fs-hub` = full-speed camera behind a hub, `nonmjpeg`, `yuy2only`, `isoc:notfound`/`isoc:zlen`/`isoc:zlen-hub`/`isoc:skip`/`isoc:ps=N`/`isoc:idle`/`isoc:ok`, `install`, `ok` — CAM-81/82); `h264EncFails`/`h264EncErr` = lifetime failed frames + last `esp_h264_enc_process()` code (CAM-77); `h264Nals` = lifetime NAL blobs encoded (CAM-108/P4 — with `h264EncFails` it separates "encoder never reached" (both 0) from "called and failing"); `h264Diag` = last H.264 outcome — `ok`, `sw` (software encoder in use), a step tag (`res`/`alloc_in`/`alloc_out`/`open`) or `hw_new:<err>/sw:<err>` (`ESP_H264_ERR_ARG`=-2, `MEM`=-3, `UNSUPPORTED`=-5) — tells an H.264 start failure apart without a serial console. |
| `GET` / `POST` | `/api/camera/config` | `handleCameraConfigGet/Post` | Full struct incl. `aec2`, `timelapse_secs`, `auto_mode`, `lampAvail`, `motionEmailAvail`, nested `motion{}`; P4 GET also includes `p4_res_w/h` and effective `p4_resolution` for selector hydration. **P7:** `fps` is the stored preference (0 = auto) plus `fpsAuto` and `fpsEffective` (the resolved rate), so a reload hydrates the `Auto (N)` label. **P1:** `xclk` (10 default / 16 / 20; anything else clamps to 10 — `cameraXclkClampMhz`), `xclkAvail` (false on P4), `xclkActive` (S3 get only). A POST of `xclk` persists and answers `success:true`, but the driver only re-clocks on the **next camera start** — `cameraApplyConfig()` logs `XCLK change takes effect on the next camera start` while saved ≠ active. **Fase 1:** `rec_codec` (0 MJPEG default, 1 H.264; forced 0 off-P4), `h264_bitrate` (1000–8000 kbps, clamped), `h264Avail`. **Fase 2:** `h264_container` (0 raw default, 1 AVI; forced 0 off-P4). **Fase 5:** `vision_mode` (0 Off default, 1 Count, 2 Defect; forced Off off-P4), `vision_thresh` (0–100), `vision_burst_n` (0–50), `vision_burst_label` (≤16, sanitised on use). POST body may be **form-encoded (`key=value&…`) or JSON** (flat keys + nested `motion{}`); numeric fields are clamped server-side; P4 MIPI `resolution=WxH` must match a known OV5647 mode. A live sensor-mode switch failure returns `success:false` and rolls back saved config; malformed JSON returns `success:false "Invalid JSON body"`. |
| `POST` | `/api/camera/start` / `stop` | `handleCameraStartPost/StopPost` | `cameraBeginAsync(0)` / `cameraStop()` (now also `esp_camera_deinit()` — full HW stop of DMA/ISR/sensor clocks) + `cameraStreamResetClients()` (a leaked `onDisconnect` never holds slots across stop/start cycles) |
| `POST` | `/api/camera/photo` | `handleCameraPhotoPost` | **Cache-first** when streaming; **waits ≤400 ms** only if a sampling window is open (never on S3 since P8); SD lock **2 s fail-fast** (was 8 s); returns `{"success":true,"filename":...}` |
| `GET` | `/api/camera/recording` | `handleCameraRecordingStatusGet` | `active/elapsed/frames/path` (page uses `/status` instead) |
| `POST` | `/api/camera/recording/start` / `stop` | `handleCameraRecordingStart/StopPost` | AVI open / header-rewrite + close; start clamps fps via `cameraClampFps()` so header duration matches sensor output; finish renames to `..._<DUR>s_<TAG>.avi` (`M` manual, `MOT` motion, `DASH` dashcam, `TL` timelapse). **Fase 1 (P4 MIPI):** `rec_codec=1` opens `.264` instead (encoder `esp_h264_enc_hw_new` with `O_UYY_E_VYY`, GOP=fps, RC at `h264_bitrate`; NALs verbatim, no header); non-MIPI source or a refused encoder answers `success:false` (`H.264 needs the P4 MIPI source` / `Record start failed (H.264 encoder)`). **Input format is silicon-dependent** (`ESP_H264_HW_IS_SUPPORTED_PIC_TYPE()`): the CSI pipeline yields UYVY, which the HW block accepts only on P4 rev < v3.0 — rev >= v3.0 takes `O_UYY_E_VYY` alone and rejects UYVY with `ESP_H264_ERR_ARG`; the software fallback takes YUYV/I420. `cameraH264PackUyvy()` (pure, native-tested) repacks the frame into whichever layout the opened encoder asked for, and `h264Diag` reports `sw` when the software encoder is in use. **Fase 4:** H.264 start uses the 1–30 POST-clamped `cfg.fps` (own ceiling, GOP=fps = up to 1 IDR/s at 30), not the MJPEG stable budget. Start failures report the **granular cause** (CAM-3): `Record start failed (SD unavailable)`, `(mkdir /CAM)`, `(mkdir folder)`, `(open file)` or `(header)` — returned by `cameraRecordStartEx()`/`cameraRecordStartCauseMessage()`; `mkdir` only counts as a failure when the folder still does not exist after the call (some FS layers report a false `mkdir` for a folder that was created). |
| `POST` | `/api/camera/motion/reset` | `handleCameraMotionResetPost` | Zeroes the persistent event counter |
| `POST` | `/api/camera/vision/burst` | `handleCameraVisionBurstPost` | **Fase 5 (P4-only):** arms a dataset burst (form `n=N&label=TAG` or JSON `{n,label}`); needs camera ready; vision task captures at ~1/s into `/CAM/VISION/<label>/`. Refusals: `Camera not ready`, `Need n=1..50 and label`, `Burst busy or invalid`, `Vision needs the P4` |
| `POST` | `/api/camera/vision/reset` | `handleCameraVisionResetPost` | **Fase 5:** zeroes RAM OK/NOK counters |
| `GET` | `/cam/motion/diff` | `handleCameraMotionDiffGet` | 40×30 visualisation JPEG (red = changed); calibration aid; same binary pattern as snapshot; also on Ethernet |

All `/api/camera/*` registered via `registerApiRoute()` (WiFi + Ethernet).
Responses < 4 KB (binary snapshot excepted).

---

## 8. Persistence

`/config/camera.json` via `camera_config.cpp` — **atomic write** (`.tmp` →
validate `bytes > 0` → `remove` + `rename`). Defaults: QVGA, quality 20,
**fps 12**, AWB/AEC/AGC/LENC on, `aec_value` 204, `agc_gain` 5, dashcam off,
timelapse off, `auto_mode` 0 (off), motion 20/3/10/5 + `action` 0 (record video),
**`fps` 0 = auto** (P7 — the old default 12 made a VGA board look half as fast as
the reference build; `cameraEffectiveFps()` resolves the table + the board clamp
and every consumer uses that number),
**`xclk_mhz` 10** (P1: closed set 10/16/20 — loaded through
`cameraXclkClampMhz()`, so a stale or hand-edited file can never clock the
sensor at an odd rate).
Saved on every `cameraApplyConfig()`
(incl. fallback-clamped framesize/fps).
**Fase 1:** `rec_codec` 0 (MJPEG default), `h264_bitrate` 4000 kbps.
**Fase 2:** `h264_container` 0 (raw `.264` default).
**Fase 5:** `vision_mode` 0 (Off), `vision_thresh` 50, `vision_burst_n` 0, `vision_burst_label` "".

---

## 9. Runtime engine

- **Pre-NTP staging (recording):** while the RTC has not synced
  (`time(nullptr) < SD_CLOCK_SYNC_EPOCH`, i.e. booted before 2020-09-13), AVI/DASH/TL/motion
  files are written to `/CAM/PENDING/` with a `NOSYNC_<uptimeSec>` base name — never a
  fabricated date folder. Once the clock is ready the active file is migrated on finish
  to `/CAM/YYYY-MM-DD/YYYY-MM-DD_HHMMSS_<name>`, and `cameraRecordTick()` runs a
  **one-shot** sweep that moves any staged leftovers (reboots) into the dated
  folder and removes the now-empty `/CAM/PENDING`. Decision helpers live in
  `src/camera_record_naming.h` (pure, native-tested).
- **H.264 `.264` recording (Fase 1, Tarefa 5, CAM_P4 / P4 MIPI only):**
  `cameraP4CaptureWithRaw()` taps each dequeued UYVY frame once (raw emitted
  before the JPEG encode; null tap = old behaviour, zero cost) into a reused
  PSRAM staging buffer sized from the live geometry; `p4H264EncodeUyvy()`
  (esp_h264 HW, UYVY pic_type, GOP=fps, RC at `h264_bitrate`, 16-px row-pad —
  only 1080p needs it) returns the Annex B blob, appended verbatim by
  `cameraRecordFrameH264()` (first blob scanned for SPS/PPS+IDR, warn-only).
  MJPEG default everywhere; dashcam/timelapse/motion stay AVI. NAL/Annex B
  decisions live in `src/camera_p4_h264.h` (pure, native-tested:
  `test_camera_p4_h264`). esp_h264 is Apache-2.0, linked from the 3.3.12 P4
  core (SBOM + notices row, no vendored code); cores without it compile the
  wrapper to a stub and recording start refuses with a clear message. S3
  compiles nothing (all entry points stubbed) and the Rec Codec block is
  hidden without `h264Avail`.
- **H.264-in-AVI (Fase 2, Tarefa 5, CAM_P4 / P4 MIPI only):** `h264_container=1`
  records `<ts>_<RES>_<FPS>.avi` with `H264` fccHandler/biCompression and the
  SPS/PPS sets (stashed from the first IDR by `cameraH264ExtractSpsPps()`,
  all-or-nothing into a 256-byte reservation) in strf. Placeholder (start)
  and final (finish) headers share the fixed 480-byte layout, so `00dc`
  offsets never move; frames reuse the shared `00dc` chunk path (queue slots
  when available, sync buffered fallback). Finish rewrites the header with
  real counts + stashed sets, then the same duration/tag rename + pre-NTP
  migration as MJPEG. Muxer is first-party MIT (no new dependency, no SBOM
  change). `/cam/playback` walks `00dc` chunks as MJPEG only — H.264 AVIs are
  listed but play as garbage there (known limit); raw `.264` stays the
  default fallback.
- **Vision foundation (Fase 5, Tarefa 5, CAM_P4 / P4 MIPI only):** own task
  (`p4vision`, prio 2, 1 Hz) that never blocks capture/record — dataset
  burst (N JPEGs + sanitised label → `/CAM/VISION/<label>/`, ~1/s, needs
  camera ready), throttled model scan (`/CAM/VISION/model.espdl`, FTP upload
  path, presence + size to the Vision tab), and the inference hook probe:
  when a mode is armed AND a model exists AND the pump is idle, one UYVY
  frame is HW-resized full-res → 320x320 via PPA SRM (cover-fit crop math in
  `camera_p4_vision.h`, `PPA_SRM_COLOR_MODE_YUV422_UYVY` both ends, blocking
  trans); the infer-fps pill reports the preprocess rate (0 = hook idle).
  No model run yet — PicoDet/YOLO + real training stay off-device (next
  task). OK/NOK counters + last path are RAM (persistence follows models).
  PPA is an IDF driver (covered by the ESP-IDF SBOM row); ESP-DL links from
  the core (SBOM row added, Apache-2.0, hook-only).
- **Init:** `cameraBeginAsync()` (core 0, 6 KB task) with resolution fallback
  chain (requested → SXGA → XGA → SVGA → VGA → QVGA); **sensor is probed at
  init and the upper framesize bound is chosen from the detected model**:
  `cameraDetectedMaxFrameSize()` returns UXGA before init (matching the old
  hard cap), then PID-based afterwards — OV3660 (3MP, detected on .17) → QXGA
  2048×1536 (19), OV5640 (5MP) → 2592×1944 (24), OV2640/GC2145 → UXGA (15),
  NT99141/SC101IOT → HD (13), unknown → VGA; `cameraGetDetectedModel()` now
  reads the **full 16-bit PID** (`sensor_id_t.PID` is `uint16_t`; the old code
  truncated it to `uint8_t` and compared against high-byte constants
  `0x26/0x36/0x56`, producing `Unknown (0x60)` for the OV3660 whose low byte is
  0x60); **XCLK 10 MHz by default, now selectable** (16/20 MHz via
  `xclk_mhz`, P1: the default is unchanged because 20 MHz was correlated with a
  silent dual-core freeze while Wi-Fi STA runs — the value is opt-in and only
  takes effect on the next camera start; policy in `camera_resolution.h`,
  `cameraXclkClampMhz`/`cameraXclkHz`, native-tested);
  FB in PSRAM: **4 buffers at ≤ SVGA, 3 at XGA+ only while PSRAM still has
  > 5 MB free (else 2), 1 without PSRAM** (P2 — `cameraFbCount()` in
  `camera_resolution.h`, pure and native-tested; one buffer makes `fb_get()`
  *be* the capture, which is the starvation the extra buffers remove);
  `CAMERA_GRAB_LATEST`; **quality is exactly what the slider says** (P11/CAM-107:
  the old code silently raised anything below 18 to 18 at XGA+, so the control
  lied above ~1 MP). Measured on the .9 (one run per cell, low light — bytes are
  the comparable part, fps shown for scale):

  | Mode | q12 fps | q12 B/frame | q20 fps | q20 B/frame |
  |---|---|---|---|---|
  | QVGA 320×240 | 9.60 | 4 681 | 9.96 | 3 629 |
  | VGA 640×480 | 6.48 | 15 069 | 5.99 | 11 741 |
  | SVGA 800×600 | 3.20 | 21 463 | 4.55 | 19 342 |
  | XGA 1024×768 | 2.37 | 29 256 | 2.65 | 28 487 |
  | UXGA 1600×1200 | 0.96 | 72 875 | 0.96 | 72 479 |

  q12 vs q20 is +28 % bytes at VGA and identical at XGA/UXGA — exactly where the
  floor forced q18. `Sensor` = q12 (fps first), default = 20, `Eco` = q24.

  fps **0 = auto** (P7: `cameraAutoFpsForPixels()` in
  `camera_resolution.h` — QVGA 25, VGA 20, SVGA 15, XGA 10, UXGA+ 8 — resolved by
  `cameraFpsForMode()` and still clamped by `recommendedMaxFps`: ≥XGA 10, SVGA 15,
  VGA 20, else 25; `cameraEffectiveFps()` is the number every consumer uses, and
  `s_config.fps` keeps the stored 0 so a mode change re-resolves; XCLK 10 MHz
  roughly halves the delivered frame rate vs
  20 MHz, so high-fps configs reach only ~half the clamp except in raw-burst
  modes — `xclkActive` in status proves which clock is live).
  `clampFrameSize()` (framesize bounds): below 96×96 → VGA (safe floor); **above
  the detected sensor max → clamped DOWN to that max** (e.g. a 5MP request on an
  OV3660 yields QXGA 19, not a jarring 640×480 drop). Init is **serialised by a
  spinlock** (`s_camMux`): a boot auto-start racing a page Start (loop task vs
  HTTP task, different cores) creates exactly one CamInit task — two concurrent
  `esp_camera_init()` smash the driver queues (`cam_task` LoadProhibited in
  `xQueueGenericSend`, decoded via addr2line). The fallback chain settles
  200 ms between deinit and re-init. `cameraStop()` waits bounded (≤5 s) for an
  in-flight init, clears `s_ready` first, gives in-flight captures 400 ms grace,
  and deinits only if the camera was live.
- **Capture task (`cameraPumpTask`, core 1, prio 6 — P3):** the pre-capture
  pump no longer runs inside `loop()`. A dedicated task
  (`xTaskCreatePinnedToCore`, 8 KB, `vTaskDelayUntil`) captures at the live
  configured fps, re-reading `camPumpPeriodMs(fps)` every pass so an fps change
  applies on the next frame with no re-init. Priority 6 keeps the sensor above
  `loop()` (prio 1) and above the HTTP work, and core 1 leaves core 0 to
  AsyncTCP/Wi-Fi, so SD writes, flash RPC, storage switching or any other pack
  work can no longer stretch the frame interval. Guard: a pass that overran its
  period yields one tick (`vTaskDelay(1)`) instead of falling into a prio-6 spin
  that would starve `loop()`/IDLE (TG1WDT); if task creation ever fails the
  pump falls back to `loop()` unchanged (`s_pumpTask == nullptr`). The task is
  created once per boot and never deleted — `cameraStop()` flips `s_ready` and
  it parks at a 200 ms tick, so no capture can race a driver deinit.
  When streaming it pre-captures and **hands the driver's own buffer to the
  readers — no ring copy** (CAM-99, P4). The `camera_fb_t` is retained in a small
  `{frame, refs}` table (`CamFbRefTable`, `camera_stream_slots.h`): the pump
  keeps one reference as "latest" (photo cache + one-shot readers), **one
  mailbox per viewer** holds a frame while it is empty (**publish only when
  empty**, so a slow viewer drops frames instead of pinning the pump — and its
  own mailbox cannot starve the other viewer, CAM-102), and a reader pins the frame
  while it copies/sends it; the **last release calls `esp_camera_fb_return()`**
  and the buffer goes back to the driver. The table is guarded by a spinlock and
  the driver call always happens outside it, so a release can never be lost to a
  lock timeout (a lost release would starve the camera permanently). The "latest"
  reference is only kept when `fb_count ≥ viewers + 2` (`camFbKeepLatest`:
  viewers + latest + the buffer the DMA engine is filling). At ≤SVGA the 4
  buffers cover 2 viewers; at XGA+ (3) the photo cache gives, so a snapshot while
  streaming can answer 503 there — the honest trade, not a silent stall.
  **The active AVI recorder is still fed from the same frame** (single frame
  source — no second `fb_get`; queue-full drops newest). The P4 backend keeps
  the old model (staged buffer copied into the 3-slot ring, `camStreamPickWriteSlot`
  / `camStreamPickNewest`): its single-occupancy capture slot cannot be retained
  per viewer without a ps_malloc per frame, which is the churn CAM-52 removed.
  Zero-copy on S3: one driver buffer, shared read-only, zero per-viewer copies;
  a session no longer costs the 3 × w*h/5 PSRAM the ring needed (P2 spends that
  budget on framebuffers instead).
  Cadence diagnostics (P3): every captured frame feeds a 32-sample interval
  window (`CamPumpJitter`, `camera_stream_policy.h`) — `/api/camera/status`
  reports `capIntervalMs` (mean), `capJitterMs` (population stddev) and
  `capIntervalN`. The sample is taken at capture time, so it isolates the
  sensor side from network jitter; a stall > 10 s re-anchors instead of
  polluting the window.
- **Loop (`cameraLoop`, core 1):** now only the non-critical ticks, and only
  when the pump has nothing to do for a viewer/H.264 session. Motion sampling
  stays paused while streaming (sensor pixformat switch would tear the JPEG
  pipeline) and keeps its own tick in an H.264-only session. When idle:
  120 ms-throttled `cameraRecordTick` (dashcam/timelapse) + adaptive
  `cameraMotionTick`.
- **Recording pump (P2, P4):** a manual/motion MJPEG session with **no viewer**
  now rides the same staging pump (`cameraPumpNeeded(streaming, h264, rec)` in
  `camera_stream_policy.h`), instead of a second capture inside
  `cameraRecordTick`. Measured at 800x640 on the .18: **5.75 fps → target ~12**
  (the stream figure) — one dequeue, one JPEG encode, one persistent PSRAM
  staging buffer. Dashcam/timelapse keep their own cadence
  (`cameraRecordSelfPaced()` excludes them from the pump, so no double feed),
  and the tick's idle pump stays as a fallback gated by
  `cameraLoopPumpFeedMs()` (stale >400 ms). The hand-off is now a pure helper,
  `cameraRecordIdlePumpDue()` in `camera_stream_policy.h`: no second capture while
  a viewer, motion sampling, dashcam/timelapse or a fresh staging heartbeat owns
  the frame; `tests/native/test_camera_record_pump.cpp` pins both sides of it.
- **Auto-mode (Task 3):** `auto_mode` (0–4) is a persisted preference. When set
  to a non-zero mode, a one-shot boot hook (`cameraMaybeAutoStart()`, called from
  `loop()`) schedules `cameraBeginAsync()` after a ~3 s settle + 1.5 s task delay,
  so the chosen mode auto-starts at boot. `cameraArmAutoMode()` (called at the end
  of a successful `cameraBegin()` and on config change) fills in an unset default
  only: video → sets `dashcam_mins=5` if 0, motion → enables `motion.enabled`,
  timelapse → sets `timelapse_secs=10` if 0, photo → no continuous engine (camera
  simply initialised ready for snapshots). The MJPEG stream is **never**
  auto-started (stays viewer-driven); the continuous engine for video/motion/
  timelapse runs from `cameraLoop()` once the camera is live. The historical
  CAM-7 policy (the web *page* never auto-starts on load) is preserved — boot
  auto-start is strictly the opt-in `auto_mode` path. Precedence rule (CAM-50):
  an explicit engine-off in a config POST (`motion_enabled=0` / `dashcam_mins=0`
  / `timelapse_secs=0`) demotes the matching `auto_mode` (3/2/4) back to 0 in
  the same apply — otherwise `cameraArmAutoMode()` would resurrect the engine
  on every save and the checkbox could never stick. An explicitly (re)selected
  non-zero `auto_mode` in the same request wins.
- **Timelapse (Task 4):** driven by `cameraRecordTick()` at the configured
  `timelapse_secs` interval; `cameraTimelapseActive()` / `cameraTimelapseNextInSecs()`
  / `cameraTimelapseLastPath()` expose live state to the UI (`tlInfo` countdown
  + last path in `/api/camera/status`).
- **Motion:** 40×30 grayscale thumbnails (PSRAM ping-pong + PSRAM scratch),
  per-pixel diff vs
  sensitivity, ≥2 % changed pixels, confirm/stop run state machine.
  **Action dispatch (Task 5):** `motion_action` (0–2, or 0–1 without SMTP) fires once per event
  (rising edge, `s_actionFired` guard) — `record_video` (AVI auto-record +
  post-record seconds, the historical behaviour), `snap_photo` (single JPEG to
  `/CAM/MOTION/` via `cameraMotionSnapSave`), `email_alert` (text-only alert via
  `startInactivityAlertAsync`, single-flight + priority-gated, no attachment;
  compiled out with `ENABLE_SMTP==0`). Without SMTP a legacy stored `2` is folded
  to Snap photo (POST clamp + `cameraMotionBegin/SetConfig` sanitize), and the page
  removes the Email option (`motionEmailAvail` flag).
  **Source (P8/CAM-104):** the S3 sampler **decodes the JPEG that is already in
  memory** — the published stream frame when a viewer is attached, one direct
  capture when idle — at the smallest decoder scale that still covers the thumb
  (`jpg2rgb565` with `JPEG_IMAGE_SCALE_1_8`: 800×600 → 100×75) and box-filters it
  (`cameraDownsampleRgb565`, `camera_motion_jpeg.h`, native-tested). No sensor
  reconfiguration, no discarded frame, and **motion runs with a viewer attached**;
  the old path switched the sensor to 96×96 GRAYSCALE for every sample, which cost
  two frames and forced the detector to be paused while streaming. The guard
  window (`cameraMotionSamplingActive()`) therefore stays closed on S3; the P4
  backend keeps its UYVY thumb path. **Ownership rule:** the post-motion timeout
  only finalises sessions motion itself started; manual/dashcam recordings are
  immune. Cadence: idle 1-in-5 (~600 ms), active every other tick (~240 ms) at the
  120 ms loop throttle → ~1.8 s to trigger with confirm=3, and while streaming the
  tick keeps its own cadence (the loop no longer returns early on a viewer).
  Diff visualisation served at `/cam/motion/diff` (previously dead code:
  `cameraMotionBuildDiffJpeg` had no callers).
- **Recording:** background `CamRecWr` task (core 0) + 16 KB staging buffer,
  adaptive flush policy under SD backpressure, drop-newest on full queue.
- **PSRAM (Task 2):** frame buffers (`CAMERA_FB_IN_PSRAM`), the 512 KB stream
  cache, motion thumbnails + scratch, AVI staging buffer + packet slots, and
  motion diff RGB all live in PSRAM (`ps_malloc`). The last DRAM static (the
  `thumb[]` scratch in `cameraMotionTick`) was moved to PSRAM, keeping the
  internal heap free (~150 KB+ after init).
- **`cameraFrameSizeToDims`:** the framesize→pixels table was corrected to the
  real `framesize_t` enum (0–24); it previously used a shifted enum (e.g. `10`
  mapped to 1024×768 instead of VGA 640×480), silently corrupting AVI headers
  and resolution labels. Now single-sourced in `camera_sensor_map.h`.
- **Ethernet note:** `ethernetHandleCameraStreamGet` is a blocking loop in the
  sequential bootstrap server (other Ethernet clients queue) — acceptable for
  camera boards; Cam-M pack disables Ethernet.

---

## 10. i18n keys

`camTitle/camWaiting/camStart/camInit/camOff/camHeap/camStartFail`,
`camTipHome/camTipStart/camTipStop/camTipCapture/camTipRecord/camTipTogglePanel(unused, kept)/camTipTabCam/camTipTabPic/camTipTabRec/camTipTabMot`,
`camTipPresetHd/camTipPresetVga/camTipPresetFast/camTipPresetNight/camTipPresetEco`,
`camTipResolution/camTipQuality/camTipFps/camTipGainCeil/camTipFx/camTipWb/camTipBright/camTipContrast/camTipSaturation/camTipAeLevel/camTipAgcGain/camTipAecValue`,
`camTipMirror/camTipFlip/camTipAwb/camTipAec/camTipAec2/camTipAgc/camTipLenc`,
`camTipRecStart/camTipRecStop/camTipDashcam/camTipDashRot/camTipTimelapse/camTipTlStop`,
`camTipMotion/camTipMotSens/camTipMotConfirm/camTipMotStop/camTipMotPost/camTipMotDiff`,
`camTipMotAction/camTipAutoMode`.
**Fase 1:** `camCodec/camTipCodec/camBitrate/camTipBitrate/camTipEst`.
**Fase 2:** `camContainer/camTipContainer`.
**Fase 3:** `camPic5mpNote`.
**Fase 5:** `camTipTabVis/camPanelVis/camVisMode/camTipVisMode/camVisThresh/camTipVisThresh/camTipVisModel/camTipVisOk/camTipVisNok/camTipVisLast/camTipVisFps/camVisBurst/camVisN/camTipVisN/camVisLabel/camTipVisLabel/camTipVisBurst/camVisGo/camTipVisReset/camVisResetC/camTipVisBurstInfo`.
EN + PT kept in sync (`lang_en_ui.h` / `lang_pt_ui.h`).

---

## 11. Review findings table

| ID | Finding | Status |
|---|---|---|
| CAM-1 | MJPEG phase-0 blocked AsyncTCP up to 1 s/frame → whole web UI froze. Non-blocking take + `TRY_AGAIN`. | fixed |
| CAM-2 | Unlimited parallel streams exhausted Async clients/heap. Single-viewer 503 + stop-on-zero-clients. | fixed |
| CAM-3 | Photo/snapshot/record each did own `fb_get` vs loop pre-capture (`fb_count=1`). Cache-first + record-fed-from-cache. | fixed |
| CAM-4 | Snapshot auto-started stream and leaked `s_streamActive` with no viewers. Removed auto-start. | fixed |
| CAM-5 | Photo SD lock 8 s stalled HTTP task. Fail-fast 2 s + `SD busy`. | fixed |
| CAM-6 | `cfg()` read `$('chkAec2')` but element missing → TypeError, no config ever saved. Checkbox added + null-guard + `loadCfg` hydration. | fixed |
| CAM-7 | Page auto-started camera on load. Explicit Start only; poll 3 s → 5 s; `pagehide` detaches stream. | fixed |
| CAM-8 | `timelapse_secs` + `aec2` persisted but had no UI; no recording Stop; photo filename discarded; SD free ignored. All surfaced. | fixed |
| CAM-9 | Defaults fps 20 aggressive for first connect. Default 12 (caps per resolution kept). | fixed |
| CAM-10 | Motion score only updated while recording (early `return` in `upd`). Always updated. | fixed |
| CAM-11 | Motion ROI (`roi_x/y/w/h`) persists + API but has no UI. Open — numeric ROI inputs still missing. | open |
| CAM-12 | Ethernet `/cam/stream` remains a blocking loop (sequential bootstrap server). By design; Cam-M disables Ethernet. | wontfix |
| CAM-13 | Motion grayscale window raced photo/snapshot/record captures → 96×96 gray frame persisted as JPEG. **Fixed:** sampling guard (wait ≤400 ms / skip) in all three paths. | fixed |
| CAM-14 | Motion post-timeout finalised ANY active recording incl. manual/dashcam. **Fixed:** ownership flag, only own sessions. | fixed |
| CAM-15 | Idle sample ~1.2 s + confirm 3 → ~3.6 s to trigger motion. **Fixed:** idle skip 9→4 (~600 ms, ~1.8 s trigger). | fixed |
| CAM-16 | Direct-API POSTs unclamped (`quality=200` → uint8 wrap). **Fixed:** clamp table on all 22 numeric fields + framesize enum guard. | fixed |
| CAM-17 | Recording start used raw cfg fps (e.g. 30 at UXGA, sensor capped 10) → AVI duration desync. **Fixed:** `cameraClampFps()` in start path (new public helper, also used by apply). | fixed |
| CAM-18 | `cameraMotionBuildDiffJpeg` dead code; header documented `/cam/motion/diff.jpg` which did not exist. **Fixed:** wired `GET /cam/motion/diff` (WiFi + Ethernet) + Mot-tab link. | fixed |
| CAM-19 | `POST /api/camera/config` with a JSON body returned `"No changes"` (form-only parser) — blocked API-based config (tests, camera-tab JSON clients). **Fixed:** JSON body support (flat keys + nested `motion{}`; booleans/numbers normalised to the shared clamp rule). | fixed |
| CAM-20 | Enum audit vs framework `framesize_t` (6=QVGA … 24=5MP): firmware already on the new numbers via `camera_sensor_map.h`; native stream-test constants still used the legacy 5/8/9/10. **Fixed:** test constants + default-sync (api test default 6). | fixed |
| CAM-21 | `streamFps` reads 0 while frames flow (rolling 1 s window) — no way to tell "no data" from "window not elapsed". **Fixed:** monotonic `streamFrames` per session in `/api/camera/status` + LIVE badge `12 FPS · 345 fr` + curl check (must increase). | fixed |
| CAM-22 | Dark theme + stretched Start/Stop + clipped tab/preset labels ("C/PI/RI/M", "NIG"). **Fixed:** blue theme, 32px topbar with fixed-size buttons, 2×2 full-label tabs, unclipped presets, slim rows. | fixed |
| CAM-20 | S3 silent freeze (~1 s after `[CAM] Camera init OK`, no panic, power-cycle-only recovery): continuous LCD_CAM/GDMA JPEG capture into PSRAM under Wi-Fi STA. RCA: ESP32-S3 dual-core + camera-DMA silicon/driver issue (community: works unicore; espressif mitigation is `LCD_CAM_ISR_IRAM_SAFE`, n in the prebuilt framework camera lib — not settable from this repo). **Mitigations:** XCLK 20→10 MHz (halved burst rate) + `cameraStop()` now calls `esp_camera_deinit()` (parks the capture engine between sessions). Definitive fix candidates pending HW validation: framework camera rebuild with `LCD_CAM_ISR_IRAM_SAFE=y`, or a unicore build. | open |
| CAM-21 | **Resolution capped at 1280×720** (HD) — the "5MP" module on .17 never delivered beyond 720p. RCA: three stacked caps — (a) API `framesize` guard `fs<=13`; (b) `clampFrameSize()` hard cap UXGA; (c) page `selFr` only offered value≤13 and those values were **shifted −1 vs the framework enum** (e.g. `1280×720` option had value `11`, framework `HD=13`), so every UI selection picked a *lower* resolution than its label; presets `hd.fr=11/vga.fr=8/fast.fr=5/night.fr=5` sent the same wrong enums. **Fixed:** API accepts 0–24; clamp bound now `cameraDetectedMaxFrameSize()` (sensor-based, UXGA pre-init); `selFr` values aligned to the framework enum + added 1920×1080(16)/2048×1536(19)/2592×1944(24); presets `hd.fr=13/vga.fr=10/fast.fr=6/night.fr=6`. | fixed |
| CAM-22 | `cameraGetDetectedModel()` returned `Unknown (0x60)` for the .17 sensor. RCA: `sensor_id_t.PID` is `uint16_t` but the code read it as `uint8_t` then compared to high-byte constants (`0x26/0x36/0x56`) — the truncated low byte never matches. Live symptom `0x60` ⇒ real PID low-byte `0x60` ⇒ **OV3660 (3MP)**, matching a camera that initialises: OV5640 would truncate to `0x40`. **Fixed:** full 16-bit PID + framework PID table in `camera_sensor_map.h`; init now logs `PID=0x….#### model=… maxFs=…`. | fixed |
| CAM-23 | `cameraFrameSizeToDims()` and `frameSizeLabel()` used a **shifted enum** (e.g. `case 10 → 1024×768`, but `FRAMESIZE_VGA = 10 = 640×480`; `case 13 → 1600×1200`, but `13 = HD = 1280×720`), corrupting AVI frame dimensions and resolution labels. **Fixed:** table rewritten to the real 0–24 enum, single-sourced in `camera_sensor_map.h` (`cameraSensorFrameSizeDims`), `frameSizeLabel` aligned (incl. FHD/QXGA/5MP). | fixed |
| CAM-24 | No auto-start / timelapse / motion-action control: camera always booted inert, timelapse had no live countdown, motion could only auto-record AVI. **Fixed (Tasks 3–5):** `auto_mode` (0–4) armed at init/config-change; timelapse countdown (`timelapseActive/NextInSecs/Last`) surfaced in `/api/camera/status` + `tlInfo`; `motion_action` (record_video/snap_photo/email_alert) with once-per-event dispatch. | fixed |
| CAM-25 | Motion scratch thumbnail (`static uint8_t thumb[1200]`) sat in DRAM. **Fixed (Task 2):** moved to a PSRAM `s_thumbScratch` buffer allocated in `cameraMotionBegin()`. | fixed |
| CAM-26 | `auto_mode` only *armed* the continuous engine but never auto-initialised the camera — Nuno's "ligar automaticamente no boot" (Task 3) was not actually delivered. **Fixed:** `cameraMaybeAutoStart()` boot hook (loop) schedules `cameraBeginAsync()` when `auto_mode != 0` after a boot-settle delay; `cameraArmAutoMode()` (unchanged) still fills the unset default so the chosen mode runs once live. Plus Timelapse Stop button + last-path in `tlInfo` (Task 4 UI). | fixed |
| CAM-27 | Configuring while the camera is OFF returned `"Config apply failed"` (spurious) and the handler re-saved the raw `cfg` over the already-clamped persisted values. **Fixed:** `cameraApplyConfig()` returns true when persisted-but-not-ready (sensor apply runs on next init); handler no longer double-saves. | fixed |
| CAM-28 | Picking a resolution above the detected sensor max silently fell back to **VGA** (`clampFrameSize()` collapsed out-of-range to `FRAMESIZE_VGA`): selecting 5MP on the OV3660 gave 640×480 with no hint. **Fixed (Muse audit):** `clampFrameSize()` now clamps DOWN to the sensor max (5MP→QXGA on OV3660); `/api/camera/status` exposes `maxFrameSize`; page `applyMaxFrameSize()` disables `selFr` options above it and auto-clamps the current selection once per detected sensor. | fixed |
| CAM-29 | Top-bar REC button (`bRecS`) showed a stale `● mm:ss` timer forever after recording ended (`upd()` early-returned before restoring it). **Fixed (Muse audit):** when `recording` is false the button label is restored to `●` if a timer had been shown. | fixed |
| CAM-30 | `CRASH_PANIC Task=cam_task Cause=28(LoadProhibited) Addr=0x2a` at ~5 s uptime. Decoded (addr2line on `firmware.elf`): `cam_task` → `xQueueGenericSend` on a dead queue. RCA: **double `esp_camera_init()`** — boot auto-start (loop task) racing page Start (HTTP task, other core) passed the volatile check-then-set and created two CamInit tasks. **Fixed:** `s_camMux` spinlock makes check+set atomic; 200 ms settle between fallback deinit and re-init. | fixed |
| CAM-31 | Same crash signature via Stop path: `cameraStop()` called `esp_camera_deinit()` while the loop task was inside `fb_get` (single `s_ready` check, no drain). **Fixed:** Stop waits bounded (≤5 s) for in-flight init, clears `s_ready` first, 400 ms capture grace, deinits only if live. Guard protocol covered by `test_camera_initguard`. | fixed |
| CAM-32 | Layout restyle: MJPEG2SD-inspired icon rail + titled panels + bottom status bar, our blue palette, original code only (AGPL no-copy). Rail captions short by design; full section names in sticky `.phead`; footer (`ftModel/ftSd/ftRec/ftMot`) always visible; mobile rail becomes horizontal. i18n `camPanelCam/Pic/Rec/Mot` EN+PT. | fixed |
| CAM-33 | Motion event counter + cooldown + best-frame + lamp-auto + ROI UI (OpenCV-inspired product-counter lote A). Counter persisted throttled; `motionEvents` in status; `POST /api/camera/motion/reset`; best JPEG saved on falling edge for SNAP/EMAIL; lamp full during event then restore; ROI sliders 0–39/0–29. | fixed |
| CAM-34 | Timelapse wrote loose JPEGs to `/CAM/TIMELAPSE/` (legacy `cameraTimelapseSave`, since removed — no callers). Now appends 1 frame/interval to a 10 fps `_T` AVI (day-rotated on `/CAM/YYYY-MM-DD/`, yields to manual/motion/dashcam, dashcam wins on conflict). | fixed |
| CAM-35 | AVI filenames had no duration/origin. Finish now renames to `..._RES_FPS_<DUR>s_<TAG>.avi` (`M`/`MOT`/`DASH`/`TL`); playback fps parser finds the token after the RES label. | fixed |
| CAM-36 | Live stream froze after ~7 frames while the loop cache kept updating (snapshots differed). RCA: pure TRY_AGAIN spin — the chunked framework only retries on TCP activity, so one empty poll with no unacked data deadlocks the pump. **Fixed:** phase-0 waits ≤250 ms then (re)sends the current frame (ACK clock never stalls; fps dedup stays honest). Playback pacing removed for the same reason (runs at SD speed). **Validated live 12-09:** 60 s single viewer → 6.75 MB / 705 frames / ~12.4 fps VGA, heap flat ~131 KB, clean disconnect. Earlier "drops" were test artefacts (status read after curl exit). | fixed |
| CAM-37 | Manual recordings died on the next loop tick (`Not recording` 2 s after start). RCA: the dashcam-off branch finished ANY active session. **Fixed:** `s_dashOwn` ownership (only closes leftover dash files) + generic idle pump feeding manual/motion sessions at session fps (these also recorded zero frames when idle). | fixed |
| CAM-38 | Recording stop returned the pre-rename path (no `_DURs_TAG`). **Fixed:** path read after finish. Stream viewer connect/disconnect now logged; `streamClients` exposed in status for the single-viewer audit. | fixed |
| CAM-42 | Camera dated folders/files used `YYYYMMDD` while sniffer/sensor_history/PSRAM used `YYYY-MM-DD`. **Fixed:** `camera_record_naming.h` now emits ISO `YYYY-MM-DD` everywhere (`/CAM/YYYY-MM-DD/YYYY-MM-DD_HHMMSS...` incl. the TL AVI day-rotation key). Pure header, tests updated (files are never emailed, so the change is safe). | fixed |
| CAM-43 | `cameraTimelapseSave` (single loose JPEG `/CAM/TIMELAPSE/`) had zero callers — dead code. **Removed** (def + decl + comments; `CAM_TL_FOLDER` kept for the native naming test). Also removed the unused `SDRotationManager` `/logs/data_*.txt` fan-out (no `getFilesForEmail` callers → nothing was emailed from it). | fixed |
| CAM-40 | Hardware sweep OV3660+S3 (q15/fps10): all 9 resolutions stream stall-free, bytes exactly 2× over 5→10 s, heap 130–136 KB flat. Delivered ceiling (XCLK 10 MHz): VGA ~13, HD ~8, UXGA ~6–7, QXGA ~5 fps. **Safe preset**: HD/q12/10 fps. | fixed |
| CAM-41 | **Pack Cam-P4 created** (`pack_cam_p4.h`, "Cam-P4", same pages/concept: /camera, /hub, /monitor, /files, /sdcard; Ethernet RMII + WiFi-via-C6, no USB/GRBL). Wiring: selector ID 11, user_config hint, home subtitle, build_firmware.sh + .bat menus/lists, rename map. **P4 build BLOCKED: no upstream P4 camera driver exists** — esp32-camera (all releases + master) has zero P4/CSI support and the Arduino core ships no P4 esp_camera; `esp_camera.h` is absent for esp32p4. Unblocked when upstream ships P4 CSI (or a DVP bring-up is done with hardware on desk). S3 path unaffected. | open |
| CAM-42 | **P4 backend implemented + statically audited (uncompiled, no HW here)**: `camera_p4_backend.*` drives Arduino ESP_Video (MIPI CSI + ISP JPEG, OV5647) and prebuilt `usb_host_uvc` (any MJPEG webcam) behind the shared pump — stream cache, AVI, snapshot/photo, record tick, playback, Ethernet paths all reuse generic code via a `camera_fb_t` shim; `framesize_t` fallback enum in `camera_sensor_map.h` keeps camera.json compatible (order-independent via `__has_include`). Audit fixes: P4 stream cache always MAX (pipelines negotiate size — Res select accepted-but-unverified), zero-alloc P4 loop path (reusable PSRAM staging), Source row hidden on S3 / P4 motion note in UI, explicit IDF includes, `s_video.end()` verified idempotent/reusable. v1 limits: motion sampling + diff JPEG off on P4, picture knobs beyond quality/flip persisted no-ops, no USB hot-plug, USB quality/flip no-ops. **HW checklist before first P4 build**: ESP_Video present, MIPI Kconfig on, OV5647 on CSI (or MJPEG webcam + Source=USB), then Start → snapshot → stream → AVI. | open |
| CAM-44 | **P4 build fixes from first esp32p4 compile**: `#ifndef` on enumerator names can never detect the framework enum (only macros) — S3 double-defined `framesize_t`; fixed via `CAM_FRAMESIZE_MIRROR` on (P4 OR no-ARDUINO). Latent `ftp_client.cpp` default-args redeclaration exposed by header touch + GCC14 (fixed). Lesson: never run two pack builds sharing `.pio-linux` (linker ate retrieved objects). | fixed |
| CAM-45 | Stream viewers 1→2 (shared cache, private pump state each, 3rd gets 503) + `/cam/raw` zero-chrome fullscreen page (same pump cost, no page overhead) + Raw button on the toolbar (EN+PT). | fixed |
| CAM-46 | Toolbar unified: Start/Stop/Photo/Rec/Hub/Raw all equal 84×22, centered group, full labels, 3px radius; status pill matched to 22px. Root cause of the giant buttons: shell `core.css` (`button{min-height:40px;font-size:16px}`) beat the asset — guard now neutralizes every core.css button property with scoped `!important`. | fixed |
| CAM-47 | Long-session heap churn: status/config/recording JSON built a heap `String` per call (5 s polls). Telemetry (`minHeap`/`maxAlloc` in status + footer readout) kept. A zero-heap slot (`HttpResponse::sendJsonBuf` + dispatcher `beginResponse(ptr)`) was tried and **reverted**: that overload builds `AsyncProgmemResponse`, which never copies — the slot died with the handler frame (use-after-free, intermittent garbled JSON on the wire). Lesson: only `beginResponse_P` (static PROGMEM) or heap-owned buffers with `freeFn` may bypass the copy. | fixed |
| CAM-49 | Tooltips everywhere: instant styled `:hover::after` (from native `title`) on toolbar/action/preset buttons + `camMotHint` line in Mot tab (EN+PT). | fixed |
| CAM-50 | FPS badge removed from stream area (was duplicated in top status pill); top bar gains left-aligned heap + board-temp pills (`🧠 134K`, `🌡️ 36.5°C`, `--` unknown; `boardTemp` S3-only in status, P4 omitted); status doc bumped 512→768 (PSRAM, headroom for the new field). | fixed |
| CAM-51 | Start/Stop merged into single `bToggle` button: green "▶ Start" ↔ red "■ Stop" ↔ neutral "■ Starting…" (`initInProgress`); `camTipStop` removed (EN+PT), `camTipStart` reused. | fixed |
| CAM-48 | Leaked `onDisconnect` held MJPEG slots forever (stop/start never cleared `s_mjpegClients`). **Fixed:** `cameraStreamResetClients()` on stop; live-audit script warns when `streamClients>0` at start (browser open). | fixed |
| CAM-43 | **P4 USB-UVC source (uncompiled)**: `uvc_host_uvc` ships prebuilt in the P4 framework libs, so USB webcams ride the same backend — MJPEG format negotiation, PSRAM frame slot fed by the driver-task callback, capture waits for fresh generations. `CameraConfig.source` (0=MIPI/CSI, 1=USB; persisted, clamped, UI select, status model shows `USB-UVC`/`OV5647`); pack enables `USB_HOST` (OTG becomes host — USB CDC dead, debug via UART0/web monitor); quality/flip persist-only on USB. v1 limits: no hot-plug while running (re-Start), MJPEG-only. | open |
| CAM-39 | Options lost on reboot (all defaults). RCA: schema grew to ~37 keys (~950 B) but the JSON doc stayed 896 B — save wrote truncated JSON, load failed parse. **Fixed:** doc 1536 B + `overflowed()` guard that refuses to persist a truncated doc. | fixed |
| CAM-53 | **Cam packs must not offer email.** Owner decision: no emails in Cam-M / Cam-P4 (no `/email` config page, no motion email alerts). **Fixed:** `pack_cam.h` + `pack_cam_p4.h` set `ENABLE_SMTP=0` + `ENABLE_GOOGLE_EMAIL=0` (same pattern as Radio/S3-CNC/Touch7/P4-CNC packs, so all email routes/buttons/handlers compile out incl. `/email` + home button, WiFi and Ethernet); camera motion exposes `motionEmailAvail=false` in `/api/camera/config`, the page drops the "Email alert" option and folds a legacy stored 2 to Snap photo (1); server clamps `motion_action` 0–1 and `cameraMotionBegin/SetConfig` sanitize a legacy 2. | fixed — needs `pio run -e n16r8` (Cam) + `pio run -e esp32p4cam` (Cam-P4) + board checks |
| CAM-52 | **Stream cost reduction (this change).** (a) The MJPEG pump allocated a private PSRAM buffer per viewer and `memcpy`'d every frame into it (a varying-size `ps_malloc`/`free` per frame → PSRAM fragmentation, plus an extra full-frame copy). **Fixed:** zero-copy `cameraStreamFramePin()`/`Unpin()` — viewers send straight from the shared cache; the loop defers the cache publish (not the capture) while pinned and keeps feeding the AVI recorder from the freshly captured frame. (b) Nagle added latency on the viewer socket. **Fixed:** `TCP_NODELAY` (`AsyncClient::setNoDelay(true)`). (c) No low-cost capture preset. **Fixed:** `Eco` preset (QVGA/q24/8 fps). Net per-viewer cost: one less full-frame PSRAM copy + one less alloc/free per frame. | fixed — needs `pio run -e n16r8` + live HW check (board .17) |
| CAM-54 | Sidebar rail restyle (owner request): CAM/PIC/REC/MOT tabs now divide the rail's full vertical height as separators — each button fills 1/4 (`flex:1 1 0`, `width:100%`) and carries emoji + full name rotated 90° (🎬 CAMERA / 🎨 PICTURES / 📹 RECORDING / 📈 MOTION via `writing-mode:vertical-rl` + `text-orientation:upright`, `letter-spacing:2px`). Names hardcoded English (same pattern as the old short labels — no new i18n keys). Mobile <1024px keeps the horizontal rail, text hidden (emoji-only buttons). Rail tooltip exclusion comment updated. Total rail width unchanged (52px). | fixed |
| CAM-55 | Rail separators polish (owner follow-up): emoji doubled to 26px desktop / 30px mobile, 10px gap between emoji and name, name no longer uppercased (Title case: Camera/Pictures/Recording/Motion), 10px corner radius, and a 3D "raised" look — 1px light border line + inset top/bottom/left/right bevel highlights & shadows (`.on` gets a brighter variant). Guard in the `core.css` neutraliser updated to the new radius. | fixed |
| CAM-56 | Source row always visible on Cam-P4 (owner request — hidden row was misleading: it only appeared after a successful start, so with `model: "Not detected"` there was no way to switch MIPI↔USB). **Fixed:** `/api/camera/status` now sends `p4src:true` on P4 (`camera_handler.cpp`, `#if TARGET_BOARD_P4==1`; omitted on other boards); `upd()` shows `#rwSrc` when `model` is `OV5647`/`USB-UVC` **or** `p4src` is present — S3/others unchanged (still hidden). `srcCfg()` unchanged (`source=0|1`, applied at next Start). Web tests: 4 new `srcRowDisplay` cases (P4 pre-start visible, non-P4 hidden, OV5647/USB-UVC legacy visible). | fixed |
| CAM-57 | P4 resolution UI and AVI geometry. Status lists six OV5647 candidates and live `width/height`; explicit resolution persists in `p4_res_w/h`, GET config returns `p4_resolution`, and all AVI start paths now use actual output dimensions. Stream/cache limit is 2 MiB for larger P4 JPEGs. Six-mode runtime switch via `VIDIOC_S_SENSOR_FMT`/SCCB is experimental pending build+OTA+HW validation; previous confirmed mode remains 800x800 (~5.8 fps). New 1280x720 profile is binned/cropped RAW10 at a target 30 fps, derived from the local Espressif 1280x960 profile and the OV5647 datasheet; unverified. | needs owner build + OTA + MIPI mode/photo/video HW check |
| CAM-19b | CAM-19 regressed: the unified-registry rewrite (`route_registry_api.cpp`) rebuilt `HttpRequest.body` from form params only, so **every** JSON POST silently arrived empty (`No changes`, even malformed JSON). **Fixed:** `onBody` accumulator (4 KB cap, form/multipart zero-overhead) + real `contentType` forwarding; `_tempObject` freed on all paths. Restores the documented form-or-JSON contract for all unified routes; OTA/firmware-upload unaffected (legacy route). | fixed — needs board check (JSON POST + form POST + OTA still fine) |
| CAM-58 | USB webcam (1b3f:1167) accepts MJPEG probe/commit at 1280x720 and 640x480 yet delivers zero frames in 8s, zero xfer errors (HW-tested 2026-09-24, v1.115). **Fixed in backend (uncompiled):** `p4UsbBegin` now (1) retries `stream_open` 3× (stale claim after stop/start → transient NOT_FOUND), (2) dumps the device's offered VS frames via `uvc_host_get_frame_list` to the Web Serial Monitor, (3) iterates MJPEG size candidates — requested, device's own MJPEG entries (dedup), VGA last resort — with 4 s frame-proven wait each (worst ~20 s on Start), (4) YUY2 data-path probe distinguishing dead-device vs wrong-format (pump serves MJPEG only; YUY2 needs SW JPEG encode = future), (5) prime in `cameraP4Begin` trimmed 8 s→2 s confirm (begin already proves frames). No API/route/UI change. **HW retest of that build (2026-09-25):** both candidates still silent (4 s each, no xfer error, no frame/underflow event) → confirmed the prebuilt `uvc_host` binds+starts but the isoch pipe yields nothing. Cause of the blind spot found: `DEVICE_CONNECTED` only fires on a real plug, so `dev_addr` was never captured (`frame list: no device addr seen yet`). **Round 2 (uncompiled):** address/function discovery via `usb_host_device_addr_list_fill` + UVC descriptor probe (logs bus devices, picks addr+`uvc_stream_index` 0..2 and uses them for open), frame dump now with fps, `urb_size` 4xMPS→16 KB and URBs 3→8 (the 3×4 KB default cannot saturate a HS isoch pipe at 720p30 MJPEG), per-candidate post-start `format_get` log, YUY2 probe with explicit open/start/data logs, and `uvc_host_desc_print` (full config descriptor: endpoints, alternate settings, frame descriptors) to the console on total failure. No API/route/UI change. **Rounds 3-4 (HW-tested 2026-09-25, builds 13:44/13:55/14:07/14:16/14:27/14:36/19:32/19:44/19:49/19:54/20:04/20:09/20:33, v1.115):** (a) the frame list is now read **before** the stream opens (the component only answers it while nothing has claimed the device): 24 VS frames on stream 0 — MJPEG 1920x1080/2560x1440/1280x720/800x480/640x480/320x240/640x360/800x600, YUY2 7 sizes, H264 8 sizes, all @3 fps; (b) bus scan + full configuration-descriptor dump through a temporary `usb_host` client taken **before** `uvc_host_install` (async clients need a non-null `async.client_event_callback`, else `ESP_ERR_INVALID_ARG`): webcam 1b3f:1167 is High-Speed, bcdUSB 0x200, bcdUVC **0x104** (UVC 1.4), control EP 0x83, VideoStreaming interface 1 with **8 alternate settings** — alt 0 without endpoints, alt 1..3 256/512/1024 B per microframe, alt 4..7 1536/2048/2556/3072 B per microframe (high-bandwidth isoch on 0x85), plus an audio interface; (c) MJPEG candidates are now tried smallest-first (320x240, 640x360, 640x480, 800x480, 800x600, 1920x1080) so a low-bandwidth alternate setting can be selected — still silent in all of them; (d) **raw isocronous probe** (`P4_USB_RAW_ISOC_PROBE`, off by default) bypasses the bundled UVC driver completely: it claims interface 1 on the widest alternate (alt 7, 0x85, 3072 B/us), does `GET_CUR`+`SET_CUR` of VS_PROBE/VS_COMMIT itself and reads the endpoint with its own transfers. Results: control transfers OK (26-byte UVC 1.4 probe: format 2, frame 3, interval 333077 = 30 fps, dwMaxVideoFrameSize 0, dwMaxPayloadTransferSize 0x1C200000), probe/commit accepted, **3644 isoch packets delivered, every one with 0 bytes**; a format x frame sweep (3x3) with a commit per pair also returned only zero-length packets. **Conclusion: the P4 USB host, the alternate-setting claim, the UVC probe/commit and isoch reception all work; the camera itself transmits nothing after accepting every negotiation, in any offered format/frame. Not a Node32-HUB firmware or `uvc_host` limitation — this unit (1b3f:1167) needs something else (vendor/VideoControl terminal init, or a different camera).** The diagnostics stay in: the next webcam can be qualified in one Start. No API/route/UI change. | diagnosed — camera does not transmit; USB backend ready for a different UVC camera |
| CAM-59 | `/camera` (72 KB of chunked HTML) was truncated mid-document in 4/4 device crawls: `net::ERR_INCOMPLETE_CHUNKED_ENCODING`, DOM cut between 5.5 KB and 54 KB, while `curl` always received the full 72817 B with a correct `0\r\n\r\n` terminator. RCA: `AsyncWebServerRequest::_onTimeout` calls `_client->close()` when the peer has not ACKed for the AsyncTCP ACK window, and this build sets `CONFIG_ASYNC_TCP_MAX_ACK_TIME=1000`; a browser busy parsing/rendering a big page (and the crawler's full-page screenshot) misses that 1 s window, so the connection dies mid-body. **Fixed:** new `allowSlowClientAck(req)` in `page_render_common.h` gives every 3-segment chunked HTML page the 30 s window the MJPEG stream already used (`setAckTimeout(30000)`), applied in all 11 page routes (camera, hub, radio, rambox, ipg-laser, modbus x3, config x2, networks). Validated on `.9` v1.120 `20261112_0531`: 5/5 crawl-like sequences clean (was 3/3 failing) and 3/3 device crawls **10/10 PASS, 0 warn** (was 9/10 with the warn). | fixed |
| CAM-60 | Attached cameras visible before Start: `cameraP4DetectSources()` status scan, throttled to 10 s while idle (MIPI SCCB `0x36`, USB UVC interface `0x0E/0x02` + VID/PID); `applySrcList()` renders attached models. Device v1.115 build 14:16 reports both MIPI and USB `1b3f:1167`. Presence does not imply that a UVC camera transmits frames (this USB unit does not). | fixed — needs user page verification after next OTA |
| CAM-61 | FHD Start panic (2026-09-29): `Task=CamInit`, `PC=0x400f3762`, `Cause=0x5`, `Addr=0x20`. `addr2line` resolves PC to `csi_get_input_bayer_order`; `esp_cam_sensor_set_format()` stores its format pointer in `dev->cur_format`, but P4 passed stack-local `fmt` and `isp`. **Fixed in source:** persistent sensor-format descriptors + ISP metadata; propagate live mode-switch failure, rollback config, hydrate saved resolution; actual dimensions for all AVI paths, 2 MiB P4 stream cache. Native resolution tests 5/5 (48 assertions), web camera tests 88/88. Added a 1280x720 RAW10 binned/cropped candidate at target 30 fps; not verified. Firmware not rebuilt/flashed; OTA then test FHD/720p Start, snapshot, stream and AVI. | fixed in source — needs `pio run -e esp32p4cam`, OTA + HW verification |
| CAM-70 | **Fase 1 H.264 `.264` (Tarefa 5, CAM_P4/P4-only, sem bump/OTA):** `camera_p4_h264.h` (codec/bitrate/Annex B helpers, 8 casos nativos), `camera_p4_h264_enc.{h,cpp}` (HW `esp_h264_enc_hw_new` UYVY/GOP/RC + stub p/ cores sem headers), `cameraP4CaptureWithRaw()` (tap raw antes do JPEG), `.264` no recorder (`StartH264/FrameH264/IsH264`, finish sem header), `rec_codec`+`h264_bitrate` em camera.json, bloco Codec na tab Rec (P4-only via `h264Avail`, estimativa MB/min), i18n EN+PT, SBOM+notices (esp_h264 Apache-2.0). MJPEG default; dashcam/timelapse/motion ficam AVI. | fixed in source — needs `pio run -e esp32p4cam` + HW check na .18 (Start H.264 → `.264` c/ SPS/PPS+IDR → Stop) |
| CAM-71 | **Fase 2 H.264-in-AVI (Tarefa 5, CAM_P4/P4-only, sem bump/OTA):** `h264_container` em camera.json (0=raw default, 1=AVI) + select Contentor na Rec (P4-only, só visível com H.264); `buildAviHeaderH264()` (480 bytes fixos: 224 base + 256 reservados p/ SPS/PPS, `H264` fcc/biCompression); `cameraH264ExtractSpsPps()` all-or-nothing (12 casos nativos); frames via path `00dc` partilhado; finish reescreve header c/ sets + rename/migração iguais ao MJPEG. Muxer nosso MIT (sem SBOM). **Limite conhecido:** `/cam/playback` só descodifica MJPEG — AVI H.264 lista mas mostra lixo. | fixed in source — needs `pio run -e esp32p4cam` + HW check na .18 (Start H.264+AVI → `.avi` abre em VLC c/ SPS/PPS → Stop) |
| CAM-72 | **Fase 3 foto 5MP (Tarefa 5, CAM_P4/P4-only, sem bump/OTA):** `2592x1944` nas tabelas (`kP4CsiModes`, `kCamResModes` 6→7, `resList` c/ 7 modos) como STILLS-ONLY (`cameraP4StillsOnly()`: w>1920; vídeo/stream/record/H.264 ficam ≤1080p); entrada `kP4SensorFmts`+ISP DERIVADA (factos: pclk 87.5 MHz, hts 2844, vts 1968 ≈15.6 fps, link 218.75 MHz — zero bytes GPL/ArduCAM) com `regs=nullptr` → `p4SetSensorFormat()` recusa limpo + revert até haver perfil de registos (HW homework na .18 c/ datasheet); buffers stills (slot JPEG 2→5 MB, staging 4→6 MB; cache stream fica 2 MB); nota `pic5mpNote` na Pictures (w>1920, sem API nova); i18n EN+PT. Nativos resolution 8/8. | fixed in source — needs `pio run -e esp32p4cam` + HW na .18 (detMipi, derivar regs, Start 5MP → foto → revert check) |
| CAM-73 | **Fase 4 fps por path (Tarefa 5, CAM_P4/P4-only, sem bump/OTA):** `cameraP4FpsMaxH264()` (MIPI 30 = sensor rate; USB negotiated/else 30) + `fpsMaxH264` no status; slider cap por codec (H.264→30, MJPEG→6); start H.264 usa `cfg.fps` (clamp 1–30 puro, `cameraH264FpsClamp()`) em vez do budget MJPEG; GOP=fps acompanha (1 IDR/s a 30). MJPEG intacto (6 medidos). Nativos p4_h264 13/13. | fixed in source — needs `pio run -e esp32p4cam` + HW na .18 (Start H.264 a 30 fps → NALs fluem → Stop) |
| CAM-74 | **Fase 5 fundação Vision (Tarefa 5, CAM_P4/P4-only, sem bump/OTA):** `camera_p4_vision.h` (modos/thresh/burst/label/crop-320 puros, 6 casos nativos) + `camera_p4_vision_rt.h/.cpp` (task própria `p4vision`: burst N JPEGs+label → `/CAM/VISION/`, scan modelo `.espdl` via FTP, probe PPA UYVY→320x320 HW c/ yield a stream/record); `vision_mode/thresh/burst_n/burst_label` em camera.json + mirror no manager (POST/boot); endpoints burst/reset + bloco vision no status; tab Vision P4-only (modo/thresh/modelo/OK-NOK/last/fps/burst); i18n EN+PT; SBOM esp-dl (hook-only). Sem modelo treinado (próxima tarefa); contadores em RAM. | fixed in source — needs `pio run -e esp32p4cam` + HW na .18 (burst 10x → SD/FTP, tab Vision, hook idle sem modelo) |
| CAM-75 | **Viewer cap + recording pump (2026-11-11, sem bump/OTA, P1-P2):** (P1) `CAM_MAX_MJPEG_CLIENTS 2→1` (`camera_stream_policy.h`, usada pela rota `/cam/stream`): dois viewers no cache de um só slot esfomeiam a publicação — medido 0.5-1 fps, `freeHeap` 37-43 KB, `maxAlloc` 2-4 KB e PANIC (`reset_reason=PANIC`) na .18 v1.120; o 2.º leva agora 503 `Stream busy`. (P2) gravação MJPEG sem viewer passa a ser alimentada pelo pump de staging da `cameraLoop()` (`cameraPumpNeeded`/`cameraPumpFeedsRecorder`), com o idle pump do tick como fallback (`cameraLoopPumpFeedMs()`, >400 ms) e dashcam/timelapse excluídos (`cameraRecordSelfPaced()`). Medido antes na .18: stream 12 fps, gravação sem viewer 5.75 fps; depois depende do OTA. Nativos `test_camera_stream_policy` 3/3 (13 asserções). | fixed in source — needs OTA + medição na .18 |
| CAM-76 | **Anel de slots MJPEG (P3, 2026-11-11, sem bump/OTA):** o cache único + `s_streamRefs == 0` como condição de publicação (v1.120) fazia um viewer lento travar todos e tornava o 2.º viewer fatal (0.5-1 fps, `freeHeap` 37-43 KB, PANIC). Agora há **3 slots iguais num só `ps_malloc`** (`camera_stream_slots.h`, lógica pura): o writer publica no próximo slot sem leitor (`camStreamPickWriteSlot`, round-robin, salta `refs>0`), e cada viewer pina o slot mais recente acima da sua `gen` (`camStreamPickNewest`), desprendendo no trailer. Nunca se escreve num slot pinado, mas publicar já não espera por pin. API: `CamStreamPin{slot,gen,len}` + `cameraStreamFramePin(&pin, afterGen)` / `cameraStreamFrameUnpin(slot)`. `CAM_MAX_MJPEG_CLIENTS` voltou a **2** depois de a medição de 2 viewers em HW mostrar ambos a streamar com heap estável e sem panic (rollback = descer a constante para 1). Zero-copy e feed do recorder mantidos. Nativos `test_camera_stream_slots` 3/3 (19 asserções). | fixed in source — needs OTA + medir 2 viewers na .18 |
| CAM-77 | **Diag H.264 por frame (P4, 2026-11-12, sem bump/OTA):** a v1.120 registava `0 frames` com `h264Diag:"ok"` e **nenhuma** pista — `esp_h264_enc_process()` falhava e o wrapper só fazia `return false`. Agora: `cameraH264EncDiag()`/`cameraH264EncShouldLog()`/`cameraH264EncRecovered()` (puros, testados) → diag passa a `enc:<código>`, log do 1.º erro de cada série + 1 a cada 100, e linha de recuperação; status ganha `h264EncFails` (total) e `h264EncErr` (último código). O código de erro real do HW (`-3` = MEM, etc.) fica legível sem consola série. | fixed in source — needs OTA + reproduzir H.264 na .18 |
| CAM-78 | **resList honesto + auto-revert (P4, 2026-11-12, sem bump/OTA):** `1920x1080` (init falha: "Not detected") e `1280x720` (stall, CAM-62) eram anunciados no `resList` e aceites; escolher um deles deixava a câmara morta até restart. Agora `cameraP4ModeBroken()`/`cameraP4ModeUsable()` (puros) filtram o `resList`, `cameraP4ValidCsiMode()` recusa-os e um POST devolve `success:false` com o motivo; um override persistido num modo quebrado é auto-revertido para a geometria do enum (`cameraResolveP4OutputDims`). Preset HD passa a `1280x960` (maior modo medido a funcionar). | fixed in source — needs OTA + confirmar lista/preset na .18 |
| CAM-79 | **Tecto MJPEG por geometria (P4, 2026-11-12, sem bump/OTA):** `cameraP4FpsMax()` era 15 fixo. `cameraP4MjpegFpsCap(pixels)` (puro) dá **25** para <=0.65 MP (800x640/800x800) e **15** acima; medido antes: 11-12 fps com tecto 15 nos modos pequenos ⇒ o tecto era nosso. **Medição pendente** (sem OTA neste run). | fixed in source — needs OTA + medir fps com tecto 25 |
| CAM-80 | **Nome de foto único (2026-11-12, sem bump/OTA):** `camTimestamp()` tem resolução de 1 s e 3 POSTs no mesmo segundo geravam **um** `.jpg` (o último apagava os outros). `camPhotoTimestamp()` acrescenta `_<ms>_<seq>` (seq só quando o ms repete). Gravações mantêm o nome antigo. | fixed in source — needs OTA + burst de fotos |
| CAM-81 | **USB: diagnóstico + validação isoc (P4, 2026-11-12, sem bump/OTA):** o fallback para MIPI só dizia "source 1 failed" no log. Novo `usbDiag` (status) com o passo exacto (`install`, `nodata:WxH`, `nonmjpeg`, `yuy2only`, `isoc:<err>`, `isoc:ps=N`, `isoc:idle`, `ok`), incluído na linha de fallback do manager; a sonda isoc passa a **recusar antes de submeter** quando o descritor pede `perUs`=0 ou >3072 B/µframe (HS máx) e imprime um veredicto quando todos os URBs são recusados (`ESP_ERR_NOT_FOUND` = endpoint/altsetting inutilizável). | fixed in source — needs OTA + webcam na .18 |
| CAM-82 | **USB isoc: veredicto único (P4, 2026-11-12, sem bump/OTA):** a sonda isoc escrevia o diagnóstico à mão e o `usbDiag` misturava tokens. Agora `camera_p4_usb_isoc.h` (puro) recebe os contadores do probe (`submits`, `submitErr`, `packets`, `nonEmpty`, `skipped`, `perUs`, `fsBehindHub`) e devolve **um** veredicto + token (`isoc:notfound`, `isoc:zlen`, `isoc:zlen-hub`, `isoc:skip`, `isoc:ps=N`, `isoc:idle`, `isoc:ok`) e a acção implícita. O backend passa a registar **velocidade e hub pai** do dispositivo (`usb_host_device_info`, VID/PID do hub) e, quando a câmara é **full/low-speed atrás de um hub**, o `nodata` passa a `nodata:fs-hub` com a explicação correcta: o USB 2.0 não faz split de transferências isócronas, pelo que essa montagem **nunca** pode streamar — a correcção é porta raiz ou câmara high-speed, não firmware. Caso medido na .18 (Sunplus 1b3f:1167 atrás de Genesys 05e3:0610: submits=80, submitErr=ESP_ERR_NOT_FOUND, packets=114, nonEmpty=0) reproduzido em teste nativo. | fixed in source — needs OTA + webcam numa porta raiz para confirmar streaming |
| CAM-83 | **UVC: negociação por revisão + ISOC-only + melhores modos USB (P4, 2026-11-20, sem bump/OTA):** `camera_p4_uvc.h` (puro) escolhe o tamanho do VS_PROBE/COMMIT **por revisão** — UVC 1.0 26 B, 1.1 34 B, 1.5 48 B — e o commit usa `min(estrutura, bytes devolvidos)`; antes pedíamos 34 a um 1.5 (devia ser 48) e 26 a um 1.1 (devia ser 34), o que dá leitura curta + commit que o dispositivo pode recusar em silêncio (zero frames). **ISOC obrigatório**: se a varredura não encontrar endpoint VideoStreaming isocronoso, a fonte USB é recusada antes de instalar o driver (`usbDiag=bulk-only`) — bulk UVC não é suportado pelo pump e é hostil em alguns hosts. **Modos USB**: a varredura de descritores passa a ler os VS_FRAME MJPEG (12 por stream) e o `resList` do USB passa a ser essa lista — paisagem, maior primeiro, ≤1920x1080 — em vez de só a resolução actual; sem escolha guardada abre no **maior modo anunciado** (um webcam 1080p era aberto a 640x480), e mudar qualidade/fps já não renegocia/reabre o stream. **800x1280 (portrait)** saiu da lista MIPI (`cameraP4ModePortrait`): modo real do sensor mas hostil para players/capture stacks. Nativos `test_camera_p4_uvc` 3/3 (44 asserções). | fixed in source — needs OTA + webcam na .18 para validar modos/ISOC |
| CAM-84 | **ISP: perfis de cor + leitura do formato do driver (P4, 2026-11-20, sem bump/OTA):** `camera_p4_isp.h/.cpp` abrem o dispositivo ISP (`/dev/video20`) uma vez (fechar repõe os controlos) e aplicam, por V4L2 `VIDIOC_S_EXT_CTRLS`: **CCM + ganhos WB** (6 perfis calibrados 2873–7600 K), **gama sRGB**, **sharpen**, **denoise Bayer** e **demosaic explícito** (nesta silicon um `isp_enable()` nu não o arranca). O selector de balanço de brancos que a página já tinha (`wb_mode` 0..4) passou a escolher o perfil — sem controlo novo: Auto→Daylight, Sun→Shade, Cloud→Cloudy, Off→cor desligada, Home→Tungsten. Aplicado no arranque (MIPI) e em cada mudança de config; `ispDiag` no status. Além disso, o arranque lê `VIDIOC_G_SENSOR_FMT` e publica `sensorFmt` (nome, WxH@fps, RAW8/10, hts, vts, pclk) — é o descriptor **do driver** contra o qual se compara o nosso 1080p feito à mão. Nativos `test_camera_p4_isp` 4/4 (95 asserções: soma das linhas do CCM = 1, curva gama dentro das regras do driver, mapeamento total). | fixed in source — needs OTA + ver cor/sensorFmt na .18 |
| CAM-85 | **Presets e resolução alinhados com cada câmara (2026-11-20, sem bump/OTA):** auditoria à página contra o que o firmware oferece. (a) **USB**: os presets deixaram de dizer "resolution fixed by the camera" — agora escolhem da lista anunciada (`usbPresetRes`: HD = maior, Eco = menor, VGA/Fast = 640x480 se existir senão o do meio, Night/Safe mantêm o tamanho) e o corpo leva `resolution=WxH`. (b) **MIPI**: defesa em profundidade — `cameraP4SetResolution()` recusa modos quebrados/portrait, fechando o caminho legado `framesize` (16 = 1080p, 13 = 720p) que ainda podia ser postado antes do primeiro poll e deixava a câmara morta. Todos os presets OV5647 (1280x960/800x800/800x640) estão na `resList` real; 720p/1080p/800x1280 já não. Web `test_camera.js` 122/122 (novo teste do picker USB + títulos). | fixed in source — needs OTA + ver os presets na .18 |
| CAM-86 | **1080p com timing real + escada de alts USB (2026-11-21, sem bump/OTA):** (a) a entrada 1080p passa a usar o timing da **tabela de registos** — HTS 2271 / VTS 1199 em `0x380c/d` e `0x380e/f` — na ordem (VTS, HTS) que os modos que funcionam usam (`CAM_P4_1080P_*` + `cameraP4ModeFps()`), em vez do par 2416x1104 que não correspondia a nenhum registo; 30.0 fps confirmado em teste. O modo continua **fora do `resList`** (`cameraP4ModeUsable`=0) mas é **seleccionável por API** (`cameraP4ModeSelectable`, `cameraP4ModeExperimental`) para a próxima medição — se falhar, o switch reverte e a config não é guardada. (b) USB: a varredura guarda a **escada de alts isoc** e a sonda passa a tentá-los do **mais estreito para o mais largo**, parando no primeiro que entrega (`cameraUsbAltAscending`), porque o alt de 24 Mbit/s é recusado pelo host; e quando o `stream_open` falha fica `usbDiag=open:<err>` (`cameraUsbOpenDiag`) em vez do genérico `nodata`. Nativos `test_camera_p4_uvc` 5/5 (65 asserções) e `test_camera_resolution` 12/12 (115).  **(c) Medido na .18 (build `20261121_0535`):** o 1080p **arranca e streama** — `ready` 1920x1080, **8,17 fps**, 48 frames / 12,3 MB em 6 s (~256 KB/frame), stop limpo e 90 s idle estável (`capStall=0`). Mas dois factos importantes: (1) `sensorFmt` continua a reportar **hts=2416 vts=1104** porque esses campos de `P4SensorFmts` são **só metadados** — o timing aplicado é `kP4CustomIspInfo[]`; (2) houve **um PANIC** num run de 45 s e, com o override 1080p guardado, o boot deu `capture device open failed` e o self-heal limpou-o (`stored P4 resolution unreachable, clearing override`). Fica **API-only** (fora do `resList`) como modo de diagnóstico. USB: a escada de **6 alts (256→2556 B/µs)** foi percorrida e **todos** devolveram `submitErr=ESP_ERR_NOT_FOUND` num device `parent=root speed=HIGH`, com `usbDiag=open:ESP_ERR_NOT_FOUND` — não é largura de banda nem hub. | fixed in source — OTA `20261121_0535` feita; 1080p medido (8,17 fps, 1 PANIC); USB `isoc:notfound` em todos os alts |
| CAM-87 | **1080p deixa de ser restaurado no arranque (2026-11-21, sem bump):** depois de medir o modo na .18, `cameraResolveP4OutputDims()` volta a aceitar **só modos anunciados** no override persistido (`cameraP4ModeUsable`), em vez de `cameraP4ModeSelectable`. O 1920x1080 continua **seleccionável por API** (é assim que se mede), mas um valor guardado deixa de ser replicado no boot — foi exactamente isso que produziu `capture device open failed` e obrigou o self-heal a limpar o override. Teste `test_camera_resolution` cobre os dois lados: override 1080p → 800x800, `cameraP4ModeSelectable(1920,1080)` → 1. | fixed in source — needs OTA |
| CAM-88 | **Timing 1080p numa fonte única (2026-11-21, sem bump/OTA):** a duplicação do CAM-86 desapareceu — `kP4CustomIspInfo[]` foi **eliminada** e `P4SensorFmtDef` deixou de ter os escalares `pclk/hts/vts` (que ninguém lia) para passar a carregar o próprio `esp_cam_sensor_isp_info_t isp`; `p4PersistentSensorFmtFor()` aponta o descritor à linha (`fmt.isp_info = &def.isp`) e é essa a estrutura que o driver retém e o CSI/ISP usa. Resultado **aplicado** no 1080p: `pclk=81666700 hts=2271 vts=1199` (30,0 fps da tabela de registos) em vez do par ajustado `2416/1104` (30,6 fps) que era o que corria em HW e o que `sensorFmt` mostrava — o valor que a página lê passa a ser o real. As outras seis linhas mantêm **exactamente os mesmos** números (só mudaram de sítio: do array paralelo para a própria linha), logo não há mudança de comportamento fora do 1080p; nenhum outro pack toca nestas estruturas (`#if P4_HAVE_ESP_VIDEO`, env `esp32p4cam`). Nativo novo `test_camera_p4_timing_single_source` 5/5 (28 asserções: macros = 2271/1199/81666700, fps derivado 30 vs 31 do par antigo, tabela única sem `kP4CustomIspInfo`/`2416`/`1104` no código, uma `isp` por linha, `&def.isp`, macros na ordem HTS→VTS). | **fixed + medido na .18** (OTA `20261121_0836`, commit `a97b4cc`, build `v1.120 - Nov 21 2026 08:33:41 WET`): `sensorFmt` passou a reportar **hts=2271 vts=1199 pclk=81666700** — o par da tabela de registos é agora o timing aplicado. **fps 1080p:** 1 viewer **4,79 fps** (~517 KB/frame, 19,8 Mbps; snapshot 543 KB) e 2 viewers **2,59+2,08 fps** sem panic; **não** chega aos ~30 fps porque o limite é o encode/bytes, não o timing do sensor (o controlo a 800x640 dá 11,39 fps e os modos pequenos não regrediram). **PANIC sem viewer continua** (mortes a ~68 s, ~438 s e ~900 s de uptime da câmara, `reset_reason=PANIC`) — falha independente do timing, a tratar noutro item |
| CAM-89 | **PANIC sem viewer a 1080p: drenagem em idle (2026-11-21, sem bump/OTA — precisa de OTA):** a câmara é **pull-driven** em todos os caminhos — pump do loop (viewer/H.264/gravação MJPEG), tick do gravador (timelapse/dashcam), amostragem de movimento e snapshot/photo a pedido. Com `streamClients=0`, `recording=False`, `motion=False`, `timelapseActive=False` e `photoPend=0` **ninguém faz DQBUF**: a sessão fica aberta e a fila V4L2 (2 buffers) cheia indefinidamente. Medido na .18 com o build `a97b4cc`: 1080p sem viewer morreu com `reset_reason=PANIC` aos **~68 s, ~438 s e ~900 s** de uptime (monitor mudo durante 10 min, `capStall=0`), enquanto 1-2 viewers nunca deram panic e o **mesmo estado idle a 800x800 aguenta horas** — o timing 2271/1199 não é a causa. Fix: `cameraP4IdleDrainTick()` (`camera_p4_backend.cpp`) chamado do `cameraLoop()` quando nada consome — **um frame descartado a cada `P4_IDLE_DRAIN_MS` (250 ms)**, sem encode nem cópia (só DQBUF+QBUF), mantendo a fila a rodar e o heartbeat do guard CAM-62 fresco (pipeline mesmo morto continua a ser detectado: o drain respeita `cameraCaptureFastFail` e o `cameraP4StallTick` de 10 s). Lógica pura em `camera_capture_guard.h` (`cameraIdleDrainDue`). Nativo `test_camera_sensor` 24/24 (104 asserções, +2 casos do drain, incl. wrap do `millis()`) | **medido na .18** (OTA `20261121_1110`, commit `d56c38c`, build `v1.120 - Nov 21 2026 11:07:59 WET`): 1080p sem viewers **2 de 3 runs passam os 20 min** — 32:19 e 20:49 de uptime da câmara com `ready` 1920x1080, `capStall=0` e `reset_reason=SW` (sem reset). **Mas 1 run ainda panica aos ~10 min** (`reset_reason=PANIC`), logo o drain **reduz** a falha (antes: 68 s / 438 s / 900 s) e **não a elimina**. Pista nova: `min_free_heap` desceu a **9 128 B** com 1080p vivo (e a 73 KB durante 2 viewers) ⇒ o próximo alvo é pressão de heap/alocação dentro do `esp_video`, a fechar com backtrace por UART/core dump. fps neste build: 1 viewer **2,43 fps** (~456 KB/frame, 8,7 Mbps) e 2 viewers **1,33 + 1,83 fps** com a câmara sempre `ready` |
| CAM-90 | **Parar a captura quando ociosa (2026-11-21, sem bump/OTA — precisa de OTA):** o drain do CAM-89 mantinha o ISP/DMA a 1080p a correr para ninguém (só descartava frames a 250 ms) — e foi exactamente esse estado que sobreviveu 32 e 21 min mas ainda panica aos ~10 min noutro run, com `min_free_heap` a **9 128 B**. Agora a sessão é **estacionada**: `cameraP4IdleParkTick()` (chamado do `cameraLoop()` quando nada consome) faz `stopCapture()` ao fim de `P4_IDLE_PARK_MS` (2 s) sem um frame consumido, e **todos** os pontos de captura (`cameraP4CaptureWithRaw`/`Raw`/`GrayThumb`) chamam `p4ResumeCapture()` antes de fazer DQBUF — um `startCapture()` de dezenas de ms, portanto viewer/snapshot/gravação/movimento continuam a receber o frame, só que com o pipeline a arrancar de novo. Detalhes: `s_capBusy` impede estacionar por baixo de uma captura em curso, `s_resSwitching` impede durante uma troca de modo, `cameraP4CaptureStalledNow()` devolve 0 quando estacionada (a página não mostra `[NO FRAMES]` por estar em idle) e o `cameraP4StallTick` não re-sincroniza uma sessão estacionada. Lógica pura `cameraIdleParkDue()` em `camera_capture_guard.h` (nunca estaciona com `lastOk==0`, janela e wrap do `millis()`). Nativo `test_camera_sensor` 25/25 (106 asserções). **Diagnóstico no status:** `camPark` (1 = sessão estacionada) e `camIdleMs` (ms desde o último frame consumido, 0 = nunca) — um run remoto distingue "o park nunca entrou" de "estacionada/retomada" sem consola série; uma recusa do driver (`stopCapture` falhado) passa a sair como WARN em vez de silêncio **Correcção do gatilho (medida na .18 com o build `2a70fb1`):** o park **não entrava** porque o `camIdleMs` nunca chegava aos 2 s — o hook de visão (`vision_mode=1` persistido) arranca a task `p4vision`, que fazia **1 dequeue por segundo** para provar o PPA. O gate passou a ser **presença de consumidor** vinda do `cameraLoop()` (`s_streamActive \|\| H.264 \|\| gravação MJPEG`) e não o heartbeat de dequeue; a task de visão **cede enquanto a sessão está estacionada** (é um hook de diagnóstico, não um consumidor). Um snapshot continua a retomar a sessão e 2 s depois ela volta a estacionar. **Primeiro frame após retomar é parcial** (medido: ~70 KB contra ~480-520 KB a 1080p q35), por isso `p4DropFirstFrameAfterResume()` descarta-o — nenhum consumidor (snapshot/viewer/visão) vê uma imagem meio preenchida. Isto também explica porque o drain do CAM-89 mudava pouco: já havia 1 dequeue/s do hook | **medido na .18** (build final `v1.120 - Nov 21 2026 17:01:19 WET`, commit `861c66b`, artefacto `20261121_1704`): 1080p **sem viewers 24,6 min estacionada** (`camIdleMs` 1 475 689 ms sem dequeue, `camPark=1`, board uptime 36:37, `reset_reason=SW`, `min_free_heap` 120 452 B **igual ao início**). Antes: 68 s / 438 s / 900 s / 10 min até ao PANIC. Snapshot retoma on-demand (333/333/261 KB em 239-271 ms; sem o `dropFirstFrame` vinha **70 KB** parcial). fps: 1 viewer **8,01 fps** (17,4 Mbps), 2 viewers **1,16 + 2,32 fps** com a câmara sempre `ready` e a voltar a estacionar. Nota: `min_free_heap` caiu a 35 140 B na janela de 2 viewers — próximo alvo de heap |
| CAM-91 | **Lock single-viewer + lista honesta no CAM_P4 (2026-11-21, sem bump/OTA — precisa de OTA):** decisão do Nuno (UID 323): fica no Arduino com **um** viewer. (a) **`CAM_MAX_MJPEG_CLIENTS 1`** — o 2.º pedido concorrente a `/cam/stream` leva **503 imediato** (`Stream busy`) em vez de competir por heap; a janela de 2 viewers a 1080p tinha baixado `min_free_heap` a 35 140 B. O anel de 3 slots mantém-se (writer + viewer + gravação), nada cresce. (b) **Visão cede com a sessão estacionada** (CAM-90, já no tip): com `camPark=1` a task `p4vision` não faz dequeue **nem** preprocess (`visFpsX10=0`) e retoma no primeiro pedido de frame. (c) **`resList` honesto:** só os modos medidos — `1280x960`, `800x800`, `800x640`; `2592x1944` sai (modo real mas sem perfil de registos: aparecia na lista e nunca arrancava), `800x1280` portrait sai de vez e o caminho legado `framesize` deixa de poder repor `800x1280`/`2592x1944` (`cameraResolveP4OutputDims` passa a validar com `cameraP4ModeUsable`, não `cameraValidResolution`); `1920x1080` ficou API-only **neste item** — o CAM-92 promoveu-o logo depois a modo normal com 1 viewer (fps 8). (d) **Tecto de fps = medido:** 12 fps para 800x640/800x800/1280x960 e **8** para a classe 1080p (11,4 / ~11 / 10-12 / 8,01 medidos na .18), em vez de 25/15. Nativos `test_camera_resolution` 13/13 (139 asserções) e `test_camera_stream_policy` 3/3 (14) | **medido na .18** (OTA `20261121_2050`, commit `d606ab6`, build `v1.120 - Nov 21 2026 20:48:11 WET`): `resList = 1280x960,800x800,800x640` (3 modos, `2592x1944`/`800x1280` fora); **2.º viewer → 503 `Stream busy` em 506-512 ms** com dois clientes independentes (o 1.º streama, 553 KB/20 frames; depois de o 1.º fechar `streamClients=0` e o seguinte é admitido com 200) — lock e libertação confirmados. **fpsMax medido no slider:** 12 nos três modos (e o servidor passou a clampá-lo: um POST `fps=15` fica em 12) e **8** no 1080p API-only. **fps 1 viewer:** 800x640 **11,25** (2,5 Mbps), 800x800 **11,14** (3,2 Mbps), 1280x960 **9,70** (9,4 Mbps), 1080p **7,28** (21,9 Mbps) |
| CAM-92 | **1080p como modo normal, 1 viewer (2026-11-21, sem bump/OTA — precisa de OTA):** a pedido do Nuno ("gostava de ter 1080p mesmo que fosse só um view nesse modo"). (a) `1920x1080` entra em `cameraP4ModeMeasured()` e sai de `cameraP4ModeBroken()` — é modo **anunciado** no `resList` (com as medições do CAM-88/90: 7,3-8,0 fps, ~500 KB/frame, ~22 Mbps, 24,6 min estacionado sem panic) e um override guardado passa a ser **restaurado**. (b) **O boot abre o tamanho guardado logo à primeira**: `cameraBeginP4()` usa `p4_res_w/h` quando é um modo MIPI seleccionável, em vez de abrir 800x800 e trocar depois — era essa troca em runtime que falhava às vezes e fazia o self-heal escrever `stored P4 resolution unreachable, clearing override`. (c) O limite de **1 viewer** é global (CAM-91), por isso 1080p é automaticamente "um viewer"; o tecto de fps continua **8** (medido). (d) 1280x720 continua fora (stall, CAM-62) e 800x1280/2592x1944 também. Nativos `test_camera_resolution` 13/13 (140 asserções; restauro do 1080p + 1080p em `resList` + tecto 8) | **medido na .18** (OTA `20261121_2308`, commit `3e99dac`, build `v1.120 - Nov 21 2026 23:07:09 WET`): `resList = 1920x1080,1280x960,800x800,800x640`; 1080p seleccionado → `live 1920x1080`, `fpsMax=8`, `sensorFmt hts=2271 vts=1199`; **1 viewer 4,58 fps** (44 f/10 s, 17,1 Mbps, ~485 KB/frame; nesta cena mais detalhada — antes 7,28-8,01 com ~275 KB — o limite continua a ser bytes/frame) e snapshot 688 KB/418 ms; depois do viewer volta a **estacionar** (`camPark=1`). **Boot-restore confirmado**: com `p4_res=1920x1080` guardado, o reboot mantém `p4_resolution=1920x1080`, o log mostra `begin source=MIPI 1920x1080` + `streaming UYVY 1920x1080` e **não** aparece `stored P4 resolution unreachable`. 2.º viewer continua a levar **503 em 51 ms**; ressalva: com a câmara **parada** o clamp de fps usa a última geometria viva, por isso `fps=12` depois de sair de 1080p só entra com a câmara a correr a 800x640 |
| CAM-93 | **Presets rápidos adaptados ao USB (2026-11-21, sem bump/OTA — precisa de OTA):** os presets USB usavam o orçamento MIPI (6/6/6/4/5/4 fps) e por isso prendiam um webcam a 6 fps. Como o UVC codifica JPEG no próprio dispositivo, não há encode no host a proteger: `P4_USB_PRESETS` passa a levar fps próprios — **hd 10, vga 15, fast 25, night 10, safe 15, eco 12** — sempre limitados por `fpsMax` (o fps negociado do webcam, tipicamente 30). Geometria continua a vir do modo anunciado (`usbPresetRes`: hd = maior, eco = menor, vga/fast = 640x480 quando existe) e `quality` fica no corpo por causa da UI partilhada (o UVC ignora). Valores típicos de webcam: **não medidos na .18** porque o Sunplus 1b3f:1167 não streama (todos os alts isoc recusados pelo host). Web `test_camera.js` **123/123** (+1 caso CAM-93: USB > MIPI em todos os presets, `fast` a 25 e clamp por `fpsMax`) | fixed in source — needs OTA + webcam UVC que streame para medir |
| CAM-94 | **O AVI declara a taxa real, não a configurada (2026-11-22, sem bump/OTA — precisa de OTA):** medido na .18, o `avih.dwMicroSecPerFrame`/`strh.dwRate` levavam o `fps` **configurado** e a taxa real variou **1,3-17,6 fps** conforme resolução/qualidade — 1280x960 q20 configurado 6 deu ~1,3 fps (12 s de captura reproduziam em 2,7 s) e 800x640 q30 deu 17,6 (13 s reproduziam em 38 s). Agora, ao fechar, `cameraAviDeclaredFps(frames, durSecs, cfgFps)` (puro, em `camera_record_naming.h`) calcula a média arredondada (clamp 1-30) e o cabeçalho AVI **e** o H.264-in-AVI passam a ser reescritos com ela; clipes degenerados (0-1 frame ou 0 s) mantêm o valor configurado. Log `[CAM] AVI rate N fps (configured M) over Ss, F frames` quando diferem. Nativo `test_camera_record_naming` 9/9 (40 asserções, +2 casos CAM-94) | **OTA feita** (build `v1.120 - Nov 22 2026 18:52:57 WET`, commit `5365fe6`, artefacto `20261122_1854`): no caso em que a taxa real **iguala** a configurada o comportamento é o correcto (800x640 q35 fps6 → 273 frames/47 s = 5,8 fps, sem log, nome `_47s_M`, cabeçalho com 6). **Não foi possível validar o caso em que difere**: as gravações com frames grandes (1280x960 **q20** e 800x640 **q50**) **panicam a board** — 2 × `reset_reason=PANIC` nas tentativas de hoje. Achados novos desse bench: (a) `POST /api/camera/recording/start` **demora ~40 s a responder** (a gravação corre entretanto, por isso `elapsed`/nomes parecem inflacionados — não é bug de contagem); (b) um panic a meio de uma gravação deixa um **AVI não finalizado que tranca a criação de ficheiros no SD** (`Record start failed (open file)`) até os órfãos serem apagados — confirmado: apagar os 2 órfãos (2,6 MB + 5,5 MB) repôs a gravação; (c) a mensagem `Cannot create AVI file on SD` usa `directLogPrintln` e **não chega ao Web Monitor** (viola a regra de logging) |
| P1 (2026-11-29, sem bump/OTA) | **Recusa do 2.º viewer provada na decisão da rota:** `cameraStreamAdmission()` em `camera_stream_policy.h` devolve `CAM_STREAM_ADMIT` / `CAM_STREAM_BUSY` / `CAM_STREAM_EVICT_ZOMBIES`; `/cam/stream` usa essa decisão em vez de repetir a regra (`millis()` só é lido para o caso zombie). O 2.º pedido enquanto o 1.º envia bytes leva **503 imediato**, sem esperar 20 s e sem repor o contador; só um socket morto sem FIN (sem bytes >20 s, CAM-63) permite evicção. Nativo `test_camera_stream_policy` 4/4 (21 asserções, +1 caso com 7 variações: admitir, busy em 0/1/20 s e com 9 zombies, evicção em 20 s+1 ms, boot sem timestamp). Resolução, `resList`, anel e pipeline intactos; secções que ainda diziam "max 2 viewers" alinhadas. | fixed in source — sem OTA neste item (já medido em HW: 503 em 265-478 ms, `streamClients=1`) |
| P2 (2026-11-29, sem bump/OTA) | **Gravação MJPEG sem viewer pelo pump de staging — contrato fixado por teste dedicado:** o mecanismo já estava no tip desde CAM-75 (`cameraPumpNeeded`/`cameraPumpFeedsRecorder` em `camera_manager.cpp`, `s_lastPumpFeedMs = millis()` como heartbeat), mas a regra de fallback do tick vivia inline e não havia teste que provasse a passagem de testemunho. `cameraRecordIdlePumpDue()` (pura, `camera_stream_policy.h`) resume a janela de 400 ms e as condições de exclusão (viewer, amostragem de movimento, dashcam/timelapse); `camera_record.cpp` usa-a no lugar do `pumpFeeding` inline, com comportamento idêntico. Nativo novo `test_camera_record_pump` 4/4 (26 asserções: gate e feed em 5+2 variações, fallback 0/399/400/1000 ms, wrap do `millis()`, três suppressores e verificação do código de produção). Sem mudança de fps, resolução, anel ou pipeline; medição de 5,75 → ~12 fps no .18 permanece o dado HW de referência. | fixed in source — sem OTA neste item (a medir na próxima OTA) |
| P3 (2026-11-29, sem bump/OTA) | **Anel de slots por viewer — contrato fixado com teste dedicado:** o anel de **3 slots num único bloco PSRAM** já vinha do CAM-76 e o comentário do header ainda descrevia 2 viewers; alinhado para o estado atual (1 viewer CAM-91 = escrita + pin + slack). `tests/native/test_camera_p3_viewer_ring.cpp` 4/4 (48 asserções) prova o shape 2–3 slots, que um pin nunca bloqueia o writer em nenhum cursor, a passagem de geração/hand-off com pin antigo ainda vivo, e o wiring production (`total = need * CAM_STREAM_SLOTS`, `camStreamPickWriteSlot`/`camStreamPickNewest`, incremento/decremento de `s_slotRefs`). Sem alteração de tamanho, contagem, zero-copy ou pipeline. | fixed in source — sem OTA neste item (P3 já medido em HW no CAM-76) |
| CAM-95 (2026-11-29, sem bump/OTA) | **P1 do `docs/esp32-cam-mjpeg2sd-analise.md`: XCLK deixou de estar preso a 10 MHz.** O valor vinha hardcoded em `cameraBegin()`; passa a ser um campo persistido `xclk_mhz` (10 default / 16 / 20) com política única em `camera_resolution.h` (`cameraXclkClampMhz` + `cameraXclkHz`, puras): qualquer outro valor — 0 "auto", resto de um build futuro, POST forjado — resolve para 10 em vez de relógio arbitrário; 16 MHz é o passo intermédio porque 80/5 é exacto. `esp_camera_init()` constrói o timing do DVP, por isso o valor **só entra no próximo Start**: `cameraApplyConfig()` regista `XCLK change takes effect on the next camera start` quando guardado ≠ activo, o status expõe `xclk` (preferido), `xclkActive` (a correr, 0 parado) e `xclkAvail` (false no P4 — MIPI/UVC têm o seu clock), e o log de init passou a `heap/psram/xclk`. Default inalterado (10 MHz) até haver soak: o freeze S3 continua a ser o risco, e subir o default exige medição em board. Nativo: `test_camera_resolution` +2 casos (clamp e Hz, 18 asserções novas, incl. -1/0/255 e default ≤ max) e `test_camera_api` +2 casos (form+JSON; 0/8/21/255/-4/abc → 10, espelhando o handler). Sem UI nesta entrada: o controlo muda o layout e `PAGES/desktop/camera.png` só se refresca com um build na board (exige OTA) — vai no mesmo item que a OTA | fixed in source — a medir na próxima OTA (60 min por modo, viewer único, `streamFrames` em janelas de 60 s) |
| CAM-97 (2026-11-29, sem bump/OTA) | **P2 do `docs/esp32-cam-mjpeg2sd-analise.md`: 4 framebuffers (3 em XGA+ com PSRAM > 5 MB, senão 2).** `computeFbCount()` era uma escada ad-hoc (≥XGA 2 ou 1, ≥VGA 3, abaixo 3-4 conforme PSRAM > 6 MB) — com **1 buffer a `fb_get()` é a própria captura**, por isso o pump perdia folga e frames. A decisão passou a uma função pura em `camera_resolution.h` (`cameraFbCount(pixels, psramAvailable, freePsram)`): sem PSRAM → 1; ≤ SVGA (480 000 px) → 4; XGA+ → 3 só com **> 5 MB** livres, senão 2 (limite estrito: 5 MB exactos dão 2). `computeFbCount()` resolve a geometria com `cameraSensorFrameSizeDims()` e chama a política — um sítio só. Diagnóstico novo (era o que faltava para provar a mudança): `cameraFbCountActive()` (buffers com que o driver abriu, 0 parado) e `cameraFbNullCount()` (chamadas `fb_get()==NULL`), ambos em `/api/camera/status` como `fbCount`/`fbNull`, mais `psramFree` para ver o orçamento a que a regra dos 5 MB se aplica; o caminho idle do snapshot passou a usar `cameraCaptureFrame()` para o contador não ficar cego. Nativo `test_camera_resolution` +3 casos (fronteira SVGA/+1 px, 5 MB exactos vs +1, 5 MP com e sem folga, sem PSRAM sempre 1). **Prova antes/depois fica pendente da OTA**: `fbCount` tem de ler 4 a VGA/800x600 e 3 a XGA+ no .9 (8 MB) e `fbNull` deve ficar plano; o `fps` entregue compara-se com o baseline de 6,3 fps (VGA/q12/fps20, P1). | fixed in source — a medir na próxima OTA |
| CAM-98 (2026-11-29, sem bump/OTA) | **P3 do `docs/esp32-cam-mjpeg2sd-analise.md`: captura em tarefa própria.** O pump vivia dentro de `cameraLoop()` (tarefa `loop()`, prio 1), atrás de `checkAndSwitchStorageMode()`, `emailFlashServe()`, `asyncScheduler.update()` e de todo o trabalho dos outros packs — o intervalo entre frames herdava esse jitter. Agora `cameraPumpTick()` corre em `cameraPumpTask` (`xTaskCreatePinnedToCore`, prio **6**, core **1**, 8 KB, `vTaskDelayUntil`) e o período é relido a cada passagem (`camPumpPeriodMs(s_config.fps)`, 1–30 fps, mínimo 33 ms) — uma mudança de fps na UI aplica-se no frame seguinte, sem re-init. `cameraLoop()` ficou só com os ticks não-críticos (120 ms: `cameraRecordTick`/`cameraMotionTick`, idle park e stall tick no P4) e continua a ser chamado de `loop_impl.h:82`; o gate `CamPumpDemand` (`cameraPumpDemand()`) garante que os dois nunca discordam sobre quem tem o frame (streaming pausa o background; H.264 sem viewer mantém só o motion tick). Guardas: passagem que excede o período faz `vTaskDelay(1)` e re-ancora em vez de entrar em spin prio-6 a esfomear `loop()`/IDLE (TG1WDT); se `xTaskCreatePinnedToCore` falhar, `s_pumpTask` fica nullptr e o pump volta ao caminho antigo dentro do loop (build continua a funcionar, com log WARN); a tarefa é criada uma vez por boot e nunca apagada — `cameraStop()` põe `s_ready=false` e ela estaciona a 200 ms, por isso nenhuma captura corre contra o `esp_camera_deinit()` (a janela de 400 ms mantém-se). `s_camMux` e o hand-off `cameraLoopPumpFeedMs()`/`cameraRecordIdlePumpDue()` intactos (o heartbeat passou a ser escrito pela tarefa; o `volatile` já estava lá). Medição nova: janela de 32 intervalos (`CamPumpJitter`) amostrada **no momento da captura** → `capIntervalMs`/`capJitterMs`/`capIntervalN` no status (isola o sensor da rede; stall >10 s re-ancora em vez de poluir). Nativo `test_camera_stream_policy` +5 casos (período 30/20/12/10/1/0/255, janela vazia, cadência regular sd=0, alternada 90/110 sd=10, stall 19,9 s ignorado, duplicado 0 ms ignorado, ring a manter 32, wrap do `millis()`, `isqrt`) — 10/10 casos, 54 asserções. **Prova antes/depois do jitter fica para a OTA**: no build antigo só existe a medição externa (intervalos de chegada dos frames MJPEG, que inclui a rede). Setúbal, sem bump/tag/release | fixed in source — a medir na próxima OTA |
| CAM-99 (2026-11-29, sem bump/OTA) | **P4 do `docs/esp32-cam-mjpeg2sd-analise.md`: frames por referência, sem cópia.** O pump copiava cada JPEG para um ring de 3 slots em PSRAM (`memcpy` + `esp_camera_fb_return` imediato) e o viewer voltava a ler do ring. Agora (S3) o buffer do driver é **retido** numa tabela `{frame, refs}` (`CamFbRefTable`, sufixo de `camera_stream_slots.h`): o pump fica com uma referência como "latest" (cache de foto + leitores pontuais), o **mailbox** do viewer recebe o frame **só quando está vazio** (regra do MJPEG2SD: viewer lento perde frames em vez de travar o pump), e cada leitor faz pin enquanto copia/envia; o **último release** chama `esp_camera_fb_return()` e o buffer volta ao driver. Tabela protegida por **spinlock** (`portMUX`) e a chamada ao driver **fora** da secção crítica — um release nunca se perde por timeout de lock (perder um release esgotava os buffers de vez). O "latest" só é retido com `fb_count ≥ 3`; com 2 buffers o pin do viewer + cache de foto esgotavam o driver e o `fb_get` morria. `cameraStreamStart` deixou de alocar o ring no S3 (os 3 × w*h/5 de PSRAM desaparecem; P2 gasta esse orçamento em framebuffers), `cameraStreamStop` liberta tudo (`camFbDropAll`) e o caminho idle do snapshot/TL/dashcam passou a fazer pin (`cameraStreamLatestPin` + `cameraStreamFrameUnpin`) porque agora lê o buffer do driver, não uma cópia. A rota `/cam/stream` mantém o pin anterior até obter um frame novo (senão o phase-0 voltava a ser um `RESPONSE_TRY_AGAIN` puro = CAM-36). **P4 fica no modelo antigo (ring + cópia)**: o slot de captura do ESPUÃVideo é de ocupação única e retinha-lo por viewer obrigaria a um `ps_malloc` por frame (o churn que o CAM-52 removeu) — desvio declarado, com o hook de release já preparado (`cameraFbHeldNow()` devolve 0 no P4). Nativo `test_camera_stream_slots` +5 casos (tabela cheia recusa, retain/release, último release liberta, latest+mailbox+leitor a partilhar 1 buffer, reset reutilizável); **prova em HW fica para a OTA** (`fbHeld` ≤3 e a zero em idle, `psramFree` acima do baseline do P2, fps vs 4,68). Sem UI. Setúbal, sem bump/tag/release | fixed in source — a medir na próxima OTA |
| CAM-100 (2026-11-29, sem bump/OTA) | **P5a do `docs/esp32-cam-mjpeg2sd-analise.md`: o filler do MJPEG deixa de bloquear a tarefa AsyncTCP.** O `fillMjpegBuffer` esperava **250 ms** pelo frame seguinte dentro da tarefa que serve *todas* as páginas: durante um stream, `/api/camera/status` passou a **p50 267 ms / p95 311 ms / max 415 ms** (controlo sem stream: p50 16 / p95 25 ms) no .9 — medido com 40 amostras a 20 Hz em SVGA/q10/fps10. Agora a espera é de **30 ms** (`CAM_FILLER_WAIT_MS`, cobre um frame a 30 fps) e o reenvio do frame retido obedece a `camFillerResend()` (`camera_stream_policy.h`, pura): (a) **≥ 2 períodos de frame sem publicação = produtor comprovadamente parado** → reenvia sempre; (b) caso contrário no máximo **um keepalive por período**, com tecto de **250 ms** — sem bytes em voo a resposta só é re-acordada pelo `tcp_poll` do AsyncTCP (500 ms; `CONFIG_ASYNC_TCP_POLL_TIMER 1`), por isso a regra literal ("só quando parado") deixaria o stream a 2 fps no caso de 1 fps; o tecto garante que nunca se aproxima do poll. Efeito: menos duplicados do que a versão anterior (que reenviava a cada invocação, dirigida pelos ACKs) e a tarefa partilhada deixa de estar presa 250 ms por frame. Nativo `test_camera_stream_policy` +3 casos (espera ≤ período a 30 fps e < 250; sem reenvio logo após um envio; keepalive por período; forçado a ≥ 2 períodos; tecto < 500 ms; fps degenerado sem divisão por zero) — 13/13. **Prova "depois" exige OTA** (esperado p95 ~30-80 ms, ou seja perto do controlo + um envio de frame). Setúbal, sem bump/tag/release | fixed in source — a medir na próxima OTA |
| CAM-101 (2026-11-29, sem bump/OTA) | **P5b (servidor de stream isolado) NÃO implementado — decisão com números.** Com a build anterior ao P5a, varri 5/10/20 fps configurados com 30 amostras de `/api/camera/status` a 25 Hz (`tests/packs/cam/bench_stream_latency.py`, novo): controlo p50 **16,6** / p95 **32,2 ms**; stream a 5 fps p50 **280,2** / p95 332,5; a 10 fps p50 **285,4** / p95 322,4; a 20 fps p50 **274,1** / p95 317,4. O p50 é o mesmo nos três e o sensor entrega 2,4-2,7 fps nesta luz (800x600 q10) → o filler esgota **sempre** os 250 ms de espera (o frame chega a cada ~400 ms) e o custo é a **espera**, não o trabalho por frame. O P5a corta exactamente isso: projecção p50 ≈ 55 ms / p95 ≈ 70 ms com o tecto de 30 ms, ou seja **2-3× o controlo**. Critério pré-registado para a OTA: p95 durante stream **≥ 10× o controlo** (ou ≥ 200 ms) reabre o P5b; até ~5× fica fechado. Não se constrói uma segunda pilha HTTP para dezenas de ms. **Achado lateral:** com o sensor como gargalo (pouca luz), mudar `fps` na UI não altera a taxa real — só o período usado para decidir reenvios. O script repõe a config e drena o slot do viewer (disciplina CAM-96). | fixed (decisão) — reavaliar na OTA |
| CAM-102 (2026-11-29, sem bump/OTA) | **P6 do `docs/esp32-cam-mjpeg2sd-analise.md`: segundo viewer admitido (cap 1→2).** Depende do P2 (4 framebuffers) e do P4 (frames por referência): com o refcount cada viewer custa uma **referência** ao buffer do driver, não uma cópia, e cada viewer passou a ter **mailbox próprio** (`s_mailboxSlot[CAM_MAX_MJPEG_CLIENTS]`) — sem isso o 2.º viewer ficaria congelado no 1.º frame, porque ambos competiam por um mailbox único. O pump enche só os mailboxes vazios (um frame pode ter N referências) e o orçamento passou a `camFbKeepLatest(fbCount, viewers)` = `fb_count ≥ viewers + 2` (viewers + latest + DMA): a ≤SVGA (4 fbs) os 2 viewers cabem com cache de foto; a XGA+ (3 fbs) o cache de foto cede, por isso um snapshot a streamar pode responder 503 nesse caso — documentado. O anel do P4 (3 slots) já era writer + 2 pinned + 1 slack (`CAM_MAX_MJPEG_CLIENTS < CAM_STREAM_SLOTS`). Nativo `test_camera_stream_policy`: admissão passou a "2 sim, 3.º não" e a rota evicta zombies com 2 contados; +1 caso do orçamento (4/2→sim, 3/2→não, 3/1→sim, 2/1→não, tabela ≥ viewers+2) — 14/14. **Medição pós-OTA**: 2 viewers 10 min a 800×640, `minFreeHeap` > 60 KB e ambos > 5 fps; se falhar, o valor volta a 1 e este item diz porquê. Rollback = `CAM_MAX_MJPEG_CLIENTS 1`. | fixed in source — a medir na próxima OTA |
| CAM-103 (2026-11-29, sem bump/OTA) | **P7 do `docs/esp32-cam-mjpeg2sd-analise.md`: fps `auto` por modo (0 = segue o sensor).** `0` no config passou a significar "a taxa do sensor para o modo" (`cameraAutoFpsForPixels` em `camera_resolution.h`: QVGA 25, VGA 20, SVGA 15, XGA 10, UXGA+ 8), resolvida por `cameraFpsForMode()` e **ainda clampada** pelo tecto medido (`recommendedMaxFps` no S3, `cameraP4FpsMax` no P4 — a tabela nunca passa o tecto, só pode ser baixada). Os consumidores que precisam de um número (período do pump, AVI/`cameraRecordStart`, intervalo do dashcam, GOP do H.264, pacing do filler) passaram a usar `cameraEffectiveFps()`; `s_config.fps` guarda o 0 para que mudar de modo volte a resolver. Default de fábrica mudou de 12 para **0** (VGA passa a arrancar a 20 como o build de referência; QVGA 25, UXGA 8). API: status `fps` (efectivo) + `fpsAuto`; GET config `fps` (preferido, 0 = auto) + `fpsAuto` + `fpsEffective`; POST aceita `fps=0`. UI: slider desktop 0–30 com etiqueta `Auto (N)` (N vem do status e mantém-se correcto quando o modo muda) e opção `Auto (N)` no select da página `/m`. Sem mudança de layout. Nativo `test_camera_resolution` +2 casos (tabela por modo, incluindo 5MP e pixels=0; a tabela nunca excede o tecto). **Prova a VGA exige OTA**: esperado `fps=20` num POST `fps=0` a 640x480 e 25 a 320x240. Imagem `PAGES/desktop/camera.png` mantém-se válida para o build actual (a etiqueta `Auto` só aparece quando o firmware reportar `fpsAuto`); refrescar com a OTA. Setúbal | fixed in source — a medir na próxima OTA |
| CAM-104 (2026-11-29, sem bump/OTA) | **P8 do `docs/esp32-cam-mjpeg2sd-analise.md`: movimento a partir do JPEG, sem trocar pixformat (S3).** O amostrador trocava o sensor para `PIXFORMAT_GRAYSCALE` a `FRAMESIZE_96X96`, deitava um frame fora, tirava outro e restaurava o modo — dois frames e uma reconfiguração (~50-100 ms) por amostra, e por isso o detector era **pausado** com um viewer ligado (a reconfiguração rasgava o pipeline). Agora descodifica o JPEG que já existe (frame publicado quando há viewer, uma captura directa em idle) com `jpg2rgb565` na escala mais pequena que ainda cobre os 40×30 (`cameraJpegScaleShift` → 1/8; 800×600 → 100×75) e faz box-filter para o thumb (`cameraDownsampleRgb565`), tudo em `camera_motion_jpeg.h` (puro, nativo). Sem troca de formato, sem frame desperdiçado, e o tick de movimento deixou de ser saltado no `cameraLoop` durante o stream. O caminho P4 (UYVY) não foi tocado. Nativo novo `test_camera_motion_jpeg` 7 casos / 33 asserções (parse SOF0/SOF2, lixo/truncado/0×0, fill/RST/DHT antes do SOF, escolha de escala 800×600/320×240/96×96/64×48, luma RGB565, box 2×1 e 2×2, argumentos degenerados). **Bench .9 (build antiga, sem OTA):** com movimento ligado e viewer o stream entrega (319 KB/8 s) mas o `motionScore` fica congelado (37 durante ~5 s, mesmo com estímulo de brilho) — a regra antiga; um POST de config com viewer ligado voltou a **wedgar** o pipeline (CAM-96: `streamFrames=0`, snapshot 503) e um evento de movimento deixou um AVI `_MOT` (apagado no fim). Recuperado com stop/start; config reposta (800×600/q10/fps10, motion off, vflip/brilho/contraste 0). **A prova "detecção a disparar com viewer sem queda de fps" exige OTA.** | fixed in source — a medir na próxima OTA |
| CAM-105 (2026-11-29, sem bump/OTA) | **P9 do `docs/esp32-cam-mjpeg2sd-analise.md`: estado por push (WebSocket) em vez de poll de 5 s.** O `/camera` (desktop e `/m`) pedia `/api/camera/status` a cada 2-5 s — 12-30 pedidos/minuto na única tarefa AsyncTCP que também bombeia o MJPEG — e cada mudança de estado (Start/Stop/REC/viewer) aparecia até 5 s depois. Agora `pack_cam.h` liga `ENABLE_ASYNC_WEBSOCKET` e `ws_camera.h` serve `/ws/cam` com o **mesmo JSON** do HTTP (`cameraBuildStatusJson()`, extraído do handler para não haver duas formas): envia no connect, em qualquer mudança de `ready`/`fps`/`recording`/`clients`/auto-fps, e a **1 Hz enquanto `streamFrames` mexe** (o watchdog de stream congelado precisa do contador). As duas páginas passaram a consumir o push (`applyState`/`applyStatus`, o handler que o poll já usava); o poll ficou como rede de segurança e abranda (desktop 30 s, `/m` ~20 s) quando a socket está de pé, com reconexão a cada 5 s. O endpoint GRBL ficou condicionado a `ENABLE_GRBL==1` — sem isso a flag arrastava `grbl_web_api.h` para dentro do pack da câmara. Sem mudança visual: `PAGES/desktop/camera.png` continua válida. **Bench pós-OTA**: com o stream aberto, mudar REC/Start deve aparecer no pill em <200 ms e a página não deve emitir `/api/camera/status` a cada 5 s (só o heartbeat de 30 s). | `pack_cam.h`, `webpages/handlers_unified/ws_camera.h`, `camera_handler.{h,cpp}`, `web_routes_camera.cpp`, `ws_handler.h`, `loop_impl.h`, `page_camera_asset.cpp`, `page_cam_mobile_asset.cpp` | fixed in source — a medir na próxima OTA |
| CAM-106 (2026-11-30, sem bump/OTA) | **P10 do `docs/esp32-cam-mjpeg2sd-analise.md`: instrumentação igual à do build de referência.** Acrescentados ao `/api/camera/status` (e portanto ao push `/ws/cam`, que usa o mesmo `cameraBuildStatusJson`): `fbNullCount` (nome canónico do contador P2; `fbNull` fica como alias), `capIntervalP95Ms` (cauda da janela P3 — a média esconde o engasgo que o olho vê; helper puro `camPumpJitterP95` com insertion sort de 32 amostras), `memcpyUs` (µs médios da cópia do frame para o pacote do gravador — o caminho do stream é zero-copy desde o P4, esta é a cópia que resta) e `sdWriteMs` (ms médios de escrita SD por frame, do acumulador `s_ioWriteMsTotal` que já existia mas não saía). Bloco de paridade com os `wTime/fTime/dTime/oTime/cTime/Busy%` deles: `recOpenMs`/`recCloseMs` (open e header-rewrite+close medidos com `micros()`), `motionUs` (amostra de movimento, P8), `recFpsReal` (frames/segundos da sessão) e `busyPct` ((cópia+movimento+SD)/período do frame, tecto 100 — o SD é assíncrono, por isso perto de 100 significa cartão no limite, não captura parada). Doc do status subiu 2048→2560. Nativo `test_camera_stream_policy` +1 caso (p95 expõe a cauda que a média esconde; janela plana; stall descartado) — 15/15, 86 asserções. **Bench pós-OTA**: os quatro campos no JSON (`fbNullCount`, `capIntervalP95Ms`, `memcpyUs`, `sdWriteMs`) e não-zero com stream/gravação a correr. | fixed in source — a medir na próxima OTA |
| CAM-107 (2026-11-30, sem bump/OTA) | **P11 do `docs/esp32-cam-mjpeg2sd-analise.md`: política de qualidade explícita.** Removido o piso escondido de 18 em XGA+ (`computeJpegQuality` passou a identidade) — o slider mentia acima de ~1 MP e o custo real ficava invisível. Acrescentado o preset **Sensor** (q12, mantém o tamanho actual, fps no tecto do slider) na prateleira (S3 e tabelas P4/USB), com tooltip EN/PT (`camTipPresetSensor`); **Eco** fica o de menor custo (q24) e q20 o default. Tabela bytes/frame medida no .9 (uma execução por célula, pouca luz): QVGA 4 681/3 629, VGA 15 069/11 741, SVGA 21 463/19 342, XGA 29 256/28 487, UXGA 72 875/72 479 (q12/q20) — a diferença é +28% em VGA e **nula em XGA/UXGA**, que é onde o piso forçava q18. Medido no .9 com o bundle do preset (VGA, q12, fps20): **6,48 fps**, 15 069 B/frame. `PAGES/desktop/camera.png` passa a mostrar 7 botões em vez de 6: fica desactualizada até à OTA que levar o build (não há como capturá-la da board actual). | fixed in source — a medir na próxima OTA |
| CAM-108 (2026-11-30, sem bump/OTA) | **P4 do plano inicial: erro H.264 diagnosticável de 1 em 1 s + contador de NALs.** O CAM-77 já mostrava `h264EncFails`/`h264EncErr`, mas o log seguia contagem de frames (1.º erro + 1 em cada 100) e não havia forma de distinguir "encoder nunca chamado" de "chamado e com falha". Novos helpers puros `cameraH264EncLogDue()` (1.º erro + no máximo 1/s, seguro no wrap do `millis()`) e `cameraH264EncLogText()` (`err=<código> nals=<total> streak=<série>`), ligados ao wrapper: `p4H264NalCount()` conta os blobs com sucesso e o status expõe `h264Nals`. Nativo `test_camera_p4_h264` 23/23 (172 asserções, +3 casos: janela 1/s e wrap, texto do log com NALs, wiring em produção). **Bench na .18 via browser** (sem OTA): REC H.264 com 1 viewer → `00:15 | 0 fr`, `h264Diag:"ok"`, `h264EncFails:0`, heap a cair (50 KB/21 KB) e a placa ficou inalcançável por ~4 min e voltou noutro build (`fpsMax` 12, 1080p no `resList` — nenhuma OTA deste agente); sem NALs e sem erros, o contador novo identifica o caso. Config reposta (`rec_codec=0`, bitrate 2000, contentor raw), gravação e câmara paradas; build atual da .18 não tem este campo (medição final fica para a próxima OTA, a pedido). | fixed in source — sem OTA neste item |

---

## 12. Notes

- **Vision pill labels its own rate:** `visFpsX10` reports the PPA preprocess
  pass while no model is loaded (`preprocess N fps`) and inference once a
  `/CAM/VISION/model.espdl` exists (`infer N fps`) — the hook is armed by the
  mode alone, not by the model, so the path is provable without one. Count/Defect
  semantics still need a trained model (Fase 5 follow-up).
- **FPS below configured value** (e.g. 10 fps configured → ~5 fps reported): not a bug. The `streamFps` pill shows *actual* throughput. On ESP32-S3 the bottleneck is JPEG encode + async-TCP pump, not the sensor. Higher resolution or lower quality pushes more bytes per frame, worsening the bottleneck. The reported FPS is the real stream rate.
- **`streamFps` counts NEW frames only** (duplicate re-sends that keep the TCP ACK clock alive are not new content), rounded to nearest (`camera_stream_fps.h`, `StreamFpsWindow`). A wire that re-sends the same frame therefore reads lower than the send rate — 2.9 shows as 3, 0.9 as 1 (previously truncated to 2 and 0). High-res streams genuinely publish ~2–3 new frames/s (capture-bound); lowering the resolution raises it.
- **Sensor XCLK is API-only for now (P1 of `docs/esp32-cam-mjpeg2sd-analise.md`)**: `POST /api/camera/config xclk=20` persists and the next Start clocks the sensor at 20 MHz (`xclkActive` proves it), but there is **no control on the page yet** — adding one changes the layout, and the desktop image (`PAGES/desktop/camera.png`) can only be refreshed from a build running on the board, which needs the OTA this item does not have. The control ships together with that build (and the CAM-95 soak result decides whether 20 MHz ever becomes the default).

---

## 13. Source map

| Layer | File |
|---|---|
| Pack flags | `chatgpt/packs/pack_cam.h` |
| Engine | `chatgpt/src/camera_manager.{h,cpp}`, `camera_config.{h,cpp}`, `camera_resolution.h` (modes + fps cap + **XCLK policy P1** + **fb count P2**), `camera_stream_policy.h` (**viewer cap + pump gate + P3 period/jitter**), `camera_motion.{h,cpp}`, `camera_record.{h,cpp}`, `camera_record_naming.h`, `camera_pins.h`, `camera_sensor_map.h`, `camera_p4_h264.h`, `camera_p4_h264_enc.{h,cpp}` (Fase 1 T5), `camera_p4_vision.h`, `camera_p4_vision_rt.{h,cpp}` (Fase 5 T5) |
| Page | `chatgpt/src/webpages/assets/page_camera_asset.{h,cpp}` (`CAMERA_PAGE`) |
| Renderer | `chatgpt/src/webpages/renderers/camera_renderer.{h,cpp}` |
| API handlers | `chatgpt/src/webpages/handlers_unified/camera_handler.{h,cpp}` |
| Routes (WiFi) | `chatgpt/src/webpages/routes/web_routes_camera.{h,cpp}` |
| Push (P9) | `chatgpt/src/webpages/handlers_unified/ws_camera.h` (`/ws/cam`), `cameraBuildStatusJson()` in `camera_handler.cpp` |
| Ethernet | `chatgpt/src/ethernet_bootstrap_handlers.h` (status/config/photo/record + blocking stream), `ethernet_bootstrap_routes.h` |
| Loop wiring | `chatgpt/src/loop_impl.h:24` (`cameraMaybeAutoStart` + `cameraLoop`) |
| i18n | `chatgpt/src/languages/lang_en_ui.h`, `lang_pt_ui.h` (`cam*`) |
| Tests | `tests/native/test_camera_stream.cpp` (20 cases: non-blocking, multi-viewer, record-from-cache, fps clamp, **zero-copy pin/refcount**), `test_camera_stream_policy.cpp` (15 cases: viewer cap 2 + immediate 503 for the 3rd (P6), fb budget per viewer, **P10 cap-interval p95 exposes the tail the mean hides**, pump gate, MJPEG-only feed, **P3 pump period 1–30 fps, jitter window: regular sd=0 / alternating sd=10 / stall and duplicate ignored / 32-sample ring / millis wrap / isqrt**, **P5a filler wait 30 ms + duplicate pacing: no resend right after a send, one keepalive per period, forced at ≥ 2 periods, keepalive capped below the 500 ms poll**, degenerate fps), `test_camera_record_pump.cpp` (4 cases, P2: staging-pump gate/feed for MJPEG-no-viewer, 400 ms idle fallback with wrap and suppressors, production wiring), `test_camera_stream_slots.cpp` (8 cases: write-slot round-robin/skip-pinned/full-ring, newest-after-gen, ring shape, **P4 refcount table: insert/full-refusal/retain-release/last-release frees/latest+mailbox+reader sharing one buffer/reset**), `test_camera_p3_viewer_ring.cpp` (4 cases, P3: 2–3 slot shape vs viewer cap, slow-viewer pin never blocks the writer, generation hand-off with old pin alive, production ring wiring), `test_camera_resolution.cpp` (CAM-78 broken/usable modes, CAM-79 fps cap, CAM-86 1080p timing + selectable-but-not-advertised, override revert, **P1 XCLK clamp 10/16/20 + Hz conversion**, **P2 fb count 4/3/2/1 by pixels + PSRAM**, **P7 auto fps table QVGA 25 / VGA 20 / SVGA 15 / XGA 10 / UXGA 8 / 5MP / 0 px, and table always <= the clamp**), `test_camera_p4_timing_single_source.cpp` (5 cases, CAM-88: one ISP-timing table — macros are 2271/1199/81666700, derived 30 fps vs 31 for the old fitted pair, no `kP4CustomIspInfo`/`2416`/`1104` in code, one `isp` per row, `fmt.isp_info = &def.isp`), `test_camera_p4_h264.cpp` (23 cases: CAM-77 encode-failure diag/rate-limit/recovery + CAM-108 1/s error log with millis wrap, NAL-count log text, production wiring), `test_camera_p4_usb_isoc.cpp` (3 cases: the .18 measurement → `isoc:notfound`, zero-length behind hub → `isoc:zlen-hub` vs `isoc:zlen` on a root port, bad packet size/skip/idle tokens), `test_camera_p4_uvc.cpp` (5 cases: probe/commit sizes 26/34/48 + short-read clamp, landscape/cap filter, largest-first ordering, CAM-86 alt ladder narrowest-first + `open:<err>` diag), `test_camera_p4_isp.cpp` (4 cases: profile table, CCM rows sum to 1, wb_mode mapping, gamma rules), `test_camera_api.cpp` (21 cases: form + JSON parser, truthy, changed-flag, all clamp groups incl. framesize 0–24 + auto_mode + **xclk 10/16/20 → everything else 10** + motion_action **(0–2 SMTP / 0–1 no-SMTP)**, checkbox round-trip, nested motion JSON), `test_camera_motion_jpeg.cpp` (7 cases, P8: JPEG SOF parse, decoder scale choice, RGB565 luma + box filter), `test_camera_motion.cpp` (13 cases: sampling guard, ownership, cadence, action dispatch, timelapse next-in-secs), `test_camera_sensor.cpp` (15 cases: compiles the real `camera_sensor_map.h` — PID→name, PID→max framesize, framesize→pixel dims 0–24, clamp-down-to-max guard; capture-stall guard incl. **CAM-90 idle park** (never before a first frame, quiet window, decision throttling, millis wrap)), `test_camera_autostart.cpp` (15 cases: Task 3 boot hook latch/settle/ready-gating + `cameraArmAutoMode` default-fill + `cameraApplyConfig` persist-gating incl. max-clamp), `tests/web/test_camera.js` (109 cases: fmt helpers, presets incl. fixed fr values + **Eco**, resolution selector mapping + `applyMaxFrameSize` disable/clamp, **motion-action option filtering by email availability**, SD/photo/timelapse/aec2 + tlStop + tlInfo last path, poll, **adaptive `applyResListOpts`/`clampFpsSlider`/`framesizeField`, P4 per-sensor presets `getP4Preset`/`buildP4PresetBody`/`presetTitles**), `tests/packs/cam/test_real_cam.sh` (live curl audit: status/config/clamps/start/snapshot/stream-503/diff/photo/record/stop + restore), `tests/packs/cam/bench_stream_latency.py` (P5a/P5b decision bench: p50/p95 of `/api/camera/status` with a viewer attached at several fps, restores config and drains the slot — CAM-100/CAM-101) |
