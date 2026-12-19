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

struct Rc5Result {
    bool ok;
    bool toggle;
    uint8_t address;
    uint8_t command;
    uint16_t rawCount;
};

struct Rc6Result {
    bool ok;
    bool toggle;
    uint8_t mode;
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

// Expand mark/space microsecond timings into half-bit level cells (1 = mark).
// Returns cell count, 0 on malformed input.
inline size_t expandHalfBits(const uint16_t* t, size_t n, uint32_t halfUs,
                             uint8_t* cells, size_t cellCap) {
    if (!t || !cells || halfUs == 0) return 0;
    size_t out = 0;
    for (size_t i = 0; i < n; i++) {
        uint32_t dur = t[i];
        uint32_t cnt = (dur + halfUs / 2u) / halfUs;
        if (cnt < 1u) cnt = 1u;
        if (cnt > 8u) return 0;
        uint8_t lvl = (i & 1u) ? 0u : 1u;
        if (out + cnt > cellCap) return 0;
        for (uint32_t k = 0; k < cnt; k++) cells[out++] = lvl;
    }
    return out;
}

// RC5: 14 bits (2 start + toggle + 5 address + 6 command), Manchester, T=889 us.
// Accepts either Manchester polarity as long as the two start bits are 1.
inline Rc5Result decodeRc5(const uint16_t* t, size_t n) {
    Rc5Result r = {false, false, 0, 0, (uint16_t)n};
    uint8_t cells[48];
    size_t nc = expandHalfBits(t, n, 889u, cells, sizeof(cells));
    if (nc < 28) return r;
    for (int pol = 0; pol < 2; pol++) {
        uint8_t bits[14];
        bool ok = true;
        for (size_t b = 0; b < 14; b++) {
            uint8_t a = cells[b * 2], c = cells[b * 2 + 1];
            if (a == c) { ok = false; break; }
            uint8_t val = (a == 1 && c == 0) ? 1u : 0u;
            if (pol) val = (uint8_t)(1u - val);
            bits[b] = val;
        }
        if (!ok) continue;
        if (bits[0] != 1 || bits[1] != 1) continue;
        r.ok = true;
        r.toggle = bits[2] != 0;
        uint8_t addr = 0, cmd = 0;
        for (size_t i = 0; i < 5; i++) addr = (uint8_t)((addr << 1) | bits[3 + i]);
        for (size_t i = 0; i < 6; i++) cmd = (uint8_t)((cmd << 1) | bits[8 + i]);
        r.address = addr;
        r.command = cmd;
        return r;
    }
    return r;
}

// RC6 mode 0: 36 kHz, T=444 us, leader 6T mark + 2T space, then
// start(1) + mode(3, 000) + trailer(2 half-bits) + 8-bit address + 8-bit command
// Manchester MSB-first. Returns ok only for mode 0.
inline Rc6Result decodeRc6(const uint16_t* t, size_t n) {
    Rc6Result r = {false, false, 0, 0, 0, (uint16_t)n};
    if (!t || n < 8) return r;
    if (!near(t[0], 2666, 450) || !near(t[1], 889, 250)) return r;
    uint8_t cells[80];
    size_t nc = expandHalfBits(t + 2, n - 2, 444u, cells, sizeof(cells));
    if (nc < 42) return r;
    for (int pol = 0; pol < 2; pol++) {
        uint8_t bits[21];
        bool ok = true;
        for (size_t b = 0; b < 21; b++) {
            uint8_t a = cells[b * 2], c = cells[b * 2 + 1];
            if (a == c) { ok = false; break; }
            uint8_t val = (a == 1 && c == 0) ? 1u : 0u;
            if (pol) val = (uint8_t)(1u - val);
            bits[b] = val;
        }
        if (!ok) continue;
        if (bits[0] != 1) continue;
        uint8_t mode = (uint8_t)((bits[1] << 2) | (bits[2] << 1) | bits[3]);
        if (mode != 0) continue;
        bool toggle = bits[4] != 0;
        uint8_t addr = 0, cmd = 0;
        for (size_t i = 0; i < 8; i++) addr = (uint8_t)((addr << 1) | bits[5 + i]);
        for (size_t i = 0; i < 8; i++) cmd = (uint8_t)((cmd << 1) | bits[13 + i]);
        r.ok = true;
        r.toggle = toggle;
        r.mode = mode;
        r.address = addr;
        r.command = cmd;
        return r;
    }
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
