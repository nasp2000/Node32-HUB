// Dedicated P2 test: a manual MJPEG recording with no viewer is fed by the
// staging pump in cameraLoop(), not by a second capture inside cameraRecordTick.
// The measured problem was 5.75 fps on the recorder's own pump vs 12 fps for
// the same camera through staging. These are the production decisions shared
// by both paths (camera_stream_policy.h); the source checks pin the wiring so
// the hand-off cannot silently become a double feed again.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "../../chatgpt/src/camera_stream_policy.h"

#include <cstdio>
#include <string>

#ifndef SRC_DIR_PATH
#define SRC_DIR_PATH "../../chatgpt/src"
#endif

namespace {

std::string readSrc(const char* rel) {
    std::string path = std::string(SRC_DIR_PATH) + "/" + rel;
    FILE* f = fopen(path.c_str(), "rb");
    REQUIRE_MESSAGE(f != nullptr, "cannot read " << path);
    std::string out;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

bool contains(const std::string& text, const char* needle) {
    return text.find(needle) != std::string::npos;
}

}  // namespace

TEST_CASE("P2 pump gate: MJPEG recording with no viewer still captures (2+ variations)") {
    CHECK_FALSE(cameraPumpNeeded(false, false, false));  // truly idle
    CHECK(cameraPumpNeeded(false, false, true));         // manual/motion MJPEG
    CHECK(cameraPumpNeeded(false, true, false));         // H.264 session, no viewer
    CHECK(cameraPumpNeeded(true, false, false));         // viewer only
    CHECK(cameraPumpNeeded(true, false, true));          // viewer + recording
}

TEST_CASE("P2 feed: staged frame goes to the MJPEG file, not to H.264") {
    CHECK(cameraPumpFeedsRecorder(true));
    CHECK_FALSE(cameraPumpFeedsRecorder(false));  // H.264 uses the raw NAL tap
}

TEST_CASE("P2 fallback: recorder tick captures only when staging has gone quiet") {
    const uint32_t t = 100000UL;
    CHECK(cameraRecordIdlePumpDue(t, 0, false, false, false));      // never fed
    CHECK_FALSE(cameraRecordIdlePumpDue(t, t - 1, false, false, false));
    CHECK_FALSE(cameraRecordIdlePumpDue(t, t - 399, false, false, false));
    CHECK(cameraRecordIdlePumpDue(t, t - 400, false, false, false));
    CHECK(cameraRecordIdlePumpDue(t, t - 1000, false, false, false));
    // millis() wrap is just unsigned subtraction, same as the firmware tick.
    CHECK_FALSE(cameraRecordIdlePumpDue(0x100, 0xFFFFFFF0UL, false, false, false));
    CHECK(cameraRecordIdlePumpDue(0x100, 0xFFFFFF00UL, false, false, false));
    // A live feeder means no second capture regardless of heartbeat age.
    CHECK_FALSE(cameraRecordIdlePumpDue(t, 0, true, false, false));         // viewer
    CHECK_FALSE(cameraRecordIdlePumpDue(t, 0, false, true, false));         // motion switch
    CHECK_FALSE(cameraRecordIdlePumpDue(t, 0, false, false, true));         // dashcam/TL
    CHECK_FALSE(cameraRecordIdlePumpDue(t, t - 5000, true, true, true));
}

TEST_CASE("P2 wiring: staging pump feeds the file and publishes the heartbeat") {
    const std::string manager = readSrc("camera_manager.cpp");
    CHECK(contains(manager, "cameraPumpNeeded(s_streamActive, pumpForH264, pumpForRec)"));
    CHECK(contains(manager, "pumpForRec = recMjpeg && !cameraRecordSelfPaced()"));
    CHECK(contains(manager, "cameraPumpFeedsRecorder(recMjpeg)"));
    CHECK(contains(manager, "s_lastPumpFeedMs = millis()"));

    const std::string rec = readSrc("camera_record.cpp");
    CHECK(contains(rec, "cameraRecordIdlePumpDue(nowMs, cameraLoopPumpFeedMs()"));
    CHECK_FALSE(contains(rec, "bool pumpFeeding = pumpFeedMs"));  // inline gate removed
}
