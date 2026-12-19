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

    const String rel = modbusCsvPathForDay(source, dayOverride);
    // One sink at a time: USB pen (if the pack enables it and it is mounted) →
    // SD card → LittleFS mirror. Same rule as TDK/IPG/proximity.
#if ENABLE_USB_MSC_STORAGE==1
    if (usbMscReady()) {
        static bool s_usbWarned = false;
        String tmp;
        tmp.reserve(len);
        for (size_t i = 0u; i < len; ++i) tmp += data[i];
        if (usbMscAppendFile(rel.c_str(), tmp)) {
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
        const bool ok = modbusCsvAppendSd(rel, data, len, header);
        if (ok) modbusCsvCountWrite();
        return ok;
    }
    const bool ok = modbusCsvAppendFlash(rel, data, len, header);
    if (ok) modbusCsvCountWrite();
    return ok;
}

bool modbusCsvAppendRowsForDay(const String& rows, const char* source, const char* header,
                               const char* dayOverride) {
    if (rows.isEmpty()) return false;
    return modbusCsvAppendBufferForDay(rows.c_str(), rows.length(), source, header, dayOverride);
}


bool modbusCsvAppendRowsWithHeader(const String& rows, const char* source, const char* header) {
    return modbusCsvAppendRowsForDay(rows, source, header, nullptr);
}

bool modbusCsvAppendRows(const String& rows, const char* source) {
    return modbusCsvAppendRowsWithHeader(rows, source, MODBUS_CSV_HEADER);
}
#endif // ENABLE_MODBUS==1
