#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Compiles the PRODUCTION header directly (strategy 3: compile prod source).
// camera_stream_policy.h holds the two decisions that were wrong in v1.120:
// how many MJPEG viewers the single-slot cache admits, and whether the capture
// pump must run for a recording with no viewer.
#include "../../chatgpt/src/camera_stream_policy.h"
#include "../../chatgpt/src/camera_stream_slots.h"  // ring size vs cap

TEST_CASE("viewer admission: strict single viewer, the 2nd gets 503 (CAM-91)") {
    CHECK(CAM_MAX_MJPEG_CLIENTS == 1);
    CHECK(CAM_MAX_MJPEG_CLIENTS < CAM_STREAM_SLOTS);  // writer always keeps a slot
    CHECK(cameraStreamAdmit(0));        // the one viewer is admitted
    CHECK_FALSE(cameraStreamAdmit(1));  // a concurrent 2nd gets 503 "Stream busy"
    CHECK_FALSE(cameraStreamAdmit(2));
    CHECK_FALSE(cameraStreamAdmit(9));  // zombie leftovers never over-admit
}

// The second viewer must be refused on the spot — no waiting for the 20 s
// zombie timeout, no counter reset, no second stream. This is the exact
// decision the /cam/stream route now takes before touching the camera.
TEST_CASE("route admission: 2nd viewer gets immediate 503 Stream busy (P1)") {
    // First viewer, no previous bytes: admitted.
    CHECK(cameraStreamAdmission(0, 0, false) == CAM_STREAM_ADMIT);
    // Second viewer arrives while the first is streaming: busy, even if the
    // last byte was long ago in absolute terms (live stream keeps pumping).
    CHECK(cameraStreamAdmission(1, 0, true) == CAM_STREAM_BUSY);
    CHECK(cameraStreamAdmission(1, 1000, true) == CAM_STREAM_BUSY);
    CHECK(cameraStreamAdmission(1, CAM_STREAM_ZOMBIE_MS, true) == CAM_STREAM_BUSY);
    CHECK(cameraStreamAdmission(9, 1234, true) == CAM_STREAM_BUSY);
    // Only a counted viewer with no bytes for >20 s is evicted and re-admits.
    CHECK(cameraStreamAdmission(1, CAM_STREAM_ZOMBIE_MS + 1, true) == CAM_STREAM_EVICT_ZOMBIES);
    // No byte timestamp at all (fresh boot) never evicts.
    CHECK(cameraStreamAdmission(1, 0, false) == CAM_STREAM_BUSY);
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
