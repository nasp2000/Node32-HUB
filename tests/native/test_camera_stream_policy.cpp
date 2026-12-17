#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Compiles the PRODUCTION header directly (strategy 3: compile prod source).
// camera_stream_policy.h holds the two decisions that were wrong in v1.120:
// how many MJPEG viewers the single-slot cache admits, and whether the capture
// pump must run for a recording with no viewer.
#include "../../chatgpt/src/camera_stream_policy.h"
#include "../../chatgpt/src/camera_stream_slots.h"  // ring size vs cap
#include "../../chatgpt/src/camera_stream_wire.h"   // MJPEG part framing (P2)
#include <algorithm>
#include <string>
#include <vector>

TEST_CASE("viewer admission: two viewers, the 3rd gets 503 (P6)") {
    CHECK(CAM_MAX_MJPEG_CLIENTS == 2);
    CHECK(CAM_MAX_MJPEG_CLIENTS < CAM_STREAM_SLOTS);  // writer always keeps a slot
    CHECK(cameraStreamAdmit(0));        // both viewers are admitted
    CHECK(cameraStreamAdmit(1));
    CHECK_FALSE(cameraStreamAdmit(2));  // the 3rd gets 503 "Stream busy"
    CHECK_FALSE(cameraStreamAdmit(3));
    CHECK_FALSE(cameraStreamAdmit(9));  // zombie leftovers never over-admit
}

// The 3rd viewer must be refused on the spot — no waiting for the 20 s zombie
// timeout, no counter reset, no third stream. This is the exact decision the
// /cam/stream route takes before touching the camera.
TEST_CASE("route admission: 3rd viewer gets immediate 503 Stream busy (P6)") {
    // First and second viewer: admitted.
    CHECK(cameraStreamAdmission(0, 0, false) == CAM_STREAM_ADMIT);
    CHECK(cameraStreamAdmission(1, 1000, true) == CAM_STREAM_ADMIT);
    // Third arrives while two stream: busy, even if the last byte was long ago
    // in absolute terms (a live stream keeps pumping).
    CHECK(cameraStreamAdmission(2, 0, true) == CAM_STREAM_BUSY);
    CHECK(cameraStreamAdmission(2, 1000, true) == CAM_STREAM_BUSY);
    CHECK(cameraStreamAdmission(2, CAM_STREAM_ZOMBIE_MS, true) == CAM_STREAM_BUSY);
    CHECK(cameraStreamAdmission(9, 1234, true) == CAM_STREAM_BUSY);
    // Only counted viewers with no bytes for >20 s are evicted and re-admit.
    CHECK(cameraStreamAdmission(2, CAM_STREAM_ZOMBIE_MS + 1, true) == CAM_STREAM_EVICT_ZOMBIES);
    // No byte timestamp at all (fresh boot) never evicts.
    CHECK(cameraStreamAdmission(2, 0, false) == CAM_STREAM_BUSY);
}

TEST_CASE("pump gate: runs for a viewer, an H.264 session or a MJPEG recording") {
    CHECK_FALSE(cameraPumpNeeded(false, false, false));  // idle camera
    CHECK(cameraPumpNeeded(true, false, false));         // viewer only
    CHECK(cameraPumpNeeded(false, true, false));         // H.264, no viewer
    CHECK(cameraPumpNeeded(false, false, true));         // MJPEG recording, no viewer
    CHECK(cameraPumpNeeded(true, false, true));          // both at once
    CHECK(cameraPumpNeeded(true, true, false));
}

TEST_CASE("feed predicate: only MJPEG sessions take pump frames as JPEG") {
    CHECK(cameraPumpFeedsRecorder(true));
    CHECK_FALSE(cameraPumpFeedsRecorder(false));  // H.264 takes the raw tap
}

// --- P3: dedicated capture task — cadence + jitter window -----------------
TEST_CASE("pump period: follows fps, clamped to 1..30") {
    CHECK(camPumpPeriodMs(30) == 33);    // 1000/30, integer ms
    CHECK(camPumpPeriodMs(20) == 50);
    CHECK(camPumpPeriodMs(12) == 83);
    CHECK(camPumpPeriodMs(10) == 100);
    CHECK(camPumpPeriodMs(1) == 1000);
    CHECK(camPumpPeriodMs(0) == 1000);   // 0 is invalid: slowest, never a spin
    CHECK(camPumpPeriodMs(31) == 33);    // above the cap -> 30
    CHECK(camPumpPeriodMs(255) == 33);
    CHECK(CAM_PUMP_FPS_MAX == 30);
}

TEST_CASE("jitter: empty window reports 0/0/0") {
    CamPumpJitter j;
    camPumpJitterReset(&j);
    uint32_t mean = 1, sd = 1;
    uint8_t n = 9;
    camPumpJitterStats(&j, &mean, &sd, &n);
    CHECK(mean == 0);
    CHECK(sd == 0);
    CHECK(n == 0);
    // Null pointers are tolerated (the status builder always passes all three).
    camPumpJitterStats(&j, nullptr, nullptr, nullptr);
}

TEST_CASE("jitter: regular cadence has zero deviation, jitter is measured") {
    CamPumpJitter j;
    camPumpJitterReset(&j);
    // Four frames 100 ms apart: mean 100, stddev 0 (the P3 target state).
    uint32_t t = 1000;
    camPumpJitterPush(&j, t);
    for (int i = 0; i < 4; i++) { t += 100; camPumpJitterPush(&j, t); }
    uint32_t mean = 0, sd = 0; uint8_t n = 0;
    camPumpJitterStats(&j, &mean, &sd, &n);
    CHECK(n == 4);
    CHECK(mean == 100);
    CHECK(sd == 0);
    // Alternating 90/110 keeps the same mean but shows a 10 ms deviation —
    // this is the loop()-jitter signature P3 removes.
    camPumpJitterReset(&j);
    t = 0;
    camPumpJitterPush(&j, t);
    const uint32_t steps[] = {90, 110, 90, 110, 90, 110};
    for (uint32_t s : steps) { t += s; camPumpJitterPush(&j, t); }
    camPumpJitterStats(&j, &mean, &sd, &n);
    CHECK(n == 6);
    CHECK(mean == 100);
    CHECK(sd == 10);
}

TEST_CASE("jitter: a stall is not cadence — it re-anchors instead of polluting") {
    CamPumpJitter j;
    camPumpJitterReset(&j);
    camPumpJitterPush(&j, 0);        // first frame: anchors, records nothing
    camPumpJitterPush(&j, 100);      // 100 ms -> recorded
    camPumpJitterPush(&j, 20000);    // 19.9 s stall -> ignored, re-anchored
    camPumpJitterPush(&j, 20100);    // 100 ms -> recorded
    uint32_t mean = 0, sd = 0; uint8_t n = 0;
    camPumpJitterStats(&j, &mean, &sd, &n);
    CHECK(n == 2);
    CHECK(mean == 100);
    CHECK(sd == 0);
    // Same timestamp twice (a duplicate) is not an interval either.
    camPumpJitterReset(&j);
    camPumpJitterPush(&j, 5);
    camPumpJitterPush(&j, 5);
    camPumpJitterStats(&j, &mean, &sd, &n);
    CHECK(n == 0);
}

TEST_CASE("jitter: window keeps the newest 32 intervals and survives millis wrap") {
    CamPumpJitter j;
    camPumpJitterReset(&j);
    uint32_t t = 0;
    camPumpJitterPush(&j, t);
    for (int i = 0; i < 40; i++) { t += 50; camPumpJitterPush(&j, t); }
    uint32_t mean = 0, sd = 0; uint8_t n = 0;
    camPumpJitterStats(&j, &mean, &sd, &n);
    CHECK(n == CAM_PUMP_JITTER_SAMPLES);
    CHECK(mean == 50);
    CHECK(sd == 0);
    // millis() wraps: 0xFFFFFFF0 -> 0x10 is an interval of 32 ms, not 4 billion.
    camPumpJitterReset(&j);
    camPumpJitterPush(&j, 0xFFFFFFF0u);
    camPumpJitterPush(&j, 0x00000010u);
    camPumpJitterStats(&j, &mean, &sd, &n);
    CHECK(n == 1);
    CHECK(mean == 32);
}

TEST_CASE("isqrt: exact for squares, nearest below otherwise") {
    CHECK(camPumpIsqrt(0) == 0);
    CHECK(camPumpIsqrt(1) == 1);
    CHECK(camPumpIsqrt(2) == 1);
    CHECK(camPumpIsqrt(99) == 9);
    CHECK(camPumpIsqrt(100) == 10);
    CHECK(camPumpIsqrt(10000) == 100);
}

// --- P5a: filler pacing (short wait, paced duplicates) -------------------
TEST_CASE("filler: wait is short enough to keep the HTTP task responsive") {
    // 30 ms covers a frame at 30 fps; the old 250 ms blocked a whole frame
    // period at 4 fps and the full quarter second at 1 fps.
    CHECK(CAM_FILLER_WAIT_MS == 30);
    CHECK(CAM_FILLER_WAIT_MS <= camPumpPeriodMs(30));
    CHECK(CAM_FILLER_WAIT_MS < 250);   // the value P5a replaces
    CHECK(CAM_FILLER_STOPPED_PERIODS == 2);
}

TEST_CASE("filler: no duplicate right after a send, one per period while alive") {
    // 10 fps -> 100 ms period.
    const uint32_t period = camPumpPeriodMs(10);
    // Just sent a frame and the producer published moments ago: send nothing,
    // the ACKs in flight will drive the next attempt.
    CHECK_FALSE(camFillerResend(10, 5, period));
    CHECK_FALSE(camFillerResend(99, 20, period));
    // A full period since the last send with the producer still alive: one
    // keepalive (without bytes in flight only the 500 ms poll would wake us).
    CHECK(camFillerResend(150, 100, period));
    CHECK(camFillerResend(150, 400, period));
    // Producer provably stopped (>= 2 periods): always re-send, even if we
    // just pushed a frame.
    CHECK(camFillerResend(200, 10, period));
    CHECK(camFillerResend(5000, 10, period));
}

TEST_CASE("filler: pace on the producer's real cadence, not the configured fps") {
    // CAM-108: the configured fps can be far above what the sensor delivers (15
    // configured, 2.5 measured in low light). Pacing on the configured period
    // made "2 periods without a frame" always true and the filler re-sent the
    // held frame back-to-back, owning the AsyncTCP task (p95 416 ms).
    CHECK(camFillerPeriodMs(66, 400) == 400);    // measured wins
    CHECK(camFillerPeriodMs(500, 400) == 500);   // configured wins
    CHECK(camFillerPeriodMs(0, 0) == 1);         // never zero
    CHECK(camFillerPeriodMs(66, 0) == 66);       // nothing measured yet

    // With the measured cadence the duplicate rate is at most one per frame:
    const uint32_t period = camFillerPeriodMs(camPumpPeriodMs(15), 400);
    CHECK(period == 400);
    CHECK_FALSE(camFillerResend(100, 0, period));   // just sent, producer alive
    CHECK_FALSE(camFillerResend(300, 200, period)); // 200 ms < one period
    CHECK(camFillerResend(500, 400, period));       // one period since the send
    CHECK(camFillerResend(900, 10, period));        // stopped: >= 2 periods
    // Degenerate input never divides by zero.
    CHECK_FALSE(camFillerResend(0, 0, 0));
    CHECK(camFillerResend(0, 5, 0));
}

// CAM-110: a frame small enough for one chunk leaves no bytes in flight. The
// filler must wait for the next publish instead of returning TRY_AGAIN, because
// a chunked response is only re-driven while an ACK credit is available.
TEST_CASE("filler: one-fill frame waits for the next publish, paced duplicates stay") {
    const uint32_t period = camPumpPeriodMs(15);  // high_fps: 66 ms
    // Just after a send the pacing gate refuses a duplicate - the exact case
    // that used to burn the last credit and freeze a QQVGA/q14 stream.
    CHECK_FALSE(camFillerResend(10, 20, period));
    const uint32_t wait = camFillerKeepaliveWaitMs(period, 20);
    CHECK(wait == period - 20);
    CHECK(wait > 0);
    CHECK(wait <= period);                         // bounded AsyncTCP task block
    CHECK(camFillerKeepaliveWaitMs(period, period) == 0);      // duplicate due
    CHECK(camFillerKeepaliveWaitMs(period, period + 5) == 0);  // never underflow
    CHECK(camFillerKeepaliveWaitMs(0, 5) == 0);                // degenerate input
}

TEST_CASE("filler: high-fps JPEG fits one fill, SVGA does not") {
    uint8_t out[1460] = {};  // one TCP MSS-sized chunked fill

    uint8_t small[1300] = {};  // QQVGA/q14 ~1.3 KB (high_fps on the .10)
    CamMjpegWire smallWire;
    camMjpegWireBegin(&smallWire, sizeof(small));
    const size_t smallN = camMjpegWireFill(&smallWire, small, sizeof(small), out, sizeof(out));
    CHECK(smallN > 0);
    CHECK(camMjpegWireDone(&smallWire, sizeof(small)));  // no bytes in flight

    uint8_t big[17600] = {};  // SVGA/q10 ~17.6 KB (standard, measured)
    CamMjpegWire bigWire;
    camMjpegWireBegin(&bigWire, sizeof(big));
    const size_t bigN = camMjpegWireFill(&bigWire, big, sizeof(big), out, sizeof(out));
    CHECK(bigN == sizeof(out));
    CHECK_FALSE(camMjpegWireDone(&bigWire, sizeof(big)));  // ACKs keep driving
}

// --- P6: frame budget per viewer ------------------------------------------
TEST_CASE("fb budget: latest only when viewers + latest + DMA fit in fb_count") {
    // <= 800x600: P2 opens 4 buffers -> 2 viewers + latest + DMA = 4, fits.
    CHECK(camFbKeepLatest(4, CAM_MAX_MJPEG_CLIENTS));
    CHECK(camFbKeepLatest(5, CAM_MAX_MJPEG_CLIENTS));
    // XGA+ on a tight board: 3 buffers cannot hold 2 viewers + latest + DMA,
    // so the photo cache is what gives (photos while streaming then 503).
    CHECK_FALSE(camFbKeepLatest(3, CAM_MAX_MJPEG_CLIENTS));
    CHECK_FALSE(camFbKeepLatest(2, CAM_MAX_MJPEG_CLIENTS));
    // One viewer keeps the old rule (P4): 3 buffers are enough.
    CHECK(camFbKeepLatest(3, 1));
    CHECK_FALSE(camFbKeepLatest(2, 1));
    // The ref table must be able to hold the mailboxes plus the latest.
    CHECK(CAM_FB_REF_SLOTS >= CAM_MAX_MJPEG_CLIENTS + 2);
}

// --- P2: MJPEG wire framing (header+JPEG+CRLF in one contiguous stream) ---
static std::vector<uint8_t> drainWire(CamMjpegWire* w, const std::vector<uint8_t>& frame,
                                      size_t maxLen, int* calls = nullptr) {
    std::vector<uint8_t> out;
    uint8_t buf[4096];
    int n;
    int count = 0;
    do {
        n = (int)camMjpegWireFill(w, frame.empty() ? nullptr : frame.data(),
                                  frame.size(), buf, maxLen);
        if (n > 0) out.insert(out.end(), buf, buf + n);
        count++;
    } while (n > 0 && count < 100000);
    if (calls) *calls = count - 1;
    return out;
}

TEST_CASE("mjpeg wire: header+jpeg+CRLF emitted as one contiguous part") {
    std::vector<uint8_t> frame(300);
    for (size_t i = 0; i < frame.size(); i++) frame[i] = (uint8_t)(i * 7 + 3);
    CamMjpegWire w;
    camMjpegWireBegin(&w, frame.size());
    std::vector<uint8_t> out;
    uint8_t buf[1024];
    size_t n = camMjpegWireFill(&w, frame.data(), frame.size(), buf, sizeof(buf));
    out.insert(out.end(), buf, buf + n);
    CHECK(camMjpegWireDone(&w, frame.size()));
    CHECK(n == w.hdrLen + frame.size() + 2);   // one fill = one chunk
    CHECK(camMjpegWireFill(&w, frame.data(), frame.size(), buf, sizeof(buf)) == 0);

    const std::string hdr((const char*)out.data(), w.hdrLen);
    CHECK(hdr == "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: 300\r\n\r\n");
    CHECK(std::equal(frame.begin(), frame.end(), out.begin() + w.hdrLen));
    CHECK(out[out.size() - 2] == '\r');
    CHECK(out[out.size() - 1] == '\n');
}

TEST_CASE("mjpeg wire: split boundaries and tiny chunks do not lose bytes") {
    std::vector<uint8_t> frame(257);
    for (size_t i = 0; i < frame.size(); i++) frame[i] = (uint8_t)(255 - i);
    CamMjpegWire w;
    camMjpegWireBegin(&w, frame.size());
    const size_t total = w.hdrLen + frame.size() + 2;

    // maxLen=1 forces every header/JPEG/trailer boundary to be crossed.
    std::vector<uint8_t> one = drainWire(&w, frame, 1);
    CHECK(one.size() == total);
    const std::string hdr((const char*)one.data(), w.hdrLen);
    CHECK(hdr.find("Content-Length: 257\r\n") != std::string::npos);
    CHECK(std::equal(frame.begin(), frame.end(), one.begin() + w.hdrLen));
    CHECK(one[one.size() - 2] == '\r');
    CHECK(one[one.size() - 1] == '\n');

    // maxLen=64 splits mid-header, mid-JPEG and mid-CRLF; same exact bytes.
    camMjpegWireBegin(&w, frame.size());
    int calls = 0;
    std::vector<uint8_t> chunks = drainWire(&w, frame, 64, &calls);
    CHECK(chunks == one);
    CHECK(calls > 1);
    CHECK(calls == (int)((total + 63) / 64));  // one fill per maxLen slice

    // Reusing the struct starts a fresh part (next frame in the stream).
    camMjpegWireBegin(&w, 0);
    std::vector<uint8_t> empty = drainWire(&w, std::vector<uint8_t>(), 16);
    CHECK(empty.size() == w.hdrLen + 2);
    CHECK(empty[empty.size() - 2] == '\r');
    CHECK(empty[empty.size() - 1] == '\n');
    // Zero-length output buffer / already-done part is a no-op.
    camMjpegWireBegin(&w, 5);
    CHECK(camMjpegWireFill(&w, frame.data(), 5, nullptr, 10) == 0);
    CHECK(camMjpegWireFill(&w, frame.data(), 5, (uint8_t*)empty.data(), 0) == 0);
}

// --- P10: capture-interval p95 (tail, not the mean) -----------------------
TEST_CASE("jitter: p95 exposes the tail the mean hides") {
    CamPumpJitter j;
    camPumpJitterReset(&j);
    CHECK(camPumpJitterP95(&j) == 0);          // empty window

    // 20 samples at 100 ms and 2 stalls at 400 ms: the mean stays ~127 ms but
    // the tail is what the viewer notices, so p95 must land on the stalls.
    uint32_t t = 0;
    camPumpJitterPush(&j, t);
    for (int i = 0; i < 18; i++) { t += 100; camPumpJitterPush(&j, t); }
    t += 400; camPumpJitterPush(&j, t);
    t += 400; camPumpJitterPush(&j, t);
    uint32_t mean = 0, sd = 0; uint8_t n = 0;
    camPumpJitterStats(&j, &mean, &sd, &n);
    CHECK(n == 20);
    CHECK(mean < 200);                          // the mean hides the stalls
    CHECK(camPumpJitterP95(&j) == 400);         // the tail does not

    // A flat window has p95 == mean == the interval.
    camPumpJitterReset(&j);
    t = 0;
    camPumpJitterPush(&j, t);
    for (int i = 0; i < 10; i++) { t += 83; camPumpJitterPush(&j, t); }
    CHECK(camPumpJitterP95(&j) == 83);

    // Stalls beyond the window are discarded by push (not cadence).
    camPumpJitterReset(&j);
    camPumpJitterPush(&j, 0);
    camPumpJitterPush(&j, 100);
    camPumpJitterPush(&j, 20000);   // ignored, re-anchors
    camPumpJitterPush(&j, 20100);
    CHECK(camPumpJitterP95(&j) == 100);
}
