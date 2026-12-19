#pragma once
// camera_manager.h — Public API for the ESP32 camera module.
// Depends on: camera_config.h, camera_pins.h, esp_camera.h
// Called from: setup_impl.h (cameraBegin), loop_impl.h (cameraLoop),
//              camera_handler.cpp (stream, snapshot, status, config endpoints).

#include "feature_flags.h"

#if ENABLE_CAMERA==1

#include <Arduino.h>
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
#include "camera_p4_backend.h"  // P4: ESPVideo backend + fb shim (no esp_camera)
#else
#include "esp_camera.h"
#endif
#include "camera_config.h"

// Initialise the camera hardware and load config from LittleFS.
// Must be called in setup() after LittleFS is mounted.
// Returns true on success.
bool cameraBegin();

// Start camera init in a background task so boot/web remain responsive.
// delayMs allows deferring hardware init until network/services are up.
bool cameraBeginAsync(uint32_t delayMs = 0);

// True while async init task is running.
bool cameraInitInProgress();

// Boot hook (Task 3): called once per boot from loop(). When the persisted
// auto_mode != 0 (photo/video/motion/timelapse), schedules camera init so the
// chosen mode starts automatically after boot settles. No-op when auto_mode
// is off (0) or when the camera is already ready/starting. Does NOT start the
// MJPEG stream (that stays viewer-driven); video/motion/timelapse run their
// continuous engine once the camera is live, photo leaves the camera ready
// for snapshots.
void cameraMaybeAutoStart();

// Called from loop() — reserved for Phase 2 (motion polling, timelapse tick).
void cameraLoop();

// Returns true if esp_camera_init() succeeded.
bool cameraIsReady();

// Current output dimensions for AVI headers/config display. Returns the live
// negotiated P4 geometry when ready, otherwise the effective saved geometry.
void cameraGetOutputDimensions(uint16_t& w, uint16_t& h);

// Returns the max stable FPS for a framesize (network + PSRAM budget).
// Used to clamp user-requested fps before applying or recording.
uint8_t cameraClampFps(framesize_t fs, uint8_t requested);

// Apply new settings to sensor and persist to LittleFS.
bool cameraApplyConfig(const CameraConfig& cfg);

// Returns a reference to the currently active config (read-only).
const CameraConfig& cameraGetConfig();

// Start MJPEG stream session — returns false if already streaming or not ready.
bool cameraStreamStart();

// Signal end of stream session (called when client disconnects).
void cameraStreamStop();

// Returns true if a stream session is currently active.
bool cameraStreamIsActive();
// Shared viewer admission (HTTP /cam/stream, /sustain, RTSP). The policy is
// CAM_MAX_MJPEG_CLIENTS with the 20 s zombie eviction; the last release stops
// the pre-capture stream.
int  cameraStreamClients();
void cameraStreamResetClients();
bool cameraStreamViewerAcquire();
void cameraStreamViewerRelease();
void cameraStreamViewerNoteByte();

// millis() of the last frame cameraLoop()'s staging pump fed to the MJPEG
// recorder (0 = never). The recorder's idle pump uses it as a fallback
// heartbeat: it only captures when this is stale.
uint32_t cameraLoopPumpFeedMs();

// Semaphore-based frame notification for MJPEG streaming tasks.
// cameraLoop() gives this semaphore after each new frame capture.
// Stream consumers take it to avoid polling.
// Returns the semaphore handle (nullptr if not created).
SemaphoreHandle_t cameraStreamFrameSemaphore();

// Full stop: deactivates camera, stops recording, stops stream.
// Camera sensor stays powered but no frames are captured.
void cameraStop();

// Full start: re-activates camera stream after stop.
bool cameraStart();

// Returns detected sensor model name (e.g. OV2640/OV3660/OV5640/PY260).
// Returns "Not detected" when camera is not ready.
const char* cameraGetDetectedModel();

// Onboard lamp (0–15 brightness, persisted in camera.json).
// No-op when the board has no lamp pin (CAM_PIN_LAMP<0); UI hides the slider.
bool cameraLampAvailable();
uint8_t cameraLampGet();
void cameraLampSet(uint8_t level);
// Apply a brightness level live without persisting (used by motion lamp-auto).
void cameraLampApply(uint8_t level);
// Returns the maximum framesize (framesize_t enum int) the detected sensor
// can output. Returns UXGA before the camera is initialised (safe default
// that matches the historical hard cap), and the PID-based max afterwards
// (e.g. QXGA 2048x1536 for OV3660, 5MP 2592x1944 for OV5640).
int cameraDetectedMaxFrameSize();

// Increment stream frame counter — call once per frame sent.
void cameraStreamFrameSent();

// Returns frames sent in the last second (rolling), 0 if no stream.
uint16_t cameraStreamFps();

// P1: sensor XCLK (MHz) the driver is actually clocking right now — 0 while the
// camera is stopped and always 0 on P4 (MIPI/UVC carry their own clock). The
// saved preference can differ until the next camera start; the API reports
// both (`xclk` = saved, `xclkActive` = this).
uint8_t cameraXclkActiveMhz();

// P2 (DMA frame buffers): buffers the driver was opened with (4 at <= SVGA,
// 3/2 at XGA+, 1 without PSRAM; 0 while stopped or on P4) and the lifetime
// count of fb_get() calls that returned NULL. `fbNull` rising while the
// delivered fps sits below the requested one is the starvation the extra
// buffers remove — the pair is what makes the change measurable.
uint8_t  cameraFbCountActive();
uint32_t cameraFbNullCount();

// P4 (dedicated capture task): cadence of the frames actually captured in the
// current session — mean and population standard deviation of the interval
// between captures, in ms, plus how many samples the window holds (max 32).
// 0/0/0 while nothing was captured. This is the number that proves the pump no
// longer inherits loop()'s jitter (network jitter is not included: the sample
// is taken at capture time, before the MJPEG publish).
void cameraPumpJitterStats(uint32_t* meanMs, uint32_t* sdMs, uint8_t* samples);

// P10: p95 of the same capture-interval window (ms, 0 when empty).
uint32_t cameraPumpJitterP95();

// CAM-108: mean capture interval of the window (ms, 0 when empty) — the
// producer's real cadence, used by the MJPEG filler to pace duplicates.
uint32_t cameraPumpJitterMeanMs();

// P7: the concrete capture rate in use (1..30). `cameraGetConfig().fps` is the
// stored preference and may be 0 (= auto, follow the framesize); the pump, the
// AVI header, the H.264 GOP and the filler pacing all use this number.
uint8_t cameraEffectiveFps();

// P5a: millis() of the last published frame (0 = nothing published yet). The
// MJPEG filler compares it with the frame period to decide whether a duplicate
// re-send means "producer stopped" or is just a keepalive.
uint32_t cameraStreamLastPublishMs();

// P4 (refcounted frames): driver buffers currently held by the pipeline (latest
// + the frame a viewer or one-shot reader is using). 0 when idle and never more
// than 2-3 while streaming; a number that keeps climbing is a leaked reference
// and the driver will starve. Always 0 on P4 (it keeps the ring).
uint8_t cameraFbHeldNow();

// P0 diag (T5): stream delivery counters (monotonic per session, reset on start).
// pubOk = frame published to a viewer mailbox/slot; pubDrop = no slot/mailbox;
// pinOk = viewer pinned a new frame; pinEmpty = pin found nothing; resend =
// filler re-sent held frame (keepalive/producer stopped).
void cameraDiagStats(uint32_t* pubOk, uint32_t* pubDrop, uint32_t* pinOk,
                     uint32_t* pinEmpty, uint32_t* resend);
void cameraDiagResendInc();

// Monotonic MJPEG frames served in the current stream session (0 after stop).
// Diagnostics: proves frames actually flow (curl: read twice, must increase).
uint32_t cameraStreamFramesSentTotal();

// Grab a single JPEG frame from the camera.
// Caller MUST call esp_camera_fb_return(fb) after use to release the DMA buffer.
// Returns nullptr if the camera is not ready.
camera_fb_t* cameraCaptureFrame();

// Single-pump file grab: still/record consumers take frames from the loop
// pre-capture when streaming (waits up to timeoutMs), refuse during motion
// grayscale windows, else one direct capture. PSRAM copy in *outCopy;
// caller MUST free() it. Returns false when no frame could be served.
bool cameraGrabFileFrame(uint8_t** outCopy, size_t* outLen, uint32_t timeoutMs);

// A pinned frame: the table slot (S3 refcount) or ring slot (P4), the publish
// generation and the JPEG length. Filled by cameraStreamFramePin() /
// cameraStreamLatestPin(), handed back verbatim to cameraStreamFrameUnpin().
struct CamStreamPin {
    uint8_t  slot = 0;
    uint32_t gen  = 0;
    size_t   len  = 0;
};

// One-shot read of the newest published frame (photo, timelapse, dashcam,
// Ethernet send). The frame is RETAINED until cameraStreamFrameUnpin(pin->slot),
// so the pointer is safe while the caller copies or sends it — on S3 (P4) it is
// the driver's own buffer, shared read-only with the live viewer. Returns
// nullptr when nothing was published in this session. Never blocks.
const uint8_t* cameraStreamLatestPin(CamStreamPin* pin);

// Zero-copy viewer pin. On S3 (P4 refcount) it takes the frame waiting in the
// viewer's mailbox (the pump only publishes when that mailbox is empty, so a
// slow viewer drops frames instead of pinning the pump). On P4 it pins the
// newest ring slot after `afterGen` (0 = any), which the writer will not
// overwrite. Each successful pin MUST be matched by exactly one unpin;
// nullptr means "nothing new" and the caller re-sends what it holds.
const uint8_t* cameraStreamFramePin(CamStreamPin* pin, uint32_t afterGen);

// Release a pin taken with either function above (also frees a retained frame's
// last reference back to the driver on S3). Unknown slots are ignored.
void cameraStreamFrameUnpin(uint8_t slot);

// Wait up to timeoutMs for a new stream frame to appear (polls the publish
// generation with a yield between checks).
bool cameraStreamWaitFrame(uint32_t timeoutMs);

#endif // ENABLE_CAMERA==1
