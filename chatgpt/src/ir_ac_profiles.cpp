#include "ir_ac_profiles.h"

#include <string.h>

namespace IrAc {

static const uint16_t kHdrMarkUs = 3000;
static const uint16_t kHdrSpaceUs = 3000;
static const uint16_t kBitMarkUs = 500;
static const uint16_t kZeroSpaceUs = 500;
static const uint16_t kOneSpaceUs = 1500;
static const uint16_t kTrailMarkUs = 500;
static const uint16_t kSpaceTolUs = 350;
static const uint16_t kHdrTolUs = 600;
static const uint16_t kMarkTolUs = 250;

static bool near(uint32_t v, uint32_t target, uint32_t tol) {
    return (v + tol >= target) && (v <= target + tol);
}

static uint8_t clampChecksum(uint8_t v) { return v & 0xFF; }

static void packBytes(Brand brand, const State& s, uint8_t out[5]) {
    out[0] = (uint8_t)brand;
    out[1] = (uint8_t)((s.power ? 0x01 : 0x00) | ((s.mode & 0x07) << 1) | ((s.swing ? 1 : 0) << 4));
    out[2] = (uint8_t)(s.tempC & 0x3F);
    out[3] = (uint8_t)(s.fan & 0x07);
    uint16_t sum = (uint16_t)out[0] + out[1] + out[2] + out[3];
    out[4] = clampChecksum((uint8_t)(sum ^ 0xA5));
}

static bool unpackBytes(const uint8_t in[5], Brand& brand, State& s) {
    if (in[0] >= kBrandCount) return false;
    uint16_t sum = (uint16_t)in[0] + in[1] + in[2] + in[3];
    uint8_t expect = clampChecksum((uint8_t)(sum ^ 0xA5));
    if (in[4] != expect) return false;
    s.power = (in[1] & 0x01) != 0;
    s.mode = (in[1] >> 1) & 0x07;
    s.swing = ((in[1] >> 4) & 0x01) != 0;
    s.tempC = in[2] & 0x3F;
    s.fan = in[3] & 0x07;
    brand = (Brand)in[0];
    return validState(s);
}

bool validState(const State& s) {
    if (s.mode >= kModeCount) return false;
    if (s.fan >= kFanCount) return false;
    if (s.tempC < kTempMinC || s.tempC > kTempMaxC) return false;
    return true;
}

const char* brandName(Brand b) {
    switch (b) {
        case kBrandHaier: return "haier";
        case kBrandBeko: return "bekko";
        default: return "unknown";
    }
}

bool brandFromName(const char* name, Brand& out) {
    if (!name) return false;
    // accept beko (legacy spelling also accepted)
    const char* n = name;
    bool isHaier = (n[0]=='h'||n[0]=='H') && (n[1]=='a'||n[1]=='A') && (n[2]=='i'||n[2]=='I') && (n[3]=='e'||n[3]=='E') && (n[4]=='r'||n[4]=='R') && n[5]=='\0';
    if (isHaier) { out = kBrandHaier; return true; }
    bool isBekoLegacy = (n[0]=='b'||n[0]=='B') && (n[1]=='e'||n[1]=='E') && (n[2]=='k'||n[2]=='K') && (n[3]=='k'||n[3]=='K') && (n[4]=='o'||n[4]=='O') && n[5]=='\0';
    bool isBeko  = (n[0]=='b'||n[0]=='B') && (n[1]=='e'||n[1]=='E') && (n[2]=='k'||n[2]=='K') && (n[3]=='o'||n[3]=='O') && n[4]=='\0';
    if (isBeko || isBekoLegacy) { out = kBrandBeko; return true; }
    return false;
}

size_t encodeState(Brand brand, const State& state, uint16_t* out, size_t outCap) {
    if (!out || outCap < kAcTimingsCount) return 0;
    if (brand >= kBrandCount || !validState(state)) return 0;
    uint8_t bytes[5];
    packBytes(brand, state, bytes);
    size_t n = 0;
    out[n++] = kHdrMarkUs;
    out[n++] = kHdrSpaceUs;
    for (size_t bi = 0; bi < kAcFrameBytes; bi++) {
        uint8_t v = bytes[bi];
        for (uint8_t bit = 0; bit < 8; bit++) {
            out[n++] = kBitMarkUs;
            out[n++] = (v & (1u << bit)) ? kOneSpaceUs : kZeroSpaceUs;
        }
    }
    out[n++] = kTrailMarkUs;
    return n;
}

bool decodeState(const uint16_t* timings, size_t n, Brand& brandOut, State& stateOut) {
    if (!timings || n != kAcTimingsCount) return false;
    if (!near(timings[0], kHdrMarkUs, kHdrTolUs)) return false;
    if (!near(timings[1], kHdrSpaceUs, kHdrTolUs)) return false;
    uint8_t bytes[5] = {0, 0, 0, 0, 0};
    size_t idx = 2;
    for (size_t bi = 0; bi < kAcFrameBytes; bi++) {
        uint8_t v = 0;
        for (uint8_t bit = 0; bit < 8; bit++) {
            if (idx + 1 >= n) return false;
            uint16_t mark = timings[idx++];
            uint16_t space = timings[idx++];
            if (!near(mark, kBitMarkUs, kMarkTolUs)) return false;
            if (near(space, kOneSpaceUs, kSpaceTolUs)) v |= (uint8_t)(1u << bit);
            else if (!near(space, kZeroSpaceUs, kSpaceTolUs)) return false;
        }
        bytes[bi] = v;
    }
    if (idx >= n) return false;
    if (!near(timings[idx], kTrailMarkUs, kMarkTolUs)) return false;
    return unpackBytes(bytes, brandOut, stateOut);
}

} // namespace IrAc
