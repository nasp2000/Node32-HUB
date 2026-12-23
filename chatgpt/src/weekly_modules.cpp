// weekly_modules.cpp — source registry + EMAILDAY section builders.
//
// The lifecycle and the storage sink live in weekly_rollup.cpp; this file only
// lists which sources are compiled in, and turns each source's day accumulator
// into the email section (same body shape for every source).

#include "weekly_rollup.h"

#include "feature_flags.h"

#include <Arduino.h>
#include <esp_heap_caps.h>

#if ENABLE_MODBUS==1
#include "modbus_report.h"
#include "modbus_weekly.h"
#endif
#if ENABLE_TDK_LAMBDA==1
#include "tdk_endurance.h"
#include "tdk_lambda.h"   // tdkLambdaCsvFlushNow(): the day close reads the file
#include "tdk_weekly.h"
#endif
#if ENABLE_RS232==1
#include "amada_weekly.h"
#endif
#if ENABLE_IPG_LASER==1
#include "ipg_weekly.h"
#endif

#if ENABLE_TDK_LAMBDA==1 || ENABLE_RS232==1 || ENABLE_IPG_LASER==1
static void* _allocCtx(uint32_t size) {
    void* p = heap_caps_calloc(1, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!p) p = calloc(1, size);
    return p;
}
#endif

#if ENABLE_MODBUS==1 || ENABLE_TDK_LAMBDA==1 || ENABLE_RS232==1 || ENABLE_IPG_LASER==1
static const WeeklyRollupModule kModules[] = {
#if ENABLE_MODBUS==1
    {"MODBUS", MODBUS_WEEK_HEADER, sizeof(ModbusWeekCtx),
     modbusWeekReset, modbusWeekFold, modbusWeekHasData, modbusWeekRows},
#endif
#if ENABLE_TDK_LAMBDA==1
    {"TDK", TDK_WEEK_HEADER, sizeof(TdkWeekCtx),
     tdkWeekReset, tdkWeekFold, tdkWeekHasData, tdkWeekRows},
#endif
#if ENABLE_RS232==1
    {"AMADA", AMADA_WEEK_HEADER, sizeof(AmadaWeekCtx),
     amadaWeekReset, amadaWeekFold, amadaWeekHasData, amadaWeekRows},
#endif
#if ENABLE_IPG_LASER==1
    {"IPG", IPG_WEEK_HEADER, sizeof(IpgWeekCtx),
     ipgWeekReset, ipgWeekFold, ipgWeekHasData, ipgWeekRows},
#endif
};
#endif

void weeklyRollupTick() {
#if ENABLE_TDK_LAMBDA==1
    (void)tdkLambdaCsvFlushNow();   // the day close reads the file, not the pending buffer
#endif
#if ENABLE_MODBUS == 1 || ENABLE_IR_CLIMATE == 1
    { extern bool modbusCsvFlushNow(); (void)modbusCsvFlushNow(); }
#endif
#if ENABLE_MODBUS==1 || ENABLE_TDK_LAMBDA==1 || ENABLE_RS232==1 || ENABLE_IPG_LASER==1
    weeklyRollupRun(kModules, sizeof(kModules) / sizeof(kModules[0]));
#endif
#if ENABLE_TDK_LAMBDA==1
    tdkEnduranceTick();   // endurance run: one CSV row per day (own quiet window)
#endif
}

#if ENABLE_TDK_LAMBDA==1
bool tdkDayReportBuild(const String& dateSuf, String& out) {
    out = "";
    (void)tdkLambdaCsvFlushNow();   // same: the email reads the day file
    struct tm day = {};
    if (!weeklyRollupParseDay(dateSuf.c_str(), &day)) return false;
    TdkWeekCtx* ctx = (TdkWeekCtx*)_allocCtx(sizeof(TdkWeekCtx));
    if (!ctx) return false;
    if (!weeklyRollupReadDay("TDK", dateSuf.c_str(), tdkWeekFold, ctx) || !ctx->has) {
        free(ctx);
        return false;
    }
    const std::string body = tdkReportBody(dateSuf.c_str(), *ctx);
    out = String(body.c_str());
    free(ctx);
    return out.length() > 0;
}
#endif

#if ENABLE_RS232==1
bool amadaDayReportBuild(const String& dateSuf, String& out) {
    out = "";
    struct tm day = {};
    if (!weeklyRollupParseDay(dateSuf.c_str(), &day)) return false;
    AmadaWeekCtx* ctx = (AmadaWeekCtx*)_allocCtx(sizeof(AmadaWeekCtx));
    if (!ctx) return false;
    if (!weeklyRollupReadDay("AMADA", dateSuf.c_str(), amadaWeekFold, ctx) || ctx->n <= 0) {
        free(ctx);
        return false;
    }
    const std::string body = amadaReportBody(dateSuf.c_str(), *ctx);
    out = String(body.c_str());
    free(ctx);
    return out.length() > 0;
}
#endif

#if ENABLE_IPG_LASER==1
bool ipgDayReportBuild(const String& dateSuf, String& out) {
    out = "";
    struct tm day = {};
    if (!weeklyRollupParseDay(dateSuf.c_str(), &day)) return false;
    IpgWeekCtx* ctx = (IpgWeekCtx*)_allocCtx(sizeof(IpgWeekCtx));
    if (!ctx) return false;
    if (!weeklyRollupReadDay("IPG", dateSuf.c_str(), ipgWeekFold, ctx) || ctx->commands == 0) {
        free(ctx);
        return false;
    }
    const std::string body = ipgReportBody(dateSuf.c_str(), *ctx);
    out = String(body.c_str());
    free(ctx);
    return out.length() > 0;
}
#endif
