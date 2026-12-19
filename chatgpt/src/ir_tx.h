#pragma once
// IR TX: NEC encoder + raw timing builder (MIT, no external IR libs).
// Timings are microseconds, alternating mark/space starting with mark.

#include <stddef.h>
#include <stdint.h>

namespace IrTx {

static const uint32_t kNecCarrierHz = 38000;
static const uint16_t kNecHdrMarkUs = 9000;
static const uint16_t kNecHdrSpaceUs = 4500;
static const uint16_t kNecBitMarkUs = 560;
static const uint16_t kNecZeroSpaceUs = 560;
static const uint16_t kNecOneSpaceUs = 1690;
static const uint16_t kNecTrailMarkUs = 560;
// Max timings: header(2) + 32*2 bits + trailing mark = 67.
static const size_t kNecMaxTimings = 68;
static const size_t kRawMaxTimings = 512;

inline uint32_t necFrame(uint8_t address, uint8_t command) {
    return (uint32_t)address |
           ((uint32_t)(uint8_t)(~address) << 8) |
           ((uint32_t)command << 16) |
           ((uint32_t)(uint8_t)(~command) << 24);
}

// Encode NEC frame into timings[mark,space,...]. Returns number of entries, 0 on bad args.
inline size_t encodeNec(uint8_t address, uint8_t command, uint16_t* out, size_t outCap) {
    if (!out || outCap < kNecMaxTimings) return 0;
    size_t n = 0;
    out[n++] = kNecHdrMarkUs;
    out[n++] = kNecHdrSpaceUs;
    uint32_t frame = necFrame(address, command);
    for (uint8_t i = 0; i < 32; i++) {
        out[n++] = kNecBitMarkUs;
        out[n++] = (frame & (1UL << i)) ? kNecOneSpaceUs : kNecZeroSpaceUs;
    }
    out[n++] = kNecTrailMarkUs;
    return n;
}

// Copy raw timings with validation. Returns 0 if invalid.
inline size_t buildRaw(const uint16_t* in, size_t inCount, uint16_t* out, size_t outCap) {
    if (!in || !out || inCount == 0 || inCount > outCap || inCount > kRawMaxTimings) return 0;
    for (size_t i = 0; i < inCount; i++) {
        if (in[i] == 0) return 0;
    }
    for (size_t i = 0; i < inCount; i++) out[i] = in[i];
    return inCount;
}

inline bool validNecTimings(const uint16_t* t, size_t n) {
    if (!t || n != kNecMaxTimings - 1) return false; // 67 entries
    if (t[0] < 8000 || t[0] > 10000) return false;
    if (t[1] < 4000 || t[1] > 5000) return false;
    if (t[n - 1] < 300 || t[n - 1] > 800) return false;
    return true;
}

bool init(uint8_t gpio);
bool sendRaw(const uint16_t* timingsUs, size_t count, uint32_t carrierHz = kNecCarrierHz);
bool sendNec(uint8_t address, uint8_t command);
bool isReady();

} // namespace IrTx
