#pragma once
// camera_stream_slots.h — MJPEG frame ring (pure selection logic).
//
// v1.120 kept ONE frame buffer for all viewers and only republished it while
// no viewer held a pin. A single slow client therefore froze every other
// viewer, and a second viewer (PAGES/camera.md CAM-75) measured 0.5-1 fps with
// freeHeap 37-43 KB / maxAlloc 2-4 KB and ended in a panic. The fix is a small
// ring: the writer publishes into the next free slot, each viewer pins the
// newest slot it has not sent yet, and a pinned slot is never overwritten.
//
// Header-only and allocation-free so the decisions are unit-tested on Linux
// (tests/native/test_camera_stream_slots.cpp); camera_manager.cpp owns the
// PSRAM and the mutex.

#include <stdint.h>
#include <stddef.h>

// Slots in the ring. 3 = one being written + up to two pinned viewers
// (cap 1 in CAM-91, 2 since P6) + slack, so a slow client never stops
// publishing. Each slot costs one full JPEG buffer in PSRAM; the cap stays at
// 3 because that is the smallest size with a free slot for every viewer state.
#define CAM_STREAM_SLOTS 3

// Pick the slot the writer should publish into. `refs[i] > 0` means a viewer
// is still sending from that slot, so it must not be overwritten. Round-robin
// from `cursor` (the last slot used) so consecutive frames land in different
// slots and a reader still sending slot N sees N+1 published, not N clobbered.
// Returns -1 when every slot is pinned (caller drops the frame: newest wins is
// not worth stalling the capture pump for).
static inline int camStreamPickWriteSlot(const int* refs, int n, int cursor) {
    if (!refs || n <= 0) return -1;
    if (cursor < 0 || cursor >= n) cursor = n - 1;
    for (int k = 1; k <= n; k++) {
        int i = (cursor + k) % n;
        if (refs[i] <= 0) return i;
    }
    return -1;
}

// Pick the newest slot strictly newer than `afterGen` (0 = any). Returns -1
// when nothing new was published since the viewer last sent that frame — the
// caller then re-sends what it already holds to keep the ACK clock alive.
// A slot may be shared by several viewers (read-only); the refcount is what
// stops the writer, not the reader.
static inline int camStreamPickNewest(const uint32_t* gens, int n, uint32_t afterGen) {
    if (!gens || n <= 0) return -1;
    int best = -1;
    uint32_t bestGen = afterGen;
    for (int i = 0; i < n; i++) {
        if (gens[i] != 0 && gens[i] > bestGen) { bestGen = gens[i]; best = i; }
    }
    return best;
}

// --- Refcounted frames (P4) -------------------------------------------------
// The S3 path hands the driver's own JPEG buffers to the readers instead of
// copying them into the ring above. A small table tracks who still holds one:
//   * the pump retains the newest frame   (photo cache / "latest"),
//   * the viewer's mailbox holds the frame waiting to be sent (one per viewer),
//   * a reader pins a frame while it copies or sends it.
// A frame goes back to the driver only when its last reference drops — the same
// idea as the reference build's `capturedFrameRefs[]`, without the copy.
//
// `CAM_FB_REF_SLOTS` must exceed the driver's `fb_count` (P2: up to 4) so that
// a burst (latest + mailbox + one pin + the pump's own pass) always finds a
// slot instead of dropping a frame.
#define CAM_FB_REF_SLOTS 8

struct CamFbRefSlot {
    uint8_t used;   // 1 = this slot holds a frame
    uint8_t refs;   // references on that frame (never 0 while used)
};

struct CamFbRefTable {
    CamFbRefSlot s[CAM_FB_REF_SLOTS];
    uint8_t held;   // frames held (occupied slots, not references)
};

static inline void camFbRefReset(CamFbRefTable* t) {
    if (!t) return;
    for (int i = 0; i < CAM_FB_REF_SLOTS; i++) { t->s[i].used = 0; t->s[i].refs = 0; }
    t->held = 0;
}

static inline uint8_t camFbRefHeld(const CamFbRefTable* t) { return t ? t->held : 0; }

static inline bool camFbRefValid(const CamFbRefTable* t, int i) {
    return t && i >= 0 && i < CAM_FB_REF_SLOTS && t->s[i].used;
}

// Take a reference on a free slot for a freshly captured frame. -1 = table
// full (the caller drops the frame, exactly like a full ring).
static inline int camFbRefInsert(CamFbRefTable* t) {
    if (!t) return -1;
    for (int i = 0; i < CAM_FB_REF_SLOTS; i++) {
        if (!t->s[i].used) {
            t->s[i].used = 1;
            t->s[i].refs = 1;
            t->held++;
            return i;
        }
    }
    return -1;
}

// One more holder on an existing frame. -1 = invalid slot.
static inline int camFbRefRetain(CamFbRefTable* t, int i) {
    if (!camFbRefValid(t, i)) return -1;
    if (t->s[i].refs < 255) t->s[i].refs++;
    return (int)t->s[i].refs;
}

// Drop one holder. Returns the references left, or -1 for an invalid slot.
// 0 means the frame must go back to the driver *now* and the slot is free.
static inline int camFbRefRelease(CamFbRefTable* t, int i) {
    if (!camFbRefValid(t, i)) return -1;
    if (t->s[i].refs > 0) t->s[i].refs--;
    if (t->s[i].refs == 0) {
        t->s[i].used = 0;
        if (t->held) t->held--;
        return 0;
    }
    return (int)t->s[i].refs;
}
