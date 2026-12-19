#pragma once
// IR log CSV + EMAILDAY aggregation (MIT). Pure C++, host-testable.

#include <stddef.h>
#include <stdint.h>

namespace IrLog {

static const char* const kCsvHeader =
    "timestamp,temp_c,humidity_pct,pressure_hpa,profile,ac,mode,target_c,action,ok";

enum Action : uint8_t {
    kActionSample = 0,
    kActionOn,
    kActionOff,
    kActionAuto,
    kActionManual,
    kActionError,
    kActionSchedule
};

struct Entry {
    uint32_t ts;
    bool hasSensor;
    int16_t tempCx10;
    int16_t humPctx10;
    int16_t pressHpaX10;
    int16_t profileId;
    bool acOn;
    uint8_t acMode;     // IrAc::Mode (0 cool .. 4 fan); only meaningful when acOn
    int16_t targetCx10;
    uint8_t action;     // Action
    bool ok;
};

struct Report {
    bool valid;
    uint32_t rows;
    bool hasTemp;
    int16_t tempMinX10;
    int16_t tempMaxX10;
    int32_t tempSumX10;
    uint32_t tempCount;
    bool hasHum;
    int16_t humMinX10;
    int16_t humMaxX10;
    int32_t humSumX10;
    uint32_t humCount;
    bool hasPress;
    int16_t pressMinX10;
    int16_t pressMaxX10;
    int32_t pressSumX10;
    uint32_t pressCount;
    uint32_t acOnSeconds;
    int16_t topProfile;
    uint16_t topProfileCount;
};

const char* actionName(uint8_t action);
bool actionFromName(const char* name, uint8_t& out);

// Fixed-width CSV row (no trailing newline). Returns bytes written, 0 on error.
size_t formatCsvRow(const Entry& e, char* out, size_t outSize);
bool parseCsvRow(const char* line, Entry& out);

Report summarizeCsv(const char* csv);
// One-line EMAILDAY summary; false when no valid rows.
bool buildReportLine(const char* csv, char* out, size_t outSize);

} // namespace IrLog
