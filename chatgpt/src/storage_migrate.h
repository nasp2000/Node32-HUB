// storage_migrate.h — one-time move of the pre-T52 LittleFS tree into /data.
//
// Before the storage standard (UID368), LittleFS used several roots:
//   /data_fallback/<sys>/...   bulk mirror (RS232/LPT)
//   /oee/...                   OEE daily/weekly
//   /logs, /sensor_history, /DEBUG, /<sys> (TDK/IPG day CSVs + .chart)
// The standard is ONE root: /data + the SD path (storage_paths.h). This moves
// the old tree once per boot, before any reader looks for it. /config is never
// touched. A directory rename is tried first; when the FS refuses it the files
// are copied and the source removed (no data loss, bounded depth).
#pragma once

#include <Arduino.h>
#include <LittleFS.h>
#include "storage_paths.h"

#if ENABLE_FILESYSTEM == 1

static inline String storageMigrateBaseName(const String& path) {
    int slash = path.lastIndexOf('/');
    return (slash >= 0) ? path.substring(slash + 1) : path;
}

// Recursive copy+remove fallback (files only; depth-limited to keep the stack).
static inline bool storageMigrateCopyTree(const String& srcDir, const String& dstDir, int depth) {
    if (depth > 3) return false;
    if (!LittleFS.exists(dstDir.c_str()) && !LittleFS.mkdir(dstDir.c_str())) return false;
    File dir = LittleFS.open(srcDir.c_str());
    if (!dir || !dir.isDirectory()) return false;
    File e = dir.openNextFile();
    while (e) {
        String name = storageMigrateBaseName(String(e.name()));
        bool isDir = e.isDirectory();
        e = dir.openNextFile(); // advance before closing/using the entry
        String src = srcDir + "/" + name;
        String dst = dstDir + "/" + name;
        if (isDir) {
            storageMigrateCopyTree(src, dst, depth + 1);
        } else {
            File in = LittleFS.open(src.c_str(), FILE_READ);
            if (in) {
                File out = LittleFS.open(dst.c_str(), FILE_WRITE);
                if (out) {
                    while (in.available()) out.write((uint8_t)in.read());
                    out.close();
                }
                in.close();
                LittleFS.remove(src.c_str());
            }
        }
    }
    dir.close();
    LittleFS.rmdir(srcDir.c_str());
    return true;
}

static inline void storageMigrateMoveDir(const String& from, const String& to) {
    if (!LittleFS.exists(from.c_str())) return;
    if (LittleFS.exists(to.c_str())) {
        // Partial/duplicate migration: merge by copy, never overwrite blindly.
        storageMigrateCopyTree(from, to, 0);
        return;
    }
    if (LittleFS.rename(from.c_str(), to.c_str())) return;
    if (!storageMigrateCopyTree(from, to, 0)) {
        Serial.printf("[FS_MIGRATE] WARN: %s -> %s failed (left in place)\n", from.c_str(), to.c_str());
    }
}

// One root: /data. Moves every legacy root that can hold telemetry.
static inline void storageMigrateLegacyTreeOnce(const String& sysName) {
    static bool done = false;
    if (done) return;
    done = true;
    if (LittleFS.totalBytes() == 0) return; // not mounted
    const bool hasLegacy = LittleFS.exists("/data_fallback") || LittleFS.exists("/oee") ||
                           LittleFS.exists("/logs") || LittleFS.exists("/sensor_history") ||
                           LittleFS.exists("/DEBUG");
    String sys = sysName.length() ? sysName : String("SD_LOG");
    if (!LittleFS.exists(STORAGE_DATA_ROOT) && !LittleFS.mkdir(STORAGE_DATA_ROOT)) return;

    // /data_fallback/<sys>/... -> /data/<sys>/...
    if (LittleFS.exists("/data_fallback")) {
        File root = LittleFS.open("/data_fallback");
        if (root && root.isDirectory()) {
            File e = root.openNextFile();
            while (e) {
                String name = storageMigrateBaseName(String(e.name()));
                bool isDir = e.isDirectory();
                e = root.openNextFile();
                if (isDir) storageMigrateMoveDir(String("/data_fallback/") + name,
                                                 String(STORAGE_DATA_ROOT) + "/" + name);
            }
            root.close();
        }
        storageMigrateMoveDir("/data_fallback", String(STORAGE_DATA_ROOT) + "/data_fallback");
    }

    // /oee/<name> -> /data/<sys>/<name> (OEE now lives in the sys folder)
    if (LittleFS.exists("/oee")) {
        const String oeeDst = String(STORAGE_DATA_ROOT) + "/" + sys;
        File root = LittleFS.open("/oee");
        if (root && root.isDirectory()) {
            File e = root.openNextFile();
            while (e) {
                String name = storageMigrateBaseName(String(e.name()));
                bool isDir = e.isDirectory();
                e = root.openNextFile();
                if (!isDir) {
                    if (!LittleFS.exists(oeeDst.c_str())) LittleFS.mkdir(oeeDst.c_str());
                    String from = String("/oee/") + name;
                    String to = oeeDst + "/" + name;
                    if (!LittleFS.rename(from.c_str(), to.c_str())) {
                        File in = LittleFS.open(from.c_str(), FILE_READ);
                        File out = LittleFS.open(to.c_str(), FILE_WRITE);
                        if (in && out) {
                            while (in.available()) out.write((uint8_t)in.read());
                            out.close();
                            in.close();
                            LittleFS.remove(from.c_str());
                        } else {
                            if (in) in.close();
                            if (out) out.close();
                        }
                    }
                }
            }
            root.close();
        }
        LittleFS.rmdir("/oee");
    }

    // Same-path roots used before the standard.
    storageMigrateMoveDir("/logs", String(STORAGE_DATA_ROOT) + "/logs");
    storageMigrateMoveDir("/sensor_history", String(STORAGE_DATA_ROOT) + "/sensor_history");
    storageMigrateMoveDir("/DEBUG", String(STORAGE_DATA_ROOT) + "/DEBUG");
    // The old SD-layout mirror root of the configured system (TDK/IPG/.chart).
    if (sys.length()) storageMigrateMoveDir("/" + sys, String(STORAGE_DATA_ROOT) + "/" + sys);

    if (hasLegacy) Serial.println(F("[FS_MIGRATE] legacy roots moved under /data"));
}

#endif // ENABLE_FILESYSTEM
