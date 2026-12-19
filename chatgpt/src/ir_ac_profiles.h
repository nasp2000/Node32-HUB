#pragma once
// AC state + brand encoders (Haier / Bekko). Own MIT encoding.
// State is packed into a 5-byte frame and emitted as mark/space timings (us).

#include <stddef.h>
#include <stdint.h>

#include "ir_tx.h"

namespace IrAc {

enum Brand : uint8_t {
    kBrandHaier = 0,
    kBrandBekko = 1,
    kBrandCount = 2
};

enum Mode : uint8_t {
    kModeCool = 0,
    kModeHeat = 1,
    kModeAuto = 2,
    kModeDry  = 3,
    kModeFan  = 4,
    kModeCount = 5
};

enum Fan : uint8_t {
    kFanAuto = 0,
    kFanLow  = 1,
    kFanMed  = 2,
    kFanHigh = 3,
    kFanCount = 4
};

struct State {
    bool power;
    uint8_t mode;   // Mode
    uint8_t tempC;  // 16..30
    uint8_t fan;    // Fan
    bool swing;
};

static const uint8_t kTempMinC = 16;
static const uint8_t kTempMaxC = 30;
static const uint32_t kAcCarrierHz = IrTx::kNecCarrierHz;
// 5 bytes * 8 bits * 2 + header(2) + trailer(1) = 83 timings
static const size_t kAcFrameBytes = 5;
static const size_t kAcTimingsCount = 2 + (kAcFrameBytes * 8 * 2) + 1;

bool validState(const State& s);
const char* brandName(Brand b);
bool brandFromName(const char* name, Brand& out);

// Encode full state to mark/space timings. Returns timing count, 0 on invalid.
size_t encodeState(Brand brand, const State& state, uint16_t* out, size_t outCap);

// Decode timings back to brand+state. Returns false on invalid.
bool decodeState(const uint16_t* timings, size_t n, Brand& brandOut, State& stateOut);

} // namespace IrAc
