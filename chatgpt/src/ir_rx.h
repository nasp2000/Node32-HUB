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

struct NecExtResult {
    bool ok;
    uint16_t address;
    uint8_t command;
    uint16_t rawCount;
};

struct SamsungResult {
    bool ok;
    uint8_t address;
    uint8_t command;
    uint16_t rawCount;
};

struct SonyResult {
    bool ok;
    uint8_t bits;
    uint8_t device;
    uint8_t command;
    uint8_t extended;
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

// NEC extended: same 32-bit timing shape as NEC, 16-bit address (little endian)
// and 8-bit command + complemented command.
inline NecExtResult decodeNecExt(const uint16_t* t, size_t n) {
    NecExtResult r = {false, 0, 0, (uint16_t)n};
    if (!t) return r;
    if (n != 67 && n != 68) return r;
    if (!near(t[0], 9000, 2000) || !near(t[1], 4500, 1000)) return r;
    uint32_t data = 0;
    size_t idx = 2;
    for (uint8_t bit = 0; bit < 32; bit++) {
        uint16_t mark = t[idx++];
        uint16_t space = (idx < n) ? t[idx++] : 0;
        if (!near(mark, 560, 300)) return r;
        if (near(space, 1690, 500)) data |= (1UL << bit);
        else if (!near(space, 560, 300)) return r;
    }
    uint8_t cmd = (uint8_t)((data >> 16) & 0xFF);
    uint8_t ncmd = (uint8_t)((data >> 24) & 0xFF);
    if ((uint8_t)(~cmd) != ncmd) return r;
    uint16_t addr = (uint16_t)(data & 0xFF) | ((uint16_t)((data >> 8) & 0xFF) << 8);
    r.ok = true;
    r.address = addr;
    r.command = cmd;
    return r;
}

// Samsung32: header 4500/4500, 32 bits LSB-first, address/complement + command/complement.
inline SamsungResult decodeSamsung(const uint16_t* t, size_t n) {
    SamsungResult r = {false, 0, 0, (uint16_t)n};
    if (!t) return r;
    if (n != 67 && n != 68) return r;
    if (!near(t[0], 4500, 700) || !near(t[1], 4500, 700)) return r;
    uint32_t data = 0;
    size_t idx = 2;
    for (uint8_t bit = 0; bit < 32; bit++) {
        uint16_t mark = t[idx++];
        uint16_t space = (idx < n) ? t[idx++] : 0;
        if (!near(mark, 560, 300)) return r;
        if (near(space, 1690, 500)) data |= (1UL << bit);
        else if (!near(space, 560, 300)) return r;
    }
    uint8_t addr = (uint8_t)(data & 0xFF);
    uint8_t naddr = (uint8_t)((data >> 8) & 0xFF);
    uint8_t cmd = (uint8_t)((data >> 16) & 0xFF);
    uint8_t ncmd = (uint8_t)((data >> 24) & 0xFF);
    if ((uint8_t)(~addr) != naddr || (uint8_t)(~cmd) != ncmd) return r;
    r.ok = true;
    r.address = addr;
    r.command = cmd;
    return r;
}

// Sony SIRC (12/15/20 bits): header 2400/600, bit mark 600, space 600 (0) / 1200 (1).
inline SonyResult decodeSony(const uint16_t* t, size_t n) {
    SonyResult r = {false, 0, 0, 0, 0, (uint16_t)n};
    if (!t || n < 26) return r;
    if (!near(t[0], 2400, 500) || !near(t[1], 600, 300)) return r;
    size_t pairs = (n - 2) / 2;
    uint8_t bits = 0;
    if (pairs == 12 || pairs == 15 || pairs == 20) bits = (uint8_t)pairs;
    else if ((pairs == 13 && near(t[n - 1], 600, 300)) ||
             (pairs == 16 && near(t[n - 1], 600, 300)) ||
             (pairs == 21 && near(t[n - 1], 600, 300))) bits = (uint8_t)(pairs - 1);
    if (bits == 0) return r;
    uint32_t data = 0;
    size_t idx = 2;
    for (uint8_t i = 0; i < bits; i++) {
        if (idx + 1 >= n) return r;
        if (!near(t[idx], 600, 300)) return r;
        uint16_t sp = t[idx + 1];
        if (near(sp, 1200, 350)) data |= (1UL << i);
        else if (!near(sp, 600, 300)) return r;
        idx += 2;
    }
    r.ok = true;
    r.bits = bits;
    if (bits == 12) { r.command = (uint8_t)(data & 0x7F); r.device = (uint8_t)((data >> 7) & 0x1F); }
    else if (bits == 15) { r.command = (uint8_t)(data & 0xFF); r.device = (uint8_t)((data >> 8) & 0x7F); }
    else { r.command = (uint8_t)(data & 0x7F); r.device = (uint8_t)((data >> 7) & 0x1F); r.extended = (uint8_t)((data >> 12) & 0xFF); }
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
