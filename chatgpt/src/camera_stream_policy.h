#pragma once
// camera_stream_policy.h — pure decisions shared by the live-stream route and
// the capture pump. Header-only so Linux/MinGW native tests compile it
// directly (no Arduino/FreeRTOS dependency).
//
// Two facts drove these constants (both measured on the P4 CAM, v1.120):
//
// 1) TWO MJPEG viewers were not just slow, they killed the board. v1.120 kept
//    ONE shared frame cache and only published while no viewer held a pin
//    (`s_streamRefs == 0`), so a second viewer widened the pinned window until
//    publishing stopped: measured 5-8 frames in 8-10 s (~0.5-1 fps) with
//    freeHeap 37-43 KB / maxAlloc 2-4 KB, ending in a panic
//    (reset_reason=PANIC, uptime restarted). One viewer: 12 fps, heap flat.
//    CAM-76 replaced that cache with a 3-slot ring (camera_stream_slots.h), so
//    publishing no longer waits on a pin, and the cap went back to 2 after the
//    2-viewer measurement on the .18 (both viewers keep streaming, heap flat,
//    no panic). If that ever regresses, dropping this constant to 1 is the
//    whole rollback.
//
// 2) A manual MJPEG recording with no viewer was fed by a separate idle pump
//    (one full capture + JPEG encode inside the recorder tick): 5.75 fps
//    measured, against 12 fps for the same camera through the streaming
//    staging pump. The staging pump reuses one PSRAM buffer and paces once
//    per frame, so the recorder now rides on it and the idle pump only
//    remains as a fallback when nobody else feeds the recorder.

#include <stdint.h>

// Maximum simultaneous MJPEG viewers: TWO (P6, 2026-11-29).
//
// CAM-91 had locked this to 1 with the shared ring: a two-viewer 1080p window
// dropped min_free_heap to ~35 KB on the P4. Two things changed since:
//   * the S3 path no longer copies frames into a ring (P4) - a viewer holds a
//     REFERENCE on the driver's own buffer, so a second viewer costs references,
//     not a second frame copy;
//   * each viewer now has its own mailbox (CAM_MAX_MJPEG_CLIENTS of them), so
//     one slow viewer can no longer starve the other.
// The ring that remains (P4/ESPVideo) has 3 slots: writer + 2 pinned + 1 slack,
// which is exactly what CAM-76 designed it for, so `CAM_MAX_MJPEG_CLIENTS <
// CAM_STREAM_SLOTS` still holds.
//
// Budget rule (camera_manager.cpp): the "latest" photo reference is only kept
// when fb_count >= CAM_MAX_MJPEG_CLIENTS + 2 (two viewers + latest + one buffer
// for the DMA engine). With fb_count 4 at <= SVGA that holds; at XGA+ (3) the
// latest is dropped so the two viewers plus DMA still fit.
//
// Rollback is the whole change: setting this back to 1 re-admits one viewer and
// the 2nd gets the immediate 503 "Stream busy" again.
#define CAM_MAX_MJPEG_CLIENTS 2

// Admission test for a new /cam/stream viewer. `current` is the number of
// viewers already attached (zombie eviction is handled by the caller).
static inline bool cameraStreamAdmit(int current) {
    return current < CAM_MAX_MJPEG_CLIENTS;
}

// Full route decision, kept pure so the native test proves the THIRD viewer
// is really refused (503 "Stream busy"), not just that the numeric cap is 2.
// A counted viewer that moves no bytes for 20 s is a dead TCP socket without
// FIN (CAM-63); only then are the slots reset and the newcomer admitted.
#define CAM_STREAM_ZOMBIE_MS 20000UL

enum CamStreamAdmission {
    CAM_STREAM_ADMIT = 0,
    CAM_STREAM_BUSY = 1,
    CAM_STREAM_EVICT_ZOMBIES = 2,
};

static inline CamStreamAdmission cameraStreamAdmission(int current,
                                                      uint32_t sinceLastByteMs,
                                                      bool haveLastByte) {
    if (cameraStreamAdmit(current)) return CAM_STREAM_ADMIT;
    if (haveLastByte && sinceLastByteMs > CAM_STREAM_ZOMBIE_MS) {
        return CAM_STREAM_EVICT_ZOMBIES;
    }
    return CAM_STREAM_BUSY;
}

// Should cameraLoop() run the capture/staging pump this pass?
//   streaming  : a viewer is attached (frames also feed the shared cache)
//   h264Session: an H.264 recording is active (raw tap / encoder pump)
//   mjpegRec   : a manual MJPEG recording is active (no viewer required)
static inline bool cameraPumpNeeded(bool streaming, bool h264Session, bool mjpegRec) {
    return streaming || h264Session || mjpegRec;
}

// Does the pump feed the MJPEG recorder from the frame it just staged? Only
// when the session is MJPEG — H.264 sessions take NALs from the raw tap.
static inline bool cameraPumpFeedsRecorder(bool mjpegRec) {
    return mjpegRec;
}

// On the P4 the staging pump above feeds a recording with no viewer (12 fps
// measured vs 5.75 fps from the recorder's own capture). The recorder tick
// keeps a fallback for boards/states with no staging feed, but it must not
// become a second feeder: only run it when no other consumer is capturing and
// the staging heartbeat has gone quiet. Same 400 ms window the tick used
// inline; extracted so the native test pins the hand-off, not just the gate.
#define CAM_REC_PUMP_FALLBACK_MS 400UL

static inline bool cameraRecordIdlePumpDue(uint32_t nowMs,
                                           uint32_t lastPumpFeedMs,
                                           bool streamActive,
                                           bool motionSampling,
                                           bool selfPaced) {
    if (streamActive || motionSampling || selfPaced) return false;
    if (lastPumpFeedMs == 0) return true;  // never fed by the staging pump
    return (uint32_t)(nowMs - lastPumpFeedMs) >= CAM_REC_PUMP_FALLBACK_MS;
}

// --- Capture cadence (P3, docs/esp32-cam-mjpeg2sd-analise.md §4) ------------
// Period the dedicated capture task re-arms to. The task re-reads the live fps
// every pass, so changing it in the UI takes effect on the next frame (the
// sensor keeps its mode — no re-init).
#define CAM_PUMP_FPS_MAX 30

static inline uint32_t camPumpPeriodMs(uint8_t fps) {
    if (fps < 1) fps = 1;
    if (fps > CAM_PUMP_FPS_MAX) fps = CAM_PUMP_FPS_MAX;
    return 1000UL / (uint32_t)fps;
}

// Rolling inter-frame interval stats (mean + standard deviation, ms) over the
// last N captured frames — the number P3 exists to move, and the only way to
// tell "the camera is slow" from "the camera is irregular".
//
// Reading is best-effort: a status poll concurrent with one push may include
// that sample. Every slot is a 32-bit aligned value written atomically, so the
// reader always sees a real interval, never a partially written one.
#define CAM_PUMP_JITTER_SAMPLES 32
#define CAM_PUMP_JITTER_MAX_MS  10000UL   // beyond this it is a stall, not cadence

struct CamPumpJitter {
    uint32_t iv[CAM_PUMP_JITTER_SAMPLES];
    uint32_t last;      // millis() of the previous capture
    uint8_t  n;         // valid intervals held
    uint8_t  head;      // next slot to write
    // Timestamp 0 is legal (a capture in the first millisecond after boot), so
    // "no previous frame" needs its own flag instead of a zero sentinel.
    uint8_t  haveLast;
};

static inline void camPumpJitterReset(CamPumpJitter* j) {
    if (!j) return;
    j->last = 0;
    j->n = 0;
    j->head = 0;
    j->haveLast = 0;
}

// Feed one capture timestamp. A one-frame stall (> 10 s, e.g. a session that
// just restarted) is not cadence: it re-anchors `last` and records nothing.
static inline void camPumpJitterPush(CamPumpJitter* j, uint32_t nowMs) {
    if (!j) return;
    const uint32_t prev = j->last;
    const uint8_t had = j->haveLast;
    j->last = nowMs;
    j->haveLast = 1;
    if (!had) return;                            // first frame of the session
    const uint32_t iv = nowMs - prev;            // wraps correctly at rollover
    if (iv == 0 || iv > CAM_PUMP_JITTER_MAX_MS) return;
    j->iv[j->head] = iv;
    j->head = (uint8_t)((j->head + 1) % CAM_PUMP_JITTER_SAMPLES);
    if (j->n < CAM_PUMP_JITTER_SAMPLES) j->n++;
}

// Integer square root (Newton), used for the stddev. n <= ~100 s in ms, so the
// unsigned 32-bit range is plenty.
static inline uint32_t camPumpIsqrt(uint32_t v) {
    if (v < 2) return v;
    uint32_t x = v;
    uint32_t y = (x + 1) / 2;
    while (y < x) {
        x = y;
        y = (x + v / x) / 2;
    }
    return x;
}

// Mean and population stddev of the intervals held (0/0/0 when empty).
static inline void camPumpJitterStats(const CamPumpJitter* j, uint32_t* meanMs,
                                      uint32_t* sdMs, uint8_t* samples) {
    if (meanMs) *meanMs = 0;
    if (sdMs) *sdMs = 0;
    if (samples) *samples = 0;
    if (!j || j->n == 0) return;
    uint32_t sum = 0;
    uint64_t sumSq = 0;
    for (uint8_t i = 0; i < j->n; i++) {
        const uint32_t v = j->iv[i];
        sum += v;
        sumSq += (uint64_t)v * (uint64_t)v;
    }
    const uint32_t n = j->n;
    const uint32_t mean = sum / n;
    int64_t var = (int64_t)(sumSq / n) - (int64_t)mean * (int64_t)mean;
    if (var < 0) var = 0;   // integer rounding must never produce a negative
    if (meanMs) *meanMs = mean;
    if (sdMs) *sdMs = camPumpIsqrt((uint32_t)var);
    if (samples) *samples = (uint8_t)n;
}

// --- P5a: filler pacing (docs/esp32-cam-mjpeg2sd-analise.md §P5) ------------
// The MJPEG filler runs inside the AsyncTCP task, so everything it blocks on
// delays every other HTTP request on that task. It used to wait up to 250 ms
// for the next frame — one frame period at 4 fps, the full 250 ms at 1 fps —
// which is exactly what showed up as p95 latency on /api/camera/status while
// streaming. 30 ms covers a frame at 30 fps and keeps the task responsive.
//
// When no new frame arrived the held frame is re-sent, but never faster than
// one per frame period (a duplicate storm wasted bandwidth and CPU), and ALWAYS
// once the producer is provably stopped (>= 2 periods without a publish).
// The one-period keepalive is not decoration: a chunked response only calls the
// filler while an ACK credit is available, and tcp_poll grants none. After a
// frame that fit in a single fill there are no bytes in flight, so returning
// "try again" burns the last credit and freezes the stream (CAM-36, CAM-110).
#define CAM_FILLER_WAIT_MS         30UL
#define CAM_FILLER_STOPPED_PERIODS 2UL

// The pacing period must follow the PRODUCER's real cadence, not the configured
// fps. Validation on the .9 (2026-11-30) showed why: in low light the sensor
// delivers 2.5 fps while the config asked for 15, so "2 periods without a frame"
// was true almost always and the filler re-sent the held frame back-to-back;
// /api/camera/status sat at p50 300 ms / p95 416 ms during the stream (idle
// 14/27 ms) because the AsyncTCP task never got a break. Taking the larger of
// the two keeps the duplicate rate at most one per real frame.
static inline uint32_t camFillerPeriodMs(uint32_t configuredMs, uint32_t measuredMs) {
    if (configuredMs == 0) configuredMs = 1;
    return (measuredMs > configuredMs) ? measuredMs : configuredMs;
}

static inline bool camFillerResend(uint32_t quietMs, uint32_t sinceSendMs,
                                   uint32_t periodMs) {
    if (periodMs == 0) periodMs = 1;
    if (quietMs >= CAM_FILLER_STOPPED_PERIODS * periodMs) return true;  // stopped
    return sinceSendMs >= periodMs;                                    // paced
}

// Time the filler may block waiting for the next published frame when the last
// part was pushed in one fill: there is no ACK credit left, so TRY_AGAIN would
// never be called again. The wait ends at the next frame or at the pacing
// deadline, whichever comes first; a duplicate is then sent to restore credit.
static inline uint32_t camFillerKeepaliveWaitMs(uint32_t periodMs, uint32_t sinceSendMs) {
    if (periodMs == 0) periodMs = 1;
    return sinceSendMs >= periodMs ? 0 : periodMs - sinceSendMs;
}

// --- P6: frame budget for the viewers (camera_manager.cpp) -------------------
// The S3 refcount path holds: one reference per pending viewer mailbox, one
// "latest" reference (photo cache / one-shot readers) and one buffer that the
// DMA engine is filling. Keeping the latest is only safe when the driver owns
// enough buffers for all three; otherwise the photo cache is what gives.
static inline bool camFbKeepLatest(uint8_t fbCount, uint8_t viewers) {
    return (int)fbCount >= (int)viewers + 2;
}

// --- P10: capture-interval p95 (same window as the jitter mean) -------------
// The mean hides the tail: a stream can average 100 ms and still show 300 ms
// every few seconds (a stall the eye sees as a freeze). The reference build
// publishes per-frame timings; this is our tail number. n <= 32, so a copy +
// insertion sort in the status handler is cheaper than keeping a sorted ring.
static inline uint32_t camPumpJitterP95(const CamPumpJitter* j) {
    if (!j || j->n == 0) return 0;
    uint32_t v[CAM_PUMP_JITTER_SAMPLES];
    const uint8_t n = (j->n > CAM_PUMP_JITTER_SAMPLES) ? CAM_PUMP_JITTER_SAMPLES : j->n;
    for (uint8_t i = 0; i < n; i++) {
        uint32_t x = j->iv[i];
        uint8_t k = i;
        while (k > 0 && v[k - 1] > x) { v[k] = v[k - 1]; k--; }
        v[k] = x;
    }
    // Nearest-rank p95 on the values actually held.
    uint32_t idx = (uint32_t)((n - 1u) * 95u / 100u);
    return v[idx];
}
