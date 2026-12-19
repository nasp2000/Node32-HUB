// camera_manager.cpp — ESP32 camera initialisation and frame management.

#include "camera_manager.h"

#include "feature_flags.h"
#if ENABLE_CAMERA==1

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "camera_pins.h"    // validates that CAM_PIN_* are defined by board_pins.h
#include "camera_config.h"
#include "camera_sensor_map.h"
#include "camera_resolution.h"
#include "camera_capture_guard.h"  // stall/photo-fallback pure logic (CAM-62/64)
#include "camera_stream_fps.h"  // rolling-FPS window (pure, rounded)
#include "camera_stream_policy.h"  // viewer cap + pump/feed decisions (pure)
#include "camera_p4_isp.h"         // CAM-84 ISP colour profiles (pure data + mapping)
#include "camera_stream_slots.h"   // MJPEG slot ring selection (pure)
#include "direct_log.h"
#include "feature_flags.h"
#if ENABLE_SDCARD==1
#include "camera_record.h"  // AVI recording + timelapse tick (Phase 2)
#endif
#include "camera_motion.h"  // Motion detection (Phase 3)
#include "log.h"            // LogLevel (INFO/WARN/ERROR)
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
#include "camera_p4_backend.h"    // Fase 1: raw UYVY tap (WithRaw) + geometry
#include "camera_p4_h264_enc.h"   // Fase 1: HW H.264 encode (stub off-esp32p4cam)
#include "camera_p4_vision_rt.h"  // Fase 5: vision task mirror (stub off-P4)
#endif

// Camera status/error messages MUST reach the Web Serial Monitor (AGENTS
// logging rule): camLog() only hits Serial+Telnet, which left P4
// camera failures invisible remotely. camLog() goes Serial + Telnet + monitor
// and bypasses the identical-message dedup so repeats still show.
extern void sendVirtualMessage(const String &msg, int msgType, bool alreadyFormatted, bool bypassDedup);
static void camLog(const String &msg, int level = INFO) {
    sendVirtualMessage(msg, level, false, true);
}

// Module-private state — all static to avoid polluting global scope.
static bool         s_ready        = false;
static bool         s_streamActive = false;
static CameraConfig s_config       = {};
static bool         s_configLoaded = false;
static volatile bool s_initInProgress = false;
static TaskHandle_t  s_initTaskHandle = nullptr;
// P1: sensor XCLK the driver is actually running (MHz), 0 = not clocking / N/A.
// The saved preference may differ between a POST and the next camera start.
static uint8_t       s_activeXclkMhz = 0;
// P2: DMA buffers the driver was opened with (0 = not initialised) and the
// lifetime count of fb_get() calls that came back empty. A rising counter with
// delivered fps below the requested rate is exactly the starvation the extra
// buffers are meant to remove, so the status publishes both.
static uint8_t       s_activeFbCount = 0;
static volatile uint32_t s_fbNullCount = 0;
// P7: the rate the pump really runs. `s_config.fps` is the stored preference
// (0 = auto = follow the mode); this is always a concrete 1..30 value and is
// what every consumer must use.
static uint8_t       s_effectiveFps = 12;
// P3: capture cadence window (inter-frame interval mean/stddev) and the
// dedicated pump task handle (nullptr = creation failed, loop() keeps pumping).
static CamPumpJitter s_pumpJitter = {};

// Init/stop serialisation. cameraBeginAsync() runs on the loop task
// (boot auto-start) AND the HTTP task (page Start button) on different cores:
// a plain volatile check-then-set allowed TWO CamInit tasks into
// esp_camera_init() concurrently, smashing the driver queues (cam_task
// LoadProhibited in xQueueGenericSend). A spinlock makes check+set atomic.
// Held only for flag flips — never across driver calls.
static portMUX_TYPE s_camMux = portMUX_INITIALIZER_UNLOCKED;

// Forward declaration (defined below cameraBegin; also part of the public API).
void cameraArmAutoMode();
void cameraLampApply(uint8_t level);
// P3: capture task, created once per boot from the first successful init.
static void ensureCameraPumpTask();
// P7: resolve the stored fps preference (0 = auto) into a concrete rate. Defined
// next to cameraClampFps(), needed by ensureConfigLoaded() far above it.
static uint8_t cameraFpsForMode(uint8_t requested, framesize_t fs);

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
// Fase 1 (Tarefa 5): file-scope staging ctx so the raw UYVY writer can be a
// plain function pointer (CameraP4ChunkWriter takes no captures).
struct P4LoopStageCtx { uint8_t* dst; size_t off; size_t cap; bool ovf; };
static void cameraP4StageWriter(const uint8_t* data, size_t len, void* c) {
    P4LoopStageCtx* s = (P4LoopStageCtx*)c;
    if (!s || !s->dst) return;
    if (s->off + len > s->cap) { s->ovf = true; return; }
    memcpy(s->dst + s->off, data, len);
    s->off += len;
}
#endif

// Stream frame cache — decouples camera capture (core 1 / loop) from TCP send (core 0 / AsyncTCP).
// cameraLoop() pre-captures frames into s_streamCache; the MJPEG callback reads from it.
// This prevents esp_camera_fb_get() and memcpy from blocking the AsyncTCP task on core 0,
// which would otherwise stall all other HTTP/TCP processing ("everything becomes inaccessible").
// Slot ring (CAM-76): one contiguous PSRAM block split into CAM_STREAM_SLOTS
// equal slots. The writer publishes into the next slot with no reader pinned,
// so a slow viewer no longer freezes the publish path (v1.120 bailed out
// whenever ANY viewer was sending, which is what made a second viewer fatal).
// Allocation stays in ONE ps_malloc: repeated per-slot reallocs were a PSRAM
// fragmentation source (CAM-52).
static uint8_t*        s_streamCache      = nullptr;   // ring base
static size_t          s_streamCacheSize  = 0;         // total bytes allocated
static size_t          s_streamSlotCap    = 0;         // bytes per slot
static size_t          s_slotLen[CAM_STREAM_SLOTS] = {0};
static uint32_t        s_slotGen[CAM_STREAM_SLOTS] = {0};
static int             s_slotRefs[CAM_STREAM_SLOTS] = {0};  // readers sending from it
static int             s_publishCursor    = -1;        // last slot published into
static volatile bool   s_streamCacheValid = false;     // at least one slot holds a frame
static SemaphoreHandle_t s_streamCacheMux = nullptr;
// Last publish timestamp (millis): photo fallback serves the cached frame
// only while it is younger than PHOTO_CACHE_MAX_AGE_MS (CAM-64).
static volatile uint32_t s_cachePublishMs = 0;

static uint32_t s_lastStreamCaptureMs = 0;  // throttle pre-capture to configured fps
static uint8_t*  s_p4RawSolo = nullptr;       // H.264-only UYVY stage (no stream)
static size_t    s_p4RawSoloCap = 0;
static uint32_t  s_lastH264PumpMs = 0;
// Last time cameraLoop()'s staging pump handed a frame to the MJPEG recorder.
// cameraRecordTick()'s idle pump uses this as a fallback heartbeat: while the
// staging pump is feeding, the recorder must not run a second capture.
static volatile uint32_t s_lastPumpFeedMs = 0;

// P0 diag (T5): delivery counters to prove "freeze = publish not reaching
// viewer" vs "viewer not pinning". Monotonic per stream session (reset on
// start). Diagnostic only — no logic change.
static volatile uint32_t s_diagPubOk    = 0;
static volatile uint32_t s_diagPubDrop  = 0;
static volatile uint32_t s_diagPinOk    = 0;
static volatile uint32_t s_diagPinEmpty = 0;
static volatile uint32_t s_diagResend   = 0;

// Binary semaphore — posted by cameraLoop() after each cache update.
// Stream consumers (MJPEG viewers, recorder, vision) sleep until a new frame arrives.
static SemaphoreHandle_t s_frameSema = nullptr;

// Rolling FPS counter — incremented by cameraStreamFrameSent(), read by cameraStreamFps().
// Uses a generation counter to avoid double-counting when the same cached frame is sent twice.
static StreamFpsWindow s_fpsWin = {0, 0, 0};
static uint32_t       s_fpsLastGen      = 0;
static uint32_t       s_cacheGen        = 0;
static uint32_t       s_framesSentTotal = 0;  // monotonic MJPEG frames served

#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4 != 1
// ── Refcounted frames (P4, S3 path) ─────────────────────────────────────────
// The driver's own JPEG buffers are handed to the readers; nothing is copied
// into the ring above (which does not even get allocated here). `s_fbRefs` is
// the pure bookkeeping (camera_stream_slots.h), `s_fbPtr` maps a table slot to
// the frame, `s_latestSlot` is the retained newest frame (photo cache / one-shot
// readers) and `s_mailboxSlot[]` one pending frame PER VIEWER (P6: the count is
// CAM_MAX_MJPEG_CLIENTS, so a slow viewer cannot starve the other one).
// Publish fills only the empty mailboxes; a pin takes any pending mailbox over
// (or retains the latest) and the last release returns the buffer to the driver
// with esp_camera_fb_return() — from whichever task dropped the last reference,
// which esp32-camera supports (its fb pool is a queue; the reference build does
// the same from the streaming task).
static CamFbRefTable    s_fbRefs;
static camera_fb_t*     s_fbPtr[CAM_FB_REF_SLOTS] = {nullptr};
static int              s_latestSlot  = -1;
static int              s_mailboxSlot[CAM_MAX_MJPEG_CLIENTS];
static uint32_t         s_mailboxGen[CAM_MAX_MJPEG_CLIENTS];
static volatile uint8_t s_fbHeldNow   = 0;   // diagnostics: frames held now

// Mailbox slots are "empty" at -1; a static array would start at 0, which is a
// valid table slot, so the empty state is set explicitly at init/session start.
static void camFbResetMailboxes() {
    for (int m = 0; m < CAM_MAX_MJPEG_CLIENTS; m++) {
        s_mailboxSlot[m] = -1;
        s_mailboxGen[m] = 0;
    }
}

// The table is tiny and touched from two cores (pump on core 1, reader on
// core 0/AsyncTCP), so it is guarded by a spinlock: the critical sections do
// bookkeeping only — esp_camera_fb_return() always happens OUTSIDE, which also
// means a release can never be lost to a lock timeout (a lost release would
// leak a driver buffer and starve the camera permanently).
static portMUX_TYPE s_fbMux = portMUX_INITIALIZER_UNLOCKED;

// Drop one reference. Returns the frame when this was the last holder (the
// caller returns it to the driver outside the critical section). Ported from
// the reference build's releaseCapturedFrameRefLocked(), same contract.
static camera_fb_t* camFbReleaseLocked(int slot) {
    if (!camFbRefValid(&s_fbRefs, slot)) return nullptr;
    if (camFbRefRelease(&s_fbRefs, slot) != 0) return nullptr;
    camera_fb_t* fb = s_fbPtr[slot];
    s_fbPtr[slot] = nullptr;
    if (s_latestSlot == slot) s_latestSlot = -1;
    for (int m = 0; m < CAM_MAX_MJPEG_CLIENTS; m++) {
        if (s_mailboxSlot[m] == slot) { s_mailboxSlot[m] = -1; s_mailboxGen[m] = 0; }
    }
    s_fbHeldNow = camFbRefHeld(&s_fbRefs);
    return fb;
}

// Drop one reference by table slot (viewer unpin / one-shot reader release).
static void camFbReleaseSlot(int slot) {
    camera_fb_t* done = nullptr;
    portENTER_CRITICAL(&s_fbMux);
    done = camFbReleaseLocked(slot);
    portEXIT_CRITICAL(&s_fbMux);
    if (done) esp_camera_fb_return(done);
}

// Publish a captured frame: retain it for the readers that can take it now,
// then drop the publish's own reference. Takes care of the frame — the caller
// must NOT return it (not even on failure).
static void camFbPublish(camera_fb_t* fb, uint32_t nowMs) {
    if (!fb) return;
    camera_fb_t* ret1 = nullptr;
    camera_fb_t* ret2 = nullptr;
    camera_fb_t* ret3 = nullptr;
    bool handed = false;
    int slot = -1;

    portENTER_CRITICAL(&s_fbMux);
    slot = camFbRefInsert(&s_fbRefs);
    if (slot >= 0) {
        s_fbPtr[slot] = fb;
        s_cacheGen++;
        const uint32_t gen = s_cacheGen;

        // 1) Photo cache ("latest", one-shot readers). Kept when buffer budget
        // allows it (viewers + latest + 1 DMA <= fb_count). Also used as pin()
        // fallback when a mailbox handoff is missed (P1 T5). On S3 with
        // fb_count==3/viewers==1 this is false — so the mailbox replace below
        // is the critical stall fix, and pin() falls back to latest only when
        // it was actually kept.
        const bool keepLatest = camFbKeepLatest(s_activeFbCount, CAM_MAX_MJPEG_CLIENTS);
        if (keepLatest) camFbRefRetain(&s_fbRefs, slot);
        int oldLatest = s_latestSlot;
        s_latestSlot = keepLatest ? slot : -1;

            // 2) One mailbox per viewer. Fill when empty; when full, REPLACE with the
        // newer frame so a slow/stuck viewer never blocks progress (it gets the
        // latest on next pin, not a stale frame). This also breaks the S3 stall
        // where mailbox stayed full, publish kept dropping, and delivery froze
        // (P0/P1 T5: streamFrames stuck, fbHeld=2, capture healthy). The publish
        // ref makes the new slot safe to retain even if we release the old one.
        for (int m = 0; m < CAM_MAX_MJPEG_CLIENTS; m++) {
            const int oldMb = s_mailboxSlot[m];
            if (oldMb < 0) {
                camFbRefRetain(&s_fbRefs, slot);
                s_mailboxSlot[m] = slot;
                s_mailboxGen[m] = gen;
                handed = true;
            } else if (oldMb == slot) {
                s_mailboxGen[m] = gen;   // same slot: just refresh gen
                handed = true;
            } else if (oldMb != oldLatest) {
                // Replace stale/undrained mailbox frame with the newer one.
                // Real S3 stall case: keepLatest is false => oldLatest == -1, so the
                // mailbox fills then drops forever while the viewer is mid-send.
                // Replacing keeps the newest frame pending and guarantees progress.
                camFbRefRetain(&s_fbRefs, slot);
                s_mailboxSlot[m] = slot;
                s_mailboxGen[m] = gen;
                handed = true;
                camera_fb_t* r = camFbReleaseLocked(oldMb);
                if (r) {
                    if (!ret2) ret2 = r; else if (!ret1) ret1 = r; else ret3 = r;
                }
            }
            // oldMb == oldLatest: same slot carries latest+mailbox refs; skip
            // replace to avoid double-release. One-cycle staleness at most, and
            // this case only occurs when keepLatest is true.
        }

        s_streamCacheValid = true;
        s_cachePublishMs = nowMs;

        // 3) The publish's own reference. If nothing above took the frame it
        // is freed here (nothing to show, nothing leaked).
        ret1 = camFbReleaseLocked(slot);
        if (oldLatest >= 0 && oldLatest != slot) ret2 = camFbReleaseLocked(oldLatest);
        s_fbHeldNow = camFbRefHeld(&s_fbRefs);
    }
    portEXIT_CRITICAL(&s_fbMux);

    if (slot < 0) esp_camera_fb_return(fb);   // table full: drop, never leak
    if (ret1) esp_camera_fb_return(ret1);
    if (ret2) esp_camera_fb_return(ret2);
    if (ret3) esp_camera_fb_return(ret3);
    if (handed) { s_diagPubOk++; xSemaphoreGive(s_frameSema); }
    else s_diagPubDrop++;
}

// Release everything held (session stop / camera stop): every frame goes back
// to the driver, otherwise the next capture finds no free buffer.
static void camFbDropAll() {
    camera_fb_t* ret[CAM_FB_REF_SLOTS] = {nullptr};
    portENTER_CRITICAL(&s_fbMux);
    for (int i = 0; i < CAM_FB_REF_SLOTS; i++) {
        // Force every outstanding reference down: a stop must not leave the
        // driver without buffers (a viewer still mid-send would see a torn
        // frame, never a crash — and it is about to be closed anyway).
        while (camFbRefValid(&s_fbRefs, i)) ret[i] = camFbReleaseLocked(i);
    }
    camFbRefReset(&s_fbRefs);
    s_latestSlot = -1;
    camFbResetMailboxes();
    s_fbHeldNow = 0;
    portEXIT_CRITICAL(&s_fbMux);
    for (int i = 0; i < CAM_FB_REF_SLOTS; i++) {
        if (ret[i]) esp_camera_fb_return(ret[i]);
    }
}
#endif // !TARGET_BOARD_P4

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
// P4 idle-capture slot (perf): one persistent PSRAM buffer replaces the two
// ps_malloc (staging + exact copy) and the extra full-frame memcpy the idle
// path used to do per frame — photo, MJPEG recording while idle and the
// motion best-frame grab all come through cameraCaptureFrame(). Single
// occupancy: while the slot is busy a caller falls back to a one-off buffer,
// so a concurrent photo never waits on the recorder's frame.
struct P4CapSlot {
    uint8_t* buf    = nullptr;
    size_t   cap    = 0;
    bool     inUse = false;
};
static P4CapSlot        s_capSlot;
static SemaphoreHandle_t s_capSlotMux = nullptr;

// Recycle a pooled (slot) frame: free the occupancy and the small fb struct.
// Never frees the slot buffer — that stays for the next frame.
static void p4CapSlotReleaseFrame(camera_fb_t* fb) {
    if (s_capSlotMux && xSemaphoreTake(s_capSlotMux, pdMS_TO_TICKS(5)) == pdTRUE) {
        if (fb && fb->buf == s_capSlot.buf) s_capSlot.inUse = false;
        xSemaphoreGive(s_capSlotMux);
    }
    if (fb) free(fb);
}
#endif // TARGET_BOARD_P4

static void ensureConfigLoaded() {
    if (s_configLoaded) return;
    cameraConfigLoad(s_config);
    s_configLoaded = true;
    s_effectiveFps = cameraFpsForMode(s_config.fps, s_config.framesize);
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    // Fase 5: boot mirror — persisted vision mode arms the task hook.
    p4VisionSetMode(s_config.vision_mode);
    p4VisionSetThresh(s_config.vision_thresh);
#endif
}

static framesize_t clampFrameSize(framesize_t fs) {
    // Values below the smallest supported frame collapse to VGA (safe floor).
    if ((int)fs < (int)FRAMESIZE_96X96) return FRAMESIZE_VGA;
    // Values above the detected sensor's max are clamped DOWN to that max
    // (e.g. picking 5MP on an OV3660 gives QXGA, not a jarring VGA drop).
    int maxFs = cameraDetectedMaxFrameSize();
    if ((int)fs > maxFs) return (framesize_t)maxFs;
    return fs;
}

static uint8_t computeFbCount(framesize_t fs) {
    // P2: the count is a memory trade, decided in one place (cameraFbCount in
    // camera_resolution.h, native-tested): 4 at <= SVGA, 3 at XGA+ when PSRAM
    // still has > 5 MB free, else 2, and 1 without PSRAM at all.
    // Spend PSRAM on DMA buffers to keep internal heap free and the
    // GRAB_LATEST pipeline smooth (the reference build runs 4). Heaps stay
    // roomy for WiFi/TLS/SMTP stacks, which is where the speed comes from.
    if (!psramFound()) return CAM_FB_COUNT_DRAM;
    uint16_t w = 640, h = 480;
    cameraSensorFrameSizeDims((uint8_t)fs, w, h);
    return cameraFbCount((uint32_t)w * (uint32_t)h, 1, (uint32_t)ESP.getFreePsram());
}

static uint8_t recommendedMaxFps(framesize_t fs) {
    if ((int)fs >= (int)FRAMESIZE_XGA) return 10;
    if (fs == FRAMESIZE_SVGA) return 15;
    if (fs == FRAMESIZE_VGA) return 20;
    return 25;
}

// P7: resolve the stored preference into a real rate. `0` means "auto": the
// per-mode table in camera_resolution.h, then the board clamp (which on the P4
// follows the live geometry/source and therefore must run after it is up).
static uint8_t cameraFpsForMode(uint8_t requested, framesize_t fs) {
    uint8_t base = requested;
    if (base == 0) {
        uint16_t w = 640, h = 480;
        cameraSensorFrameSizeDims((uint8_t)fs, w, h);
        base = cameraAutoFpsForPixels((uint32_t)w * (uint32_t)h);
    }
    if (base == 0) base = 1;
    return cameraClampFps(fs, base);
}

uint8_t cameraClampFps(framesize_t fs, uint8_t requested) {
    if (requested < 1) return 1;
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    // P4: the stored framesize enum is the legacy boot mode, not the live
    // geometry (a 720p session keeps framesize=6), so deriving the ceiling
    // from it caps the wrong thing — a stale FHD enum silently capped 15 fps
    // to 10. The P4 backend owns its own per-source ceiling.
    uint8_t p4Max = cameraP4FpsMax();
    return (requested > p4Max) ? p4Max : requested;
#else
    uint8_t maxFps = recommendedMaxFps(clampFrameSize(fs));
    return (requested > maxFps) ? maxFps : requested;
#endif
}

static uint8_t computeJpegQuality(framesize_t fs, uint8_t requestedQuality) {
    // P11: no hidden floor. The old code silently raised any quality below 18 to
    // 18 at XGA and above, which made the slider lie above ~1 MP and hid the real
    // cost of asking for a better JPEG (the bench in PAGES/camera.md shows XGA
    // q12 and q20 producing the same bytes/frame precisely because both ran at
    // 18). The sensor is told exactly what was asked; the price is now visible in
    // the status instrumentation (P10) and in the 'Sensor' preset, which picks
    // q12 on purpose when frame rate is the goal.
    (void)fs;
    return requestedQuality;
}

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
// setSensorFrameSizeWithFallback: S3-only (needs sensor_t). P4 resolution
// switches go through cameraP4SetResolution() in applyConfigToSensor().
#else
static bool setSensorFrameSizeWithFallback(sensor_t* s, framesize_t requested, framesize_t& applied) {
    if (!s) return false;
    const framesize_t candidates[] = {
        clampFrameSize(requested),
        FRAMESIZE_SXGA,
        FRAMESIZE_XGA,
        FRAMESIZE_SVGA,
        FRAMESIZE_VGA,
        FRAMESIZE_QVGA
    };
    for (size_t i = 0; i < sizeof(candidates)/sizeof(candidates[0]); i++) {
        bool duplicate = false;
        for (size_t j = 0; j < i; j++) {
            if (candidates[j] == candidates[i]) { duplicate = true; break; }
        }
        if (duplicate) continue;
        if (s->set_framesize(s, candidates[i]) == 0) {
            applied = candidates[i];
            return true;
        }
    }
    return false;
}
#endif // !TARGET_BOARD_P4

// Apply the in-memory config struct to the sensor registers.
// Safe to call after esp_camera_init(); no-op if sensor unavailable.
static bool applyConfigToSensor(const CameraConfig& cfg, framesize_t* appliedFrameSize = nullptr) {
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    // P4 (ESPVideo backend): resolution + quality + flip are live-settable.
    // Picture knobs without an ESPVideo equivalent are persisted no-ops.
    framesize_t appliedFs = clampFrameSize(cfg.framesize);
    uint16_t w = 640, h = 480;
    const bool hasRes = (cfg.p4_res_w > 0 && cfg.p4_res_h > 0);
    if (hasRes && (cfg.source == CAM_P4_SRC_MIPI || cfg.source == CAM_P4_SRC_USB)) {
        // Explicit pick from the resolution selector (persisted). CAM-83: the
        // USB source has its own advertised modes, so its pick is honoured too.
        w = cfg.p4_res_w; h = cfg.p4_res_h;
    } else if (cfg.source == CAM_P4_SRC_USB) {
        // No pick: keep the negotiated size. Deriving it from the legacy
        // framesize enum reopened the webcam at 640x480 on every quality/fps
        // change (and threw away the best mode CAM-83 had selected).
        cameraP4ActualDims(w, h);
        if (!w || !h) { w = 640; h = 480; }
    } else {
        cameraSensorFrameSizeDims((uint8_t)appliedFs, w, h);
    }
    if (!cameraP4SetResolution(w, h)) return false;
    if (appliedFrameSize) *appliedFrameSize = appliedFs;
    cameraP4SetQuality(computeJpegQuality(appliedFs, cfg.quality));
    cameraP4SetFlip(cfg.hmirror, cfg.vflip);
    // CAM-84: wb_mode picks the ISP colour profile (the page already has the
    // selector); applying it here makes the change visible without a restart.
    if (cfg.source == CAM_P4_SRC_MIPI) {
        cameraP4IspApply(cameraIspProfileForWbMode(cfg.wb_mode));
    }
    return true;
#else
    sensor_t* s = esp_camera_sensor_get();
    if (!s) return false;
    framesize_t appliedFs = clampFrameSize(cfg.framesize);
    if (!setSensorFrameSizeWithFallback(s, cfg.framesize, appliedFs)) {
        return false;
    }
    if (appliedFrameSize) *appliedFrameSize = appliedFs;
    s->set_quality(s, computeJpegQuality(appliedFs, cfg.quality));
    s->set_brightness(s, cfg.brightness);
    s->set_contrast(s, cfg.contrast);
    s->set_saturation(s, cfg.saturation);
    s->set_hmirror(s, cfg.hmirror ? 1 : 0);
    s->set_vflip(s, cfg.vflip ? 1 : 0);
    s->set_gainceiling(s, (gainceiling_t)cfg.gainceiling);
    s->set_whitebal(s, cfg.awb ? 1 : 0);
    s->set_exposure_ctrl(s, cfg.aec ? 1 : 0);
    s->set_gain_ctrl(s, cfg.agc ? 1 : 0);
    s->set_lenc(s, cfg.lenc ? 1 : 0);
    s->set_special_effect(s, cfg.special_effect);
    s->set_wb_mode(s, cfg.wb_mode);
    s->set_aec_value(s, cfg.aec_value);
    s->set_aec2(s, cfg.aec2 ? 1 : 0);
    s->set_agc_gain(s, cfg.agc_gain);
    s->set_ae_level(s, cfg.ae_level);
    return true;
#endif // !TARGET_BOARD_P4
}

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
// NOTE on the ISP (Q4): a bare esp_video ISP enable does NOT turn demosaic on.
// The backend now primes gamma + explicit demosaic + sharpen + Bayer denoise
// right after s_video.begin(), before the prime frame; this wrapper applies
// the colour profile (CCM/WB) after cameraP4Begin() and on every wb/resolution
// change. Flat/striped MJPEG means the prime step failed — check `ispDiag` and
// the [CAM-P4/ISP] log, not the sensor timing.
// P4 init: ESPVideo MIPI-CSI pipeline (OV5647) + shared pump plumbing.
// Mirrors the S3 post-init tail (mutex/sema, motion begin, auto-mode arm)
// without any esp_camera calls.
static bool cameraBeginP4() {
    ensureConfigLoaded();

    framesize_t requestedFs = clampFrameSize(s_config.framesize);
    uint8_t maxFps = recommendedMaxFps(requestedFs);
    // P7: only a concrete preference is clamped/persisted; auto (0) is resolved
    // into s_effectiveFps and must stay 0 on disk.
    if (s_config.fps > maxFps) s_config.fps = maxFps;
    s_effectiveFps = cameraFpsForMode(s_config.fps, requestedFs);

    uint16_t w = 640, h = 480;
    cameraSensorFrameSizeDims((uint8_t)requestedFs, w, h);
    // CAM-92: a stored MIPI pick wins over the legacy framesize guess, so the
    // sensor is opened at that size on the FIRST attempt (p4OpenCapture tries
    // the driver path, then the sensor-format switch). Opening 800x800 and
    // switching afterwards is what made a stored 1920x1080 hit "stored P4
    // resolution unreachable" at boot and fall back to 800x800.
    if (s_config.source == CAM_P4_SRC_MIPI && s_config.p4_res_w && s_config.p4_res_h &&
        cameraP4ModeSelectable(s_config.p4_res_w, s_config.p4_res_h)) {
        w = s_config.p4_res_w;
        h = s_config.p4_res_h;
    }
    // CAM-83: a USB webcam is opened at the size it advertises, not at the
    // legacy framesize guess. A persisted pick wins; otherwise the largest
    // landscape mode the camera itself announced (a 1080p webcam used to be
    // opened at 640x480 here and every bigger mode was wasted).
    if (s_config.source == CAM_P4_SRC_USB) {
        uint16_t bw = 0, bh = 0;
        if (s_config.p4_res_w && s_config.p4_res_h &&
            cameraP4UsbModeUsable(s_config.p4_res_w, s_config.p4_res_h)) {
            w = s_config.p4_res_w; h = s_config.p4_res_h;
        } else if (cameraP4UsbBestMode(&bw, &bh)) {
            w = bw; h = bh;
        }
    }
    uint8_t quality = computeJpegQuality(requestedFs, s_config.quality);
    // CAM-109 (P5 auto-revert): CAM-92 opens the stored mode on the FIRST
    // attempt, so the old post-init self-heal no longer runs when that mode
    // fails. Retry the same source at the safe measured geometry and clear the
    // bad override BEFORE the retry, so a failed revert cannot brick the next
    // boot too. The size is persisted here (the common save below only runs
    // after a successful init).
    const bool storedRevertable = s_config.source == CAM_P4_SRC_MIPI &&
        cameraP4StoredModeRevertable(s_config.p4_res_w, s_config.p4_res_h);
    // Source fallback: a USB webcam that fails to start (unplugged mid-boot,
    // descriptor quirk, heap) must not leave the board with NO camera when the
    // other source is attached and working. Try the requested source, then the
    // other one, and keep whichever came up — the persisted source is
    // corrected so the next boot (and the UI selector) match reality.
    bool begun = cameraP4Begin(w, h, quality, s_config.source);
    if (!begun && storedRevertable) {
        camLog("[CAM] stored P4 resolution failed to init, auto-reverting to 800x800", WARN);
        s_config.p4_res_w = 0; s_config.p4_res_h = 0;
        cameraConfigSave(s_config);
        cameraP4SafeDims(&w, &h);
        begun = cameraP4Begin(w, h, quality, s_config.source);
    }
    if (!begun) {
        uint8_t other = cameraP4OtherSource(s_config.source);
        if (cameraP4Begin(w, h, quality, other)) {
            // CAM-81: carry the reason, not just "failed" — the web client
            // reads the same token from `usbDiag` in /api/camera/status.
            String why = String(cameraP4UsbDiag());
            camLog(String("[CAM] source ") + s_config.source + " failed to start" +
                   (why.length() ? String(" (") + why + ")" : String("")) +
                   " — fell back to " + other + " (" + cameraP4Model() + ")", WARN);
            s_config.source = other;
        } else {
            camLog("[CAM] P4 pipeline init failed on both sources", ERROR);
            return false;
        }
    }
    s_config.framesize = requestedFs;
    cameraConfigSave(s_config);

    cameraP4SetFlip(s_config.hmirror, s_config.vflip);

    if (!s_streamCacheMux) {
        s_streamCacheMux = xSemaphoreCreateMutex();
    }
    if (!s_frameSema) {
        s_frameSema = xSemaphoreCreateBinary();
    }
    if (!s_capSlotMux) {
        s_capSlotMux = xSemaphoreCreateMutex();
    }
    s_streamCacheValid = false;

    s_ready = true;
    ensureCameraPumpTask();  // P3: capture gets its own task from the first frame
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    // CAM-84: colour pipeline for the MIPI source. The ISP device is not part
    // of the USB path, so only apply it when the sensor pipeline came up.
    if (s_config.source == CAM_P4_SRC_MIPI) {
        cameraP4IspApply(cameraIspProfileForWbMode(s_config.wb_mode));
    }
#endif
    // Stored HD override (Camera panel resolution selector): apply after the
    // probe so only ACKed modes switch; anything else stays at boot geometry.
    if (s_config.source == 0 && s_config.p4_res_w > 0 && s_config.p4_res_h > 0) {
        uint16_t aw = 0, ah = 0;
        cameraP4ActualDims(aw, ah);
        if (aw != s_config.p4_res_w || ah != s_config.p4_res_h) {
            if (!cameraP4SetResolution(s_config.p4_res_w, s_config.p4_res_h)) {
                camLog("[CAM] stored P4 resolution unreachable, clearing override", WARN);
                // Self-healing: don't retry a dead mode on every boot.
                s_config.p4_res_w = 0; s_config.p4_res_h = 0;
                cameraConfigSave(s_config);
            }
        }
    }
    {
        char okmsg[48];
        snprintf(okmsg, sizeof(okmsg), "[CAM] Camera init OK (P4/%s)", cameraP4Model());
        camLog(okmsg);
    }
    char diag[80];
    snprintf(diag, sizeof(diag), "[CAM] heap=%uKB psram=%uKB", ESP.getFreeHeap() / 1024, ESP.getFreePsram() / 1024);
    camLog(diag);
    cameraMotionBegin(s_config.motion);
    cameraArmAutoMode();
    return true;
}
#endif

bool cameraBegin() {
    if (s_ready) return true;

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    return cameraBeginP4();
#else
    ensureConfigLoaded();

    camera_config_t hw = {};
    hw.ledc_channel = LEDC_CHANNEL_0;
    hw.ledc_timer   = LEDC_TIMER_0;
    hw.pin_d0       = CAM_PIN_D0;
    hw.pin_d1       = CAM_PIN_D1;
    hw.pin_d2       = CAM_PIN_D2;
    hw.pin_d3       = CAM_PIN_D3;
    hw.pin_d4       = CAM_PIN_D4;
    hw.pin_d5       = CAM_PIN_D5;
    hw.pin_d6       = CAM_PIN_D6;
    hw.pin_d7       = CAM_PIN_D7;
    hw.pin_xclk     = CAM_PIN_XCLK;
    hw.pin_pclk     = CAM_PIN_PCLK;
    hw.pin_vsync    = CAM_PIN_VSYNC;
    hw.pin_href     = CAM_PIN_HREF;
    hw.pin_sccb_sda = CAM_PIN_SIOD;
    hw.pin_sccb_scl = CAM_PIN_SIOC;
    hw.pin_pwdn     = CAM_PIN_PWDN;
    hw.pin_reset    = CAM_PIN_RESET;
    // Sensor XCLK (P1): a persisted choice of 10 (default) / 16 / 20 MHz.
    // 10 MHz stays the default because the silent dual-core freeze that pinned
    // this value was correlated with 20 MHz + Wi-Fi STA (CAM-40); the clamp,
    // the Hz conversion and the 20->16->10 init fallback live in
    // camera_resolution.h so the API, the driver and the native test share one
    // policy. This is the only place the driver is told the clock — changing it
    // live is not possible (the DVP timing is built inside esp_camera_init),
    // hence "next camera start".
    uint8_t xclkMhz = cameraXclkClampMhz((int)s_config.xclk_mhz);
    hw.xclk_freq_hz = cameraXclkHz(xclkMhz);
    framesize_t requestedFs = clampFrameSize(s_config.framesize);

    // Low-PSRAM safe mode: cap resolution and FPS to keep camera init stable.
    if (psramFound()) {
        uint32_t freePs = ESP.getFreePsram();
        if (freePs < (3UL * 1024UL * 1024UL)) {
            if ((int)requestedFs > (int)FRAMESIZE_VGA) requestedFs = FRAMESIZE_VGA;
            if (s_config.fps > 15) s_config.fps = 15;
        }
    }

    uint8_t maxFps = recommendedMaxFps(requestedFs);
    if (s_config.fps > maxFps) s_config.fps = maxFps;
    // P7: run the resolved rate (auto follows the mode that was actually
    // opened, including the VGA fallback below).
    s_effectiveFps = cameraFpsForMode(s_config.fps, requestedFs);

    if (requestedFs != s_config.framesize) {
        s_config.framesize = requestedFs;
        cameraConfigSave(s_config);
    }

    // CAM-109: open at the LARGEST mode this board can hold, then switch down to
    // `requestedFs` after init. The driver sizes its DMA buffers here, so any
    // later set_framesize() to a bigger mode would otherwise produce no frames
    // (measured: UXGA after an 800x600 init recorded 0 frames in 12 s with
    // fb_get() returning NULL). Same model as the reference build.
    // Cost: the buffers are sized for the init mode, so fb_count follows it
    // (P2's 4 at <=SVGA becomes 3 when the init mode is XGA+). The only runtime
    // alternative - a deinit/init on every increase - would block the HTTP task
    // for seconds and drop the stream, so the boot-time cost is the safer trade.
    const CamInitMode initMode = cameraInitMode(psramFound() ? 1 : 0,
                                                (uint32_t)ESP.getFreePsram());
    framesize_t initFs = requestedFs;
    if (initMode == CAM_INIT_SENSOR_MAX) {
        const framesize_t sensorMax = (framesize_t)cameraDetectedMaxFrameSize();
        if ((int)sensorMax > (int)initFs) initFs = sensorMax;
    } else if (initMode == CAM_INIT_CAP_VGA) {
        if ((int)requestedFs > (int)FRAMESIZE_VGA) initFs = FRAMESIZE_VGA;
    }
    if (initFs != requestedFs) {
        char msg[96];
        snprintf(msg, sizeof(msg), "[CAM] DMA buffers opened at fs=%d (requested %d)",
                 (int)initFs, (int)requestedFs);
        camLog(msg);
    }

    hw.frame_size   = initFs;
    hw.pixel_format = PIXFORMAT_JPEG;
    // CAMERA_GRAB_LATEST: always returns the most recent frame, minimising latency.
    // Also ensures fb_get() is non-blocking when fb_count >= 2.
    hw.grab_mode    = CAMERA_GRAB_LATEST;

    if (psramFound()) {
        // Allocate frame buffers in PSRAM to preserve internal heap.
        hw.fb_location  = CAMERA_FB_IN_PSRAM;
        hw.jpeg_quality = computeJpegQuality(requestedFs, s_config.quality);
        hw.fb_count = computeFbCount(initFs);
    } else {
        hw.fb_location  = CAMERA_FB_IN_DRAM;
        hw.jpeg_quality = computeJpegQuality(requestedFs, s_config.quality);
        hw.fb_count     = 1;
        camLog("[CAM] No PSRAM: single frame buffer, streaming may be slow");
    }

    // Single-attempt init (MJPEG2SD model): buffers are sized for the
    // requested framesize, so init is one deterministic pass — not a
    // 6-resolution probe chain (each failed esp_camera_init costs seconds).
    // On hard failure, exactly one retry at the VGA safe floor follows.
    framesize_t tryList[] = {
        initFs,        // CAM-109: the mode the DMA buffers will cover
        requestedFs,   // fallback: the mode actually asked for (tight PSRAM)
        FRAMESIZE_VGA  // last resort
    };

    esp_err_t err = ESP_FAIL;
    framesize_t usedFs = requestedFs;
    bool haveCamera = false;
    while (!haveCamera) {
        for (size_t i = 0; i < sizeof(tryList)/sizeof(tryList[0]); i++) {
            framesize_t fs = tryList[i];
            bool duplicate = false;
            for (size_t j = 0; j < i; j++) {
                if (tryList[j] == fs) { duplicate = true; break; }
            }
            if (duplicate) continue;

            hw.frame_size = fs;
            hw.fb_count = computeFbCount(fs);
            hw.jpeg_quality = computeJpegQuality(fs, s_config.quality);
            err = esp_camera_init(&hw);
            if (err == ESP_OK) {
                usedFs = fs;
                haveCamera = true;
                break;
            }

            esp_camera_deinit();
            // Settle: let the driver task and queues fully release before the
            // next attempt — immediate re-init on a half-torn-down driver is the
            // same cam_task queue smash as a double init.
            vTaskDelay(pdMS_TO_TICKS(200));

            char msg[96];
            snprintf(msg, sizeof(msg), "[CAM] Init fail fs=%d xclk=%u err=0x%x — trying lower resolution",
                     (int)fs, (unsigned)xclkMhz, (int)err);
            camLog(msg);
        }

        if (haveCamera) break;

        // A clock the sensor rejects fails every framesize above identically;
        // walk down the documented XCLK steps before giving up on the camera.
        const uint8_t lowerXclk = cameraXclkFallback(xclkMhz);
        if (!lowerXclk) break;
        char msg[96];
        snprintf(msg, sizeof(msg), "[CAM] XCLK %uMHz init failed — falling back to %uMHz",
                 (unsigned)xclkMhz, (unsigned)lowerXclk);
        camLog(msg);
        xclkMhz = lowerXclk;
        hw.xclk_freq_hz = cameraXclkHz(xclkMhz);
    }

    if (!haveCamera) {
        char msg[72];
        snprintf(msg, sizeof(msg), "[CAM] Init failed after fallback chain (err=0x%x)", (int)err);
        camLog(msg);
        return false;
    }

    // CAM-109: compare against the mode the DRIVER was asked for, not the
    // configured one — an init at UXGA is not a "fallback" for a board running
    // at 800x600, and it must never be written to the config.
    if (usedFs != initFs) {
        s_config.framesize = usedFs;
        cameraConfigSave(s_config);
        char msg[88];
        snprintf(msg, sizeof(msg), "[CAM] Fallback applied: framesize %d -> %d", (int)initFs, (int)usedFs);
        camLog(msg);
    }
    if (xclkMhz != cameraXclkClampMhz((int)s_config.xclk_mhz)) {
        const uint8_t requestedXclk = cameraXclkClampMhz((int)s_config.xclk_mhz);
        s_config.xclk_mhz = xclkMhz;
        cameraConfigSave(s_config);
        char msg[88];
        snprintf(msg, sizeof(msg), "[CAM] Fallback applied: xclk %uMHz -> %uMHz",
                 (unsigned)requestedXclk, (unsigned)xclkMhz);
        camLog(msg);
    }

    framesize_t sensorApplied = usedFs;
    if (applyConfigToSensor(s_config, &sensorApplied) && sensorApplied != s_config.framesize) {
        s_config.framesize = sensorApplied;
        cameraConfigSave(s_config);
    }

    // Optional: onboard lamp (PWM brightness 0–15). LEDC channel 1 keeps
    // channel 0 free for the camera XCLK.
    #if defined(CAM_PIN_LAMP) && CAM_PIN_LAMP >= 0
    ledcSetup(1, 5000, 8);
    ledcAttachPin(CAM_PIN_LAMP, 1);
    #endif
    cameraLampApply(s_config.lamp);

    // Create stream cache mutex for cross-core frame sharing.
    if (!s_streamCacheMux) {
        s_streamCacheMux = xSemaphoreCreateMutex();
    }
    // Create binary semaphore for frame-ready notification.
    // Binary, initially empty (0). Posted by the capture task after each publish.
    if (!s_frameSema) {
        s_frameSema = xSemaphoreCreateBinary();
    }
    // P4/P6: no frame is retained and every viewer mailbox starts empty.
    camFbDropAll();
    s_streamCacheValid = false;

    s_ready = true;
    s_activeXclkMhz = xclkMhz;  // what the driver is really clocking (P1)
    s_activeFbCount = hw.fb_count;  // buffers the driver really owns (P2)
    ensureCameraPumpTask();  // P3: capture gets its own task from the first frame
    camLog("[CAM] Camera init OK");
    sensor_t* det = esp_camera_sensor_get();
    if (det) {
        char spid[96];
        snprintf(spid, sizeof(spid), "[CAM] Sensor PID=0x%04X model=%s maxFs=%d",
                 (int)det->id.PID, cameraGetDetectedModel(), cameraDetectedMaxFrameSize());
        camLog(spid);
    }
    char diag[96];
    snprintf(diag, sizeof(diag), "[CAM] heap=%uKB psram=%uKB xclk=%uMHz",
             ESP.getFreeHeap() / 1024, ESP.getFreePsram() / 1024, (unsigned)xclkMhz);
    camLog(diag);
    // Initialise motion detector with config loaded above.
    cameraMotionBegin(s_config.motion);
    // Honor auto-mode (Task 3): arm the selected continuous mode so it runs
    // once the camera is live. Does NOT auto-start the camera — the Start
    // button / scheduled trigger still drives init.
    cameraArmAutoMode();
    return true;
#endif // !TARGET_BOARD_P4
}

// cameraArmAutoMode — derives and enables the continuous subsystem selected by
// auto_mode. Called after a successful init and after config changes that touch
// auto_mode. Only fills in an unset default; never overrides an explicit user
// value. Camera init itself is driven either explicitly (Start button/task) or
// by the cameraMaybeAutoStart() boot hook when auto_mode != 0.
void cameraArmAutoMode() {
    const uint8_t mode = s_config.auto_mode;
    if (mode == 0) return;

    bool changed = false;
    switch (mode) {
        case 1:  // photo — no continuous engine; armed for manual snapshot
            break;
        case 2:  // video (dashcam)
            if (s_config.dashcam_mins == 0) {
                s_config.dashcam_mins = 5;  // arm a sensible rotation default
                changed = true;
            }
            break;
        case 3:  // motion
            if (!s_config.motion.enabled) {
                s_config.motion.enabled = true;
                cameraMotionSetConfig(s_config.motion);
                changed = true;
            }
            break;
        case 4:  // timelapse
            if (s_config.timelapse_secs == 0) {
                s_config.timelapse_secs = 10;  // arm a sensible interval default
                changed = true;
            }
            break;
        default:
            break;
    }

    if (changed) {
        cameraConfigSave(s_config);
    }
    char msg[64];
    snprintf(msg, sizeof(msg), "[CAM] auto-mode=%u armed", (unsigned)mode);
    camLog(msg);
}

// ---------------------------------------------------------------------------
// cameraMaybeAutoStart — boot hook for Task 3 (auto-start modes)
//
// The historical CAM-7 policy (no auto-start from the web page) is preserved:
// the page never auto-starts on load. This hook is the *explicitly configured*
// boot auto-start the user opts into by selecting auto_mode != 0. It only
// schedules `cameraBeginAsync()` (which in turn calls cameraArmAutoMode() at
// the end of a successful init); the continuous engine for video/motion/
// timelapse then runs from cameraLoop() once the camera is live.
// ---------------------------------------------------------------------------
static bool s_autoStartScheduled = false;

void cameraMaybeAutoStart() {
    if (s_autoStartScheduled || s_ready || s_initInProgress) return;

    // Wait for boot to settle (LittleFS mount, web server, network) before the
    // first decision so the persisted config is reliably readable. Until then,
    // return without marking the flag so loop() re-checks on the next pass.
    if (millis() < 3000UL) return;
    s_autoStartScheduled = true;

    ensureConfigLoaded();
    if (s_config.auto_mode == 0) {
        camLog("[CAM] auto-start off");
        return;
    }

    char msg[64];
    snprintf(msg, sizeof(msg), "[CAM] auto-start mode=%u — scheduling init",
             (unsigned)s_config.auto_mode);
    camLog(msg);
    cameraBeginAsync(1500);
}

static void cameraInitTask(void* param) {
    uint32_t delayMs = (uint32_t)(uintptr_t)param;
    if (delayMs > 0) {
        vTaskDelay(pdMS_TO_TICKS(delayMs));
    }

    camLog("[CAM] Async init start");
    bool ok = cameraBegin();
    if (!ok) {
        camLog("[CAM] Async init failed", ERROR);
    }

    taskENTER_CRITICAL(&s_camMux);
    s_initInProgress = false;
    s_initTaskHandle = nullptr;
    taskEXIT_CRITICAL(&s_camMux);
    vTaskDelete(nullptr);
}

bool cameraBeginAsync(uint32_t delayMs) {
    // Atomic check+set: a loop-task boot auto-start racing a page Start
    // (different cores) must never create two CamInit tasks.
    taskENTER_CRITICAL(&s_camMux);
    bool busy = s_ready || s_initInProgress;
    if (!busy) s_initInProgress = true;
    taskEXIT_CRITICAL(&s_camMux);
    if (busy) return true;
    BaseType_t rc = xTaskCreatePinnedToCore(
        cameraInitTask,
        "CamInit",
        6144,
        (void*)(uintptr_t)delayMs,
        1,
        &s_initTaskHandle,
        0);

    if (rc != pdPASS) {
        taskENTER_CRITICAL(&s_camMux);
        s_initInProgress = false;
        s_initTaskHandle = nullptr;
        taskEXIT_CRITICAL(&s_camMux);
        camLog("[CAM] Async init task create failed", ERROR);
        return false;
    }
    return true;
}

bool cameraInitInProgress() {
    return s_initInProgress;
}

// Absolute ceiling for one cached JPEG — P4 only (the S3 path keeps the
// driver's own buffers, P4 refcount, and never allocates a ring). P4 uses a
// 2 MB encoder output slot for 1080p; the ring slots are sized from it so HD
// frames are not silently dropped between capture and MJPEG publication. The
// buffer is allocated once at stream start and never reallocated while readers
// exist, avoiding a race between core 0's callback reading the pointer and
// core 1's loop freeing it.
#define STREAM_CACHE_MAX_BYTES (2UL * 1024UL * 1024UL)

// ── Capture pump (P3): own task, fixed cadence ─────────────────────────────
// What the pump must serve this pass. cameraPumpTask() and cameraLoop()'s gate
// both read it, so the two always agree on who owns the frame.
struct CamPumpDemand {
    bool h264;      // H.264 session (P4 raw tap / encoder)
    bool mjpegRec;  // MJPEG recording active (may run with no viewer)
    bool rec;       // ...and it rides on this pump (not self-paced)
    bool any;       // any consumer needs frames this pass
};

static CamPumpDemand cameraPumpDemand() {
    CamPumpDemand d = {};
    // The single-pump path serves BOTH the live MJPEG cache and the H.264 raw
    // tap (one dequeue feeds the MJPEG cache and the `.264` file). A H.264
    // session therefore has to run it even with no viewer attached: otherwise
    // the encoder is only reached while streaming, and recording without a
    // viewer drops to a handful of frames (observed: 6 in 15 s).
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1 && ENABLE_SDCARD==1
    d.h264 = cameraRecordIsH264();
#endif
    // MJPEG recording with no viewer has to run this pump too. Previously it
    // was fed by the recorder's own idle pump (one capture + JPEG encode in
    // cameraRecordTick): measured 5.75 fps at 800x640 against 12 fps for the
    // same camera through this staging path. Both feed the same recorder; the
    // idle pump now only acts as a fallback (see cameraLoopPumpFeedMs()).
#if ENABLE_SDCARD==1
    d.mjpegRec = cameraRecordActive() && !cameraRecordIsH264();
#endif
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1 && ENABLE_SDCARD==1
    // Dashcam/timelapse pump their own frames from cameraRecordTick — feeding
    // them here too would queue every frame twice.
    d.rec = d.mjpegRec && !cameraRecordSelfPaced();
#endif
    d.any = cameraPumpNeeded(s_streamActive, d.h264, d.rec);
    return d;
}

// One capture pass. Runs on cameraPumpTask (prio 6, core 1): P3 moved the
// cadence off loop(), so SD writes, flash RPC, storage switching or any other
// pack work can no longer stretch the frame interval. The body below is the
// pre-P3 cameraLoop() pump, unchanged.
static void cameraPumpTick(uint32_t nowMs) {
    if (!s_ready) return;
    const CamPumpDemand d = cameraPumpDemand();
    const bool pumpForH264 = d.h264;
    const bool pumpForRec  = d.rec;
    const bool recMjpeg    = d.mjpegRec;
    (void)recMjpeg;    // feed below is compiled out without SD
    (void)pumpForRec;  // S3 keeps its own idle pump (same feed, other feeder)
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1 && ENABLE_SDCARD==1
    // H.264 with no viewer: skip the MJPEG half of the pump entirely — one
    // dequeue straight into the encoder. Nothing else consumes a JPEG frame
    // in this state, and encoding it was the slow part.
    if (pumpForH264 && !s_streamActive) {
        uint32_t intervalMs = 1000UL / max((uint8_t)1, s_effectiveFps);
        if (s_lastH264PumpMs == 0 || (nowMs - s_lastH264PumpMs) >= intervalMs) {
            s_lastH264PumpMs = nowMs;
            uint16_t rw = 0, rh = 0;
            cameraP4ActualDims(rw, rh);
            size_t need = (size_t)rw * rh * 2u;
            if (rw && rh && need) {
                if (!s_p4RawSolo || s_p4RawSoloCap < need) {
                    if (s_p4RawSolo) free(s_p4RawSolo);
                    s_p4RawSolo = (uint8_t*)(psramFound() ? ps_malloc(need) : malloc(need));
                    s_p4RawSoloCap = s_p4RawSolo ? need : 0;
                }
                if (s_p4RawSolo) {
                    P4LoopStageCtx rctx{s_p4RawSolo, 0, s_p4RawSoloCap, false};
                    if (cameraP4CaptureRaw(cameraP4StageWriter, &rctx, intervalMs) > 0 &&
                        !rctx.ovf && rctx.off > 0) {
                        const uint8_t* nals = nullptr;
                        size_t nalsLen = 0;
                        if (p4H264EncodeUyvy(rctx.dst, rctx.off, &nals, &nalsLen) &&
                            nals && nalsLen > 0) {
                            cameraRecordFrameH264(nals, nalsLen);
                        }
                    }
                }
            }
        }
        // Motion sampling keeps its own tick, now driven by cameraLoop()
        // (P3): the pump task only captures.
        return;
    }
#endif
    if (d.any) {
        // Pre-capture frames on core 1 (loop task) so the AsyncTCP task on core 0
        // never needs to call esp_camera_fb_get() — that would block WiFi/TCP and
        // make all other web pages inaccessible.
        uint32_t intervalMs = 1000UL / max((uint8_t)1, s_effectiveFps);
        if (s_lastStreamCaptureMs == 0 || (nowMs - s_lastStreamCaptureMs) >= intervalMs) {
            s_lastStreamCaptureMs = nowMs;

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
            // P4: capture straight into a reusable PSRAM staging buffer, then
            // run the identical cache-commit path as S3 (no per-frame alloc
            // churn, readers never blocked during capture).
            static uint8_t* s_p4Stage = nullptr;
            static size_t s_p4StageCap = 0;
            // Without a viewer neither the stream cache nor the JPEG staging
            // area exists: a H.264 session still needs one (raw tap dropped
            // after the encode) and so does a manual MJPEG recording (the
            // recorder rides on this pump) — give both the same ceiling a
            // stream would have used.
            if (!s_p4Stage && (s_streamSlotCap > 0 || pumpForH264 || pumpForRec)) {
                // One slot's worth (the ring is slots*cap, so using the ring
                // total here would triple the staging buffer for no reason).
                // P4 only (this block is inside the P4 branch): one ring slot
                // worth, or the ceiling when no viewer sized the ring.
                size_t cap = s_streamSlotCap ? s_streamSlotCap
                                             : (size_t)STREAM_CACHE_MAX_BYTES;
                s_p4Stage = (uint8_t*)(psramFound() ? ps_malloc(cap) : malloc(cap));
                s_p4StageCap = s_p4Stage ? cap : 0;
            }
            const uint8_t* src = nullptr;
            size_t srcLen = 0;
            // Fase 1 (Tarefa 5): raw UYVY staging for the H.264 encoder —
            // sized from the live geometry, reused across frames (PSRAM).
            static uint8_t* s_p4RawStage = nullptr;
            static size_t s_p4RawStageCap = 0;
#if ENABLE_SDCARD==1
            bool wantH264 = cameraRecordIsH264();
#else
            bool wantH264 = false;
#endif
            if (s_p4Stage) {
                P4LoopStageCtx ctx{s_p4Stage, 0, s_p4StageCap, false};
                P4LoopStageCtx rawCtx{nullptr, 0, 0, false};
                if (wantH264) {
                    uint16_t aw = 0, ah = 0;
                    cameraP4ActualDims(aw, ah);
                    size_t need = (size_t)aw * ah * 2u;  // UYVY bytes
                    if (need > 0) {
                        if (!s_p4RawStage || s_p4RawStageCap < need) {
                            if (s_p4RawStage) free(s_p4RawStage);
                            s_p4RawStage = (uint8_t*)(psramFound() ? ps_malloc(need) : malloc(need));
                            s_p4RawStageCap = s_p4RawStage ? need : 0;
                        }
                        if (s_p4RawStage) rawCtx = P4LoopStageCtx{s_p4RawStage, 0, s_p4RawStageCap, false};
                    }
                }
                size_t total = cameraP4CaptureWithRaw(
                    cameraP4StageWriter, &ctx,
                    rawCtx.dst ? cameraP4StageWriter : nullptr,
                    rawCtx.dst ? &rawCtx : nullptr, intervalMs);
                if (total > 0 && !ctx.ovf && ctx.off > 0) {
                    src = s_p4Stage;
                    srcLen = ctx.off;
                }
                // Encode + append AFTER the JPEG path staging: one dequeue
                // feeds both the live MJPEG cache and the `.264` file.
                if (wantH264 && rawCtx.dst && !rawCtx.ovf && rawCtx.off > 0) {
                    const uint8_t* nals = nullptr;
                    size_t nalsLen = 0;
                    if (p4H264EncodeUyvy(rawCtx.dst, rawCtx.off, &nals, &nalsLen) &&
                        nals && nalsLen > 0) {
                        cameraRecordFrameH264(nals, nalsLen);
                    }
                }
            }
#else
            camera_fb_t* fb = cameraCaptureFrame();
            const uint8_t* src = nullptr;
            size_t srcLen = 0;
            if (fb) {
                src = fb->buf;
                srcLen = fb->len;
            }
#endif
            // P3 diagnostics: one sample per captured frame (both boards), so
            // the mean/stddev in status describe the capture cadence and not
            // the network. What happens to the frame afterwards is irrelevant.
            if (src && srcLen > 0) camPumpJitterPush(&s_pumpJitter, nowMs);

            // Recorder feed happens BEFORE the cache publish and outside its
            // size condition: a pinned cache (or no cache at all — recording
            // with no viewer) must never starve the file. H.264 sessions take
            // NALs from the raw tap above, not JPEG.
#if ENABLE_SDCARD==1
            if (src && srcLen > 0 && cameraPumpFeedsRecorder(recMjpeg)) {
                cameraRecordFrame(src, srcLen);
                s_lastPumpFeedMs = millis();  // idle-pump fallback heartbeat
            }
#endif
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
            if (src && s_streamSlotCap > 0 && srcLen <= s_streamSlotCap) {
                bool published = false;
                if (s_streamCacheMux && xSemaphoreTake(s_streamCacheMux, pdMS_TO_TICKS(10)) == pdTRUE) {
                    // Publish into the next slot nobody is sending from. A
                    // pinned slot is never overwritten, but a pinned ring no
                    // longer blocks publishing: with 3 slots a slow viewer
                    // keeps its frame while new ones land elsewhere (CAM-76).
                    int idx = camStreamPickWriteSlot(s_slotRefs, CAM_STREAM_SLOTS, s_publishCursor);
                    if (idx >= 0) {
                        memcpy(s_streamCache + (size_t)idx * s_streamSlotCap, src, srcLen);
                        s_cacheGen++;
                        s_slotLen[idx] = srcLen;
                        s_slotGen[idx] = s_cacheGen;
                        s_publishCursor = idx;
                        s_streamCacheValid = true;
                        s_cachePublishMs = nowMs;  // photo fallback freshness (CAM-64)
                        published = true;
                    }
                    xSemaphoreGive(s_streamCacheMux);
                    if (published) {
                        s_diagPubOk++;
                        // Notify stream consumers: a new frame is ready in the cache.
                        // Using a binary semaphore: give (post) even if already given — the
                        // next consumer take will succeed. This works because binary semaphores
                        // in FreeRTOS queue a maximum of one notification; excess gives are
                        // no-ops, which is fine — the consumer only needs the latest frame.
                        xSemaphoreGive(s_frameSema);
                    } else {
                        s_diagPubDrop++;
                    }
                }
                // P4 staging buffer is reused, not freed (see above).
            }
#else
            // P4 (refcount): no copy — the captured driver frame becomes the
            // newest frame (one reference for one-shot readers) and, if the
            // viewer's mailbox is empty, the frame waiting to be sent. The
            // publish takes its own references, so the pump must not return it.
            if (fb && s_streamActive) {
                camFbPublish(fb, nowMs);
            } else if (fb) {
                esp_camera_fb_return(fb);   // no consumer: straight back to the driver
            }
#endif
        }
    }
}

// P3: the capture task. Priority 6 puts the sensor above loop() (prio 1) and
// above the HTTP work, and pinning to core 1 leaves core 0 to AsyncTCP/Wi-Fi.
// vTaskDelayUntil re-arms to the live fps every pass.
#define CAM_PUMP_STACK 8192
#define CAM_PUMP_PRIO  6

static TaskHandle_t s_pumpTask = nullptr;

static void cameraPumpTask(void*) {
    TickType_t lastWake = xTaskGetTickCount();
    for (;;) {
        // Live fps: a UI change applies on the next frame, no re-init.
        const uint32_t periodMs = s_ready ? camPumpPeriodMs(s_effectiveFps) : 200UL;
        TickType_t period = pdMS_TO_TICKS(periodMs);
        if (period < 1) period = 1;
        if (s_ready) cameraPumpTick(millis());
        if ((TickType_t)(xTaskGetTickCount() - lastWake) >= period) {
            // The pass overran its period (long exposure, slow encode, SD
            // stall): vTaskDelayUntil would return immediately and a prio-6
            // loop would starve loop()/IDLE on core 1 (TG1WDT). Yield one tick
            // and re-anchor instead of spinning.
            vTaskDelay(1);
            lastWake = xTaskGetTickCount();
        } else {
            vTaskDelayUntil(&lastWake, period);
        }
    }
}

// Idempotent, one task per boot. It is never deleted: cameraStop() flips
// s_ready and the task parks at a slow tick, so no capture can race a driver
// deinit through a task teardown.
static void ensureCameraPumpTask() {
    if (s_pumpTask) return;
    if (xTaskCreatePinnedToCore(cameraPumpTask, "camPump", CAM_PUMP_STACK, nullptr,
                                CAM_PUMP_PRIO, &s_pumpTask, 1) != pdPASS) {
        s_pumpTask = nullptr;   // cameraLoop() picks the pump back up
        camLog("[CAM] capture task not started - pump falls back to loop()", WARN);
    } else {
        camLog("[CAM] capture task started (core 1, prio 6)", INFO);
    }
}

void cameraLoop() {
    if (!s_ready) return;

    // P6: one clock read per pass (the P4 clock costs ~0.8 us a call).
    const uint32_t nowMs = millis();
    const CamPumpDemand d = cameraPumpDemand();

    // Fallback: no dedicated task (creation failed) — keep the pre-P3 shape,
    // capturing here with the same internal fps throttle.
    if (!s_pumpTask) cameraPumpTick(nowMs);

    // H.264 without a viewer: the pump owns the sensor; the loop only keeps
    // motion sampling alive (it used to ride the shared pump pass).
    if (d.h264 && !s_streamActive) { cameraMotionTick(nowMs); return; }
    // Streaming pauses the background work — except motion sampling: since P8
    // it decodes the JPEG the stream just published instead of reconfiguring the
    // sensor, so it no longer tears the pipeline and runs with a viewer attached
    // (the whole point of P8).
    if (d.any && s_streamActive) { cameraMotionTick(nowMs); return; }

    // Background tasks below only run when the stream is inactive.

    // Keep camera polling bounded so web routes stay responsive under load.
    static uint32_t s_lastCameraLoopMs = 0;
    if (s_lastCameraLoopMs != 0 && (nowMs - s_lastCameraLoopMs) < 120UL) {
        return;
    }
    s_lastCameraLoopMs = nowMs;

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    // CAM-90: with no consumer there is nothing to keep running. CAM-89 kept
    // the pipeline alive by draining a frame every 250 ms, which still left
    // min_free_heap at ~9 KB and panicked one run at ~10 min; parking the
    // session (stopCapture) is what actually removes the cost. Every capture
    // path resumes it on demand, so viewers/snapshots/recording are unaffected.
    // CAM-90: only a real consumer keeps the pipeline awake; the idle park
    // gate is the caller's knowledge, not the dequeue heartbeat.
    cameraP4IdleParkTick(nowMs, d.any);
    // MIPI stall re-sync (CAM-62): loop task only, self-throttled to one
    // session restart per 10 s. Recovers a sensor that stops delivering
    // (e.g. marginal mode) instead of wedging every later capture in DQBUF.
    cameraP4StallTick(nowMs);
#endif

#if ENABLE_SDCARD==1
    cameraRecordTick(nowMs);
#endif
    cameraMotionTick(nowMs);
}

bool cameraIsReady()          { return s_ready; }
bool cameraStreamIsActive()   { return s_streamActive; }

// Shared viewer registry: /cam/stream, /sustain and the RTSP server all count
// against the same CAM_MAX_MJPEG_CLIENTS slots.
static volatile int s_viewerClients = 0;
static volatile uint32_t s_viewerLastByteMs = 0;

int cameraStreamClients() { return s_viewerClients; }
void cameraStreamResetClients() {
    s_viewerClients = 0;
    s_viewerLastByteMs = 0;
}
bool cameraStreamViewerAcquire() {
    const uint32_t now = millis();
    const uint32_t since = s_viewerLastByteMs ? (now - s_viewerLastByteMs) : 0;
    switch (cameraStreamAdmission(s_viewerClients, since, s_viewerLastByteMs != 0)) {
      case CAM_STREAM_ADMIT:
        s_viewerClients++;
        return true;
      case CAM_STREAM_EVICT_ZOMBIES:
        camLog("[CAM] Stream slots stale 20s: evicting zombie viewers", WARN);
        s_viewerClients = 1;
        s_viewerLastByteMs = now;
        return true;
      default:
        return false;
    }
}
void cameraStreamViewerNoteByte() { s_viewerLastByteMs = millis(); }
void cameraStreamViewerRelease() {
    if (s_viewerClients > 0) s_viewerClients--;
    if (s_viewerClients <= 0) {
        s_viewerClients = 0;
        s_viewerLastByteMs = 0;
        cameraStreamStop();
    }
}

// P1: MHz the esp_camera driver is really clocking the sensor at (0 when the
// camera is stopped, and always 0 on P4 — MIPI/UVC have their own clock).
uint8_t cameraXclkActiveMhz() { return s_activeXclkMhz; }

// P2: DMA buffers in flight (0 stopped / N/A on P4) and the lifetime count of
// fb_get() calls that returned NULL (driver had no free buffer).
uint8_t  cameraFbCountActive() { return s_activeFbCount; }
uint32_t cameraFbNullCount()   { return s_fbNullCount; }

// P3: capture cadence over the last frames of the current session (mean and
// population stddev of the interval between captured frames, in ms).
void cameraPumpJitterStats(uint32_t* meanMs, uint32_t* sdMs, uint8_t* samples) {
    camPumpJitterStats(&s_pumpJitter, meanMs, sdMs, samples);
}

// P10: tail of the same window (ms). The mean hides a stall every few seconds;
// this is the number that matches what a viewer calls a freeze.
uint32_t cameraPumpJitterP95() { return camPumpJitterP95(&s_pumpJitter); }

// CAM-108: the producer's real cadence (mean capture interval, ms). The MJPEG
// filler paces its duplicate re-sends on this instead of the configured fps.
uint32_t cameraPumpJitterMeanMs() {
    uint32_t mean = 0;
    camPumpJitterStats(&s_pumpJitter, &mean, nullptr, nullptr);
    return mean;
}

// P7: the concrete capture rate in use (1..30). `cameraGetConfig().fps` is the
// stored preference, where 0 means auto; every consumer that needs a number
// (pump period, AVI header, H.264 GOP, filler pacing) must use this.
uint8_t cameraEffectiveFps() { return s_effectiveFps; }

// P5a: millis() of the last published frame (0 = nothing published in this
// session). Lets the MJPEG filler tell "the producer is alive, just between
// frames" from "the producer stopped" before re-sending a duplicate.
uint32_t cameraStreamLastPublishMs() { return s_cachePublishMs; }

// P4 (refcount): frames currently held by the pipeline (driver buffers that
// have not been returned yet). 0 in every steady state is the goal: latest +
// the viewer's frame is at most 2 while streaming, so a number that climbs
// means a leaked reference (and, soon, a starved driver).
uint8_t cameraFbHeldNow() {
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4 != 1
    return s_fbHeldNow;
#else
    return 0;   // P4 keeps the ring: no driver buffers are retained
#endif
}

// P0 diag (T5): counters read by /api/camera/status (and resend inc from route).
void cameraDiagResendInc() { s_diagResend++; }
void cameraDiagStats(uint32_t* pubOk, uint32_t* pubDrop, uint32_t* pinOk,
                     uint32_t* pinEmpty, uint32_t* resend) {
    if (pubOk) *pubOk = s_diagPubOk;
    if (pubDrop) *pubDrop = s_diagPubDrop;
    if (pinOk) *pinOk = s_diagPinOk;
    if (pinEmpty) *pinEmpty = s_diagPinEmpty;
    if (resend) *resend = s_diagResend;
}

// Heartbeat for the recorder's idle pump: millis() of the last frame the
// staging pump handed to the MJPEG recorder (0 = never). cameraRecordTick()
// only captures on its own when this is stale, so a running staging pump is
// never fought by a second capture+encode.
uint32_t cameraLoopPumpFeedMs() { return s_lastPumpFeedMs; }

const char* cameraGetDetectedModel() {
    if (!s_ready) return "Not detected";

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4==1
    return cameraP4Model();  // OV5647 via ESPVideo; no PID probe on P4
#else
    sensor_t* s = esp_camera_sensor_get();
    if (!s) return "Unknown";

    const uint16_t pid = s->id.PID;

    const char* name = cameraSensorModelName(pid);
    if (name) return name;

    static char unknownModel[24];
    snprintf(unknownModel, sizeof(unknownModel), "Unknown (0x%02X)", (pid & 0xFF));
    return unknownModel;
#endif
}

void cameraGetOutputDimensions(uint16_t& w, uint16_t& h) {
    ensureConfigLoaded();
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    if (s_ready) {
        cameraP4ActualDims(w, h);
        if (w > 0 && h > 0) return;
    }
    cameraSensorFrameSizeDims((uint8_t)s_config.framesize, w, h);
    if (s_config.source == CAM_P4_SRC_MIPI) {
        cameraResolveP4OutputDims(s_config.p4_res_w, s_config.p4_res_h, w, h, &w, &h);
    }
#else
    cameraSensorFrameSizeDims((uint8_t)s_config.framesize, w, h);
#endif
}

int cameraDetectedMaxFrameSize() {
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4==1
    return cameraP4MaxFrameSize();  // OV5647 5MP class
#else
    sensor_t* s = esp_camera_sensor_get();
    if (!s) return (int)FRAMESIZE_UXGA;  // pre-init safe default (matches historical cap)
    return cameraSensorMaxFrameSize(s->id.PID);
#endif
}

bool cameraStreamStart() {
    if (!s_ready || s_streamActive) return false;

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    // P4 ring: size the cache for the live framesize (w*h/5 JPEG estimate).
    // Realloc here is safe: no stream readers exist yet (s_streamActive is
    // false), and the loop pre-capture only runs while active. Reuse the buffer
    // when it already covers the need to avoid repeated PSRAM churn.
    // P4 exception: the MIPI/USB pipelines capture at device-negotiated size
    // (Res select is accepted-but-unverified until HW measures the actual
    // default), so always size at the ceiling there — never drop real frames.
    size_t need = STREAM_CACHE_MAX_BYTES;
    // Ring needs CAM_STREAM_SLOTS slots of `need` bytes each, contiguous.
    size_t total = need * (size_t)CAM_STREAM_SLOTS;
    if (!s_streamCache || s_streamCacheSize < total) {
        if (s_streamCache) free(s_streamCache);
        s_streamCache = (uint8_t*)(psramFound() ? ps_malloc(total) : malloc(total));
        if (!s_streamCache) {
            camLog("[CAM] Failed to allocate stream cache", ERROR);
            s_streamCacheSize = 0;
            s_streamSlotCap = 0;
            return false;
        }
        s_streamCacheSize = total;
    }
    s_streamSlotCap = need;
#else
    // P4 (refcount): no ring at all — the driver's buffers ARE the cache, so a
    // session costs zero extra PSRAM (the 3 x w*h/5 block that used to be
    // allocated here is gone; P2 spends that budget on framebuffers instead).
    s_streamSlotCap = 0;
    if (s_streamCache) { free(s_streamCache); s_streamCache = nullptr; s_streamCacheSize = 0; }
    camFbDropAll();   // fresh session: nothing retained from a previous one
#endif

    s_streamActive = true;
    s_streamCacheValid = false;
    for (int i = 0; i < CAM_STREAM_SLOTS; i++) {
        s_slotLen[i] = 0;
        s_slotGen[i] = 0;
        s_slotRefs[i] = 0;   // fresh session: no reader can hold a stale pin
    }
    s_publishCursor = -1;
    s_lastStreamCaptureMs = 0;
    camPumpJitterReset(&s_pumpJitter);  // P3: fresh cadence window per session
    s_diagPubOk = 0; s_diagPubDrop = 0; s_diagPinOk = 0; s_diagPinEmpty = 0; s_diagResend = 0;
    return true;
}

void cameraStreamStop() {
    s_streamActive = false;
    s_streamCacheValid = false;
    s_cachePublishMs = 0;  // cached frame is stale after stop (CAM-64)
    streamFpsWindowReset(&s_fpsWin);
    s_framesSentTotal = 0;
    camPumpJitterReset(&s_pumpJitter);  // P3: no session, no cadence claim
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4 != 1
    // P4 (refcount): return every held driver buffer, or the next capture has
    // no free one (the driver never allocates more than fb_count).
    camFbDropAll();
#endif
    // P4: the ring stays allocated for the next session (avoids malloc/free).
}

void cameraStop() {
    cameraStreamStop();
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    cameraP4IspReset();   // controls are re-applied on the next begin (CAM-84)
#endif
#if ENABLE_SDCARD==1
    if (cameraRecordActive()) cameraRecordFinish();
#endif
    // If an init is in flight (boot auto-start racing a page Stop), ask a USB
    // probing begin to abort and wait bounded — deinit racing init corrupts
    // the driver task queues. Polling read is safe: the init task is the
    // only writer.
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    cameraP4CancelUsb();
#endif
    for (int i = 0; i < 80 && s_initInProgress; i++) vTaskDelay(pdMS_TO_TICKS(100));
    taskENTER_CRITICAL(&s_camMux);
    bool wasReady = s_ready;
    s_ready = false;  // loop/photo/snapshot/record paths check this first
    taskEXIT_CRITICAL(&s_camMux);
    if (!wasReady) return;
    // Grace period: an in-flight loop fb_get / motion sensor switch /
    // direct capture must finish before the driver is torn down.
    vTaskDelay(pdMS_TO_TICKS(400));
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    cameraP4End();
#else
    // Release the hardware capture engine (DMA + ISR + sensor clocks).
    // Continuous S3 LCD_CAM DMA into PSRAM while Wi-Fi is active is the
    // correlated trigger for the silent dual-core freeze; deinit is the only
    // way to actually park the capture engine between sessions.
    esp_camera_deinit();
    s_activeXclkMhz = 0;  // no clock running (P1): status must not claim a value
    s_activeFbCount = 0;  // no buffers held (P2)
#endif
    camLog("[CAM] Stopped");
}

bool cameraStart() {
    if (s_ready) { cameraStreamStart(); return true; }
    return false;
}

void cameraStreamFrameSent() {
    if (!s_streamActive) return;
    uint32_t gen;
    if (s_streamCacheMux && xSemaphoreTake(s_streamCacheMux, pdMS_TO_TICKS(2)) == pdTRUE) {
        gen = s_cacheGen;
        xSemaphoreGive(s_streamCacheMux);
    } else {
        return;
    }
    if (gen == s_fpsLastGen) return;  // same frame already counted
    s_fpsLastGen = gen;
    s_framesSentTotal++;  // monotonic: diagnostics + curl audit (never reset except stop)

    streamFpsWindowTick(&s_fpsWin, millis());
}

uint16_t cameraStreamFps() {
    return s_fpsWin.last;
}

uint32_t cameraStreamFramesSentTotal() {
    return s_framesSentTotal;
}

bool cameraApplyConfig(const CameraConfig& cfg) {
    ensureConfigLoaded();
    const CameraConfig previous = s_config;
    s_config = cfg;
    s_config.framesize = clampFrameSize(s_config.framesize);
    // P7: fps 0 = auto, kept as 0 on disk; anything else is clamped as before.
    if (s_config.fps != 0) s_config.fps = cameraClampFps(s_config.framesize, s_config.fps);
    s_effectiveFps = cameraFpsForMode(s_config.fps, s_config.framesize);
    if (!s_ready) {
        cameraConfigSave(s_config);  // sensor apply runs on the next init
        return true;
    }
    framesize_t appliedFs = s_config.framesize;
    if (!applyConfigToSensor(s_config, &appliedFs)) {
        // In particular, a failed P4 sensor-mode switch must not be reported
        // as success or persist a mode the camera did not enter. The P4
        // backend reverts the physical sensor before returning false.
        s_config = previous;
        cameraConfigSave(s_config);
        return false;
    }
    if (appliedFs != s_config.framesize) {
        s_config.framesize = appliedFs;
    }
    cameraConfigSave(s_config);
    // Propagate motion config change without full re-init.
    cameraMotionSetConfig(s_config.motion);
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    // Fase 5 (Tarefa 5): mirror vision mode/thresholds into the vision task
    // (covers POST apply, boot apply and sensor-switch paths alike).
    p4VisionSetMode(s_config.vision_mode);
    p4VisionSetThresh(s_config.vision_thresh);
#endif
    // Lamp applies live (no sensor reinit needed).
    cameraLampApply(s_config.lamp);
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4 != 1
    // P1: the sensor clock is built into esp_camera_init(), so a live change
    // cannot reach the running driver. Persist it and say so — silently
    // ignoring it is what makes a bench read the wrong number.
    if (s_ready && s_activeXclkMhz &&
        cameraXclkClampMhz((int)s_config.xclk_mhz) != s_activeXclkMhz) {
        camLog("[CAM] XCLK change takes effect on the next camera start");
    }
#endif
    // Re-arm the continuous mode if auto_mode was (re)selected while live.
    if (s_config.auto_mode != 0) cameraArmAutoMode();
    return true;
}

bool cameraLampAvailable() {
#if defined(CAM_PIN_LAMP) && CAM_PIN_LAMP >= 0
    return true;
#else
    return false;
#endif
}

uint8_t cameraLampGet() {
    ensureConfigLoaded();
    return s_config.lamp > 15 ? 15 : s_config.lamp;
}

void cameraLampApply(uint8_t level) {
#if defined(CAM_PIN_LAMP) && CAM_PIN_LAMP >= 0
    if (level > 15) level = 15;
    // Map 0–15 to 8-bit PWM (0=off). Level 15 ≈ full brightness.
    ledcWrite(1, (uint32_t)level * 17);
#else
    (void)level;
#endif
}

void cameraLampSet(uint8_t level) {
    ensureConfigLoaded();
    if (level > 15) level = 15;
    s_config.lamp = level;
    cameraConfigSave(s_config);
    if (s_ready) cameraLampApply(level);
}

const CameraConfig& cameraGetConfig() {
    ensureConfigLoaded();
    return s_config;
}

camera_fb_t* cameraCaptureFrame() {
    if (!s_ready) return nullptr;
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    // P4: single ESPVideo capture into an owned shim fb (freed by
    // esp_camera_fb_return). Serialised by callers via the sampling guard
    // and the stream-active cache path — same single-pump discipline as S3.
    // NOTE: capture lambdas must not capture (plain function pointer type).
    struct CapState { uint8_t* dst; size_t off; size_t cap; bool ovf; };
    // Live geometry sizes the buffer AND is reported back: on P4 the legacy
    // framesize enum is meaningless (a 720p session still stores
    // framesize=6/QVGA), and the old lookup reported 640x480 for every idle
    // capture — which also poisoned the AVI header geometry.
    uint16_t fw = 0, fh = 0;
    cameraP4ActualDims(fw, fh);
    if (fw == 0 || fh == 0) { fw = 640; fh = 480; }
    // P4 HD modes (1080p JPEG worst case ~2 MB): size the staging area to the
    // live geometry so big frames are never truncated (PSRAM-gated).
    // Fase 3 (Tarefa 5): 5MP stills need ~5 MB — cap raised 4→6 MB on P4
    // (PSRAM is roomy there; S3 path untouched, still 4 MB via the same cap).
    size_t need = (size_t)fw * fh;  // ~1 byte/px JPEG upper bound
    if (need < 1024UL * 1024UL) need = 1024UL * 1024UL;
    if (need > 6UL * 1024UL * 1024UL) need = 6UL * 1024UL * 1024UL;

    // Reserve the persistent slot for this frame. The mutex is held only for
    // the reservation, never across the capture, so a slow DQBUF cannot pin
    // another caller out.
    bool slot = false;
    if (s_capSlotMux && xSemaphoreTake(s_capSlotMux, pdMS_TO_TICKS(5)) == pdTRUE) {
        if (!s_capSlot.inUse && (!s_capSlot.buf || s_capSlot.cap < need)) {
            uint8_t* nb = (uint8_t*)(psramFound() ? ps_malloc(need) : malloc(need));
            if (nb) {
                if (s_capSlot.buf) free(s_capSlot.buf);
                s_capSlot.buf = nb;
                s_capSlot.cap = need;
            }
        }
        if (!s_capSlot.inUse && s_capSlot.buf && s_capSlot.cap >= need) {
            s_capSlot.inUse = true;
            slot = true;
        }
        xSemaphoreGive(s_capSlotMux);
    }

    uint8_t* dst;
    size_t   dcap;
    camera_fb_t* fb = (camera_fb_t*)malloc(sizeof(camera_fb_t));
    if (slot) {
        dst  = s_capSlot.buf;
        dcap = s_capSlot.cap;
    } else {
        // Slot busy or too small (concurrent consumer): one-off buffer keeps
        // the frame flowing instead of dropping it.
        dst  = (uint8_t*)(psramFound() ? ps_malloc(need) : malloc(need));
        dcap = need;
    }
    if (!dst || !fb) {
        if (slot) p4CapSlotReleaseFrame(fb);   // frees fb only, keeps buffer
        else { if (dst) free(dst); if (fb) free(fb); }
        return nullptr;
    }

    CapState cs{dst, 0, dcap, false};
    size_t total = cameraP4Capture(
        [](const uint8_t* data, size_t len, void* ctx) {
            CapState* s = (CapState*)ctx;
            if (s->off + len > s->cap) { s->ovf = true; return; }
            memcpy(s->dst + s->off, data, len);
            s->off += len;
        },
        &cs, 2000);
    if (total == 0 || cs.ovf || cs.off == 0) {
        if (slot) p4CapSlotReleaseFrame(fb);
        else { free(dst); free(fb); }
        return nullptr;
    }
    fb->buf    = dst;
    fb->len    = cs.off;
    fb->width  = fw;
    fb->height = fh;
    if (slot) {
        fb->owned   = false;                 // buffer belongs to the slot
        fb->release = p4CapSlotReleaseFrame;  // recycled on fb_return
    } else {
        fb->owned   = true;
        fb->release = nullptr;
    }
    return fb;
#else
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) s_fbNullCount++;   // P2 diagnostics: driver had no free buffer
    return fb;
#endif
}

// Single-pump file grab (MJPEG2SD model): every still/record consumer takes
// frames from the loop pre-capture — never a concurrent esp_camera_fb_get().
// Policy:
//   stream active → wait up to timeoutMs for a fresh cached frame (copy out);
//   idle + motion sampling → refuse (sensor is in grayscale mode);
//   idle otherwise → one direct fb_get (loop pre-capture is parked).
// Returns true with data/len set; caller frees NOTHING (cache is internal,
// direct fb is returned internally before return — data is a copy in PSRAM).
bool cameraGrabFileFrame(uint8_t** outCopy, size_t* outLen, uint32_t timeoutMs) {
    if (!s_ready || !outCopy || !outLen) return false;
    *outCopy = nullptr;
    *outLen = 0;

    if (s_streamActive) {
        // Prefer a fresh frame, but never fail a photo just because the pump
        // is pin-blocked by a slow viewer (CAM-64: snapshot 503d on every
        // attempt while streaming at a few fps). Fall back to the latest
        // published frame while it is younger than PHOTO_CACHE_MAX_AGE_MS.
        // The frame is pinned for the duration of the copy (P4): on S3 (P4)
        // the reader shares the driver's buffer with the current viewer, so an
        // unpinned read could be recycled under the memcpy.
        if (!cameraStreamWaitFrame(timeoutMs) &&
            !cameraCachedPhotoOk(s_cachePublishMs, millis(), PHOTO_CACHE_MAX_AGE_MS)) {
            return false;
        }
        CamStreamPin pin{};
        const uint8_t* src = cameraStreamLatestPin(&pin);
        // On failure the pin stays empty and no reference was taken: do NOT
        // unpin (slot 0 is a valid slot on the refcount path).
        if (!src || pin.len == 0) return false;
        uint8_t* copy = (uint8_t*)(psramFound() ? ps_malloc(pin.len) : malloc(pin.len));
        if (copy) memcpy(copy, src, pin.len);
        cameraStreamFrameUnpin(pin.slot);
        if (!copy) return false;
        *outCopy = copy;
        *outLen = pin.len;
        return true;
    }
    if (cameraMotionSamplingActive()) return false;
    // `*outCopy` must stay an OWNED allocation: both callers hand the pointer
    // to the HTTP response, whose freeFn frees it once the socket is done
    // (camera_handler.cpp snapshot freeFn). A pooled/shared buffer here would
    // be freed under the next grab — so the copy-out allocation is required,
    // not churn. The win for the photo path is the capture slot in
    // cameraCaptureFrame() (no staging alloc of its own).
    // Same entry point as the pump: on S3 it is esp_camera_fb_get() + the
    // fb_get-NULL counter (P2 diagnostics), on P4 it is the ESPVideo capture.
    camera_fb_t* fb = cameraCaptureFrame();
    if (!fb) return false;
    uint8_t* copy = (uint8_t*)(psramFound() ? ps_malloc(fb->len) : malloc(fb->len));
    if (!copy) { esp_camera_fb_return(fb); return false; }
    memcpy(copy, fb->buf, fb->len);
    *outLen = fb->len;
    esp_camera_fb_return(fb);
    *outCopy = copy;
    return true;
}

// One-shot read of the newest published frame (photo, timelapse, dashcam,
// Ethernet stream). The frame is RETAINED, so the pointer stays valid while the
// caller copies or sends it; release with cameraStreamFrameUnpin(pin->slot).
// It never consumes the viewer's mailbox — that is what cameraStreamFramePin()
// is for. Returns nullptr when nothing was published in this session.
const uint8_t* cameraStreamLatestPin(CamStreamPin* pin) {
    if (pin) { pin->slot = 0; pin->gen = 0; pin->len = 0; }
    if (!pin || !s_ready || !s_streamActive || !s_streamCacheValid) return nullptr;
    const uint8_t* ptr = nullptr;
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4 != 1
    // P4 (refcount): retain the newest frame for as long as it is read.
    portENTER_CRITICAL(&s_fbMux);
    const int slot = s_latestSlot;
    if (camFbRefValid(&s_fbRefs, slot) && s_fbPtr[slot] && s_fbPtr[slot]->len > 0 &&
        camFbRefRetain(&s_fbRefs, slot) > 0) {
        ptr = s_fbPtr[slot]->buf;
        pin->slot = (uint8_t)slot;
        pin->gen  = s_cacheGen;
        pin->len  = s_fbPtr[slot]->len;
    }
    s_fbHeldNow = camFbRefHeld(&s_fbRefs);
    portEXIT_CRITICAL(&s_fbMux);
#else
    // P4 ring: pin the slot the publish cursor points at (the writer will not
    // touch it again until the ring wraps — 3 slots of slack).
    if (!s_streamCacheMux || xSemaphoreTake(s_streamCacheMux, pdMS_TO_TICKS(5)) != pdTRUE) return nullptr;
    const int idx = s_publishCursor;
    if (s_streamCache && s_streamSlotCap > 0 && idx >= 0 && idx < CAM_STREAM_SLOTS &&
        s_slotLen[idx] > 0) {
        s_slotRefs[idx]++;
        ptr = s_streamCache + (size_t)idx * s_streamSlotCap;
        pin->slot = (uint8_t)idx;
        pin->gen  = s_slotGen[idx];
        pin->len  = s_slotLen[idx];
    }
    xSemaphoreGive(s_streamCacheMux);
#endif
    return ptr;
}

// Zero-copy viewer pin. On S3 (P4) this TAKES the frame waiting in the viewer's
// mailbox: the pump only publishes when that mailbox is empty, so a slow viewer
// drops frames instead of pinning the pump, and each frame is delivered once.
// `afterGen` is kept for the ring path; a mailbox frame is new by construction
// (frames are published monotonically and removed when taken).
// Each successful pin MUST be matched by exactly one cameraStreamFrameUnpin().
const uint8_t* cameraStreamFramePin(CamStreamPin* pin, uint32_t afterGen) {
    if (pin) { pin->slot = 0; pin->gen = 0; pin->len = 0; }
    if (!s_ready || !s_streamActive || !s_streamCacheValid || !pin) return nullptr;
    const uint8_t* ptr = nullptr;
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4 != 1
    portENTER_CRITICAL(&s_fbMux);
    // Every viewer takes one pending mailbox: the pump fills one per viewer, so
    // two viewers each get their own reference to the same frame (P6).
    for (int m = 0; m < CAM_MAX_MJPEG_CLIENTS && !ptr; m++) {
        const int slot = s_mailboxSlot[m];
        if (camFbRefValid(&s_fbRefs, slot) && s_fbPtr[slot] && s_fbPtr[slot]->len > 0) {
            s_mailboxSlot[m] = -1;      // this pin owns the mailbox reference now
            ptr = s_fbPtr[slot]->buf;
            pin->slot = (uint8_t)slot;
            pin->gen  = s_mailboxGen[m];
            pin->len  = s_fbPtr[slot]->len;
        }
    }
    // Fallback (P1 T5): if mailbox was missed/emptied but a newer frame was
    // published, serve "latest" so delivery never freezes (the S3 stall showed
    // capture healthy + mailbox not delivering). Only when latest is strictly
    // newer than afterGen to avoid re-sending the same frame as "new".
    if (!ptr) {
        const int slot = s_latestSlot;
        if (slot >= 0 && camFbRefValid(&s_fbRefs, slot) && s_fbPtr[slot] &&
            s_fbPtr[slot]->len > 0 && s_cacheGen > afterGen &&
            camFbRefRetain(&s_fbRefs, slot) > 0) {
            ptr = s_fbPtr[slot]->buf;
            pin->slot = (uint8_t)slot;
            pin->gen  = s_cacheGen;
            pin->len  = s_fbPtr[slot]->len;
        }
    }
    s_fbHeldNow = camFbRefHeld(&s_fbRefs);
    portEXIT_CRITICAL(&s_fbMux);
#else
    if (!s_streamCacheMux || xSemaphoreTake(s_streamCacheMux, pdMS_TO_TICKS(5)) != pdTRUE) return nullptr;
    int idx = camStreamPickNewest(s_slotGen, CAM_STREAM_SLOTS, afterGen);
    if (idx >= 0 && s_streamCache && s_streamSlotCap > 0 && s_slotLen[idx] > 0) {
        s_slotRefs[idx]++;
        ptr = s_streamCache + (size_t)idx * s_streamSlotCap;
        pin->slot = (uint8_t)idx;
        pin->gen  = s_slotGen[idx];
        pin->len  = s_slotLen[idx];
    }
    xSemaphoreGive(s_streamCacheMux);
#endif
    if (ptr) s_diagPinOk++; else s_diagPinEmpty++;
    return ptr;
}

void cameraStreamFrameUnpin(uint8_t slot) {
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4 != 1
    // P4 (refcount): drop this holder; the last one returns the buffer to the
    // driver (camFbReleaseSlot takes the spinlock and does the driver call
    // outside it).
    camFbReleaseSlot((int)slot);
#else
    if (slot >= CAM_STREAM_SLOTS) return;
    if (s_streamCacheMux && xSemaphoreTake(s_streamCacheMux, pdMS_TO_TICKS(5)) == pdTRUE) {
        if (s_slotRefs[slot] > 0) s_slotRefs[slot]--;
        xSemaphoreGive(s_streamCacheMux);
    } else if (s_slotRefs[slot] > 0) {
        s_slotRefs[slot]--;  // best effort if the mutex is momentarily busy
    }
#endif
}

bool cameraStreamWaitFrame(uint32_t timeoutMs) {
    if (!s_ready || !s_streamActive) return false;

    uint32_t startGen;
    if (s_streamCacheMux && xSemaphoreTake(s_streamCacheMux, pdMS_TO_TICKS(10)) == pdTRUE) {
        startGen = s_cacheGen;
        xSemaphoreGive(s_streamCacheMux);
    } else {
        startGen = s_cacheGen;
    }

    uint32_t deadline = millis() + timeoutMs;
    while (millis() < deadline) {
        uint32_t gen;
        bool valid;
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4 != 1
        portENTER_CRITICAL(&s_fbMux);
        gen = s_cacheGen;
        valid = s_streamCacheValid && camFbRefValid(&s_fbRefs, s_latestSlot);
        portEXIT_CRITICAL(&s_fbMux);
#else
        if (s_streamCacheMux && xSemaphoreTake(s_streamCacheMux, pdMS_TO_TICKS(5)) == pdTRUE) {
            gen = s_cacheGen;
            valid = s_streamCacheValid && s_publishCursor >= 0 &&
                    s_slotLen[s_publishCursor] > 0;
            xSemaphoreGive(s_streamCacheMux);
        } else {
            delay(2);
            continue;
        }
#endif
        if (gen != startGen && valid) return true;
        delay(2);
    }
    return false;
}

SemaphoreHandle_t cameraStreamFrameSemaphore() {
    return s_frameSema;
}

#endif // ENABLE_CAMERA==1
