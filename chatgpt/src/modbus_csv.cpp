// modbus_csv.cpp — standard module CSV for Modbus readings.
//
// Same storage convention as the other modules (TDK/IPG/proximity):
//   /{sys}/{sys}_MODBUS_DD-MM-YYYY.csv  (flat day file, sd_layout)
//   SD while mounted, otherwise the LittleFS mirror at /data<path>.
// Header on a new file, one row per logged register per poll, no fake dates
// before the clock is set.
#include "modbus_csv.h"

#include "feature_flags.h"
#if ENABLE_MODBUS==1 || ENABLE_IR_CLIMATE==1

#include <time.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "ConfigManager.h"
#include "littlefs_manager.h"
#include "modbus_core.h"
#include "sd_layout.h"
#include "sdcard.h"
#include "storage_paths.h"
#include "usb_msc_storage.h"   // optional USB pen sink (flag off = no code)
#include "log.h"               // WARN level for the one-shot pen write warning

extern ConfigManager configManager;

namespace {

// Timestamp,device,unit_id,fc,address,type,bit,label,value,unit,scale,offset,ok
const char MODBUS_CSV_HEADER[] =
    "timestamp,device,unit_id,fc,address,type,bit,label,value,unit,scale,offset,ok";

static String modbusCsvPathForDay(const char* source, const char* dayOverride) {
    String sys = configManager.getSdcardName();
    if (sys.isEmpty()) sys = configManager.getSystemName();
    if (sys.isEmpty()) sys = "SD_LOG";
    if (dayOverride && dayOverride[0]) {
        return sd_layout::dayDataFile(sys, source ? source : "MODBUS", String(dayOverride), "csv");
    }
    const time_t now = time(nullptr);
    struct tm ti = {};
    localtime_r(&now, &ti);
    char day[12];
    snprintf(day, sizeof(day), "%02d-%02d-%04d", ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
    return sd_layout::dayDataFile(sys, source ? source : "MODBUS", String(day), "csv");
}


// Rotate day CSV parts at the per-source limit (1 MB EMAILDAY files, 10 MB raw
// SNIFFER CSV): base name for the first part, then _001, _002, ... before the
// extension (still containing the day string).
static String modbusCsvPartPath(const String& base, uint32_t index) {
    if (index == 0u) return base;
    char suffix[8];
    snprintf(suffix, sizeof(suffix), "_%03u", (unsigned)index);
    const int dot = base.lastIndexOf('.');
    if (dot < 0) return base + suffix;
    return base.substring(0, dot) + String(suffix) + base.substring(dot);
}

static size_t modbusCsvPartSize(const String& rel) {
#if ENABLE_USB_MSC_STORAGE==1
    if (usbMscReady()) return (size_t)usbMscFileSize(rel.c_str());
#endif
    if (sdcardShouldUseSD()) {
#if ENABLE_SDCARD==1
        if (!sdMutexLock(pdMS_TO_TICKS(500))) return 0u;
        size_t sz = 0u;
        if (SD_MMC.exists(rel.c_str())) {
            File f = SD_MMC.open(rel.c_str(), FILE_READ);
            if (f) { sz = (size_t)f.size(); f.close(); }
        }
        sdMutexUnlock();
        return sz;
#else
        return 0u;
#endif
    }
#if ENABLE_FILESYSTEM==1
    if (!littlefsBegin() || !littlefsMounted()) return 0u;
    const String path = storageOnLittleFs(rel);
    if (!lfsMutexLock(pdMS_TO_TICKS(500))) return 0u;
    size_t sz = 0u;
    if (LittleFS.exists(path.c_str())) {
        File f = LittleFS.open(path.c_str(), FILE_READ);
        if (f) { sz = (size_t)f.size(); f.close(); }
    }
    lfsMutexUnlock();
    return sz;
#else
    return 0u;
#endif
}

static size_t modbusCsvRotateLimitForSource(const char* source) {
    if (source && strcmp(source, "SNIFFER") == 0)
        return (size_t)MODBUS_CSV_RAW_SNIFFER_ROTATE_BYTES;
    return (size_t)STORAGE_ROTATED_FILE_MAX_SIZE_BYTES;
}

static String modbusCsvPickPart(const String& base, size_t len, size_t limit, bool* isNew) {
    for (uint32_t idx = 0u; idx < 1000u; ++idx) {
        const String rel = modbusCsvPartPath(base, idx);
        const size_t sz = modbusCsvPartSize(rel);
        if (sz == 0u) {
            if (isNew) *isNew = true;
            return rel;
        }
        if (sz + len <= limit) {
            if (isNew) *isNew = false;
            return rel;
        }
    }
    if (isNew) *isNew = false;
    return base;
}

bool modbusCsvAppendSd(const String& rel, const char* data, size_t len, const char* header) {
#if ENABLE_SDCARD==1
    if (!sdMutexLock(pdMS_TO_TICKS(1500))) return false;
    // The direct writers bypass the SD pipeline that creates /<sys>.
    const int slash = rel.lastIndexOf('/');
    if (slash > 0) {
        const String dir = rel.substring(0, slash);
        if (!SD_MMC.exists(dir.c_str())) SD_MMC.mkdir(dir.c_str());
    }
    // FILE_APPEND on a missing file fails on SD_MMC: create it first.
    const bool isNew = !SD_MMC.exists(rel.c_str());
    File f = SD_MMC.open(rel.c_str(), isNew ? FILE_WRITE : FILE_APPEND);
    if (!f) { sdMutexUnlock(); return false; }
    if (f.size() == 0) f.println(header ? header : MODBUS_CSV_HEADER);
    f.write((const uint8_t*)data, len);
    f.close();
    sdMutexUnlock();
    return true;
#else
    (void)rel; (void)data; (void)len;
    return false;
#endif
}

bool modbusCsvAppendFlash(const String& rel, const char* data, size_t len, const char* header) {
#if ENABLE_FILESYSTEM==1
    if (!littlefsBegin() || !littlefsMounted()) return false;
    if (littlefsFreeBytes() < (1024ULL * 1024ULL)) return false;   // /config reserve
    const String path = storageOnLittleFs(rel);
    if (!lfsMutexLock(pdMS_TO_TICKS(2000))) return false;
    const int slash = path.lastIndexOf('/');
    if (slash > 0) {
        const String dir = path.substring(0, slash);
        const int parentSlash = dir.lastIndexOf('/');
        if (parentSlash > 0) {
            const String parent = dir.substring(0, parentSlash);
            if (!LittleFS.exists(parent.c_str())) LittleFS.mkdir(parent.c_str());
        }
        if (!LittleFS.exists(dir.c_str())) LittleFS.mkdir(dir.c_str());
    }
    File f = LittleFS.open(path.c_str(), FILE_APPEND);
    if (!f) { lfsMutexUnlock(); return false; }
    if (f.size() == 0) f.println(header ? header : MODBUS_CSV_HEADER);
    f.write((const uint8_t*)data, len);
    f.close();
    lfsMutexUnlock();
    return true;
#else
    (void)rel; (void)data; (void)len;
    return false;
#endif
}

static uint32_t s_modbusCsvWrites = 0;

static void modbusCsvCountWrite() { s_modbusCsvWrites++; }

} // namespace

uint32_t modbusCsvWriteCount() { return s_modbusCsvWrites; }

const char* modbusCsvTypeName(uint8_t dataType) {
    switch (dataType) {
        case MB_TYPE_INT16:   return "INT16";
        case MB_TYPE_UINT32:  return "UINT32";
        case MB_TYPE_INT32:   return "INT32";
        case MB_TYPE_FLOAT32: return "FLOAT32";
        case MB_TYPE_BIT:     return "BIT";
        default:              return "UINT16";
    }
}

bool modbusCsvAppendBufferForDay(const char* data, size_t len, const char* source,
                                 const char* header, const char* dayOverride) {
    if (!data || len == 0u) return false;
    // Same clock rule as every other day-file writer: no valid clock (NTP or a
    // battery RTC applied at boot) means no file — never a 1970 name.
    const time_t now = time(nullptr);
    if (!sd_layout::clockReady(now)) return false;

    const String relBase = modbusCsvPathForDay(source, dayOverride);
    bool isNewPart = false;
    const String rel = modbusCsvPickPart(relBase, len, modbusCsvRotateLimitForSource(source), &isNewPart);
    const char* hdr = (header && header[0]) ? header : MODBUS_CSV_HEADER;
    // One sink at a time: USB pen (if the pack enables it and it is mounted) →
    // SD card → LittleFS mirror. Same rule as TDK/IPG/proximity.
#if ENABLE_USB_MSC_STORAGE==1
    if (usbMscReady()) {
        static bool s_usbWarned = false;
        bool ok = true;
        if (isNewPart) {
            ok = usbMscAppendFile(rel.c_str(), hdr, strlen(hdr)) &&
                 usbMscAppendFile(rel.c_str(), "\n", 1);
        }
        if (ok) ok = usbMscAppendFile(rel.c_str(), data, len);
        if (ok) {
            modbusCsvCountWrite();
            return true;
        }
        if (!s_usbWarned) {
            s_usbWarned = true;
            sendVirtualMessage(String(F("USB pen: CSV write failed: ")) + rel, WARN);
        }
        return false;
    }
#endif
    if (sdcardShouldUseSD()) {
        const bool ok = modbusCsvAppendSd(rel, data, len, hdr);
        if (ok) modbusCsvCountWrite();
        return ok;
    }
    const bool ok = modbusCsvAppendFlash(rel, data, len, hdr);
    if (ok) modbusCsvCountWrite();
    return ok;
}

// ---- Buffered module CSV sink (Modbus / S7 / Omron / IR direct writers) ----
// One 256 KB PSRAM buffer shared by the active PLC protocol: appends are
// buffered and flushed at 192 KB (75% high-water, same ratio as RS232/TDK
// 128 KB -> 96 KB), on the configured 30-minute interval, or explicitly on
// module switch/poll stop. Each write rotates at 1 MB (EMAILDAY split size).
namespace {
static const size_t MODBUS_CSV_BUF_BYTES = 262144UL;   // 256 KB PSRAM
static const size_t MODBUS_CSV_FLUSH_AT  = 196608UL;   // 192 KB watermark (75%)
static SemaphoreHandle_t s_modCsvMutex = nullptr;
static char*     s_modCsvBuf = nullptr;
static size_t    s_modCsvLen = 0u;
static char      s_modCsvSource[16] = "";
static char      s_modCsvDay[12] = "";
static char      s_modCsvHeader[224] = "";
static uint32_t  s_modCsvWindowMs = 0u;
static uint32_t  s_modCsvLastCheckMs = 0u;

static uint32_t modbusCsvFlushIntervalMs() {
    String v = configManager.getSdcardFlushInterval();
    if (v == "10m") return 10UL * 60UL * 1000UL;
    if (v == "60m") return 60UL * 60UL * 1000UL;
    return 30UL * 60UL * 1000UL;
}

static bool modbusCsvBufEnsure() {
    if (!s_modCsvMutex) s_modCsvMutex = xSemaphoreCreateMutex();
    if (!s_modCsvBuf) {
        s_modCsvBuf = (char*)heap_caps_malloc(MODBUS_CSV_BUF_BYTES + 1u, MALLOC_CAP_SPIRAM);
        if (s_modCsvBuf) s_modCsvBuf[0] = '\0';
    }
    return s_modCsvMutex != nullptr && s_modCsvBuf != nullptr;
}

static bool modbusCsvBufFlushLocked() {
    if (!s_modCsvBuf || s_modCsvLen == 0u) return true;
    const char* src = s_modCsvSource[0] ? s_modCsvSource : "MODBUS";
    const char* hdr = s_modCsvHeader[0] ? s_modCsvHeader : MODBUS_CSV_HEADER;
    const bool ok = modbusCsvAppendBufferForDay(s_modCsvBuf, s_modCsvLen, src, hdr, s_modCsvDay);
    if (!ok) return false;
    s_modCsvLen = 0u;
    s_modCsvBuf[0] = '\0';
    s_modCsvWindowMs = (uint32_t)millis();
    return true;
}

static bool modbusCsvQueueRows(const char* data, size_t len, const char* source,
                               const char* header, const char* dayOverride) {
    if (!data || len == 0u) return false;
    const time_t now = time(nullptr);
    if (!sd_layout::clockReady(now)) return false;
    char day[12];
    if (dayOverride && dayOverride[0]) {
        strncpy(day, dayOverride, 10);
        day[10] = '\0';
    } else {
        struct tm ti = {};
        localtime_r(&now, &ti);
        snprintf(day, sizeof(day), "%02d-%02d-%04d", ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
    }
    const char* src = (source && source[0]) ? source : "MODBUS";
    const char* hdr = (header && header[0]) ? header : MODBUS_CSV_HEADER;

    if (!modbusCsvBufEnsure()) {
        return modbusCsvAppendBufferForDay(data, len, src, hdr, dayOverride ? dayOverride : day);
    }
    if (xSemaphoreTake(s_modCsvMutex, pdMS_TO_TICKS(2000)) != pdTRUE) return false;

    bool ok = true;
    if (s_modCsvLen > 0u &&
        (strcmp(s_modCsvSource, src) != 0 || strncmp(s_modCsvDay, day, 11) != 0 ||
         strcmp(s_modCsvHeader, hdr) != 0)) {
        ok = modbusCsvBufFlushLocked();
    }
    if (ok && s_modCsvLen == 0u) {
        strncpy(s_modCsvSource, src, sizeof(s_modCsvSource) - 1u);
        s_modCsvSource[sizeof(s_modCsvSource) - 1u] = '\0';
        strncpy(s_modCsvDay, day, sizeof(s_modCsvDay) - 1u);
        s_modCsvDay[sizeof(s_modCsvDay) - 1u] = '\0';
        strncpy(s_modCsvHeader, hdr, sizeof(s_modCsvHeader) - 1u);
        s_modCsvHeader[sizeof(s_modCsvHeader) - 1u] = '\0';
        s_modCsvWindowMs = (uint32_t)millis();
    }
    if (ok && s_modCsvLen + len > MODBUS_CSV_BUF_BYTES) {
        ok = modbusCsvBufFlushLocked();
    }
    bool queued = false;
    if (ok && s_modCsvLen + len <= MODBUS_CSV_BUF_BYTES) {
        memcpy(s_modCsvBuf + s_modCsvLen, data, len);
        s_modCsvLen += len;
        s_modCsvBuf[s_modCsvLen] = '\0';
        queued = true;
        if (s_modCsvLen >= MODBUS_CSV_FLUSH_AT) {
            (void)modbusCsvBufFlushLocked();   // on failure the rows stay queued for retry
        }
    }
    xSemaphoreGive(s_modCsvMutex);
    return queued;
}
} // namespace

bool modbusCsvFlushNow() {
    if (!s_modCsvBuf || s_modCsvLen == 0u) return true;
    if (xSemaphoreTake(s_modCsvMutex, pdMS_TO_TICKS(2000)) != pdTRUE) return false;
    const bool ok = modbusCsvBufFlushLocked();
    xSemaphoreGive(s_modCsvMutex);
    return ok;
}

void modbusCsvLoop() {
    if (!s_modCsvBuf || !s_modCsvMutex || s_modCsvLen == 0u) return;
    const uint32_t now = (uint32_t)millis();
    if ((uint32_t)(now - s_modCsvLastCheckMs) < 1000u) return;
    s_modCsvLastCheckMs = now;
    if (s_modCsvWindowMs == 0u) s_modCsvWindowMs = now;
    if ((uint32_t)(now - s_modCsvWindowMs) < modbusCsvFlushIntervalMs()) return;
    (void)modbusCsvFlushNow();
}

bool modbusCsvAppendRowsForDay(const String& rows, const char* source, const char* header,
                               const char* dayOverride) {
    if (rows.isEmpty()) return false;
    return modbusCsvQueueRows(rows.c_str(), rows.length(), source, header, dayOverride);
}


bool modbusCsvAppendRowsWithHeader(const String& rows, const char* source, const char* header) {
    return modbusCsvAppendRowsForDay(rows, source, header, nullptr);
}

bool modbusCsvAppendRows(const String& rows, const char* source) {
    return modbusCsvAppendRowsWithHeader(rows, source, MODBUS_CSV_HEADER);
}
#endif // ENABLE_MODBUS==1
