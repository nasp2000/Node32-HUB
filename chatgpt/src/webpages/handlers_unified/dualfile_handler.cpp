#include "dualfile_handler.h"

#include "../../feature_flags.h"

#if ENABLE_DUALFILE==1

#include <Arduino.h>
#include <FS.h>
#include <LittleFS.h>
#include <esp_task_wdt.h>

#include "../../arduinojson_fix.h"
#include <ArduinoJson.h>

#include "../../ConfigManager.h"
#include "../../littlefs_manager.h"
#include "../../psram_vfs.h"
#include "../../sd_security.h"
#include "../../sdcard.h"
#include "../../usb_msc_storage.h"
#include "../../ftp_client.h"
#include "../../psram_helpers.h"
#include <esp_heap_caps.h>
#include "../../structures.h"

extern ConfigManager configManager;
extern volatile StorageMode currentStorageMode;
extern bool acquireSDAccess(const char* owner, uint32_t timeoutMs);
extern void releaseSDAccess();

// =============================================================================
// Local helpers (duplicated from files_handler.cpp for encapsulation)
// =============================================================================

namespace {

static unsigned long lastSdOperationMs = 0;
static const unsigned long SD_OPERATION_DELAY_MS = 1000;

bool isSdOperationAllowed() {
    unsigned long now = millis();
    unsigned long elapsed = now - lastSdOperationMs;
    if (now < lastSdOperationMs) elapsed = now;
    return elapsed >= SD_OPERATION_DELAY_MS;
}

void updateSdOperationTime() {
    lastSdOperationMs = millis();
}

String getFormValue(const String& src, const char* key) {
    String search = String(key) + "=";
    int idx = src.indexOf(search);
    if (idx < 0) return String();
    int start = idx + search.length();
    int end = src.indexOf('&', start);
    return end < 0 ? src.substring(start) : src.substring(start, end);
}

String resolveStorageType(const HttpRequest& req) {
    const String& q = req.query.length() ? req.query : req.body;
    String storageType = getFormValue(q, "storage");
    storageType.toLowerCase();
    bool supported = false;
#if ENABLE_SDCARD==1
    if (storageType == "sd") supported = true;
#endif
#if ENABLE_FILESYSTEM==1
    if (storageType == "flash") supported = true;
#endif
    if (storageType == "psram" && (psramFound() || psramVFSIsEnabled())) supported = true;
#if ENABLE_USB_MSC_STORAGE==1
    if (storageType == "usb") supported = true;
#endif
    if (storageType == "ftp") supported = true;
    if (supported) return storageType;
#if ENABLE_SDCARD==1
    if (sdcardIsMounted()) return "sd";
#endif
    if (psramVFSIsEnabled()) return "psram";
#if ENABLE_FILESYSTEM==1
    return "flash";
#elif ENABLE_SDCARD==1
    return "sd";
#else
    return "psram";
#endif
}

struct FsResult {
    fs::FS* fs = nullptr;
    bool usesFlash = false;
    bool mounted = false;
};

FsResult getFileSystemByStorage(const String& storageType) {
    FsResult r;
    r.usesFlash = (storageType == "flash");
    if (storageType == "psram") {
        r.mounted = psramVFSIsEnabled();
        return r;
    }
#if ENABLE_USB_MSC_STORAGE==1
    if (storageType == "usb") {
        r.fs = usbMscFileSystem();
        r.mounted = (r.fs != nullptr);
        return r;
    }
#endif
    if (r.usesFlash) {
#if ENABLE_FILESYSTEM==1
        r.mounted = littlefsMounted();
        if (r.mounted) r.fs = &getLittleFS();
#else
        r.mounted = false;
#endif
    } else {
#if ENABLE_SDCARD==1
        if (currentStorageMode == STORAGE_MODE_PSRAM && psramVFSIsEnabled()) {
            r.mounted = false;
            return r;
        }
        r.mounted = sdcardIsMounted();
        if (r.mounted) r.fs = &SD_MMC;
#else
        r.mounted = false;
#endif
    }
    return r;
}

FsResult getFileSystem(const HttpRequest& req) {
    return getFileSystemByStorage(resolveStorageType(req));
}

// Async local copy job (polled by /api/dualfile/copy-status so the page can show % progress)
struct DualFileCopyJob {
    volatile uint8_t state; // 0 idle, 1 running, 2 done, 3 failed
    volatile size_t done;
    volatile size_t total;
    char error[64];
    char path[192];
    String src;
    String dst;
    String srcSt;
    String dstSt;
};

static DualFileCopyJob gCopyJob = {0, 0, 0, {0}, {0}, String(), String(), String(), String()};
static portMUX_TYPE gCopyJobMux = portMUX_INITIALIZER_UNLOCKED;

static bool dualFileCopyStream(FsResult& srcFs, FsResult& dstFs, const String& src, const String& dst,
                               DualFileCopyJob* job, size_t& copiedOut, String& error) {
    copiedOut = 0;
    File srcFile = srcFs.fs->open(src.c_str(), FILE_READ);
    if (!srcFile) { error = "ENOENT"; return false; }
    size_t totalSize = srcFile.size();
    if (job) { job->total = totalSize; job->done = 0; }

    File dstFile = dstFs.fs->open(dst.c_str(), FILE_WRITE);
    if (!dstFile) { srcFile.close(); error = "Cannot create destination"; return false; }

    const size_t kBufSize = 32768;
    uint8_t* heapBuf = (uint8_t*)malloc(kBufSize);
    uint8_t fallbackBuf[2048];
    uint8_t* buf = heapBuf ? heapBuf : fallbackBuf;
    size_t chunkSize = heapBuf ? kBufSize : sizeof(fallbackBuf);
    size_t copied = 0;
    size_t sinceYield = 0;
    const char* failReason = nullptr;
    while (copied < totalSize) {
        size_t toRead = (totalSize - copied > chunkSize) ? chunkSize : (totalSize - copied);
        size_t rd = srcFile.read(buf, toRead);
        if (rd == 0) { failReason = "Read failed"; break; }
        size_t wr = dstFile.write(buf, rd);
        if (wr != rd) { failReason = "Write failed"; break; }
        copied += rd;
        if (job) job->done = copied;
        sinceYield += rd;
        if (sinceYield >= 512UL * 1024UL) { sinceYield = 0; vTaskDelay(1); }
    }
    if (heapBuf) free(heapBuf);

    srcFile.close();
    dstFile.close();
    copiedOut = copied;
    if (dstFs.usesFlash && copied > 0) flashIncrementWriteCount(copied);
    if (!failReason && copied != totalSize) failReason = "Copy incomplete";
    if (failReason) {
        dstFs.fs->remove(dst.c_str());
        error = failReason;
        return false;
    }
    return true;
}

static bool dualFileCopyLocal(String srcSt, String src, String dstSt, String dst,
                              DualFileCopyJob* job, size_t& copiedOut, String& error) {
    FsResult srcFs = getFileSystemByStorage(srcSt);
    if (!srcFs.fs || !srcFs.mounted) { error = "Source storage not mounted"; return false; }
    FsResult dstFs = getFileSystemByStorage(dstSt);
    if (!dstFs.fs || !dstFs.mounted) { error = "Dest storage not mounted"; return false; }
    bool needSdLock = (srcSt == "sd" || dstSt == "sd");
    if (needSdLock && !acquireSDAccess("dualfile-copy-task", 8000)) {
        error = "SD busy";
        return false;
    }
    bool ok = dualFileCopyStream(srcFs, dstFs, src, dst, job, copiedOut, error);
    updateSdOperationTime();
    if (needSdLock) releaseSDAccess();
    return ok;
}

static void dualFileCopyTask(void* pv) {
    (void)pv;
    String src, dst, srcSt, dstSt;
    portENTER_CRITICAL(&gCopyJobMux);
    src = gCopyJob.src; dst = gCopyJob.dst; srcSt = gCopyJob.srcSt; dstSt = gCopyJob.dstSt;
    portEXIT_CRITICAL(&gCopyJobMux);
    String error;
    size_t copied = 0;
    bool ok = dualFileCopyLocal(srcSt, src, dstSt, dst, &gCopyJob, copied, error);
    portENTER_CRITICAL(&gCopyJobMux);
    gCopyJob.done = copied;
    if (ok) {
        gCopyJob.state = 2;
        gCopyJob.error[0] = 0;
    } else {
        gCopyJob.state = 3;
        snprintf(gCopyJob.error, sizeof(gCopyJob.error), "%s", error.length() ? error.c_str() : "Copy failed");
    }
    portEXIT_CRITICAL(&gCopyJobMux);
    vTaskDelete(nullptr);
}

String getParam(const HttpRequest& req, const char* key) {
    String v = getFormValue(req.body, key);
    if (v.length()) return v;
    return getFormValue(req.query, key);
}

static String dualFileParentOf(const String& path) {
    if (path == "/") return "/";
    int slash = path.lastIndexOf('/');
    return slash <= 0 ? String("/") : path.substring(0, slash);
}

static void sendDualFileFtpList(HttpResponse& res, const String& path) {
#if ENABLE_FTP_CLIENT==1
    static const uint16_t kMaxFtpEntries = 32;
    FtpRemoteEntry* entries = (FtpRemoteEntry*)heap_caps_calloc(
        kMaxFtpEntries, sizeof(FtpRemoteEntry), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!entries) {
        res.send(503, "application/json", F("{\"success\":false,\"error\":\"OOM\"}"));
        return;
    }
    uint16_t total = 0;
    String detail;
    bool ok = ftpRemoteDirListPage(path, entries, kMaxFtpEntries, total, detail);
    SpiRamJsonDocument doc(8192);
    doc["success"] = ok;
    doc["path"] = path;
    doc["parent"] = dualFileParentOf(path);
    doc["storage"] = "ftp";
    if (!ok) {
        doc["error"] = detail;
    } else {
        doc["total"] = total;
        doc["truncated"] = total > kMaxFtpEntries;
        JsonArray list = doc.createNestedArray("entries");
        if (path != "/") {
            JsonObject up = list.createNestedObject();
            up["n"] = ".."; up["d"] = 1; up["s"] = 0; up["t"] = 0;
        }
        uint16_t shown = total < kMaxFtpEntries ? total : kMaxFtpEntries;
        for (uint16_t i = 0; i < shown; ++i) {
            JsonObject e = list.createNestedObject();
            e["n"] = entries[i].name;
            e["d"] = entries[i].isDir ? 1 : 0;
            e["s"] = entries[i].size;
            e["t"] = 0;
        }
    }
    heap_caps_free(entries);
    String out;
    serializeJson(doc, out);
    res.sendJson(out);
#else
    (void)path;
    res.send(501, "application/json", F("{\"success\":false,\"error\":\"FTP client disabled\"}"));
#endif
}

} // namespace

// =============================================================================
// GET /api/dualfile/list?path=/&storage=sd
// =============================================================================

void handleDualFileListGet(HttpRequest& req, HttpResponse& res) {
    String path = getParam(req, "path");
    if (!path.length()) path = "/";
    path = SDSecurity::normalizePath(path);
    if (!SDSecurity::isPathSafe(path)) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"Path traversal blocked\"}"));
        return;
    }

    String st = resolveStorageType(req);
    if (st == "ftp") {
        sendDualFileFtpList(res, path);
        return;
    }
    FsResult fsr = getFileSystem(req);
    if (st == "psram" && psramVFSIsEnabled()) {
        // PSRAM VFS listing not supported in Phase 1
        StaticJsonDocument<256> doc;
        doc["success"] = false;
        doc["error"] = F("PSRAM VFS listing not supported");
        doc["path"] = path;
        doc["storage"] = "psram";
        String out;
        serializeJson(doc, out);
        res.sendJson(out);
        return;
    }

#if ENABLE_SDCARD==1
    if (st == "sd") {
        if (!acquireSDAccess("dualfile-list", 8000)) {
            res.send(503, "application/json", F("{\"success\":false,\"error\":\"SD busy\"}"));
            return;
        }
        if (!sdcardIsMounted()) {
            releaseSDAccess();
            StaticJsonDocument<256> doc;
            doc["success"] = false;
            doc["error"] = F("SD not mounted");
            doc["path"] = path;
            doc["storage"] = "sd";
            String out;
            serializeJson(doc, out);
            res.sendJson(out);
            return;
        }
    }
#endif
    if (!fsr.fs || !fsr.mounted) {
#if ENABLE_SDCARD==1
        if (st == "sd") releaseSDAccess();
#endif
        StaticJsonDocument<256> doc;
        doc["success"] = false;
        doc["error"] = F("Storage not mounted");
        doc["path"] = path;
        doc["storage"] = st;
        String out;
        serializeJson(doc, out);
        res.sendJson(out);
        return;
    }

    // Only SD transfers share the SD throttle; USB pen / Flash / PSRAM / FTP
    // panels must load independently (otherwise the second pane gets 429).
    if (st == "sd" && !isSdOperationAllowed()) {
#if ENABLE_SDCARD==1
        if (st == "sd") releaseSDAccess();
#endif
        res.send(429, "application/json", F("{\"success\":false,\"error\":\"Rate limit\"}"));
        return;
    }

    if (st == "sd") updateSdOperationTime();

    File dir = fsr.fs->open(path.c_str());
    if (!dir || !dir.isDirectory()) {
        if (dir) dir.close();
#if ENABLE_SDCARD==1
        if (st == "sd") releaseSDAccess();
#endif
        StaticJsonDocument<256> doc;
        doc["success"] = false;
        doc["error"] = F("ENOENT");
        doc["path"] = path;
        doc["storage"] = st;
        String out;
        serializeJson(doc, out);
        res.sendJson(out);
        return;
    }

    DynamicJsonDocument doc(8192);
    doc["success"] = true;
    doc["path"] = path;
    doc["separator"] = "/";

    if (path == "/") {
        doc["parent"] = nullptr;
    } else {
        String parent = path;
        if (parent.endsWith("/")) parent.remove(parent.length() - 1);
        int slash = parent.lastIndexOf('/');
        parent = (slash <= 0) ? "/" : parent.substring(0, slash);
        doc["parent"] = parent;
    }

    JsonArray entries = doc.createNestedArray("entries");

    // Parent directory entry
    if (path != "/") {
        JsonObject up = entries.createNestedObject();
        up["n"] = "..";
        up["d"] = 1;
        up["s"] = 0;
        up["t"] = 0;
    }

    File entry = dir.openNextFile();
    while (entry) {
        JsonObject e = entries.createNestedObject();
        e["n"] = String(entry.name());
        e["d"] = entry.isDirectory() ? 1 : 0;
        e["s"] = entry.size();
        e["t"] = entry.getLastWrite();
        entry.close();
        entry = dir.openNextFile();
    }
    dir.close();

    doc["storage"] = st;

    // Storage info (total/used/free) - omit if unavailable
    if (fsr.usesFlash) {
#if ENABLE_FILESYSTEM==1
        size_t total = LittleFS.totalBytes();
        size_t used  = LittleFS.usedBytes();
        doc["total_kb"] = total / 1024;
        doc["used_kb"]  = used / 1024;
        doc["free_kb"]  = (total - used) / 1024;
#endif
    }
#if ENABLE_SDCARD==1
    else if (st == "sd") {
        uint64_t total = SD_MMC.totalBytes();
        uint64_t used  = SD_MMC.usedBytes();
        doc["total_kb"] = (unsigned long)(total / 1024);
        doc["used_kb"]  = (unsigned long)(used / 1024);
        doc["free_kb"]  = (unsigned long)((total - used) / 1024);
    }
#endif
#if ENABLE_USB_MSC_STORAGE==1
    else if (st == "usb") {
        uint64_t total = 0, freeBytes = 0;
        if (usbMscSpace(total, freeBytes)) {
            doc["total_kb"] = (unsigned long)(total / 1024);
            doc["used_kb"]  = (unsigned long)((total - freeBytes) / 1024);
            doc["free_kb"]  = (unsigned long)(freeBytes / 1024);
        }
    }
#endif
    else if (st == "flash") {
#if ENABLE_FILESYSTEM==1
        size_t total = LittleFS.totalBytes();
        size_t used  = LittleFS.usedBytes();
        doc["total_kb"] = total / 1024;
        doc["used_kb"]  = used / 1024;
        doc["free_kb"]  = (total - used) / 1024;
#endif
    }

    String out;
    serializeJson(doc, out);
    res.sendJson(out);

#if ENABLE_SDCARD==1
    if (st == "sd") releaseSDAccess();
#endif
}

// =============================================================================
// POST /api/dualfile/copy
//   body: src=<path>&src_storage=<sd|flash>&dst=<path>&dst_storage=<sd|flash>
// =============================================================================

void handleDualFileCopyPost(HttpRequest& req, HttpResponse& res) {
    String src   = getParam(req, "src");
    String dst   = getParam(req, "dst");
    String srcSt = getParam(req, "src_storage");
    String dstSt = getParam(req, "dst_storage");

    if (!src.length() || !dst.length()) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"src and dst required\"}"));
        return;
    }
    if (!srcSt.length()) srcSt = resolveStorageType(req);
    if (!dstSt.length()) dstSt = srcSt;
    src = SDSecurity::normalizePath(src);
    dst = SDSecurity::normalizePath(dst);
    if (!SDSecurity::isPathSafe(src) || !SDSecurity::isPathSafe(dst)) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"Path traversal blocked\"}"));
        return;
    }
    if (srcSt == dstSt && src == dst) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"Source and destination are the same\"}"));
        return;
    }
    if (srcSt == "ftp" || dstSt == "ftp") {
#if ENABLE_FTP_CLIENT==1
        if (srcSt == "ftp" && dstSt == "ftp") {
            res.send(400, "application/json", F("{\"success\":false,\"error\":\"FTP to FTP copy not supported\"}"));
            return;
        }
        bool toFtp = (dstSt == "ftp");
        String localSt = toFtp ? srcSt : dstSt;
        String localPath = toFtp ? src : dst;
        String remotePath = toFtp ? dst : src;
        HttpRequest localReq;
        localReq.query = String("storage=") + localSt;
        FsResult lfs = getFileSystem(localReq);
        if (!lfs.fs || !lfs.mounted) {
            res.send(503, "application/json", F("{\"success\":false,\"error\":\"Local storage not mounted\"}"));
            return;
        }
        bool needSdLock = (localSt == "sd");
        if (needSdLock && !acquireSDAccess("dualfile-copy-ftp", 8000)) {
            res.send(503, "application/json", F("{\"success\":false,\"error\":\"SD busy\"}"));
            return;
        }
        if (!isSdOperationAllowed()) {
            if (needSdLock) releaseSDAccess();
            res.send(429, "application/json", F("{\"success\":false,\"error\":\"Rate limit\"}"));
            return;
        }
        updateSdOperationTime();
        String detail;
        bool ok = false;
        size_t copied = 0;
        if (toFtp) {
            File srcFile = lfs.fs->open(localPath.c_str(), FILE_READ);
            if (srcFile) {
                size_t totalSize = srcFile.size();
                if (totalSize <= 8UL * 1024UL * 1024UL) ok = ftpRemoteStoreFile(srcFile, totalSize, remotePath, detail);
                else detail = "File too large (>8MB)";
                copied = ok ? totalSize : 0;
                srcFile.close();
            } else detail = "ENOENT";
        } else {
            File dstFile = lfs.fs->open(localPath.c_str(), FILE_WRITE);
            if (dstFile) {
                ok = ftpRemoteRetrieveToFile(remotePath, dstFile, detail);
                copied = dstFile.size();
                dstFile.close();
                if (ok && lfs.usesFlash) flashIncrementWriteCount(copied);
            } else detail = "Cannot create destination";
        }
        if (needSdLock) releaseSDAccess();
        StaticJsonDocument<384> doc;
        doc["success"] = ok;
        doc["copied"] = (unsigned long)copied;
        doc["path"] = toFtp ? remotePath : localPath;
        if (!ok) doc["error"] = detail.length() ? detail : String("Copy failed");
        String out;
        serializeJson(doc, out);
        res.sendJson(out);
#else
        res.send(501, "application/json", F("{\"success\":false,\"error\":\"FTP client disabled\"}"));
#endif
        return;
    }

    // Resolve source FS
    HttpRequest srcReq;
    srcReq.query = String("storage=") + srcSt;
    FsResult srcFs = getFileSystem(srcReq);
    if (!srcFs.fs || !srcFs.mounted) {
        res.send(503, "application/json", F("{\"success\":false,\"error\":\"Source storage not mounted\"}"));
        return;
    }

    // Resolve dest FS
    HttpRequest dstReq;
    dstReq.query = String("storage=") + dstSt;
    FsResult dstFs = getFileSystem(dstReq);
    if (!dstFs.fs || !dstFs.mounted) {
        res.send(503, "application/json", F("{\"success\":false,\"error\":\"Dest storage not mounted\"}"));
        return;
    }

    bool needSdLock = (srcSt == "sd" || dstSt == "sd");
    if (needSdLock) {
        if (!acquireSDAccess("dualfile-copy", 8000)) {
            res.send(503, "application/json", F("{\"success\":false,\"error\":\"SD busy\"}"));
            return;
        }
    }

    if (!isSdOperationAllowed()) {
        if (needSdLock) releaseSDAccess();
        res.send(429, "application/json", F("{\"success\":false,\"error\":\"Rate limit\"}"));
        return;
    }

    updateSdOperationTime();

    size_t copied = 0;
    String error;
    bool ok = dualFileCopyStream(srcFs, dstFs, src, dst, nullptr, copied, error);
    updateSdOperationTime();
    if (needSdLock) releaseSDAccess();

    StaticJsonDocument<256> doc;
    doc["success"] = ok;
    doc["copied"] = (unsigned long)copied;
    doc["path"] = dst;
    if (!ok) doc["error"] = error.length() ? error : String("Copy failed");
    String out;
    serializeJson(doc, out);
    res.sendJson(out);
}

// POST /api/dualfile/copy-start → starts async local copy; poll GET /api/dualfile/copy-status
void handleDualFileCopyStartPost(HttpRequest& req, HttpResponse& res) {
    String src   = getParam(req, "src");
    String dst   = getParam(req, "dst");
    String srcSt = getParam(req, "src_storage");
    String dstSt = getParam(req, "dst_storage");

    if (!src.length() || !dst.length()) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"src and dst required\"}"));
        return;
    }
    if (!srcSt.length()) srcSt = resolveStorageType(req);
    if (!dstSt.length()) dstSt = srcSt;
    srcSt.toLowerCase(); dstSt.toLowerCase();
    src = SDSecurity::normalizePath(src);
    dst = SDSecurity::normalizePath(dst);
    if (!SDSecurity::isPathSafe(src) || !SDSecurity::isPathSafe(dst)) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"Path traversal blocked\"}"));
        return;
    }
    if (srcSt == dstSt && src == dst) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"Source and destination are the same\"}"));
        return;
    }
    if (srcSt == "ftp" || dstSt == "ftp") {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"Use sync copy for FTP\"}"));
        return;
    }
    FsResult srcFs = getFileSystemByStorage(srcSt);
    if (!srcFs.fs || !srcFs.mounted) {
        res.send(503, "application/json", F("{\"success\":false,\"error\":\"Source storage not mounted\"}"));
        return;
    }
    FsResult dstFs = getFileSystemByStorage(dstSt);
    if (!dstFs.fs || !dstFs.mounted) {
        res.send(503, "application/json", F("{\"success\":false,\"error\":\"Dest storage not mounted\"}"));
        return;
    }
    if ((srcSt == "sd" || dstSt == "sd") && !isSdOperationAllowed()) {
        res.send(429, "application/json", F("{\"success\":false,\"error\":\"Rate limit\"}"));
        return;
    }
    portENTER_CRITICAL(&gCopyJobMux);
    bool busy = (gCopyJob.state == 1);
    if (!busy) {
        gCopyJob.state = 1;
        gCopyJob.done = 0;
        gCopyJob.total = 0;
        gCopyJob.error[0] = 0;
        gCopyJob.src = src;
        gCopyJob.dst = dst;
        gCopyJob.srcSt = srcSt;
        gCopyJob.dstSt = dstSt;
        snprintf(gCopyJob.path, sizeof(gCopyJob.path), "%s", dst.c_str());
    }
    portEXIT_CRITICAL(&gCopyJobMux);
    if (busy) {
        res.send(409, "application/json", F("{\"success\":false,\"error\":\"Copy already in progress\"}"));
        return;
    }
    if (srcSt == "sd" || dstSt == "sd") updateSdOperationTime();
    BaseType_t created = xTaskCreatePinnedToCore(dualFileCopyTask, "dfCopy", 6144, nullptr, 1, nullptr, 0);
    if (created != pdPASS) {
        portENTER_CRITICAL(&gCopyJobMux);
        gCopyJob.state = 3;
        snprintf(gCopyJob.error, sizeof(gCopyJob.error), "Task create failed");
        portEXIT_CRITICAL(&gCopyJobMux);
        res.send(500, "application/json", F("{\"success\":false,\"error\":\"Task create failed\"}"));
        return;
    }
    StaticJsonDocument<256> doc;
    doc["success"] = true;
    doc["state"] = "running";
    String out;
    serializeJson(doc, out);
    res.sendJson(out);
}

// GET /api/dualfile/copy-status
void handleDualFileCopyStatusGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    uint8_t st;
    size_t done, total;
    char error[sizeof(gCopyJob.error)];
    char path[sizeof(gCopyJob.path)];
    portENTER_CRITICAL(&gCopyJobMux);
    st = gCopyJob.state;
    done = gCopyJob.done;
    total = gCopyJob.total;
    strlcpy(error, gCopyJob.error, sizeof(error));
    strlcpy(path, gCopyJob.path, sizeof(path));
    portEXIT_CRITICAL(&gCopyJobMux);

    StaticJsonDocument<384> doc;
    doc["success"] = (st != 3);
    doc["state"] = (st == 1) ? "running" : (st == 2) ? "done" : (st == 3) ? "failed" : "idle";
    doc["done"] = (unsigned long)done;
    doc["total"] = (unsigned long)total;
    doc["path"] = path;
    if (st == 3) doc["error"] = error;
    String out;
    serializeJson(doc, out);
    res.sendJson(out);
}

// =============================================================================
// GET /api/dualfile/view?path=/x.txt&storage=sd&mode=text&offset=0&limit=4096
// =============================================================================

void handleDualFileViewGet(HttpRequest& req, HttpResponse& res) {
    String path = getParam(req, "path");
    if (!path.length()) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"path required\"}"));
        return;
    }
    path = SDSecurity::normalizePath(path);
    if (!SDSecurity::isPathSafe(path)) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"Path traversal blocked\"}"));
        return;
    }

    long offsetLong = getParam(req, "offset").toInt();
    if (offsetLong < 0) offsetLong = 0;
    size_t offset = (size_t)offsetLong;
    long limitLong = getParam(req, "limit").toInt();
    if (limitLong < 0) limitLong = 0;
    size_t limit = (size_t)limitLong;
    if (limit == 0 || limit > 65536) limit = 4096;
    String mode = getParam(req, "mode");
    if (mode.length() == 0) mode = "text";

    String viewSt = resolveStorageType(req);
    if (viewSt == "ftp") {
#if ENABLE_FTP_CLIENT==1
        String content, detail;
        size_t totalSize = 0;
        bool truncated = false;
        if (!ftpRemoteReadFilePage(path, offset, limit, content, totalSize, truncated, detail)) {
            SpiRamJsonDocument errDoc(512);
            errDoc["success"] = false;
            errDoc["error"] = detail;
            String errOut;
            serializeJson(errDoc, errOut);
            res.sendJson(errOut);
            return;
        }
        SpiRamJsonDocument ftpDoc(limit * 3 + 1024);
        ftpDoc["success"] = true;
        ftpDoc["storage"] = "ftp";
        ftpDoc["total_size"] = (unsigned long)totalSize;
        ftpDoc["truncated"] = truncated;
        ftpDoc["content"] = content;
        String out;
        serializeJson(ftpDoc, out);
        res.sendJson(out);
#else
        res.send(501, "application/json", F("{\"success\":false,\"error\":\"FTP client disabled\"}"));
#endif
        return;
    }

    FsResult fsr = getFileSystem(req);
    if (!fsr.fs || !fsr.mounted) {
        res.send(503, "application/json", F("{\"success\":false,\"error\":\"Storage not mounted\"}"));
        return;
    }

    File f = fsr.fs->open(path.c_str(), FILE_READ);
    if (!f) {
        StaticJsonDocument<256> doc;
        doc["success"] = false;
        doc["error"] = F("ENOENT");
        String out;
        serializeJson(doc, out);
        res.sendJson(out);
        return;
    }

    if (f.isDirectory()) {
        f.close();
        StaticJsonDocument<256> doc;
        doc["success"] = false;
        doc["error"] = F("EISDIR");
        String out;
        serializeJson(doc, out);
        res.sendJson(out);
        return;
    }

    size_t totalSize = f.size();
    if (offset >= totalSize) {
        f.close();
        StaticJsonDocument<256> doc;
        doc["success"] = true;
        doc["total_size"] = (unsigned long)totalSize;
        doc["truncated"] = false;
        doc["content"] = "";
        String out;
        serializeJson(doc, out);
        res.sendJson(out);
        return;
    }
    bool truncated = (totalSize > offset + limit);

    if (offset > 0) f.seek(offset, SeekSet);

    size_t toRead = limit;
    if (offset + toRead > totalSize) toRead = totalSize - offset;

    DynamicJsonDocument doc(8192);
    doc["success"] = true;
    doc["total_size"] = (unsigned long)totalSize;
    doc["truncated"] = truncated;

    if (mode == "hex") {
        // Hex mode: read as bytes, build hex + ascii strings
        uint8_t* buf = (uint8_t*)malloc(toRead > 0 ? toRead : 1);
        if (!buf) {
            f.close();
            res.send(500, "application/json", F("{\"success\":false,\"error\":\"OOM\"}"));
            return;
        }
        size_t rd = f.read(buf, toRead);
        f.close();

        String hexStr;
        hexStr.reserve(rd * 3 + 1);
        String asciiStr;
        asciiStr.reserve(rd + 1);
        char hexBuf[4];
        for (size_t i = 0; i < rd; i++) {
            if (i > 0) hexStr += " ";
            snprintf(hexBuf, sizeof(hexBuf), "%02X", (unsigned int)buf[i]);
            hexStr += hexBuf;
            char c = (char)buf[i];
            asciiStr += (c >= 32 && c < 127) ? c : '.';
        }
        free(buf);
        doc["hex"]   = hexStr;
        doc["ascii"] = asciiStr;
    } else {
        // Text mode
        String content;
        if (toRead > 0) {
            uint8_t* buf = (uint8_t*)malloc(toRead + 1);
            if (!buf) {
                f.close();
                res.send(500, "application/json", F("{\"success\":false,\"error\":\"OOM\"}"));
                return;
            }
            size_t rd = f.read(buf, toRead);
            buf[rd] = 0;
            content = String((char*)buf);
            free(buf);
        }
        f.close();
        doc["content"] = content;
    }

    String out;
    serializeJson(doc, out);
    res.sendJson(out);
}

// =============================================================================
// POST /api/dualfile/write
//   body: path=/x.txt&storage=sd&content=...
// =============================================================================

void handleDualFileWritePost(HttpRequest& req, HttpResponse& res) {
    String path = getParam(req, "path");
    String content = getParam(req, "content");

    String writeSt = resolveStorageType(req);
    if (!path.length()) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"path required\"}"));
        return;
    }
    path = SDSecurity::normalizePath(path);
    if (!SDSecurity::isPathSafe(path)) {
        res.send(400, "application/json", F("{\"success\":false,\"error\":\"Path traversal blocked\"}"));
        return;
    }

    if (content.length() > 65536) {
        res.send(413, "application/json", F("{\"success\":false,\"error\":\"Content too large (>64KB)\"}"));
        return;
    }
    if (writeSt == "ftp") {
#if ENABLE_FTP_CLIENT==1
        String detail;
        bool ok = ftpRemoteStoreBuffer(path, (const uint8_t*)content.c_str(), content.length(), detail);
        StaticJsonDocument<320> doc;
        doc["success"] = ok;
        doc["written"] = (unsigned long)content.length();
        doc["path"] = path;
        if (!ok) doc["error"] = detail.length() ? detail : String("FTP store failed");
        String out;
        serializeJson(doc, out);
        res.sendJson(out);
#else
        res.send(501, "application/json", F("{\"success\":false,\"error\":\"FTP client disabled\"}"));
#endif
        return;
    }

    FsResult fsr = getFileSystem(req);
    if (!fsr.fs || !fsr.mounted) {
        res.send(503, "application/json", F("{\"success\":false,\"error\":\"Storage not mounted\"}"));
        return;
    }

    bool needSdLock = !fsr.usesFlash;
    if (needSdLock) {
        if (!acquireSDAccess("dualfile-write", 8000)) {
            res.send(503, "application/json", F("{\"success\":false,\"error\":\"SD busy\"}"));
            return;
        }
    }

    if (!isSdOperationAllowed()) {
        if (needSdLock) releaseSDAccess();
        res.send(429, "application/json", F("{\"success\":false,\"error\":\"Rate limit\"}"));
        return;
    }

    updateSdOperationTime();

    File f = fsr.fs->open(path.c_str(), FILE_WRITE);
    if (!f) {
        if (needSdLock) releaseSDAccess();
        StaticJsonDocument<256> doc;
        doc["success"] = false;
        doc["error"] = F("Cannot open file for writing");
        String out;
        serializeJson(doc, out);
        res.sendJson(out);
        return;
    }

    size_t written = f.print(content);
    f.close();

    if (fsr.usesFlash) flashIncrementWriteCount(written);
    if (needSdLock) releaseSDAccess();

    StaticJsonDocument<256> doc;
    doc["success"] = true;
    doc["written"] = (unsigned long)written;
    doc["path"] = path;
    String out;
    serializeJson(doc, out);
    res.sendJson(out);
}

// =============================================================================
// POST /api/dualfile/upload (body accumulator, manual route)
// =============================================================================

struct DualFileUploadCtx {
    fs::File file;
    String path;
    String storage;
    String error;
    uint8_t* ftpBuf = nullptr;
    size_t ftpCap = 0;
    bool failed = false;
    bool usesFlash = false;
    bool sdLockAcquired = false;
    size_t written = 0;
    size_t totalSize = 0;
    ~DualFileUploadCtx() {
        if (ftpBuf) heap_caps_free(ftpBuf);
    }
};

void handleDualFileUploadBody(AsyncWebServerRequest* request, uint8_t* data,
    size_t len, size_t index, size_t total) {
    DualFileUploadCtx* ctx = (DualFileUploadCtx*)request->_tempObject;

    if (index == 0) {
        ctx = new (std::nothrow) DualFileUploadCtx();
        if (!ctx) { request->send(500, "application/json", F("{\"success\":false,\"error\":\"OOM\"}")); return; }
        request->_tempObject = ctx;
        ctx->totalSize = total;

        const AsyncWebParameter* pPath = request->getParam("path");
        const AsyncWebParameter* pStor = request->getParam("storage");
        if (!pPath) { ctx->failed = true; return; }
        ctx->path = SDSecurity::normalizePath(pPath->value());
        if (!SDSecurity::isPathSafe(ctx->path)) { ctx->failed = true; return; }
        ctx->storage = pStor ? pStor->value() : String("sd");
        ctx->storage.toLowerCase();

        fs::FS* fs = nullptr;
        if (ctx->storage == "sd") {
#if ENABLE_SDCARD==1
            if (!acquireSDAccess("dualfile-upload", 8000)) { ctx->failed = true; return; }
            ctx->sdLockAcquired = true;
            if (!sdcardIsMounted()) { ctx->failed = true; return; }
            fs = &SD_MMC;
#endif
        } else if (ctx->storage == "flash") {
#if ENABLE_FILESYSTEM==1
            if (!littlefsMounted()) { ctx->failed = true; return; }
            fs = &getLittleFS();
            ctx->usesFlash = true;
#endif
        } else if (ctx->storage == "usb") {
#if ENABLE_USB_MSC_STORAGE==1
            fs = usbMscFileSystem();
#endif
        } else if (ctx->storage == "ftp") {
#if ENABLE_FTP_CLIENT==1
            if (total > 8UL * 1024UL * 1024UL) {
                ctx->error = F("File too large (>8MB)");
                ctx->failed = true;
                return;
            }
            ctx->ftpBuf = (uint8_t*)heap_caps_malloc(total ? total : 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
            if (!ctx->ftpBuf) { ctx->error = F("OOM (PSRAM)"); ctx->failed = true; return; }
            ctx->ftpCap = total;
#else
            ctx->error = F("FTP client disabled");
            ctx->failed = true;
#endif
        }
        if (ctx->storage != "ftp") {
            if (!fs) { ctx->failed = true; return; }

            ctx->file = fs->open(ctx->path.c_str(), FILE_WRITE);
            if (!ctx->file) { ctx->failed = true; return; }
        }
    }

    if (ctx->failed) return;

    if (ctx->storage == "ftp") {
        if (len > 0 && ctx->ftpBuf && index + len <= ctx->ftpCap) {
            memcpy(ctx->ftpBuf + index, data, len);
            ctx->written += len;
        }
    } else if (len > 0) {
        size_t w = ctx->file.write(data, len);
        ctx->written += w;
        if (w != len) {
            ctx->error = F("Write failed");
            ctx->failed = true;
            return;
        }
    }

    if (total > 0 && index + len >= total) {
        if (ctx->storage != "ftp") ctx->file.close();
        ctx->totalSize = total;
    }
}

void handleDualFileUploadPost(AsyncWebServerRequest* request) {
    DualFileUploadCtx* ctx = (DualFileUploadCtx*)request->_tempObject;
    if (!ctx) {
        request->send(400, "application/json", F("{\"success\":false,\"error\":\"No upload data\"}"));
        return;
    }
    if (ctx->file) ctx->file.close();
    if (ctx->sdLockAcquired) releaseSDAccess();
    if (ctx->usesFlash) flashIncrementWriteCount(ctx->written);
    if (!ctx->failed && ctx->storage == "ftp") {
#if ENABLE_FTP_CLIENT==1
        String detail;
        if (!ftpRemoteStoreBuffer(ctx->path, ctx->ftpBuf, ctx->written, detail)) {
            ctx->failed = true;
            ctx->error = detail.length() ? detail : String("FTP store failed");
        }
#else
        ctx->failed = true;
        ctx->error = F("FTP client disabled");
#endif
    }

    if (!ctx->failed && ctx->storage != "ftp" && ctx->totalSize > 0 && ctx->written != ctx->totalSize) {
        ctx->failed = true;
        ctx->error = F("Incomplete upload");
    }

    DynamicJsonDocument doc(384);
    if (ctx->failed) {
        doc["success"] = false;
        doc["error"] = ctx->error.length() ? ctx->error : String(F("Upload failed"));
    } else {
        doc["success"] = true;
        doc["written"] = (unsigned long)ctx->written;
        doc["path"] = ctx->path;
    }
    String out;
    serializeJson(doc, out);
    request->send(ctx->failed ? 500 : 200, "application/json", out);
    delete ctx;
    request->_tempObject = nullptr;
}

#else // ENABLE_DUALFILE==0

void handleDualFileListGet(HttpRequest& req, HttpResponse& res)  { (void)req; res.send(404, "application/json", F("{\"error\":\"DualFile not enabled\"}")); }
void handleDualFileCopyPost(HttpRequest& req, HttpResponse& res) { (void)req; res.send(404, "application/json", F("{\"error\":\"DualFile not enabled\"}")); }
void handleDualFileViewGet(HttpRequest& req, HttpResponse& res)  { (void)req; res.send(404, "application/json", F("{\"error\":\"DualFile not enabled\"}")); }
void handleDualFileWritePost(HttpRequest& req, HttpResponse& res){ (void)req; res.send(404, "application/json", F("{\"error\":\"DualFile not enabled\"}")); }
void handleDualFileUploadPost(AsyncWebServerRequest* request)    { (void)request; request->send(404, "application/json", F("{\"error\":\"DualFile not enabled\"}")); }
void handleDualFileUploadBody(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) { (void)request; (void)data; (void)len; (void)index; (void)total; }

#endif // ENABLE_DUALFILE
