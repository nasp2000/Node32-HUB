// ir_report.h — EMAILDAY section for Node32-IR.
// Reads the day CSV written by the shared sink (<sys>_IR_DD-MM-YYYY.csv) and
// builds the summary via IrLog::buildReportLine (no second sink).
#pragma once

#include "feature_flags.h"

#if ENABLE_IR_CLIMATE==1

#include <Arduino.h>
#include <string>
#include <LittleFS.h>
#include <SD_MMC.h>

#include "ConfigManager.h"
#include "ir_log.h"
#include "littlefs_manager.h"
#include "sd_layout.h"
#include "sdcard.h"
#include "storage_paths.h"

extern ConfigManager configManager;

static bool irReportOpenDay(const String &rel, File &out) {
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

static bool irDayReportBuild(const String &dateSuf, String &out) {
    String sys = configManager.getSdcardName();
    if (sys.isEmpty()) sys = configManager.getSystemName();
    if (sys.isEmpty()) sys = "IR_LOG";
    const String rel = sd_layout::dayDataFile(sys, "IR", dateSuf, "csv");
    File f;
    if (!irReportOpenDay(rel, f)) return false;

    std::string csv;
    csv.reserve(2048);
    char line[192];
    while (f.available()) {
        const int len = f.readBytesUntil('\n', line, sizeof(line) - 1);
        if (len <= 0) continue;
        line[len] = 0;
        csv += line;
        csv += '\n';
        if (csv.size() > 65536) break; // cap heap for the summary pass
    }
    f.close();

    char summary[320];
    if (!IrLog::buildReportLine(csv.c_str(), summary, sizeof(summary))) return false;
    char hdr[64];
    snprintf(hdr, sizeof(hdr), "Registos: (IR %s)\n\n", dateSuf.c_str());
    out = hdr;
    out += summary;
    out += '\n';
    return true;
}

#else
#include <WString.h>
static inline bool irDayReportBuild(const String &, String &) { return false; }
#endif
