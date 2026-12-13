// omron_report.h — EMAILDAY section for the Omron (FINS) module.
//
// Reads the day CSV the S7 poll writes (<sys>_S7_DD-MM-YYYY.csv, source S7) and
// builds the same kind of block the other modules append:
//
//   Registos: (Omron 13-12-2026)
//
//   Word 0    min 460.0  med 460.0  max 460.0  (N=12)
//
// Rule of the house: the section reads what the pipeline already wrote (no extra
// sink), so it survives reboots and matches the chart/attachments exactly.
#pragma once

#include "feature_flags.h"

#if ENABLE_OMRON_CLIENT == 1

#include <Arduino.h>
#include <LittleFS.h>
#include <SD_MMC.h>

#include "ConfigManager.h"
#include "littlefs_manager.h"
#include "sd_layout.h"
#include "sdcard.h"
#include "storage_paths.h"

extern ConfigManager configManager;

static bool omronReportOpenDay(const String &rel, File &out) {
    if (sdcardShouldUseSD()) {
        out = SD_MMC.open(rel.c_str(), FILE_READ);
        if (out) return true;
    }
    if (littlefsBegin() && littlefsMounted()) {
        out = LittleFS.open(storageOnLittleFs(rel).c_str(), FILE_READ);
        if (out) return true;
    }
    return false;
}

static bool omronDayReportBuild(const String &dateSuf, String &out) {
    String sys = configManager.getSdcardName();
    if (sys.isEmpty()) sys = configManager.getSystemName();
    if (sys.isEmpty()) sys = "S7_LOG";
    const String rel = sd_layout::dayDataFile(sys, "OMRON", dateSuf, "csv");

    File f;
    if (!omronReportOpenDay(rel, f)) return false;

    struct Agg { char label[24]; char unit[8]; double min, max, sum; uint32_t n; };
    static Agg aggs[24];
    uint8_t count = 0;
    char line[192];
    while (f.available()) {
        const int len = f.readBytesUntil('\n', line, sizeof(line) - 1);
        if (len <= 0) continue;
        line[len] = 0;
        if (line[0] == 0 || line[0] == 't') continue;             // header
        // ts,device,id,fc,addr,type,order,label,value,unit,log,?
        char *save = nullptr;
        char *ts = strtok_r(line, ",", &save);
        (void)strtok_r(nullptr, ",", &save);                      // device
        (void)strtok_r(nullptr, ",", &save);                      // id
        (void)strtok_r(nullptr, ",", &save);                      // fc
        (void)strtok_r(nullptr, ",", &save);                      // addr
        (void)strtok_r(nullptr, ",", &save);                      // type
        (void)strtok_r(nullptr, ",", &save);                      // order
        char *label = strtok_r(nullptr, ",", &save);
        char *value = strtok_r(nullptr, ",", &save);
        char *unit  = strtok_r(nullptr, ",", &save);
        (void)strtok_r(nullptr, ",", &save);                      // scale
        (void)strtok_r(nullptr, ",", &save);                      // offset
        char *ok    = strtok_r(nullptr, ",", &save);              // 13th: ok
        if (!ts || !label || !value || !unit) continue;
        if (ok && ok[0] == '0') continue;                          // failed read
        const double v = atof(value);
        int idx = -1;
        for (uint8_t i = 0; i < count; ++i) {
            if (strncmp(aggs[i].label, label, sizeof(aggs[i].label) - 1) == 0) { idx = i; break; }
        }
        if (idx < 0) {
            if (count >= (uint8_t)(sizeof(aggs) / sizeof(aggs[0]))) continue;
            idx = count++;
            memset(&aggs[idx], 0, sizeof(Agg));
            strncpy(aggs[idx].label, label, sizeof(aggs[idx].label) - 1);
            strncpy(aggs[idx].unit, unit, sizeof(aggs[idx].unit) - 1);
            aggs[idx].min = v;
            aggs[idx].max = v;
        }
        if (v < aggs[idx].min) aggs[idx].min = v;
        if (v > aggs[idx].max) aggs[idx].max = v;
        aggs[idx].sum += v;
        aggs[idx].n++;
    }
    f.close();
    if (count == 0) return false;

    char hdr[64];
    snprintf(hdr, sizeof(hdr), "Registos: (Omron %s)\n\n", dateSuf.c_str());
    out = hdr;
    char row[128];
    for (uint8_t i = 0; i < count; ++i) {
        const Agg &a = aggs[i];
        const double med = a.n ? a.sum / (double)a.n : 0.0;
        snprintf(row, sizeof(row), "%-12.12s min %7.1f  med %7.1f  max %7.1f %-4.4s (N=%lu)\n",
                 a.label, a.min, med, a.max, a.unit, (unsigned long)a.n);
        out += row;
    }
    return true;
}

#else
#include <WString.h>   // the stub below takes String even when S7 is off
static inline bool omronDayReportBuild(const String &, String &) { return false; }
#endif
