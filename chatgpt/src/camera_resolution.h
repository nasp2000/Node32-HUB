#pragma once
// camera_resolution.h — pure-C "WxH" resolution parsing + OV5647 MIPI mode
// table + the sensor XCLK policy (P1: 10 / 16 / 20 MHz, default 10) and the
// DMA frame-buffer count (P2).
// Zero Arduino/ESP dependencies so native (doctest) tests can include
// it directly; the P4 firmware uses the same table as camera_p4_backend.cpp.
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Parse "WIDTHxHEIGHT" (e.g. "1920x1080"). Returns 1 on success, 0 otherwise.
// Rejects empty parts, non-digits, zeros and oversized values (>4096).
int cameraParseResolution(const char* s, uint16_t* w, uint16_t* h);

// OV5647 MIPI sensor modes (must match kP4CsiModes in camera_p4_backend.cpp).
// Fase 3 (Tarefa 5): 2592x1944 leads (high to low) as a STILLS-ONLY mode —
// the sensor register profile for full-res is still HW homework (see the
// kP4SensorFmts entry: null regs = clean refuse + revert), and video paths
// (stream/record/H.264 ≤1920 wide) never use it.
static const uint16_t kCamResModes[][2] = {
    {2592, 1944}, {1920, 1080}, {1280, 960}, {1280, 720}, {800, 1280}, {800, 800}, {800, 640},
};
#define CAM_RES_MODE_COUNT 7

// 1 when WxH is a known sensor mode, 0 otherwise.
static inline int cameraValidResolution(uint16_t w, uint16_t h) {
    for (int i = 0; i < CAM_RES_MODE_COUNT; i++) {
        if (kCamResModes[i][0] == w && kCamResModes[i][1] == h) return 1;
    }
    return 0;
}

// 1 when WxH is a stills-only size (wider than the video/H.264 ceiling of
// 1920): stream/record/H.264 must not run there; Photo (idle direct capture)
// may. 0 for all video-safe sizes.
static inline int cameraP4StillsOnly(uint16_t w, uint16_t h) {
    (void)h;
    return w > 1920 ? 1 : 0;
}

// Modes the table can describe but the P4 pipeline cannot actually run on this
// OV5647 bring-up:
//   1280x720 — RAW10 30 fps profile: capture stalls (CAM-62); every command
//              times out until the sensor is restarted.
// 1920x1080 used to be here too (CAM-78: init failed, "Not detected"). That is
// no longer true: with the register-table timing (CAM-88) and the idle park
// (CAM-90) it runs at 7.3-8.0 fps for one viewer and survives 24.6 min parked,
// so CAM-92 promoted it to a normal measured mode (fps cap 8). The size stays
// in kCamResModes regardless; only 1280x720 must never be offered.
static inline int cameraP4ModeBroken(uint16_t w, uint16_t h) {
    return (w == 1280 && h == 720);
}

// Portrait modes are a host hazard: capture stacks and players handle
// 800x1280 badly (non-standard portrait, rotated preview, some browsers drop
// the stream). The sensor mode stays in the table, but it is never advertised
// and never selected — the pump's UI is landscape.
static inline int cameraP4ModePortrait(uint16_t w, uint16_t h) {
    (void)h;
    return w == 800 && h == 1280 ? 1 : 0;
}

// Modes actually MEASURED on the .18 (2026-11-21, v1.120 + CAM-90): what a
// viewer may pick today.
//   1920x1080 — Full HD, ONE viewer only (7.3-8.0 fps measured, ~500 KB/frame,
//               22 Mbps; parked-stable for 24.6 min). Promoted from API-only
//               by CAM-92 at the owner's request.
//   1280x960  — HD, 10-12 fps measured
//   800x800   — safe/night default (11 fps measured, also the boot fallback)
//   800x640   — Eco/Fast (11.4 fps measured, the best per-byte rate)
// 2592x1944 (no register profile yet), 1280x720 (CAM-62 stall) and 800x1280
// (portrait, host hazard) are not offered at all.
static inline int cameraP4ModeMeasured(uint16_t w, uint16_t h) {
    return (w == 1920 && h == 1080) || (w == 1280 && h == 960) ||
           (w == 800 && h == 800) || (w == 800 && h == 640);
}

// 1 when the mode may be listed in resList / restored from a stored override.
// CAM-91: measured modes only — a size the table can describe but nobody has
// seen run (2592x1944 today) must not be advertised or replayed at boot.
// Q3: portrait is refused explicitly even if a future measurement adds one:
// non-standard portrait UVC modes crash some capture stacks/hosts (800x1280).
static inline int cameraP4ModeUsable(uint16_t w, uint16_t h) {
    return cameraP4ModeMeasured(w, h) && !cameraP4ModePortrait(w, h);
}

// --- 1920x1080 timing (CAM-86, unified by CAM-88) ---------------------------
// Numbers from the sensor REGISTER table: 0x380c/d = 2271, 0x380e/f = 1199 ->
// 81.6667 MHz / (2271*1199) = 30.0 fps. The old 2416 x 1104 pair matched no
// register value; it was fitted to 30 fps.
//
// These macros are the single source: the 1920x1080 row of kP4SensorFmts[]
// (camera_p4_backend.cpp) builds its isp_info from them, and that descriptor is
// what the sensor driver retains and the CSI/ISP pipeline is built with — so
// `sensorFmt` now reports hts=2271 vts=1199. Before CAM-88 the applied timing
// lived in a second table (kP4CustomIspInfo[]) that still carried 2416/1104,
// which is why a measured run streamed ~8.2 fps while the metadata said 30.
// Changing these is a behavioural change that needs a hardware run.
#define CAM_P4_1080P_HTS   2271
#define CAM_P4_1080P_VTS   1199
#define CAM_P4_1080P_PCLK  81666700u
#define CAM_P4_1080P_FPS   30

// Frame rate implied by a timing triple, rounded to the nearest integer.
static inline uint32_t cameraP4ModeFps(uint32_t pclk, uint16_t hts, uint16_t vts) {
    if (!pclk || !hts || !vts) return 0;
    const uint64_t den = (uint64_t)hts * (uint64_t)vts;
    const uint64_t tenths = ((uint64_t)pclk * 10ull + den / 2) / den;  // fps * 10
    return (uint32_t)((tenths + 5ull) / 10ull);                        // rounded
}

// Historical marker kept for API/test compatibility: CAM-86 opened 1920x1080
// as an API-only diagnostic. CAM-92 promoted it to a measured mode (it is in
// cameraP4ModeMeasured() and therefore in resList); this predicate still
// answers 1 for it so old callers keep working. Broken (720p stall) and
// portrait sizes remain refused outright.
static inline int cameraP4ModeExperimental(uint16_t w, uint16_t h) {
    return (w == 1920 && h == 1080) ? 1 : 0;
}

// 1 when a mode may be selected at all (advertised or experimental).
static inline int cameraP4ModeSelectable(uint16_t w, uint16_t h) {
    return cameraP4ModeUsable(w, h) || cameraP4ModeExperimental(w, h);
}

// MJPEG fps ceiling by LIVE pixel count (CAM-79, retuned by CAM-91, then P7).
// The larger modes keep their measured ceilings (12 at 1280x960, 8 at 1080p).
// P7/CAM-111 raises only the <=0.65 MP binning modes (800x640, 800x800 and
// equivalents) from 12 to 25: at ~11 fps delivered with the 12 cap it was not
// clear whether the cap or the pump/sensor was the limit. 25 removes the cap
// from that question; the published `streamFps` still reports what the box
// actually sustains (the .18 bench decides whether to keep it).
#define CAM_P4_FPS_CAP_SMALL        25    // <=0.65 MP: 800x640 / 800x800 (P7)
#define CAM_P4_FPS_CAP_LARGE        12    // 1280x960 (10-12 measured)
#define CAM_P4_FPS_CAP_1080P        8     // 1920x1080 (8.01 measured)
#define CAM_P4_SMALL_MODE_PIXELS    650000UL    // 800x800 = 640 000 px
#define CAM_P4_LARGE_MODE_PIXELS    1500000UL   // above this = 1080p class

static inline uint8_t cameraP4MjpegFpsCap(uint32_t pixels) {
    if (pixels == 0) return CAM_P4_FPS_CAP_LARGE;   // unknown geometry: stay conservative
    if (pixels > CAM_P4_LARGE_MODE_PIXELS) return CAM_P4_FPS_CAP_1080P;
    return (pixels <= CAM_P4_SMALL_MODE_PIXELS) ? CAM_P4_FPS_CAP_SMALL : CAM_P4_FPS_CAP_LARGE;
}

// Resolve the effective P4 MIPI output size. An explicit persisted mode wins;
// otherwise use the legacy framesize-derived size only if it is a real OV5647
// mode. Unsupported enum sizes fall back to safe 800x800.
// Returns 1 when the preferred/enum mode is supported, 0 when fallback was used.
// Safe boot geometry when a stored MIPI mode cannot be opened (CAM-109/P5).
// 800x800 is the HW-verified default and is always in resList, so a retry
// there cannot itself pick an unadvertised mode.
#define CAM_P4_SAFE_W 800
#define CAM_P4_SAFE_H 800

static inline void cameraP4SafeDims(uint16_t* w, uint16_t* h) {
    if (w) *w = CAM_P4_SAFE_W;
    if (h) *h = CAM_P4_SAFE_H;
}

// 1 when a failed boot init on a stored mode should be retried at the safe
// geometry and the bad override cleared. Only an explicitly stored, selectable
// MIPI mode qualifies: a legacy framesize guess has no saved size to clear,
// and a mode already at the safe size needs no second attempt.
static inline int cameraP4StoredModeRevertable(uint16_t w, uint16_t h) {
    return cameraP4ModeSelectable(w, h) &&
           !(w == CAM_P4_SAFE_W && h == CAM_P4_SAFE_H) ? 1 : 0;
}

static inline int cameraResolveP4OutputDims(uint16_t override_w, uint16_t override_h,
                                            uint16_t enum_w, uint16_t enum_h,
                                            uint16_t* out_w, uint16_t* out_h) {
    if (!out_w || !out_h) return 0;
    // CAM-87: only ADVERTISED modes may be restored from a persisted override.
    // The experimental 1920x1080 stays selectable through an explicit API call,
    // but a stored one must not be replayed at boot: measured on the .18 it
    // made the boot path hit "capture device open failed" and burn the camera
    // until the self-heal cleared the override.
    if (override_w && override_h && cameraP4ModeUsable(override_w, override_h)) {
        *out_w = override_w;
        *out_h = override_h;
        return 1;
    }
    // CAM-91: the legacy framesize enum may not smuggle in a mode that is no
    // longer offered (800x1280 portrait used to pass through here, and
    // 2592x1944 has no register profile).
    if (cameraP4ModeUsable(enum_w, enum_h)) {
        *out_w = enum_w;
        *out_h = enum_h;
        return 1;
    }
    *out_w = 800;
    *out_h = 800;
    return 0;
}

// --- Sensor XCLK (P1, docs/esp32-cam-mjpeg2sd-analise.md §4) ----------------
// XCLK is the DVP pixel clock the S3 sensor is fed; it bounds the frame rate
// for a given framesize. The reference build runs it at 20 MHz (README, OV2640
// a 20 MHz: VGA 20 fps) while this board has run 10 MHz since CAM-40 and
// measured VGA ~13 at the same size — the missing factor ~1.5-2.
//
// 10 MHz stays the DEFAULT: the value is opt-in and must be proven on a real
// board first (a silent dual-core freeze was correlated with 20 MHz while
// Wi-Fi STA runs, which is why the clock was pinned in the first place).
//
// Only the documented steps are accepted; everything else — 0 = "auto", a stale
// value from a newer build, a crafted POST — resolves to the default instead of
// clocking the sensor at some odd rate. 16 MHz is the middle step: it still
// divides 80 MHz exactly (80/5) and is the first thing to try on a board that
// shows instability at 20.
#define CAM_XCLK_MIN_MHZ     10
#define CAM_XCLK_MAX_MHZ     20
#define CAM_XCLK_DEFAULT_MHZ 10

static inline uint8_t cameraXclkClampMhz(int mhz) {
    if (mhz == 16 || mhz == 20) return (uint8_t)mhz;
    return CAM_XCLK_DEFAULT_MHZ;   // covers 10, 0 and every invalid value
}

// Hz for camera_config_t.xclk_freq_hz (esp_camera takes an integer Hz value).
static inline uint32_t cameraXclkHz(uint8_t mhz) {
    return (uint32_t)cameraXclkClampMhz((int)mhz) * 1000000UL;
}

// Next lower documented step after a failed esp_camera_init (0 = chain end).
// 20 -> 16 -> 10: a board that cannot init at 20 keeps streaming at the middle
// step or the safe default instead of failing camera start outright.
static inline uint8_t cameraXclkFallback(uint8_t mhz) {
    const uint8_t clamped = cameraXclkClampMhz((int)mhz);
    if (clamped > 16) return 16;
    if (clamped > 10) return 10;
    return 0;
}

// --- DMA frame buffers (P2, docs/esp32-cam-mjpeg2sd-analise.md §4) ----------
// esp_camera keeps N decoded buffers in a queue; with CAMERA_GRAB_LATEST the
// consumer always gets the newest one. One buffer means fb_get() *is* the
// capture (it blocks until the sensor finishes a frame), so the pump loses its
// slack and a slow encode/consumer shows up as missing frames. The reference
// build runs 4 buffers; we ran 2-3 at ≥VGA and 1-2 at ≥XGA.
//
// The count is a memory trade, not a rate: each buffer is roughly one JPEG of
// the sensor's geometry, so the XGA+ class only gets 3 when PSRAM has room.
// `freePsram` is the value seen at init, BEFORE any buffer exists.
//
//   no PSRAM           -> 1  (DRAM only: one buffer, the safe minimum)
//   <= SVGA (480 k px) -> 4
//   >= XGA  (786 k px) -> 3 when free > 5 MB, else 2
//
// The gap between SVGA and XGA holds no sensor mode, so `> SVGA px` is the
// exact boundary of the documented rule.
#define CAM_FB_COUNT_DRAM       1
#define CAM_FB_COUNT_SMALL      4
#define CAM_FB_COUNT_LARGE      3
#define CAM_FB_COUNT_LARGE_LOW  2
#define CAM_FB_SMALL_MAX_PIXELS (800UL * 600UL)
#define CAM_FB_PSRAM_MIN_LARGE  (5UL * 1024UL * 1024UL)

static inline uint8_t cameraFbCount(uint32_t pixels, int psramAvailable,
                                    uint32_t freePsram) {
    if (!psramAvailable) return CAM_FB_COUNT_DRAM;
    if (pixels <= CAM_FB_SMALL_MAX_PIXELS) return CAM_FB_COUNT_SMALL;
    return (freePsram > CAM_FB_PSRAM_MIN_LARGE) ? CAM_FB_COUNT_LARGE
                                                : CAM_FB_COUNT_LARGE_LOW;
}

#ifdef __cplusplus
}
#endif

// --- P7: fps "auto" (sensor rate per mode) ---------------------------------
// `fps = 0` in the config means "follow the mode", not "1 fps": the UI shows
// "Auto (N)" and the firmware runs N. These are OUR measured/target rates per
// framesize class (the reference build starts a VGA board at 20 fps and ours
// started at 12, which made the product look slower than it is).
// The board clamp (cameraClampFps / cameraP4FpsMax) still wins afterwards, so
// an auto value can only be lowered, never pushed past the measured ceiling.
static inline uint8_t cameraAutoFpsForPixels(uint32_t pixels) {
    if (pixels == 0) return 15;                        // unknown geometry
    if (pixels <= 320UL * 240UL) return 25;            // QVGA
    if (pixels <= 640UL * 480UL) return 20;            // VGA
    if (pixels <= 800UL * 600UL) return 15;            // SVGA
    if (pixels <= 1024UL * 768UL) return 10;           // XGA
    return 8;                                          // UXGA and above
}

// --- CAM-109: init mode (the driver sizes its DMA buffers at init) ----------
// esp_camera allocates the frame buffers (and their receive size) inside
// esp_camera_init() from frame_size. set_framesize() later only changes the
// sensor: a frame LARGER than the one opened at init does not fit the DMA
// buffers and the pipeline produces nothing (measured: UXGA after an 800x600
// init = 0 frames in 12 s, fb_get returning NULL).
//
// The reference build avoids this by opening the camera at its LARGEST mode and
// switching DOWN to the requested one. We do the same, capped so a board with
// little PSRAM keeps its current behaviour.
typedef enum {
    CAM_INIT_KEEP_REQUESTED = 0,  // no PSRAM (one DRAM buffer) or unknown
    CAM_INIT_CAP_VGA        = 1,  // tight PSRAM: VGA is the ceiling
    CAM_INIT_SENSOR_MAX     = 2,  // open at the sensor's largest mode
} CamInitMode;

static inline CamInitMode cameraInitMode(int psramAvailable, uint32_t freePsram) {
    if (!psramAvailable) return CAM_INIT_KEEP_REQUESTED;
    if (freePsram < (3UL * 1024UL * 1024UL)) return CAM_INIT_CAP_VGA;
    return CAM_INIT_SENSOR_MAX;
}
