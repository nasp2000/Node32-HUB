// modbus_weekly.cpp — Modbus adapter for the shared weekly rollup + EMAILDAY.
//
// The weekly writer itself lives in weekly_rollup.cpp (same lifecycle for every
// source); this file only says what a Modbus day line means and builds the email
// section from the same day CSV.

#include "modbus_weekly.h"
#include "modbus_report.h"

#include "feature_flags.h"
#if ENABLE_MODBUS==1

#include <Arduino.h>
#include <esp_heap_caps.h>

#include "weekly_rollup.h"

#define MODBUS_REPORT_MAX_TAGS 128  // MODBUS_MAX_DEVICES x MODBUS_MAX_REGISTERS

struct ModbusReportCtx {
    int count;
    ModbusReportTag tags[MODBUS_REPORT_MAX_TAGS];
};

static void _reportFold(void* p, const char* line, size_t) {
    ModbusReportCtx* c = (ModbusReportCtx*)p;
    ModbusDayTag sample;
    if (!modbusDayParseLine(line, &sample)) return;
    const int hour = (sample.time[0] && sample.time[1])
                         ? (sample.time[0] - '0') * 10 + (sample.time[1] - '0') : 0;
    int idx = -1;
    for (int i = 0; i < c->count; ++i) {
        if (strncmp(c->tags[i].device, sample.device, sizeof(c->tags[i].device) - 1) == 0 &&
            strncmp(c->tags[i].label, sample.label, sizeof(c->tags[i].label) - 1) == 0 &&
            strncmp(c->tags[i].unit, sample.unit, sizeof(c->tags[i].unit) - 1) == 0) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        if (c->count >= MODBUS_REPORT_MAX_TAGS) return;
        modbusReportTagInit(c->tags[c->count], sample.label, sample.unit, sample.type);
        snprintf(c->tags[c->count].device, sizeof(c->tags[c->count].device), "%s", sample.device);
        idx = c->count++;
    }
    modbusReportTagAdd(c->tags[idx], hour, sample.last);
}

bool modbusDayReportBuild(const String& dateSuf, String& out) {
    out = "";
    struct tm day = {};
    if (!weeklyRollupParseDay(dateSuf.c_str(), &day)) return false;

    ModbusReportCtx* ctx = (ModbusReportCtx*)heap_caps_calloc(
        1, sizeof(ModbusReportCtx), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!ctx) ctx = (ModbusReportCtx*)calloc(1, sizeof(ModbusReportCtx));
    if (!ctx) return false;

    if (!weeklyRollupReadDay("MODBUS", dateSuf.c_str(), _reportFold, ctx) ||
        ctx->count == 0) {
        free(ctx);
        return false;
    }
    const std::string body = modbusReportBody(dateSuf.c_str(), ctx->tags, ctx->count);
    out = String(body.c_str());
    free(ctx);
    return out.length() > 0;
}

#endif // ENABLE_MODBUS==1
