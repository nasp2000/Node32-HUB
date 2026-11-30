// Dedicated P3 test: the MJPEG viewer ring (CAM-76) keeps a slow client from
// freezing publishing. The old v1.120 cache had one slot and waited for the
// pin to clear; with 3 slots the writer always lands in a slot nobody is
// sending from, while the viewer picks the newest generation it has not sent.
// CAM-91 later capped viewers at 1, so 3 slots = writing + pinned + slack.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "../../chatgpt/src/camera_stream_slots.h"
#include "../../chatgpt/src/camera_stream_policy.h"  // viewer cap vs ring size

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

TEST_CASE("P3 ring shape: 2-3 slots, always more slots than viewers") {
    CHECK(CAM_STREAM_SLOTS >= 2);
    CHECK(CAM_STREAM_SLOTS <= 3);
    CHECK(CAM_STREAM_SLOTS == 3);  // the size currently allocated in PSRAM
    // The cap moved 1 (CAM-91) -> 2 (P6/CAM-106); the ring still outnumbers it.
    CHECK(CAM_MAX_MJPEG_CLIENTS >= 1);
    CHECK(CAM_MAX_MJPEG_CLIENTS <= 2);
    CHECK(CAM_STREAM_SLOTS > CAM_MAX_MJPEG_CLIENTS);  // writer keeps a free slot
}

TEST_CASE("P3 slow viewer: one pinned slot never blocks the writer (3 variations)") {
    for (int pinned = 0; pinned < CAM_STREAM_SLOTS; ++pinned) {
        int refs[CAM_STREAM_SLOTS] = {0};
        refs[pinned] = 1;
        for (int cursor = -1; cursor < CAM_STREAM_SLOTS; ++cursor) {
            int w = camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, cursor);
            REQUIRE(w >= 0);             // publishing never stalls on one pin
            CHECK(w != pinned);          // and never clobbers the held frame
        }
    }
    int two[CAM_STREAM_SLOTS] = {1, 0, 1};
    for (int cursor = -1; cursor < CAM_STREAM_SLOTS; ++cursor) {
        CHECK(camStreamPickWriteSlot(two, CAM_STREAM_SLOTS, cursor) == 1);
    }
    int full[CAM_STREAM_SLOTS] = {1, 1, 1};
    CHECK(camStreamPickWriteSlot(full, CAM_STREAM_SLOTS, 0) == -1);  // drop frame
    CHECK(camStreamPickWriteSlot(nullptr, CAM_STREAM_SLOTS, 0) == -1);
}

TEST_CASE("P3 hand-off: viewer follows generations while old slot stays pinned") {
    int refs[CAM_STREAM_SLOTS] = {0};
    uint32_t gens[CAM_STREAM_SLOTS] = {0};

    // Viewer holds slot 0 (gen 10) and is still sending it.
    refs[0] = 1;
    gens[0] = 10;
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, 0) == 1);
    gens[1] = 11;  // writer publishes slot 1
    CHECK(camStreamPickNewest(gens, CAM_STREAM_SLOTS, 10) == 1);
    CHECK(camStreamPickNewest(gens, CAM_STREAM_SLOTS, 11) == -1);  // resend until new frame

    // Viewer pins the new slot before releasing the old one; slack stays free.
    refs[1] = 1;
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, 1) == 2);
    gens[2] = 12;
    CHECK(camStreamPickNewest(gens, CAM_STREAM_SLOTS, 11) == 2);

    // Old frame sent: unpin slot 0 and the writer can reuse it after wrap.
    refs[0] = 0;
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, 2) == 0);
    CHECK(camStreamPickNewest(gens, CAM_STREAM_SLOTS, 12) == -1);
}

TEST_CASE("P3 wiring: PSRAM ring, pin and unpin are in the production manager") {
    const std::string mgr = readSrc("camera_manager.cpp");
    CHECK(contains(mgr, "size_t total = need * (size_t)CAM_STREAM_SLOTS;"));
    CHECK(contains(mgr, "camStreamPickWriteSlot(s_slotRefs, CAM_STREAM_SLOTS, s_publishCursor)"));
    CHECK(contains(mgr, "camStreamPickNewest(s_slotGen, CAM_STREAM_SLOTS, afterGen)"));
    CHECK(contains(mgr, "s_slotRefs[idx]++"));
    CHECK(contains(mgr, "s_slotRefs[slot]--"));
}
