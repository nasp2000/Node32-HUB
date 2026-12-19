#include "ir_adaptive.h"

#include <string.h>

namespace IrAdaptive {

void init(Model& m) {
    memset(&m, 0, sizeof(m));
}

void observe(Model& m, int16_t tempDeci, uint32_t ts, bool acOn) {
    if (!m.hasLast) {
        m.hasLast = true;
        m.lastTempDeci = tempDeci;
        m.lastTs = ts;
        return;
    }
    if (ts > m.lastTs) {
        uint32_t dt = ts - m.lastTs;
        if (acOn && dt >= 30u && dt <= 900u) {
            int32_t dT = (int32_t)tempDeci - (int32_t)m.lastTempDeci;
            int32_t mag = dT < 0 ? -dT : dT;
            int32_t rate = (mag * 3600) / (int32_t)dt;
            if (!m.hasRate) {
                m.rateDeciPerHour = rate;
                m.hasRate = true;
            } else {
                m.rateDeciPerHour = (m.rateDeciPerHour * 4 + rate) / 5;
            }
        }
        m.lastTempDeci = tempDeci;
        m.lastTs = ts;
    }
}

uint8_t leadMinutes(int16_t diffDeci, const Model& m, uint8_t maxLeadMin) {
    if (maxLeadMin == 0 || !m.hasRate || m.rateDeciPerHour <= 0) return 0;
    int32_t diff = diffDeci < 0 ? -(int32_t)diffDeci : (int32_t)diffDeci;
    if (diff <= 0) return 0;
    int32_t minutes = (diff * 60 + m.rateDeciPerHour - 1) / m.rateDeciPerHour;
    if (minutes < 1) minutes = 1;
    if (minutes > (int32_t)maxLeadMin) minutes = (int32_t)maxLeadMin;
    return (uint8_t)minutes;
}

} // namespace IrAdaptive
