#pragma once
// Adaptive-start helper (MIT pure C++): learns how fast the room responds
// while the A/C is on and estimates how many minutes to start early.
#include <stdint.h>

namespace IrAdaptive {

struct Model {
    bool hasLast;
    int16_t lastTempDeci;
    uint32_t lastTs;
    bool hasRate;
    int32_t rateDeciPerHour; // EMA of |dT/dt| while A/C is on
};

void init(Model& m);
// Feed a temperature sample (tenths C) and monotonic/epoch seconds.
void observe(Model& m, int16_t tempDeci, uint32_t ts, bool acOn);
// diff > 0 means current temperature is above target (cooling needed).
// Returns minutes to start early, capped by maxLeadMin (0 disables).
uint8_t leadMinutes(int16_t diffDeci, const Model& m, uint8_t maxLeadMin);

} // namespace IrAdaptive
