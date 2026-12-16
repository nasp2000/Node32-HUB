#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Compiles the PRODUCTION header directly (strategy 3: compile prod source).
// camera_stream_slots.h is the MJPEG frame ring: the writer publishes into a
// slot no viewer is sending from, and each viewer pins the newest slot it has
// not sent yet. v1.120 had one slot and stopped publishing for ANY pin, which
// is what made a second viewer fatal (CAM-75 -> CAM-76).
#include "../../chatgpt/src/camera_stream_slots.h"

TEST_CASE("write slot: round-robin skips pinned slots and reports a full ring") {
    int refs[CAM_STREAM_SLOTS] = {0};
    // From cursor -1 (fresh session) the writer starts at slot 0.
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, -1) == 0);
    // Then it walks forward: 1, 2, then wraps to 0.
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, 0) == 1);
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, 1) == 2);
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, 2) == 0);

    // A viewer sending from slot 1: the writer goes around it.
    refs[1] = 1;
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, 0) == 2);
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, 2) == 0);
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, 1) == 2);

    // Both remaining slots pinned as well: nothing to write into (drop frame).
    refs[0] = 1;
    refs[2] = 1;
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, 0) == -1);

    // Two viewers sharing one slot still leave a free one (the ring's point).
    refs[0] = 2;
    refs[1] = 0;
    refs[2] = 0;
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, 1) == 2);
}

TEST_CASE("reader slot: newest strictly after the viewer's generation") {
    uint32_t gens[CAM_STREAM_SLOTS] = {0};
    CHECK(camStreamPickNewest(gens, CAM_STREAM_SLOTS, 0) == -1);  // nothing published yet

    gens[0] = 10; gens[1] = 12; gens[2] = 11;
    CHECK(camStreamPickNewest(gens, CAM_STREAM_SLOTS, 0) == 1);    // 12 is newest
    CHECK(camStreamPickNewest(gens, CAM_STREAM_SLOTS, 10) == 1);
    CHECK(camStreamPickNewest(gens, CAM_STREAM_SLOTS, 11) == 1);
    CHECK(camStreamPickNewest(gens, CAM_STREAM_SLOTS, 12) == -1);  // already sent: resend held frame
    CHECK(camStreamPickNewest(gens, CAM_STREAM_SLOTS, 13) == -1);

    // Wrap-around in the generation counter must not go backwards.
    gens[0] = 0xFFFFFFFFu; gens[1] = 0; gens[2] = 0;
    CHECK(camStreamPickNewest(gens, CAM_STREAM_SLOTS, 5) == 0);
    // Slot 0 with gen 0 means "never written" and is never picked.
    CHECK(camStreamPickNewest(gens, CAM_STREAM_SLOTS, 0xFFFFFFFFu) == -1);
}

TEST_CASE("ring shape: 3 slots keep one viewer pinned without stalling") {
    // 1 writer + 1 pinned viewer (CAM-91) + 1 slack, so a slow viewer always
    // keeps the frame it is sending while new ones land elsewhere.
    CHECK(CAM_STREAM_SLOTS == 3);
    int refs[CAM_STREAM_SLOTS] = {1, 1, 0};
    CHECK(camStreamPickWriteSlot(refs, CAM_STREAM_SLOTS, 1) == 2);
}

// --- P4: refcounted frames (S3 path) --------------------------------------
TEST_CASE("fb refs: insert takes the first free slot with one reference") {
    CamFbRefTable t;
    camFbRefReset(&t);
    CHECK(camFbRefHeld(&t) == 0);
    // Nothing valid on a fresh table.
    CHECK_FALSE(camFbRefValid(&t, 0));
    CHECK(camFbRefRetain(&t, 0) == -1);
    CHECK(camFbRefRelease(&t, 0) == -1);

    const int a = camFbRefInsert(&t);   // the capture
    const int b = camFbRefInsert(&t);   // the next frame
    CHECK(a == 0);
    CHECK(b == 1);
    CHECK(camFbRefHeld(&t) == 2);
    CHECK(camFbRefValid(&t, a));
    CHECK(camFbRefValid(&t, b));
    // Out-of-range indices are invalid, never a crash.
    CHECK_FALSE(camFbRefValid(&t, -1));
    CHECK_FALSE(camFbRefValid(&t, CAM_FB_REF_SLOTS));
}

TEST_CASE("fb refs: a full table refuses more frames instead of overwriting") {
    CamFbRefTable t;
    camFbRefReset(&t);
    for (int i = 0; i < CAM_FB_REF_SLOTS; i++) CHECK(camFbRefInsert(&t) == i);
    CHECK(camFbRefHeld(&t) == CAM_FB_REF_SLOTS);
    // The caller drops the frame (and returns the buffer) on -1, exactly like
    // a full ring: a held frame is never silently overwritten.
    CHECK(camFbRefInsert(&t) == -1);
    CHECK(camFbRefHeld(&t) == CAM_FB_REF_SLOTS);
}

TEST_CASE("fb refs: retain/release count holders, last release frees the slot") {
    CamFbRefTable t;
    camFbRefReset(&t);
    const int slot = camFbRefInsert(&t);      // refs 1 (the publish)
    CHECK(slot == 0);
    CHECK(camFbRefRetain(&t, slot) == 2);     // + mailbox
    CHECK(camFbRefRelease(&t, slot) == 1);    // publish drops its own
    CHECK(camFbRefValid(&t, slot));           // the mailbox still owns it
    CHECK(camFbRefHeld(&t) == 1);
    CHECK(camFbRefRelease(&t, slot) == 0);    // viewer unpins: back to the driver
    CHECK_FALSE(camFbRefValid(&t, slot));
    CHECK(camFbRefHeld(&t) == 0);
    CHECK(camFbRefRelease(&t, slot) == -1);   // double release is ignored
    CHECK(camFbRefHeld(&t) == 0);
}

TEST_CASE("fb refs: latest + viewer + one-shot reader share one frame") {
    CamFbRefTable t;
    camFbRefReset(&t);
    const int slot = camFbRefInsert(&t);      // capture
    camFbRefRetain(&t, slot);                 // latest (photo cache)
    camFbRefRetain(&t, slot);                 // viewer mailbox
    camFbRefRelease(&t, slot);                // publish's own reference
    CHECK(camFbRefHeld(&t) == 1);             // ONE buffer held, three owners
    camFbRefRetain(&t, slot);                 // a one-shot reader (photo copy)
    CHECK(camFbRefRelease(&t, slot) == 2);    // reader done
    CHECK(camFbRefRelease(&t, slot) == 1);    // viewer done
    CHECK(camFbRefValid(&t, slot));           // latest still keeps it alive
    CHECK(camFbRefRelease(&t, slot) == 0);    // next publish replaces latest
    CHECK(camFbRefHeld(&t) == 0);
}

TEST_CASE("fb refs: reset drops every slot and starts from zero") {
    CamFbRefTable t;
    camFbRefReset(&t);
    camFbRefInsert(&t);
    const int s = camFbRefInsert(&t);
    camFbRefRetain(&t, s);
    CHECK(camFbRefHeld(&t) == 2);
    camFbRefReset(&t);
    CHECK(camFbRefHeld(&t) == 0);
    for (int i = 0; i < CAM_FB_REF_SLOTS; i++) CHECK_FALSE(camFbRefValid(&t, i));
    // The table is reusable after a reset (session stop -> next session).
    CHECK(camFbRefInsert(&t) == 0);
    CHECK(camFbRefHeld(&t) == 1);
}


// P0 diag (T5): model the S3 mailbox invariant with the refcount primitives.
// "Publish continuous + viewer slow" must not freeze delivery: publish fills the
// mailbox only when empty; viewer taking the mailbox frees it so the next
// publish lands. A slow viewer drops intermediate frames but never blocks
// progress (no stall).
TEST_CASE("S3 mailbox model: slow viewer does not block continuous publish") {
    // Minimal mailbox state: -1 empty, else holds a slot index.
    int mailbox = -1;
    CamFbRefTable t;
    camFbRefReset(&t);
    int published = 0;
    int delivered = 0;

    auto publish = [&](int /*frameNo*/) {
        if (mailbox >= 0) return false;          // mailbox full: drop (real S3 code)
        int slot = camFbRefInsert(&t);           // ref=1 (publish's own)
        REQUIRE(slot >= 0);
        // mailbox takes a ref (real: camFbRefRetain before handing to mailbox)
        camFbRefRetain(&t, slot);                 // ref=2
        mailbox = slot;
        // publish drops its own ref (real: camFbReleaseLocked after handoff)
        camFbRefRelease(&t, slot);                // ref=1 (mailbox owns it)
        published++;
        return true;
    };
    auto viewer_take = [&]() {
        if (mailbox < 0) return false;
        int slot = mailbox;
        mailbox = -1;                              // pin takes the mailbox ref
        int left = camFbRefRelease(&t, slot);      // viewer done -> ref 0
        CHECK(left == 0);                          // last ref -> back to driver
        delivered++;
        return true;
    };

    // 30 frames produced; viewer only consumes every 5th opportunity: must keep
    // progressing (no deadlock/stall) and never leak refs.
    for (int i = 0; i < 30; i++) {
        publish(i);                                // may drop if mailbox full
        if (i % 5 == 0) viewer_take();             // slow viewer
    }
    // drain
    viewer_take();

    CHECK(published >= 6);    // at least the frames the viewer could take
    CHECK(delivered == published);
    CHECK(mailbox == -1);
    CHECK(camFbRefHeld(&t) == 0); // no leaked frame/buffer
}

// P1 T5 (real stall): when the viewer is mid-send (holds pinned frame) the
// mailbox fills with one frame and further publishes used to DROP (mailbox
// full) — so the viewer, after finishing, took one stale frame then the next
// publish had to refill; under the real 2-task timing this produced the
// observed freeze (streamFrames stuck, fbHeld=2, capture healthy). The fix
// REPLACES the mailbox frame with the newer one. This models the interleaved
// publish/pin sequence of the real S3 path.
TEST_CASE("S3 mailbox replace: slow viewer mid-send does not stall delivery") {
    int mailbox = -1;
    CamFbRefTable t;
    camFbRefReset(&t);
    int published = 0;   // frames made available to viewer (filled or replaced)
    int delivered = 0;
    int latestSlot = -1;

    auto publish = [&]() {
        int slot = camFbRefInsert(&t);           // ref=1 (publish own)
        REQUIRE(slot >= 0);
        // (keepLatest false as on real S3: fbCount=3, viewers=1 => 3 >= 2+1 false)
        const int oldMb = mailbox;
        if (oldMb < 0) {
            camFbRefRetain(&t, slot);            // mailbox ref
            mailbox = slot;
        } else {
            // REPLACE: retain new, swap, release old mailbox ref
            camFbRefRetain(&t, slot);
            mailbox = slot;
            camFbRefRelease(&t, oldMb);
        }
        // publish drops own ref
        camFbRefRelease(&t, slot);
        latestSlot = slot;
        published++;
        return true;
    };
    auto viewer_take = [&]() {
        if (mailbox < 0) return false;
        int slot = mailbox;
        mailbox = -1;                              // pin takes mailbox ref
        int left = camFbRefRelease(&t, slot);      // viewer done
        CHECK(left == 0);
        delivered++;
        return true;
    };

    // Frame 1: publish then viewer pins it (takes mailbox ref, holds while sending).
    publish();
    REQUIRE(mailbox >= 0);
    int pinned = mailbox; mailbox = -1;           // viewer pins (mid-send)

    // While viewer is mid-send holding `pinned`, 5 publishes arrive. Old code:
    // mailbox fills once then DROPs the rest -> only 1 frame pending, and the
    // handoff can stall. Replace keeps the newest pending.
    for (int i = 0; i < 5; i++) publish();
    CHECK(mailbox >= 0);                           // mailbox holds newest
    CHECK(camFbRefHeld(&t) == 2);                  // pinned + mailbox newest

    // Viewer finishes sending pinned frame, then takes mailbox.
    CHECK(camFbRefRelease(&t, pinned) == 0);       // unpin old
    REQUIRE(viewer_take());                        // takes newest
    CHECK(delivered == 1);

    // Repeat: hold one pinned frame while bursts of publishes arrive.
    for (int round = 0; round < 20; round++) {
        publish();
        REQUIRE(mailbox >= 0);
        pinned = mailbox; mailbox = -1;            // viewer pins
        for (int i = 0; i < 3; i++) publish();    // burst while mid-send
        REQUIRE(mailbox >= 0);                     // never loses the pending frame
        CHECK(camFbRefRelease(&t, pinned) == 0);   // viewer done with old
        REQUIRE(viewer_take());                    // always makes progress
    }
    CHECK(delivered == 21);
    CHECK(mailbox == -1);
    CHECK(camFbRefHeld(&t) == 0);                  // no leaked frame
}
