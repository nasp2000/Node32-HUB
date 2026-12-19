#pragma once
// IR RX: NEC decoder + raw timing capture buffer (MIT, no external IR libs).
// Decode works on plain microsecond duration arrays (testable on host).

#include <stddef.h>
#include <stdint.h>

namespace IrRx {

static const size_t kMaxCapture = 512;

struct NecResult {
    bool ok;
    uint8_t address;
    uint8_t command;
    uint16_t rawCount;
};

struct Capture {
    uint16_t timingsUs[kMaxCapture];
    size_t count;
    volatile bool done;

    void reset() { count = 0; done = false; }
    bool push(uint16_t us) {
        if (count >= kMaxCapture) return false;
        timingsUs[count++] = us;
        return true;
    }
};

inline bool near(uint32_t v, uint32_t target, uint32_t tol) {
    return (v + tol >= target) && (v <= target + tol);
}

// Decode a NEC frame from mark/space durations (us), starting with header mark.
// Accepts 67 entries (header mark+space + 32*2 bits + trailing mark) or 68 (trailing space present).
inline NecResult decodeNec(const uint16_t* t, size_t n) {
    NecResult r = {false, 0, 0, (uint16_t)n};
    if (!t) return r;
    if (n != 67 && n != 68) return r;
    if (!near(t[0], 9000, 2000)) return r;
    // Repeat frame: 9ms mark, 2.25ms space, 560us mark
    if (near(t[1], 2250, 500)) {
        r.ok = false; // repeat not decoded as command
        return r;
    }
    if (!near(t[1], 4500, 1000)) return r;

    uint32_t data = 0;
    size_t idx = 2;
    for (uint8_t bit = 0; bit < 32; bit++) {
        if (idx + 1 > n) return r;
        uint16_t mark = t[idx++];
        uint16_t space = (idx < n) ? t[idx++] : 0;
        if (!near(mark, 560, 300)) return r;
        if (near(space, 1690, 500)) {
            data |= (1UL << bit);
        } else if (near(space, 560, 300)) {
            // zero
        } else {
            return r;
        }
    }
    // trailing mark (optional check)
    if (idx < n) {
        uint16_t trail = t[idx];
        if (trail != 0 && !near(trail, 560, 400)) return r;
    }
    uint8_t addr = (uint8_t)(data & 0xFF);
    uint8_t naddr = (uint8_t)((data >> 8) & 0xFF);
    uint8_t cmd = (uint8_t)((data >> 16) & 0xFF);
    uint8_t ncmd = (uint8_t)((data >> 24) & 0xFF);
    if ((uint8_t)(~addr) != naddr) return r;
    if ((uint8_t)(~cmd) != ncmd) return r;
    r.ok = true;
    r.address = addr;
    r.command = cmd;
    return r;
}

bool init(uint8_t gpio);
bool isReady();
bool takeCapture(Capture& out);
NecResult decodeLast();
// Learning capture (internal buffer)
void startCapture();
void stopCapture();
const Capture& capture();

} // namespace IrRx
