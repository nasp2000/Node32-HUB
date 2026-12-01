// storage_paths.h — ONE rule for where a data file lives (T52/UID368 standard).
//
// Every telemetry artefact has ONE relative path, whatever the board:
//   SD        "<rel>"          ex. "/HomeE32/RS232_01-12-2026.csv"
//   LittleFS  "/data<rel>"     ex. "/data/HomeE32/RS232_01-12-2026.csv"
//
// The SD layout stays the reference; LittleFS is the same tree under /data
// (there is no /data_fallback and no /oee root any more — "fallback" was the
// old name for "the same data, another root", which made every reader carry two
// mappings). /config stays outside /data: it is configuration, not telemetry.
//
// Pure / host-testable (String only): tests/native/test_storage_paths.cpp.
#pragma once

#include <Arduino.h>

#define STORAGE_DATA_ROOT "/data"

// True when p already carries the LittleFS data root ("/data" or "/data/...").
static inline bool storagePathHasDataRoot(const String& p) {
    if (p == STORAGE_DATA_ROOT) return true;
    return p.indexOf(String(STORAGE_DATA_ROOT) + "/") == 0;
}

// SD relative path -> LittleFS path. Idempotent (a path already under /data is
// returned unchanged), so writers may call it without knowing the caller.
static inline String storageOnLittleFs(const String& relPath) {
    if (relPath.length() == 0) return String(STORAGE_DATA_ROOT);
    if (storagePathHasDataRoot(relPath)) return relPath;
    if (relPath.charAt(0) == '/') return String(STORAGE_DATA_ROOT) + relPath;
    return String(STORAGE_DATA_ROOT) + "/" + relPath;
}

// LittleFS path -> SD relative path (readers that list the mirror and compare
// with an SD request). Leaves a path without /data untouched.
static inline String storageRelPath(const String& anyPath) {
    if (anyPath == STORAGE_DATA_ROOT) return String("/");
    if (anyPath.indexOf(String(STORAGE_DATA_ROOT) + "/") == 0) {
        return anyPath.substring(String(STORAGE_DATA_ROOT).length());
    }
    return anyPath;
}
