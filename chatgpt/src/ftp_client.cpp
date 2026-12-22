#if defined(ARDUINO)
#include "feature_flags.h"
#include "ftp_stream_guard.h"   // storage-lock scope for the upload stream
#include "log.h"  // WARN/INFO/ERROR enum (un-breaks the /config guard)
#if ENABLE_FTP_CLIENT==1

#include "ftp_client.h"
#include "rtc_boot_report.h"
#include "ftp_status_store.h"
#include "config_manager_runtime.h"
#include "runtime_environment.h" // hasNetworkConnectivity() for the monitor tick gate
#include "sdcard.h"
#include "psram_vfs.h"
#include "psram_helpers.h"
#include "littlefs_manager.h"
#include "usb_msc_storage.h"
#include "diag_trace.h"     // RTC-RAM breadcrumbs (survive a WDT reset)
#include <WiFiClient.h>
#include <FS.h>
#include <esp_task_wdt.h>   // feed IDLE0's watchdog during long transfers (see ftpWdtFeed)
#include <lwip/sockets.h>   // bounded, non-blocking data-socket writes (see ftpWriteBounded)
#include <errno.h>
#if ENABLE_SDCARD==1
#include <SD_MMC.h>
#endif
#include <LittleFS.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <esp_heap_caps.h>
#include <algorithm>
#include "psram_alloc.h" // PSRAM-first status store
#include <time.h>
#include "rtc_state_util.h"

// All user-facing messages go through sendVirtualMessage so they reach Serial + Web Monitor.
// NOTE: no default args here — they are declared once in ConfigManager.h/commands.h;
// repeating them is a hard error (-fpermissive) on newer GCC.
extern void sendVirtualMessage(const String& msg, int msgType, bool alreadyFormatted, bool bypassDedup);

// --- Pure helpers (mirrored in native test) ---
bool ftpReplyIs(const char* resp, int code) {
    if (!resp) return false;
    while (*resp == ' ' || *resp == '\r' || *resp == '\n') resp++;
    int v = (resp[0] - '0') * 100 + (resp[1] - '0') * 10 + (resp[2] - '0');
    return v == code;
}

bool ftpParsePasvResponse(const char* resp, char* outIp, size_t ipSize, uint16_t* outPort) {
    if (!resp || !outIp || !outPort || ipSize < 16) return false;
    const char* p = nullptr;
    for (const char* q = resp; *q; q++) if (*q == '(') p = q;
    if (!p) return false;
    int h1, h2, h3, h4, p1, p2;
    if (sscanf(p, "(%d,%d,%d,%d,%d,%d)", &h1, &h2, &h3, &h4, &p1, &p2) != 6) return false;
    if (h1 < 0 || h1 > 255 || h2 < 0 || h2 > 255 || h3 < 0 || h3 > 255 || h4 < 0 || h4 > 255) return false;
    if (p1 < 0 || p1 > 255 || p2 < 0 || p2 > 255) return false;
    snprintf(outIp, ipSize, "%d.%d.%d.%d", h1, h2, h3, h4);
    *outPort = (uint16_t)(p1 * 256 + p2);
    return true;
}

int ftpClampPort(int p) { if (p < 1) return 1; if (p > 65535) return 65535; return p; }
int ftpClampIntervalMin(int m) { if (m < 300) return 300; if (m > 2160) return 2160; return m; }
int ftpClampMaxFiles(int m) { if (m < 1) return 1; if (m > FTP_MAX_FILES_PER_CYCLE) return FTP_MAX_FILES_PER_CYCLE; return m; }

void ftpNormalizeRemotePath(const char* in, char* out, size_t outSize) {
    if (!out || outSize == 0) return;
    if (!in || !*in) { strncpy(out, "/", outSize); out[outSize - 1] = 0; return; }
    size_t j = 0;
    if (in[0] != '/') { out[j++] = '/'; }
    for (size_t i = 0; in[i] && j + 1 < outSize; i++) out[j++] = in[i];
    out[j] = 0;
    while (j > 1 && out[j - 1] == '/') out[--j] = 0;
}

// Remote base folder = board system name (same rule on ALL packs).
// Sanitized for FTP paths; falls back to "Node32" when empty.
static String ftpRemoteBase() {
    String n = configManager.getSystemName();
    String o;
    for (size_t i = 0; i < n.length() && o.length() < 48; i++) {
        char c = n[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_') o += c;
        else if (o.length() && !o.endsWith("-")) o += '-';
    }
    while (o.endsWith("-")) o.remove(o.length() - 1);
    if (!o.length()) o = "Node32";
    return String("/") + o;
}

int ftpRemoteDirList(const char* remotePath, char out[][64], int maxOut) {
    if (!out || maxOut <= 0) return 0;
    char norm[128];
    ftpNormalizeRemotePath(remotePath, norm, sizeof(norm));
    if (strcmp(norm, "/") == 0) return 0;   // root/home already exists
    int count = 0;
    char prefix[64];
    size_t pj = 0;
    prefix[0] = 0;
    const char* s = norm;
    while (*s) {
        while (*s == '/') s++;
        if (!*s) break;
        const char* start = s;
        while (*s && *s != '/') s++;
        size_t seg = (size_t)(s - start);
        if (pj + 1 + seg >= sizeof(prefix)) break;   // too long — stop cleanly
        prefix[pj++] = '/';
        memcpy(prefix + pj, start, seg);
        pj += seg;
        prefix[pj] = 0;
        if (count < maxOut) {
            strncpy(out[count], prefix, 63);
            out[count][63] = 0;
            count++;
        }
    }
    return count;
}

static bool matchExt(const char* filename, const char* ext) {
    size_t fl = strlen(filename), el = strlen(ext);
    if (el == 0 || fl < el) return false;
    const char* tail = filename + fl - el;
    for (size_t i = 0; i < el; i++) {
        char a = tail[i], b = ext[i];
        if (a >= 'A' && a <= 'Z') a += 32;
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return false;
    }
    return true;
}

bool ftpMatchFilter(const char* filename, const char* filter) {
    if (!filename || !*filename) return false;
    if (!filter || !*filter) return true;
    const char* base = filename;
    for (const char* q = filename; *q; q++) if (*q == '/' || *q == '\\') base = q + 1;
    char tmp[96];
    size_t fi = 0;
    // Iterate ;-separated patterns like "*.csv;*.log"
    for (size_t i = 0; ; i++) {
        char c = filter[i];
        if (c == ';' || c == ',' || c == 0) {
            tmp[fi] = 0;
            // trim spaces
            char* s = tmp;
            while (*s == ' ') s++;
            size_t L = strlen(s);
            while (L && s[L - 1] == ' ') s[--L] = 0;
            if (strchr(s, '*')) {
                // Glob pattern: match by the extension after the last dot, so
                // "*.csv", "*.*.csv" and "*.*.*.json" all resolve to ".csv"/".json".
                // A bare "*" (no dot) matches everything.
                const char* dot = strrchr(s, '.');
                if (dot && dot[1]) { if (matchExt(base, dot)) return true; }
                else return true;
            }
            else if (*s && strcmp(s, base) == 0) return true;
            fi = 0;
            if (c == 0) break;
        } else if (fi + 1 < sizeof(tmp)) tmp[fi++] = c;
    }
    return false;
}

bool ftpShouldUpload(const char* filename, size_t fileSize, const char* filter,
                     bool onlyNew, const char* sentList) {
    if (!filename || !*filename || fileSize == 0) return false;
    if (fileSize >= FTP_MAX_UPLOAD_BYTES) return false;
    if (!ftpMatchFilter(filename, filter)) return false;
    if (!onlyNew) return true;
    if (!sentList || !*sentList) return true;
    // sentList holds "name:size" lines; match the exact line with a two-step
    // compare (no fixed-size needle buffer — deep relPaths exceed any stack
    // buffer and then never match, re-uploading every cycle).
    size_t fnLen = strlen(filename);
    const char* p = sentList;
    while (*p) {
        while (*p == '\r' || *p == '\n' || *p == ' ') p++;
        if (!*p) break;
        if (strncmp(p, filename, fnLen) == 0 && p[fnLen] == ':') {
            const char* num = p + fnLen + 1;
            char* end = nullptr;
            unsigned long v = strtoul(num, &end, 10);
            if (end != num && v == (unsigned long)fileSize &&
                (*end == '\r' || *end == '\n' || *end == 0)) return false;
        }
        while (*p && *p != '\n') p++;
    }
    return true;
}

size_t ftpSentKeepOffset(const char* buf, size_t len, size_t keepMax) {
    if (!buf || len <= keepMax) return 0;
    size_t cut = len - keepMax;
    if (cut > 0 && buf[cut - 1] == '\n') return cut;  // already line-aligned
    size_t i = cut;
    while (i < len && buf[i] != '\n') i++;
    if (i + 1 < len) return i + 1;  // first whole line inside the window
    return 0;                       // only a partial tail fits: keep all
}

void ftpSentTailWindow(size_t fileSize, size_t want, size_t slack,
                       size_t* seekOut, size_t* lenOut) {
    size_t cap = want + slack;
    size_t len = (fileSize > cap) ? cap : fileSize;
    if (seekOut) *seekOut = fileSize - len;
    if (lenOut) *lenOut = len;
}

bool ftpIsConnectFailure(const char* detail) {
    if (!detail || !*detail) return false;
    // Exact tokens produced by ftpLogin()/connect above. Per-file failures
    // ("TYPE/PASV/STOR/SIZE/data/open-read") must NOT match here.
    static const char* const kConnect[] = {
        "control connect failed",
        "greeting:",
        "USER timeout",
        "USER rejected:",
        "PASS timeout",
        "login failed:",
    };
    for (size_t i = 0; i < sizeof(kConnect) / sizeof(kConnect[0]); i++) {
        const char* t = kConnect[i];
        size_t n = strlen(t);
        if (strncmp(detail, t, n) == 0) return true;
    }
    return false;
}

FtpLocalFs ftpParseLocalRef(const char* ref, const char*& outPath) {
    if (ref && strncmp(ref, "SD:", 3) == 0) { outPath = ref[3] ? ref + 3 : "/"; return FTP_FS_SD; }
    if (ref && strncmp(ref, "PSRAM:", 6) == 0) { outPath = ref[6] ? ref + 6 : "/"; return FTP_FS_PSRAM; }
    if (ref && strncmp(ref, "LFS:", 4) == 0) { outPath = ref[4] ? ref + 4 : "/"; return FTP_FS_LFS; }
    if (ref && strncmp(ref, "USB:", 4) == 0) { outPath = ref[4] ? ref + 4 : "/"; return FTP_FS_USB; }
    outPath = (ref && *ref) ? ref : "/";
    return FTP_FS_AUTO;
}

FtpLocalFs ftpResolveLocalFs(FtpLocalFs fs, bool sdActive, bool usbActive) {
    if (fs == FTP_FS_AUTO) { if (usbActive) return FTP_FS_USB; return sdActive ? FTP_FS_SD : FTP_FS_PSRAM; }
    return fs;
}

// A saved prefix that names a backend this board cannot use would scan nothing
// and silently upload nothing — e.g. "SD:/logs" copied from an SD board onto a
// pack with no card, or "LFS:" where LittleFS did not mount. Fall back to the
// board's own storage (AUTO: SD when active, otherwise LittleFS + the PSRAM hot
// tier) instead of disabling FTP; both directions must keep working.
FtpLocalFs ftpNormalizeLocalFs(FtpLocalFs asked, bool sdActive, bool lfsActive, bool psramActive, bool usbActive = false) {
    if (asked == FTP_FS_SD    && !sdActive)    return FTP_FS_AUTO;
    if (asked == FTP_FS_LFS   && !lfsActive)   return FTP_FS_AUTO;
    if (asked == FTP_FS_PSRAM && !psramActive) return FTP_FS_AUTO;
    if (asked == FTP_FS_USB   && !usbActive)   return FTP_FS_AUTO;
    return asked;
}

// /config is never a valid upload source (any backend, any prefix).
bool ftpIsProtectedUploadPath(const char* path) {
    if (!path || !*path) return false;
    // Normalize: skip a single "SD:"/"LFS:"/"PSRAM:" prefix for the check so
    // "LFS:/config/..." can not smuggle the protected tree in.
    const char* p = path;
    if (strncmp(p, "SD:", 3) == 0) p += 3;
    else if (strncmp(p, "LFS:", 4) == 0) p += 4;
    else if (strncmp(p, "PSRAM:", 6) == 0) p += 6;
    else if (strncmp(p, "USB:", 4) == 0) p += 4;
    if (*p == '\0') return false;
    // Exact "/config" or anything underneath it (trailing slashes tolerated).
    if (strcmp(p, "/config") == 0) return true;
    if (strncmp(p, "/config/", 8) == 0) return true;
    size_t len = strlen(p);
    while (len > 8 && p[len - 1] == '/') len--;
    if (len == 7 && strncmp(p, "/config", 7) == 0) return true;
    return false;
}

// --- Runtime state (DRAM: ~150 bytes) ---
static FtpStatus s_status;
// Durable "last sends" (FTP page must still explain the last cycle after a
// reboot). Written ONLY on an upload event — never on the hot path; the file
// is ~1 KB and lives beside the only_new journal (which keeps its own format).
// PSRAM (psram_alloc.h): status/journal store, not .bss.
static FtpStatusStore* s_statusStore = nullptr;
static bool s_statusStoreLoaded = false;
static SemaphoreHandle_t s_mutex = nullptr;
static TaskHandle_t s_monitorTask = nullptr;
static unsigned long s_lastCycle = 0;

// Durable status (defined after ftpMarkSent, where the LittleFS helpers live).
static void ftpStatusStoreLoad();
static void ftpStatusStoreSave();
static void ftpStatusStoreRecord(const char* file, uint32_t size, bool ok, const char* result);

// --- RTC RAM: auto-upload schedule phase (FTPC) --------------------
// RTC_SLOW_MEM (SRAM, zero flash wear). `lastCyEpoch` mirrors the wall-clock
// epoch of the last completed cycle so the every-`interval_min` phase survives
// a warm reboot/OTA; a power cut clears it and the post-boot countdown restarts
// from zero (the millis fallback below).
#define FTP_RTC_MAGIC    0x46545043UL // "FTPC"
#define FTP_RTC_VERSION  1U
RTC_NOINIT_ATTR static struct {
    uint32_t magic;
    uint32_t version;
    uint32_t lastCyEpoch; // NTP epoch seconds of the last completed cycle (0 = none)
} s_ftpRtc;
static bool s_ftpRtcValid = false;

static void _ftpRtcRead() {
    s_ftpRtcValid = (s_ftpRtc.magic == FTP_RTC_MAGIC && s_ftpRtc.version == FTP_RTC_VERSION);
}

// Compact RTC_BOOT summary (read-only, called once early in setup).
void ftpRtcBootSummary(char* out, size_t cap) {
    if (!out || cap == 0) return;
    out[0] = '\0';
    if (s_ftpRtc.magic != FTP_RTC_MAGIC) return;
    if (s_ftpRtc.version != FTP_RTC_VERSION) return;
    snprintf(out, cap, "ftp_rtc=valid last_epoch=%lu",
             (unsigned long)s_ftpRtc.lastCyEpoch);
}

static void _ftpRtcSaveEpoch() {
    time_t raw = time(nullptr);
    if (raw <= 1000) return; // not NTP-synced yet: keep the previous anchor
    s_ftpRtc.lastCyEpoch = (uint32_t)raw;
    s_ftpRtc.version     = FTP_RTC_VERSION;
    s_ftpRtc.magic       = FTP_RTC_MAGIC; // written last: guards a partial mirror
    s_ftpRtcValid = true;
}


static void ftpLock() {
    if (!s_mutex) s_mutex = xSemaphoreCreateMutex();
    if (s_mutex) xSemaphoreTake(s_mutex, pdMS_TO_TICKS(2000));
}
static void ftpUnlock() { if (s_mutex) xSemaphoreGive(s_mutex); }

// IDLE0's watchdog (CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0, 5 s, PANIC) fires
// when nothing lets the idle task run for 5 s — and the .9 upload did exactly
// that: ftpStoreStream on the web task, CRASH_TASK_WDT Task=IDLE0, six times on
// 2026-11-15/16. Note esp_task_wdt_reset() only counts for a task that is
// subscribed to the TWDT (IDF >= 5), so feeding from an unsubscribed task is a
// no-op: the transfer therefore SUBSCRIBES the calling task for its duration
// (FtpWdtGuard) and resets on every unit of progress. That keeps the watchdog
// meaningful — a chunk or a socket write that really hangs still trips it —
// while a slow-but-moving transfer no longer blames IDLE0.
static inline void ftpWdtFeed() { esp_task_wdt_reset(); }

// Subscribe the caller for one transfer, unhook on every exit path.
struct FtpWdtGuard {
    bool owned;
    FtpWdtGuard() : owned(esp_task_wdt_add(NULL) == ESP_OK) {}
    ~FtpWdtGuard() { if (owned) esp_task_wdt_delete(NULL); }
    FtpWdtGuard(const FtpWdtGuard&) = delete;
    FtpWdtGuard& operator=(const FtpWdtGuard&) = delete;
};

// Bounded, non-blocking write to the FTP data socket.
//
// NetworkClient::write() is not usable for a slow peer: each attempt does a
// select() with a ONE-SECOND timeout (WIFI_CLIENT_SELECT_TIMEOUT_US) and up to
// 10 retries, i.e. one call can occupy the caller for 10 s, and on a "writable
// but EAGAIN" socket it re-selects immediately. Either way the .9 crossed the
// 5 s watchdog inside a single write. Here every wait is 100 ms, every wait
// yields, and the total is bounded, so the caller always regains control and
// can feed the watchdog. Returns bytes written, or -1 on a hard error/timeout.
static int ftpWriteBounded(int fd, const uint8_t* buf, size_t len, uint32_t budgetMs) {
    if (fd < 0 || !buf || !len) return -1;
    unsigned long t0 = millis();
    size_t done = 0;
    while (done < len) {
        ssize_t n = lwip_send(fd, buf + done, len - done, MSG_DONTWAIT);
        if (n > 0) { done += (size_t)n; continue; }
        if (n == 0) { vTaskDelay(pdMS_TO_TICKS(2)); }
        else if (errno != EAGAIN && errno != EWOULDBLOCK) return -1;
        else {
            fd_set set;
            FD_ZERO(&set);
            FD_SET(fd, &set);
            struct timeval tv;
            tv.tv_sec = 0;
            tv.tv_usec = 100000;      // 100 ms, never the 1 s of NetworkClient
            int r = select(fd + 1, nullptr, &set, nullptr, &tv);
            if (r < 0) return -1;
        }
        if ((millis() - t0) > budgetMs) return -1;
        ftpWdtFeed();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    return (int)done;
}

static bool readRespLine(WiFiClient& c, char* out, size_t outSize, uint32_t timeoutMs) {
    size_t n = 0;
    unsigned long t0 = millis();
    while (millis() - t0 < timeoutMs) {
        while (c.available() && n + 1 < outSize) {
            char ch = (char)c.read();
            if (ch == '\n') { out[n] = 0; return n > 0; }
            if (ch != '\r') out[n++] = ch;
        }
        if (!c.connected()) { out[n] = 0; return n > 0; }
        ftpWdtFeed();   // waits are up to 15 s after a transfer: keep IDLE0's watchdog fed
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    out[n] = 0;
    return n > 0;
}

static bool sendCmd(WiFiClient& c, const String& cmd, char* resp, size_t respSize, int expectCode) {
    c.print(cmd + "\r\n");
    if (!readRespLine(c, resp, respSize, 8000)) return false;
    return expectCode < 0 || ftpReplyIs(resp, expectCode);
}

void ftpClientInit();
// The monitor task executes the ENTIRE FTP cycle inline: recursive SD scan
// (deep FAT/VFS path, e.g. f_stat → sdmmc_read_sectors_dma → wait on the DMA
// interrupt) + WiFi client + FTP streaming. 4096 B was far too small for that
// path — the first auto cycle crashed inside sdmmc_host_wait_for_event
// (LoadStoreError Addr=0x0, Task=ftpMon) while manual uploads, which run in
// the larger web task, never crashed. Keep the headroom measured in the
// monitor (s_status.monitorStackFree, re-surfaced in the web monitor + API).
#ifndef FTP_MONITOR_STACK_BYTES
#define FTP_MONITOR_STACK_BYTES 16384
#endif
static void ftpMonitorTask(void* p);
// REVERTED 2026-10-06 (OEE-69b): ftpMon stack back to heap (xTaskCreate).
// The PSRAM-stack experiment caused production crash-loops (see HISTORIC
// OEE-69). Heap-snapshot later proved TRUE peak use ~29KB (HWM), so the
// tuned 32KB was unsafe too: keep the historic 64KB headroom.
// NOTE: depth param is in WORDS (16384 words = 64KB).
void ftpClientInit() {
    if (!s_mutex) s_mutex = xSemaphoreCreateMutex();
    if (!s_monitorTask) xTaskCreate(ftpMonitorTask, "ftpMon", FTP_MONITOR_STACK_BYTES, nullptr, 1, &s_monitorTask);
    // First automatic cycle waits a full interval after boot: the first few
    // minutes of uptime are a risky window for SD/PSRAM (FatFS cache in PSRAM +
    // SDMMC DMA can corrupt heap — see sd_status_impl.h). With interval=60min
    // the first run happens at ~60min uptime, not 30s.
    s_lastCycle = millis();
    _ftpRtcRead();
    ftpStatusStoreLoad();   // persisted last-sends (page survives reboot)
}

bool ftpIsAvailable() {
    String host = configManager.getFtpHost();
    if (host.length() == 0) return false;
    if (configManager.getFtpAnonymous()) return true;
    return configManager.getFtpUser().length() > 0;
}

void ftpGetStatus(FtpStatus& out) {
    ftpLock();
    out = s_status;
    out.enabled = configManager.getFtpEnabled();
    out.autoUpload = configManager.getFtpAutoUpload();
    ftpUnlock();
}

// Persisted "last sends" (survives reboot). Copy under the lock: an upload in
// progress may be rewriting the ring.
void ftpGetStatusStore(FtpStatusStore& out) {
    ftpStatusStoreLoad();   // idempotent; LittleFS read outside the lock
    ftpLock();
    if (!s_statusStore) s_statusStore = (FtpStatusStore*)psramCalloc(sizeof(FtpStatusStore));
    if (!s_statusStore) return;
    out = *s_statusStore;
    ftpUnlock();
}

bool ftpIsBusy() {
    if (!s_mutex) return s_status.busy;
    if (xSemaphoreTake(s_mutex, 0) != pdTRUE) return true; // writer active -> treat as busy
    bool b = s_status.busy;
    xSemaphoreGive(s_mutex);
    return b;
}

static bool ftpLogin(WiFiClient& ctl, char* resp, size_t rs, String& detail) {
    if (!readRespLine(ctl, resp, rs, 8000) || !ftpReplyIs(resp, 220)) { detail = String("greeting: ") + resp; return false; }
    String user = configManager.getFtpAnonymous() ? String("anonymous") : configManager.getFtpUser();
    String pass = configManager.getFtpAnonymous() ? String("node32@hub") : configManager.getFtpPassword();
    ctl.print(String("USER ") + user + "\r\n");
    if (!readRespLine(ctl, resp, rs, 8000)) { detail = "USER timeout"; return false; }
    if (ftpReplyIs(resp, 230)) return true;
    if (!ftpReplyIs(resp, 331)) { detail = String("USER rejected: ") + resp; return false; }
    ctl.print(String("PASS ") + pass + "\r\n");
    if (!readRespLine(ctl, resp, rs, 8000)) { detail = "PASS timeout"; return false; }
    if (!ftpReplyIs(resp, 230)) { detail = String("login failed: ") + resp; return false; }
    return true;
}

// Chunked source reader for ftpStoreStream: copies the next bytes of the file
// into buf (at most maxLen); returns bytes delivered, 0 on EOF/error.
typedef size_t (*FtpChunkReader)(void* ctx, uint8_t* buf, size_t maxLen);

// Arduino File-backed source (SD_MMC and LittleFS share the fs::File API).
// The storage lock is taken per chunk read only (see ftp_stream_guard.h): the
// File handle is touched exclusively inside that read, and never while the
// network write runs, so no FTP hold can approach the SD watchdog.
struct FtpFileReaderCtx {
    File* f;
    size_t remaining;
    bool useSd;      // lock choice for the per-chunk read
    bool useLfs;
};
static bool ftpCtxLock(void* ctx) {
    FtpFileReaderCtx* r = (FtpFileReaderCtx*)ctx;
    if (!r) return false;
    if (r->useSd) {
#if ENABLE_SDCARD==1
        return sdMutexLock(pdMS_TO_TICKS(2000));
#else
        return true;
#endif
    }
    if (r->useLfs) {
#if ENABLE_FILESYSTEM==1
        extern bool lfsMutexLock(TickType_t timeoutTicks);
        return lfsMutexLock(pdMS_TO_TICKS(2000));
#else
        return true;
#endif
    }
    return true;
}
static void ftpCtxUnlock(void* ctx) {
    FtpFileReaderCtx* r = (FtpFileReaderCtx*)ctx;
    if (!r) return;
    if (r->useSd) {
#if ENABLE_SDCARD==1
        sdMutexUnlock();
#endif
    } else if (r->useLfs) {
#if ENABLE_FILESYSTEM==1
        extern void lfsMutexUnlock();
        lfsMutexUnlock();
#endif
    }
}
static int ftpCtxRead(void* ctx, uint8_t* buf, size_t len) {
    FtpFileReaderCtx* r = (FtpFileReaderCtx*)ctx;
    if (!r || !r->f || !r->remaining) return 0;
    size_t n = r->remaining < len ? r->remaining : len;
    int got = r->f->read(buf, n);
    if (got > 0) r->remaining -= (size_t)got;
    return got;
}
static size_t ftpFileReadChunk(void* ctx, uint8_t* buf, size_t maxLen) {
    FtpFileReaderCtx* r = (FtpFileReaderCtx*)ctx;
    if (!r || !r->f || !r->remaining) return 0;
    FtpSourceOps ops{ ftpCtxLock, ftpCtxUnlock, ftpCtxRead, r };
    return ftpReadChunkScoped(ops, buf, maxLen);
}

// PSRAM VFS source (already chunk-addressable; just advance the offset).
struct FtpVfsReaderCtx { String folder; String fname; size_t offset; size_t remaining; };
static size_t ftpVfsReadChunk(void* ctx, uint8_t* buf, size_t maxLen) {
    FtpVfsReaderCtx* r = (FtpVfsReaderCtx*)ctx;
    if (!r || !r->remaining) return 0;
    size_t n = r->remaining < maxLen ? r->remaining : maxLen;
    size_t got = psramVFSReadChunk(r->folder, r->fname, r->offset, buf, n);
    if (!got) return 0;
    r->offset += got;
    r->remaining -= got;
    return got;
}

// STOR with an internal-RAM streaming buffer. Source bytes are pulled through
// `reader` in FTP_STREAM_CHUNK pieces and written to the data socket in
// ~1460 B segments. Returns true on full 226 completion; sentBytes = file size.
//
// WHY STREAMING (never stage whole files in PSRAM): SDMMC DMA cannot reliably
// target PSRAM on ESP32-S3 — staging a file in PSRAM then f.read()ing it there
// corrupted heap-adjacent SDMMC state and ended in a deterministic ftpMon panic
// inside xQueueReceive (Addr=0x0) on the next SD op (proven 2026-09-25 via
// core-dump BT decode: vfs_fat_stat -> ... -> sdmmc_read_sectors_dma ->
// xQueueReceive). The bounce buffer below is therefore MALLOC_CAP_INTERNAL
// (+DMA) so every SDMMC sector read lands in DMA-safe RAM.
// See HISTORIC/Waveshare/HISTORICO.md entry 56.
#define FTP_STREAM_CHUNK 8192
static bool ftpStoreStream(WiFiClient& ctl, size_t totalLen, const String& remotePath,
                           char* resp, size_t rs, String& detail, size_t& sentBytes,
                           FtpChunkReader reader, void* ctx) {
    diagTraceMark("ftp:stream");
    FtpWdtGuard wdt;   // this task answers for its own liveness while streaming
    (void)wdt;
    ctl.print("TYPE I\r\n");
    if (!readRespLine(ctl, resp, rs, 8000) || !ftpReplyIs(resp, 200)) { detail = String("TYPE failed: ") + resp; return false; }
    diagStage(1, 0, 0);                     // 1 = TYPE I accepted
    ctl.print("PASV\r\n");
    if (!readRespLine(ctl, resp, rs, 8000) || !ftpReplyIs(resp, 227)) { detail = String("PASV failed: ") + resp; return false; }
    char ip[24]; uint16_t port = 0;
    if (!ftpParsePasvResponse(resp, ip, sizeof(ip), &port)) { detail = String("PASV parse failed: ") + resp; return false; }
    diagStage(2, (uint32_t)port, 0);        // 2 = data address known
    WiFiClient ds;
    // MUST stay below the 5 s TASK_WDT: a single blocking call (connect() or a
    // select() inside write()) with the old 8000 ms timeout starved IDLE0 and
    // rebooted the .9 (RTC trace: last step `ftp:stream`, 2026-11-16). 2.5 s per
    // attempt still covers a slow LAN, and the caller retries.
    ds.setTimeout(2500);
    if (!ds.connect(ip, port)) { detail = String("data connect failed: ") + ip; vTaskDelay(pdMS_TO_TICKS(10)); return false; }
    diagStage(3, (uint32_t)port, 0);        // 3 = data socket connected
    ctl.print(String("STOR ") + remotePath + "\r\n");
    if (!readRespLine(ctl, resp, rs, 10000) || (!ftpReplyIs(resp, 150) && !ftpReplyIs(resp, 125))) {
        detail = String("STOR rejected: ") + resp; ds.stop(); return false;
    }
    diagStage(4, (uint32_t)totalLen, 0);    // 4 = server accepted STOR (150/125)
    // DMA-safe bounce buffer (internal RAM only) with graceful shrink fallback.
    size_t chunkCap = FTP_STREAM_CHUNK;
    uint8_t* chunk = (uint8_t*)heap_caps_malloc(chunkCap, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT);
    if (!chunk) { chunkCap = 4096; chunk = (uint8_t*)heap_caps_malloc(chunkCap, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT); }
    if (!chunk) { chunkCap = 1460; chunk = (uint8_t*)heap_caps_malloc(chunkCap, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT); }
    if (!chunk) { detail = "no internal RAM for stream buffer"; ds.stop(); return false; }
    size_t off = 0;
    bool ok = true;
    uint32_t chunks = 0;
    uint32_t halfMarked = 0;
    while (off < totalLen) {
        ftpWdtFeed();
        diagStage(5, (uint32_t)off, chunks);    // 5 = streaming, a = bytes read, b = chunks
        size_t got = reader(ctx, chunk, chunkCap);
        if (!got) { detail = "source read failed (file changed mid-upload?)"; ok = false; break; }
        // One bounded write per segment: never NetworkClient::write (10 s worst case).
        int fd = ds.fd();
        if (fd < 0) { detail = "data socket closed"; ok = false; break; }
        size_t woff = 0;
        while (woff < got) {
            size_t n = got - woff;
            if (n > 1460) n = 1460;
            int w = ftpWriteBounded(fd, chunk + woff, n, 4000);
            if (w <= 0) {
                // Socket buffer full on a slow link / busy peer. Failing here
                // used to abort the file; spinning here starves IDLE0. Wait a
                // tick (bounded) so the network drains AND the idle task runs.
                diagStage(7, (uint32_t)off, (uint32_t)errno);   // 7 = write failed
                detail = String("data write failed (") + String((unsigned)off) + "B in)";
                ok = false;
                break;
            }
            woff += (size_t)w;
        }
        if (!ok) break;
        off += got;
        chunks++;
        if (!halfMarked && off * 2 >= totalLen) { halfMarked = 1; diagTraceMark("ftp:50%"); }
        // Long transfers must not starve the idle task (TASK_WDT watches IDLE0).
        ftpWdtFeed();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    heap_caps_free(chunk);
    if (!ok) { ds.stop(); return false; }
    ds.stop();
    diagStage(6, (uint32_t)off, chunks);    // 6 = stream done, waiting for 226
    if (!readRespLine(ctl, resp, rs, 15000) || !ftpReplyIs(resp, 226)) { detail = String("STOR incomplete: ") + resp; return false; }
    diagStage(9, (uint32_t)totalLen, chunks);   // 9 = stored + 226 acknowledged
    sentBytes = totalLen;
    return true;
}

bool ftpTestConnection(String& detail) {
    ftpLock();
    if (s_status.busy) { ftpUnlock(); detail = "busy"; return false; }
    s_status.busy = true;
    ftpUnlock();
    bool ok = false;
    WiFiClient ctl;
    ctl.setTimeout(2500);   // < 5 s TASK_WDT, see the data-socket note in ftpStoreStream
    char resp[192];
    String host = configManager.getFtpHost();
    int port = ftpClampPort(configManager.getFtpPort());
    if (!ctl.connect(host.c_str(), (uint16_t)port)) {
        detail = "control connect failed";
    } else if (!ftpLogin(ctl, resp, sizeof(resp), detail)) {
        ok = false;
    } else {
        // PWD + PASV probe (no file written)
        ctl.print("PWD\r\n");
        if (!readRespLine(ctl, resp, sizeof(resp), 8000) || !ftpReplyIs(resp, 257)) {
            detail = String("PWD failed: ") + resp;
        } else {
            ctl.print("PASV\r\n");
            if (!readRespLine(ctl, resp, sizeof(resp), 8000) || !ftpReplyIs(resp, 227)) {
                detail = String("PASV failed: ") + resp;
            } else {
                char ip[24]; uint16_t dp = 0;
                if (!ftpParsePasvResponse(resp, ip, sizeof(ip), &dp)) detail = String("PASV parse failed: ") + resp;
                else {
                    detail = String("OK control+login+PASV ") + ip + ":" + dp;
                    ok = true;
                    // Report whether the system-name remote folder exists. Missing
                    // is not fatal (uploader MKDs it) but a server that then
                    // returns 553 on STOR usually cannot create it (permissions).
                    String rp = ftpRemoteBase();
                    if (rp != "/") {
                        ctl.print(String("CWD ") + rp + "\r\n");
                        if (readRespLine(ctl, resp, sizeof(resp), 8000) && ftpReplyIs(resp, 250)) detail += String(" | path ") + rp + " OK";
                        else detail += String(" | path ") + rp + " missing (will be created on upload)";
                    }
                }
            }
        }
        ctl.print("QUIT\r\n");
    }
    ctl.stop();
    ftpLock();
    s_status.busy = false;
    s_status.lastCode = ok ? 200 : 500;
    strncpy(s_status.lastResult, detail.c_str(), sizeof(s_status.lastResult) - 1);
    s_status.lastTime = millis();
    if (ok) s_status.okCount++; else s_status.failCount++;
    ftpUnlock();
    sendVirtualMessage(String(F("FTP test: ")) + detail, ok ? 0 : 1, true, true);
    return ok;
}

// List candidate files from active source into PSRAM vector.
struct FtpCandidate {
    FtpLocalFs fs;    // where the file physically lives
    String relPath;   // path relative to the chosen local root (remote mirror target)
    String readPath;  // full local read path (absolute for SD/LFS, "folder/file" for PSRAM)
    size_t size;
};
// Defensive basename: both the old and the recursive walk reuse this so it works
// whether File::name() returns a bare name or a path.
static String ftpBaseName(const String& full) {
    int sl = full.lastIndexOf('/');
    return sl >= 0 ? full.substring(sl + 1) : full;
}

// Runs under the sdMutex held by ftpRunCycle for the WHOLE scan+upload cycle,
// so FTP is the only SD user while it walks the tree (fix for the crash-loop,
// HISTORIC #57: the old per-entry unlock+vTaskDelay let concurrent writers /
// web pages interleave with the scan and wedge the SDMMC host). The lock is
// never dropped; a 1-tick yield per entry keeps IDLE0 alive so a big tree
// (CAM: /CAM/PHOTOS with hundreds of files) cannot starve the task watchdog —
// 2026-11-15: "upload now" on .9 rebooted with Task=IDLE0 / TASK_WDT because
// this loop ran >5 s without yielding on the caller's stack (async_tcp or the
// cycle host), and it was the only scan in the file without a delay.
static void ftpSdScan(const String& dirPath, const String& relPrefix, const char* filter,
                       std::vector<FtpCandidate, PsramAllocatorStd<FtpCandidate>>& out) {
    if (out.size() >= FTP_MAX_PENDING) return;
#if ENABLE_SDCARD==1
    std::vector<String, PsramAllocatorStd<String>> subDirs;
    File d = SD_MMC.open(dirPath);
    if (d && d.isDirectory()) {
        File f = d.openNextFile();
        while (f) {
            if (f.isDirectory()) {
                String sub = dirPath;
                if (!sub.endsWith("/")) sub += "/";
                sub += ftpBaseName(String(f.name()));  // full child path, not bare entry name
                // Belt: never descend into /config (also enforced at listing entry).
                if (ftpIsProtectedUploadPath(sub.c_str())) { f.close(); f = d.openNextFile(); continue; }
                subDirs.push_back(sub);
            } else {
                String full = String(f.name());
                // Belt: never upload /config entries (also enforced at listing entry).
                if (ftpIsProtectedUploadPath(full.c_str())) { f.close(); f = d.openNextFile(); continue; }
                String base = ftpBaseName(full);
                size_t sz = f.size();
                if (sz > 0 && ftpMatchFilter(full.c_str(), filter)) {
                    FtpCandidate c;
                    c.fs = FTP_FS_SD;
                    c.relPath = relPrefix.isEmpty() ? base : relPrefix + "/" + base;
                    c.readPath = dirPath.endsWith("/") ? dirPath + base : dirPath + "/" + base;
                    c.size = sz;
                    out.push_back(c);
                }
            }
            f.close();
            f = d.openNextFile();
            vTaskDelay(pdMS_TO_TICKS(1));   // yield, never unlock: IDLE0 must run (TASK_WDT)
        }
    }
    if (d) d.close();
    for (size_t i = 0; i < subDirs.size() && out.size() < FTP_MAX_PENDING; i++) {
        String base = ftpBaseName(subDirs[i]);
        String subRel = relPrefix.isEmpty() ? base : relPrefix + "/" + base;
        ftpSdScan(subDirs[i], subRel, filter, out);
        vTaskDelay(pdMS_TO_TICKS(1));
    }
#else
    (void)dirPath; (void)relPrefix; (void)filter;
#endif
}

static void ftpLfsScan(const String& dirPath, const String& relPrefix, const char* filter,
                       std::vector<FtpCandidate, PsramAllocatorStd<FtpCandidate>>& out) {
    if (out.size() >= FTP_MAX_PENDING) return;
#if ENABLE_FILESYSTEM==1
    if (!littlefsBegin()) return;
    std::vector<String, PsramAllocatorStd<String>> subDirs;
    fs::FS& lfs = getLittleFS();
    File d = lfs.open(dirPath);
    if (d && d.isDirectory()) {
        File f = d.openNextFile();
        while (f) {
            if (f.isDirectory()) {
                String sub = dirPath;
                if (!sub.endsWith("/")) sub += "/";
                sub += ftpBaseName(String(f.name()));  // full child path, not bare entry name
                // Belt: never descend into /config (also enforced at listing entry).
                if (ftpIsProtectedUploadPath(sub.c_str())) { f.close(); f = d.openNextFile(); continue; }
                subDirs.push_back(sub);
            } else {
                String full = String(f.name());
                // Belt: never upload /config entries (also enforced at listing entry).
                if (ftpIsProtectedUploadPath(full.c_str())) { f.close(); f = d.openNextFile(); continue; }
                String base = ftpBaseName(full);
                size_t sz = f.size();
                if (sz > 0 && ftpMatchFilter(full.c_str(), filter)) {
                    FtpCandidate c;
                    c.fs = FTP_FS_LFS;
                    c.relPath = relPrefix.isEmpty() ? base : relPrefix + "/" + base;
                    c.readPath = dirPath.endsWith("/") ? dirPath + base : dirPath + "/" + base;
                    c.size = sz;
                    out.push_back(c);
                }
            }
            f.close();
            f = d.openNextFile();
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
    if (d) d.close();
    for (size_t i = 0; i < subDirs.size() && out.size() < FTP_MAX_PENDING; i++) {
        String base = ftpBaseName(subDirs[i]);
        String subRel = relPrefix.isEmpty() ? base : relPrefix + "/" + base;
        ftpLfsScan(subDirs[i], subRel, filter, out);
    }
#else
    (void)dirPath; (void)relPrefix; (void)filter;
#endif
}

static void ftpUsbScan(const String& dirPath, const String& relPrefix, const char* filter,
                       std::vector<FtpCandidate, PsramAllocatorStd<FtpCandidate>>& out) {
    if (out.size() >= FTP_MAX_PENDING) return;
#if ENABLE_USB_MSC_STORAGE==1
    fs::FS* ufs = usbMscFileSystem();
    if (!ufs) return;
    std::vector<String, PsramAllocatorStd<String>> subDirs;
    File d = ufs->open(dirPath);
    if (d && d.isDirectory()) {
        File f = d.openNextFile();
        while (f) {
            if (f.isDirectory()) {
                String sub = dirPath;
                if (!sub.endsWith("/")) sub += "/";
                sub += ftpBaseName(String(f.name()));
                if (ftpIsProtectedUploadPath(sub.c_str())) { f.close(); f = d.openNextFile(); continue; }
                subDirs.push_back(sub);
            } else {
                String full = String(f.name());
                if (ftpIsProtectedUploadPath(full.c_str())) { f.close(); f = d.openNextFile(); continue; }
                String base = ftpBaseName(full);
                size_t sz = f.size();
                if (sz > 0 && ftpMatchFilter(full.c_str(), filter)) {
                    FtpCandidate c;
                    c.fs = FTP_FS_USB;
                    c.relPath = relPrefix.isEmpty() ? base : relPrefix + "/" + base;
                    c.readPath = dirPath.endsWith("/") ? dirPath + base : dirPath + "/" + base;
                    c.size = sz;
                    out.push_back(c);
                }
            }
            f.close();
            f = d.openNextFile();
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
    if (d) d.close();
    for (size_t i = 0; i < subDirs.size() && out.size() < FTP_MAX_PENDING; i++) {
        String base = ftpBaseName(subDirs[i]);
        String subRel = relPrefix.isEmpty() ? base : relPrefix + "/" + base;
        ftpUsbScan(subDirs[i], subRel, filter, out);
    }
#else
    (void)dirPath; (void)relPrefix; (void)filter;
#endif
}

static void ftpPsramScan(const String& folder, const char* filter,
                         std::vector<FtpCandidate, PsramAllocatorStd<FtpCandidate>>& out) {
    if (!psramVFSIsEnabled()) return;
    std::vector<String> folders = psramVFSListFolders();
    for (size_t i = 0; i < folders.size() && out.size() < FTP_MAX_PENDING; i++) {
        // folder == "/" means "all" (root); otherwise restrict to that one.
        if (folder != "/" && folder != folders[i]) continue;
        std::vector<String> files = psramVFSListFiles(folders[i]);
        for (size_t j = 0; j < files.size() && out.size() < FTP_MAX_PENDING; j++) {
            if (ftpMatchFilter(files[j].c_str(), filter)) {
                size_t sz = psramVFSGetFileSize(folders[i], files[j]);
                if (sz > 0) {
                    FtpCandidate c;
                    c.fs = FTP_FS_PSRAM;
                    c.relPath = (folder == folders[i]) ? files[j] : folders[i] + "/" + files[j];
                    c.readPath = folders[i] + "/" + files[j];
                    c.size = sz;
                    out.push_back(c);
                }
            }
        }
    }
}

static void ftpListCandidates(std::vector<FtpCandidate, PsramAllocatorStd<FtpCandidate>>& out,
                              const String& localRef, const char* filter) {
    out.clear();
    const char* pathP = nullptr;
    FtpLocalFs parsed = ftpParseLocalRef(localRef.c_str(), pathP);
    const bool sdActive = sdcardShouldUseSD();
    const bool lfsActive = littlefsBegin() && littlefsMounted();
    const bool psramActive = psramVFSIsEnabled();
    const bool usbActive = (usbMscFileSystem() != nullptr);
    FtpLocalFs asked = ftpNormalizeLocalFs(parsed, sdActive, lfsActive, psramActive, usbActive);
    if (asked != parsed) {
        static bool warnedFallback = false;
        if (!warnedFallback) {
            warnedFallback = true;
            sendVirtualMessage(String(F("FTP: local folder names a storage this board does not have (SD/LFS/PSRAM) — using the board's own storage")),
                               WARN, false, true);
        }
    }
    String path = String(pathP);
    if (path.isEmpty() || path == "/") path = "/";
    // /config is never uploaded (any backend, any prefix) — refuse loudly.
    if (ftpIsProtectedUploadPath(path.c_str())) {
        sendVirtualMessage(String(F("FTP: refusing protected path (never uploaded): ")) + path, WARN, false, true);
        return;
    }
    FtpLocalFs fs = ftpResolveLocalFs(asked, sdActive, usbActive);
    if (fs == FTP_FS_USB) ftpUsbScan(path, "", filter, out);
    else if (asked == FTP_FS_AUTO && !sdActive) {
        // Parity without SD: LittleFS mirrors (durable tier — the same content
        // SD would hold) PLUS the PSRAM hot tier (unflushed windows, blobs),
        // deduped by relPath. Either tier alone would miss files; together the
        // no-SD upload covers what the SD upload covers. Each tier is scanned
        // only when this board really has it.
        if (lfsActive) ftpLfsScan(path, "", filter, out);
        if (psramActive) {
            std::vector<FtpCandidate, PsramAllocatorStd<FtpCandidate>> hot;
            String folder = (path == "/") ? "/" : ftpBaseName(path);
            ftpPsramScan(folder, filter, hot);
            for (size_t i = 0; i < hot.size() && out.size() < FTP_MAX_PENDING; i++) {
                bool dup = false;
                for (size_t j = 0; j < out.size(); j++) {
                    if (out[j].relPath == hot[i].relPath) { dup = true; break; }
                }
                if (!dup) out.push_back(hot[i]);
            }
        }
    }
    else if (fs == FTP_FS_PSRAM) {
        String folder = (path == "/") ? "/" : ftpBaseName(path);
        ftpPsramScan(folder, filter, out);
    }
#if ENABLE_FILESYSTEM==1
    else if (fs == FTP_FS_LFS) ftpLfsScan(path, "", filter, out);
#endif
    else ftpPsramScan("/", filter, out);  // AUTO + SD inactive → PSRAM fallback

    // Newest first by date extracted from name (supports ISO YYYY-MM-DD and
    // dd-mm-YYYY used by PROXIMITY/stopbins). Prevents fresh files from starving
    // behind an old backlog when max_files or a lost only_new journal limits a cycle.
    auto dateKey = [](const String& p) -> uint32_t {
        // returns YYYYMMDD as number, 0 if not found
        const char* s = p.c_str();
        // ISO: YYYY-MM-DD
        for (const char* q = s; *q; ++q) {
            if (q[0]>='2'&&q[0]<='2'&&q[1]>='0'&&q[2]>='0'&&q[2]<='9'&&q[3]>='0'&&q[3]<='9'
                &&q[4]=='-'&&q[5]>='0'&&q[5]<='1'&&q[7]=='-'&&q[8]>='0'&&q[8]<='3') {
                int y=(q[0]-'0')*1000+(q[1]-'0')*100+(q[2]-'0')*10+(q[3]-'0');
                int m=(q[5]-'0')*10+(q[6]-'0');
                int d=(q[8]-'0')*10+(q[9]-'0');
                return (uint32_t)y*10000u + (uint32_t)m*100u + (uint32_t)d;
            }
        }
        // dd-mm-YYYY
        for (const char* q = s; *q; ++q) {
            if (q[0]>='0'&&q[0]<='3'&&q[1]>='0'&&q[1]<='9'&&q[2]=='-'
                &&q[3]>='0'&&q[3]<='1'&&q[4]>='0'&&q[4]<='9'&&q[5]=='-'
                &&q[6]=='2'&&q[7]=='0'&&q[8]>='0'&&q[8]<='9'&&q[9]>='0'&&q[9]<='9') {
                int d=(q[0]-'0')*10+(q[1]-'0');
                int m=(q[3]-'0')*10+(q[4]-'0');
                int y=(q[6]-'0')*1000+(q[7]-'0')*100+(q[8]-'0')*10+(q[9]-'0');
                return (uint32_t)y*10000u + (uint32_t)m*100u + (uint32_t)d;
            }
        }
        return 0;
    };
    std::sort(out.begin(), out.end(), [&](const FtpCandidate& a, const FtpCandidate& b) {
        uint32_t ka = dateKey(a.relPath), kb = dateKey(b.relPath);
        if (ka != kb) return ka > kb;
        return a.relPath > b.relPath;
    });
}

// Only-new journal: one "relPath:size" line per uploaded file. We SCAN the
// file on disk (512 B chunks) instead of loading it into a String — a whole-file
// String caused a ~96 KB heap spike and a fixed window forgot old entries, which
// re-uploaded unchanged old files (owner 2026-12-08, Equip15). The scan uses a
// tiny fixed buffer, so heap cost is constant no matter how many files exist.
static bool ftpWasSent(const char* name, size_t size) {
    if (!name || !*name) return false;
    if (!littlefsBegin()) return false;
    File f = LittleFS.open("/config/ftp_sent.log", "r");
    if (!f) return false;
    char line[320];
    size_t n = 0;
    bool found = false;
    while (f.available()) {
        int c = f.read();
        if (c < 0) break;
        if (c == '\n' || c == '\r') {
            if (n > 0) {
                line[n] = 0;
                // match exact "name:size"
                size_t fnLen = strlen(name);
                if (n > fnLen + 1 && strncmp(line, name, fnLen) == 0 && line[fnLen] == ':') {
                    char* end = nullptr;
                    unsigned long v = strtoul(line + fnLen + 1, &end, 10);
                    if (end != line + fnLen + 1 && v == (unsigned long)size && *end == 0) { found = true; break; }
                }
                n = 0;
            }
        } else if (n + 1 < sizeof(line)) {
            line[n++] = (char)c;
        } else {
            // line too long to match (our names are << 300): skip rest of line
            n = sizeof(line) - 1;
        }
    }
    if (!found && n > 0) {
        line[n] = 0;
        size_t fnLen = strlen(name);
        if (n > fnLen + 1 && strncmp(line, name, fnLen) == 0 && line[fnLen] == ':') {
            char* end = nullptr;
            unsigned long v = strtoul(line + fnLen + 1, &end, 10);
            if (end != line + fnLen + 1 && v == (unsigned long)size && *end == 0) found = true;
        }
    }
    f.close();
    return found;
}

static void ftpMarkSent(const String& base, size_t size) {
    diagTraceMark("ftp:mark_sent");
    if (!littlefsBegin()) return;
    File f = LittleFS.open("/config/ftp_sent.log", "a");
    if (!f) return;
    size_t w = f.print(base + ":" + String((unsigned)size) + "\n");
    f.close();
    storNoteLfsWrite(w);
    // No trim: the journal is scanned on disk in 320 B chunks (constant RAM), so a
    // large file never re-uploads old entries and never spikes heap. Growth is one
    // small line per unique file (e.g. ~200 KB for 5000 files) on LittleFS /config.
}

// Remove journal entries for a local path that was deleted by auto-cleanup.
// `path` may be a full SD/LFS path ("/Equip15/foo.csv") or a relPath ("foo.csv").
// Matches exact name and also children of a deleted directory ("dir/..." prefix).
// Streams line-by-line (constant RAM); atomic .tmp swap.
void ftpForgetSentPath(const char* path) {
    if (!path || !*path) return;
    if (!littlefsBegin()) return;
    File in = LittleFS.open("/config/ftp_sent.log", "r");
    if (!in) return;
    File out = LittleFS.open("/config/ftp_sent.log.tmp", "w");
    if (!out) { in.close(); return; }
    // Normalize to a basename/rel key: strip leading '/' and the known base dirs
    // are already gone from relPath; keep the tail after the last '/' as a fallback
    // but also compare the full suffix so "dir/file" matches.
    String key = String(path);
    while (key.startsWith("/")) key.remove(0, 1);
    // If a full device path was passed (e.g. "/Equip15/turno1_..."), drop the first
    // segment (sdcard base) to get the relPath used in the journal.
    int slash = key.indexOf('/');
    String rel = (slash >= 0) ? key.substring(slash + 1) : key;
    String base = key;
    int lastSlash = base.lastIndexOf('/');
    if (lastSlash >= 0) base = base.substring(lastSlash + 1);

    char line[320];
    size_t n = 0;
    bool changed = false;
    auto flushLine = [&]() {
        if (n == 0) return;
        line[n] = 0;
        // extract name before ':'
        char* colon = strchr(line, ':');
        size_t nameLen = colon ? (size_t)(colon - line) : n;
        String name = String(line).substring(0, (int)nameLen);
        bool drop = false;
        if (rel.length() > 0 && (name == rel || name == base)) drop = true;
        // directory prefix: dropping "dir" should drop "dir/anything"
        if (!drop && rel.length() > 0 && name.startsWith(rel) && name.length() > rel.length() && name.charAt(rel.length()) == '/') drop = true;
        if (!drop && base.length() > 0 && name.startsWith(base) && name.length() > base.length() && name.charAt(base.length()) == '/') drop = true;
        if (drop) { changed = true; }
        else { out.print(line); out.print("\n"); }
        n = 0;
    };
    while (in.available()) {
        int c = in.read();
        if (c < 0) break;
        if (c == '\n' || c == '\r') { flushLine(); }
        else if (n + 1 < sizeof(line)) line[n++] = (char)c;
        else n = sizeof(line) - 1; // overlong: keep tail, will not match
    }
    flushLine();
    in.close();
    out.close();
    if (changed) {
        LittleFS.remove("/config/ftp_sent.log");
        LittleFS.rename("/config/ftp_sent.log.tmp", "/config/ftp_sent.log");
    } else {
        LittleFS.remove("/config/ftp_sent.log.tmp");
    }
}

// ---- Durable status: /config/ftp_status.json --------------------------------
// Separate file from the only_new journal on purpose: ftp_sent.log is a
// name:size parser input, this one is a display summary (JSON).
#define FTP_STATUS_PATH "/config/ftp_status.json"

static void ftpStatusStoreLoad() {
    if (s_statusStoreLoaded) return;
    if (!s_statusStore) s_statusStore = (FtpStatusStore*)psramCalloc(sizeof(FtpStatusStore));
    if (!s_statusStore) return;
    diagTraceMark("ftp:status_load");
    // This call runs from setup() on the first boot after an OTA; a previous
    // crash landed here with IDLE0 starving. Arm the CPU-hog sampler so the next
    // WDT names the task instead of only IDLE0.
    struct _Hog { _Hog(){ diagHogArm(true); } ~_Hog(){ diagHogArm(false); } } _hog;
    s_statusStoreLoaded = true;
    ftpStatusStoreInit(*s_statusStore);
    if (!littlefsBegin()) return;
    File f = LittleFS.open(FTP_STATUS_PATH, "r");
    if (!f) return;
    String js;
    if ((size_t)f.size() < 8192) js.reserve((size_t)f.size() + 1);
    while (f.available()) js += (char)f.read();
    f.close();
    if (!ftpStatusStoreFromJson(js, *s_statusStore)) {
        // Unreadable/foreign file: start clean (next upload rewrites it).
        ftpStatusStoreInit(*s_statusStore);
        return;
    }
    // Seed the RAM status so the page/whoever asks shows the persisted totals
    // from before the reboot (they are the source of truth for uploads).
    s_status.okCount = s_statusStore->okCount;
    s_status.failCount = s_statusStore->failCount;
    if (s_statusStore->count > 0) {
        strncpy(s_status.lastFile, s_statusStore->recent[0].name, sizeof(s_status.lastFile) - 1);
        s_status.lastCode = s_statusStore->recent[0].ok ? 226 : 500;
    }
    strncpy(s_status.lastResult, s_statusStore->lastResult, sizeof(s_status.lastResult) - 1);
    diagTraceMark("ftp:status_done");
}

static void ftpStatusStoreSave() {
    if (!s_statusStore) return;
    diagTraceMark("ftp:status_save");
    if (!littlefsBegin()) return;
    const String js = ftpStatusStoreToJson(*s_statusStore);
    if (js.length() == 0) return;
    File f = LittleFS.open(FTP_STATUS_PATH ".tmp", "w");
    if (!f) return;
    const size_t w = f.print(js);
    f.close();
    // Atomic swap: never write the final path directly (power-cut safe).
    if (w == 0) { LittleFS.remove(FTP_STATUS_PATH ".tmp"); return; }
    LittleFS.remove(FTP_STATUS_PATH);
    LittleFS.rename(FTP_STATUS_PATH ".tmp", FTP_STATUS_PATH);
    storNoteLfsWrite(w);   // every LittleFS write must be counted
}

// One upload attempt: append to the ring, bump totals, persist. Called with
// the FTP lock already held (rare path: <= max_files per cycle, 12 h apart).
static void ftpStatusStoreRecord(const char* file, uint32_t size, bool ok, const char* result) {
    if (!s_statusStoreLoaded) ftpStatusStoreLoad();
    const time_t now = time(nullptr);
    const uint32_t ts = (now > 1000000000L) ? (uint32_t)now : 0;  // 0 = clock not set
    if (!s_statusStore) return;
    ftpStatusStoreAddSend(*s_statusStore, file, size, ok, ts, result);
    ftpStatusStoreSave();
}

// Best-effort creation of the configured remote base folder and its parents
// ("/Equip15" -> MKD /Equip15; "/a/b" -> MKD /a, MKD /a/b). A missing target
// folder is the usual cause of STOR "553 Could not create file". "Already
// exists" / permission replies are ignored; STOR decides success. Root = no-op.
static void ftpEnsureRemoteBase(WiFiClient& ctl, char* resp, size_t rs, const String& remoteBase) {
    char dirs[8][64];
    int n = ftpRemoteDirList(remoteBase.c_str(), dirs, 8);
    for (int i = 0; i < n; i++) {
        ctl.print(String("MKD ") + dirs[i] + "\r\n");
        readRespLine(ctl, resp, rs, 8000);
    }
}

// Best-effort creation of remote subfolders for a recursive relPath. When the
// session is already inside remoteBase (cwdOk) subfolders are created relative
// to it; otherwise remoteBase is prefixed (absolute path).
// ("logs/2026-09-19/file.csv" -> [<base>/]logs, [<base>/]logs/2026-09-19).
// "Already exists" replies are ignored; STOR decides success.
static void ftpEnsureRemoteDirs(WiFiClient& ctl, char* resp, size_t rs,
                                const String& remoteBase, const String& remoteName) {
    if (remoteName.indexOf('/') < 0) return;
    String prefix = remoteBase;
    int start = 0;
    while (true) {
        int idx = remoteName.indexOf('/', (unsigned)start);
        if (idx < 0) break;
        String seg = remoteName.substring(start, idx);
        start = idx + 1;
        if (seg.isEmpty()) continue;
        if (prefix.length() && !prefix.endsWith("/")) prefix += "/";
        prefix += seg;
        ctl.print(String("MKD ") + prefix + "\r\n");
        readRespLine(ctl, resp, rs, 8000);
    }
}

// Best-effort CWD into the remote base. Returns true when the folder exists
// (or the base is the FTP root/home, where no CWD is needed). Using CWD +
// relative STOR is far more compatible than STOR with an absolute path.
static bool ftpCwdTo(WiFiClient& ctl, char* resp, size_t rs, const String& remoteBase) {
    if (remoteBase.isEmpty() || remoteBase == "/") return true;
    ctl.print(String("CWD ") + remoteBase + "\r\n");
    return readRespLine(ctl, resp, rs, 8000) && ftpReplyIs(resp, 250);
}

bool ftpUploadFileImpl(FtpLocalFs fs, const String& localPath, const String& remoteName,
                       String& detail, bool deleteAfter, size_t* sentOut) {
    bool useSd = (fs == FTP_FS_SD);
    bool usePsram = (fs == FTP_FS_PSRAM);
    // Resolve size first (cheap stat, no bulk DMA), then STREAM the file in
    // internal-RAM chunks via ftpStoreStream — never stage whole files in
    // PSRAM (SDMMC DMA into PSRAM corrupts memory on ESP32-S3; see above).
    size_t fileSize = 0;
    File f;                    // SD / LFS handle, kept open for the stream
    String vfsFolder, vfsFname;  // PSRAM-VFS source identity
#if ENABLE_SDCARD==1
    if (useSd) {
        // Open+size only: the stream below re-locks per chunk (ftpFileReadChunk),
        // so the SD mutex is never held across a network write. Holding it for the
        // whole transfer is what made ftpMon exceed the watchdog (79-123 s, .9).
        if (!sdMutexLock(pdMS_TO_TICKS(5000))) { detail = "SD busy"; return false; }
        f = SD_MMC.open(localPath, FILE_READ);
        if (f && !f.isDirectory()) fileSize = f.size();
        sdMutexUnlock();
    }
#endif
#if ENABLE_USB_MSC_STORAGE==1
    if (!useSd && !usePsram && fs == FTP_FS_USB) {
        fs::FS* ufs = usbMscFileSystem();
        if (ufs) {
            f = ufs->open(localPath, FILE_READ);
            if (f && !f.isDirectory()) fileSize = f.size();
        }
    }
#endif
#if ENABLE_FILESYSTEM==1
    if (!useSd && !usePsram && fs == FTP_FS_LFS) {
        // Open+size only, same rule as the SD path: the stream re-locks per
        // chunk read (ftpFileReadChunk) instead of holding the flash lock.
        if (littlefsBegin()) {
            fs::FS& lfs = getLittleFS();
            f = lfs.open(localPath, FILE_READ);
            if (f && !f.isDirectory()) fileSize = f.size();
        }
    }
#endif
    if (usePsram) {
        // localPath is "folder/filename" (rel to VFS root)
        int sl = localPath.lastIndexOf('/');
        vfsFolder = sl >= 0 ? localPath.substring(0, sl) : String("?");
        vfsFname = sl >= 0 ? localPath.substring(sl + 1) : localPath;
        size_t sz = psramVFSGetFileSize(vfsFolder, vfsFname);
        if (sz > 0 && sz < FTP_MAX_UPLOAD_BYTES) fileSize = sz;
    }
    if (!(fileSize > 0 && fileSize < FTP_MAX_UPLOAD_BYTES)) {
#if ENABLE_SDCARD==1
        if (useSd && f) {
            if (sdMutexLock(pdMS_TO_TICKS(1000))) { f.close(); sdMutexUnlock(); }
            else f.close();   // never leak the handle even if the card is busy
        } else
#endif
        if (f) f.close();
        detail = "open/read failed or empty";
        return false;
    }
    WiFiClient ctl;
    ctl.setTimeout(2500);   // < 5 s TASK_WDT (see ftpStoreStream): a stalled peer must not reboot us
    char resp[192];
    String host = configManager.getFtpHost();
    int port = ftpClampPort(configManager.getFtpPort());
    bool ok = false;
    if (!ctl.connect(host.c_str(), (uint16_t)port)) detail = "control connect failed";
    else if (!ftpLogin(ctl, resp, sizeof(resp), detail)) ok = false;
    else {
        String remoteBase = ftpRemoteBase();
        // Prefer CWD + relative STOR: some servers reject STOR with an absolute
        // path, and a target folder that doesn't exist returns 553. Create the
        // base folder first when it's missing, then retry the CWD.
        bool cwdOk = ftpCwdTo(ctl, resp, sizeof(resp), remoteBase);
        if (!cwdOk && remoteBase != "/") {
            ftpEnsureRemoteBase(ctl, resp, sizeof(resp), remoteBase);
            cwdOk = ftpCwdTo(ctl, resp, sizeof(resp), remoteBase);
        }
        ftpEnsureRemoteDirs(ctl, resp, sizeof(resp), cwdOk ? String("") : remoteBase, remoteName);
        String remote = cwdOk ? remoteName : (remoteBase + "/" + remoteName);
        size_t sent = 0;
        FtpFileReaderCtx fctx{ &f, fileSize, useSd, (fs == FTP_FS_LFS) };
        FtpVfsReaderCtx vctx{ vfsFolder, vfsFname, 0, fileSize };
        bool stored;
        if (usePsram) stored = ftpStoreStream(ctl, fileSize, remote, resp, sizeof(resp), detail, sent, ftpVfsReadChunk, &vctx);
        else stored = ftpStoreStream(ctl, fileSize, remote, resp, sizeof(resp), detail, sent, ftpFileReadChunk, &fctx);
#if ENABLE_SDCARD==1
        if (useSd && f) {
            if (sdMutexLock(pdMS_TO_TICKS(1000))) { f.close(); sdMutexUnlock(); }
            else f.close();   // never leave the handle open for the next cycle
        } else
#endif
        if (f) f.close();
        if (stored) {
            ok = true;
            if (sentOut) *sentOut = sent;
            detail = String("OK ") + remoteName + " (" + String((unsigned)sent) + "B)";
            ftpMarkSent(remoteName, fileSize);
            if (deleteAfter) {
                // SIZE verify before local delete
                ctl.print(String("SIZE ") + remote + "\r\n");
                char sr[96];
                if (readRespLine(ctl, sr, sizeof(sr), 8000) && ftpReplyIs(sr, 213)) {
                    long rsz = atol(sr + 4);
                    if (rsz == (long)fileSize) {
                        if (useSd) {
#if ENABLE_SDCARD==1
                            if (sdMutexLock(pdMS_TO_TICKS(2000))) { SD_MMC.remove(localPath); sdMutexUnlock(); }
#endif
                        } else if (fs == FTP_FS_LFS) {
#if ENABLE_FILESYSTEM==1
                            if (littlefsBegin()) getLittleFS().remove(localPath);
#endif
                        } else if (fs == FTP_FS_USB) {
#if ENABLE_USB_MSC_STORAGE==1
                            fs::FS* ufs = usbMscFileSystem();
                            if (ufs) ufs->remove(localPath);
#endif
                        }
                        // PSRAM VFS has per-file remove only via folder cleanup; kept local.
                    } else detail += " (size mismatch, kept local)";
                } else detail += " (SIZE verify failed, kept local)";
            }
        }
        ctl.print("QUIT\r\n");
    }
    ctl.stop();
    ftpLock();
    // NOTE: busy stays set — the monitor cycle owns it and clears it at the end.
    strncpy(s_status.lastFile, remoteName.c_str(), sizeof(s_status.lastFile) - 1);
    strncpy(s_status.lastResult, detail.c_str(), sizeof(s_status.lastResult) - 1);
    s_status.lastTime = millis();
    s_status.lastCode = ok ? 226 : 500;
    if (ok) s_status.okCount++; else s_status.failCount++;
    strncpy(s_status.activeSource, useSd ? "SD" : (usePsram ? "PSRAM" : (fs == FTP_FS_USB ? "USB" : "LFS")), sizeof(s_status.activeSource) - 1);
    // Durable history for the page (survives the reboot that used to erase it).
    ftpStatusStoreRecord(remoteName.c_str(), (uint32_t)fileSize, ok, detail.c_str());
    ftpUnlock();
    sendVirtualMessage(String(F("FTP upload ")) + detail, ok ? 0 : 1, true, true);
    return ok;
}

static int ftpRunCycle(String& detail) {
    if (!configManager.getFtpEnabled() || !ftpIsAvailable()) { detail = "disabled/incomplete"; return 0; }
    diagTraceMark("ftp:cycle");
    ftpLock(); if (s_status.busy) { ftpUnlock(); detail = "busy"; return 0; } s_status.busy = true; ftpUnlock();
    // Sample CPU ownership for the duration of the cycle (diag_trace): if the
    // board dies with TASK_WDT the next boot names the task that took IDLE0's
    // CPU, which the core dump cannot (it saves IDLE0's frames).
    struct HogArm {
        HogArm() { diagHogArm(true); }
        ~HogArm() { diagHogArm(false); }
    } hogArm;
    String localRef = configManager.getFtpLocalDir();
    String filter = configManager.getFtpFilter();
    bool onlyNew = configManager.getFtpOnlyNew();
    bool deleteAfter = configManager.getFtpDeleteAfter();
    int maxFiles = ftpClampMaxFiles(configManager.getFtpMaxFiles());
    // The storage lock is taken for the candidate SCAN and for each chunk read
    // of an upload (ftpFileReadChunk), never for the whole cycle and never
    // across a network write: the old cycle-wide hold kept the SD mutex for
    // 79-123 s on .9 (multi-file queue over a slow link) and the SD watchdog
    // force-released it. Writers (proximity CSV, log flush, web pages) now wait
    // only for one scan or one 8 KB read, and the scan itself still runs with
    // the lock held so a rotation cannot interleave mid-listing (HISTORIC #57).
    const char* pathP = nullptr;
    FtpLocalFs fs = ftpParseLocalRef(localRef.c_str(), pathP);
    fs = ftpResolveLocalFs(fs, sdcardShouldUseSD(), usbMscFileSystem() != nullptr);
#if ENABLE_FILESYSTEM==1
    bool touchesFlash = false;
    {
        const char* lpP = nullptr;
        FtpLocalFs askedFs = ftpParseLocalRef(localRef.c_str(), lpP);
        touchesFlash = (fs == FTP_FS_LFS) || (askedFs == FTP_FS_AUTO && !sdcardShouldUseSD() && usbMscFileSystem() == nullptr);
    }
#endif
    std::vector<FtpCandidate, PsramAllocatorStd<FtpCandidate>> cands;
    {
        bool scanLocked = false;
#if ENABLE_SDCARD==1
        if (fs == FTP_FS_SD) {
            if (!sdMutexLock(pdMS_TO_TICKS(8000))) {
                ftpLock(); s_status.busy = false; ftpUnlock();
                detail = "SD busy"; return 0;
            }
            scanLocked = true;
        }
#endif
#if ENABLE_FILESYSTEM==1
        bool lfsScanLocked = false;
        if (!scanLocked && touchesFlash) {
            extern bool lfsMutexLock(TickType_t timeoutTicks);
            lfsScanLocked = lfsMutexLock(pdMS_TO_TICKS(8000));
            if (!lfsScanLocked) {
                ftpLock(); s_status.busy = false; ftpUnlock();
                detail = "LittleFS busy"; return 0;
            }
        }
#endif
        ftpListCandidates(cands, localRef, filter.c_str());
#if ENABLE_FILESYSTEM==1
        if (lfsScanLocked) { extern void lfsMutexUnlock(); lfsMutexUnlock(); }
#endif
#if ENABLE_SDCARD==1
        if (scanLocked) sdMutexUnlock();
#endif
    }
    diagTraceMark("ftp:scanned");
    int done = 0;
    for (size_t i = 0; i < cands.size() && done < maxFiles; i++) {
        // Oversized files can never upload (4 MB cap): skip loudly instead of
        // failing every cycle and wedging the queue behind them (the old
        // `break` retried them forever).
        if (cands[i].size >= FTP_MAX_UPLOAD_BYTES) {
            sendVirtualMessage(String(F("FTP skip (over 4MB cap): ")) + cands[i].relPath, 0, true, false);
            continue;
        }
        vTaskDelay(pdMS_TO_TICKS(1));   // keep IDLE0 alive between files (TASK_WDT)
        // only_new: scan the on-disk journal (constant RAM) instead of loading a
        // whole tail String — avoids a heap spike and never "forgets" old entries.
        if (onlyNew && ftpWasSent(cands[i].relPath.c_str(), cands[i].size)) continue;
        if (!ftpShouldUpload(cands[i].relPath.c_str(), cands[i].size, filter.c_str(), /*onlyNew=*/false, "")) continue;
        diagTraceMark("ftp:upload");
#if ENABLE_TDK_LAMBDA == 1
        // PSU CSV: rows wait in its own 128 KB RAM buffer until the configured
        // window. Flushing here (only for a TDK file about to be sent) keeps the
        // upload current without writing on every FTP cycle.
        if (ftpIsTdkCsvName(cands[i].relPath.c_str())) {
            extern bool tdkLambdaCsvFlushNow();
            (void)tdkLambdaCsvFlushNow();
        }
#endif
        String d;
        size_t sentBytes = 0;
        if (ftpUploadFileImpl(cands[i].fs, cands[i].readPath, cands[i].relPath, d, deleteAfter, &sentBytes)) {
            diagTraceMark("ftp:uploaded");
            done++;
            // Marked inside ftpUploadFileImpl with the real streamed size.
        }
        else if (ftpIsConnectFailure(d.c_str())) break;  // server/session down: retry next interval
        else {
            // Per-file failure (rejected STOR, bad data socket, unreadable
            // file): skip loudly and continue with the rest of the queue
            // instead of wedging behind one bad file every cycle.
            sendVirtualMessage(String(F("FTP skip (file failed, continuing): ")) + cands[i].relPath + " | " + d, 1, true, false);
        }
    }
    ftpLock(); s_status.busy = false; ftpUnlock();
    s_lastCycle = millis();
    _ftpRtcSaveEpoch();
    detail = String("cycle done: ") + done + " file(s)";
    return done;
}

int ftpUploadNow(String& detail) { return ftpRunCycle(detail); }

void ftpMonitorTick() {
    if (!configManager.getFtpEnabled() || !configManager.getFtpAutoUpload()) return;
    // No network yet (early boot, WiFi reconnecting): skip without touching
    // s_lastCycle so the next 30 s tick retries — never burn a cycle/fail.
    if (!hasNetworkConnectivity()) return;
    int iv = ftpClampIntervalMin(configManager.getFtpIntervalMin());
    if (s_lastCycle && millis() - s_lastCycle < (unsigned long)iv * 60000UL) {
        // Countdown quiet. After a warm reboot/OTA the countdown restarted at
        // boot; if the RTC anchor shows the next cycle is already due, break
        // the wait so the every-interval phase survives the reboot. A 2 min
        // floor keeps the post-boot SD/PSRAM settle window from the ftpMon
        // crash history (first auto cycle used to crash right after boot).
        uint32_t nowEpoch = (time(nullptr) > 1000) ? (uint32_t)time(nullptr) : 0;
        if (!s_ftpRtcValid || !nowEpoch ||
            !ftpCycleDueEpoch(s_ftpRtc.lastCyEpoch, nowEpoch, (uint32_t)iv * 60u) ||
            millis() < 120000UL) return;
    }
    String d;
    ftpRunCycle(d);
    // Record the cycle's peak stack use here (after the deepest call): reads
    // into the monitor + /api/ftp-status so a regression back toward overflow
    // is visible before it turns into another ftpMon crash. Skipped early-outs
    // (disabled/incomplete, busy) do not count as cycles and are not logged.
    if (!d.startsWith("cycle done")) return;
    uint32_t freeB = (uint32_t)uxTaskGetStackHighWaterMark(NULL);
    ftpLock();
    s_status.monitorStackFree = (uint16_t)(freeB > 0xFFFF ? 0xFFFF : freeB);
    ftpUnlock();
    sendVirtualMessage(String(F("FTP cycle: ")) + d + F(" (monitor stack free ") + String((unsigned)freeB) + F("B)"), 0, true, true);
}

static void ftpMonitorTask(void* p) {
    (void)p;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(30000));
        ftpMonitorTick();
    }
}


// ── Remote FTP browser (DualFile read-only panel) ──────────────────────────
static bool ftpRemotePathSafe(const char* p) {
    if (!p || !*p) return false;
    for (; *p; ++p) {
        unsigned char c = (unsigned char)*p;
        if (c < 0x20 || c == 0x7F) return false;  // no CR/LF/control command injection
    }
    return true;
}

static bool ftpBrowserOpenCtl(WiFiClient& ctl, char* resp, size_t rs, String& detail) {
    if (!ftpIsAvailable()) { detail = "FTP not configured"; return false; }
    String host = configManager.getFtpHost();
    int port = configManager.getFtpPort();
    if (port <= 0 || port > 65535) port = 21;
    ctl.setTimeout(2500);
    if (!ctl.connect(host.c_str(), (uint16_t)port)) { detail = "control connect failed"; return false; }
    if (!ftpLogin(ctl, resp, rs, detail)) { ctl.stop(); return false; }
    return true;
}

static bool ftpBrowserPasv(WiFiClient& ctl, WiFiClient& ds, char* resp, size_t rs, String& detail) {
    ctl.print(F("PASV\r\n"));
    if (!readRespLine(ctl, resp, rs, 8000) || !ftpReplyIs(resp, 227)) {
        detail = String("PASV failed: ") + resp;
        return false;
    }
    char ip[32];
    uint16_t port = 0;
    if (!ftpParsePasvResponse(resp, ip, sizeof(ip), &port)) {
        detail = String("PASV parse failed: ") + resp;
        return false;
    }
    ds.setTimeout(3000);
    if (!ds.connect(ip, port)) {
        detail = String("data connect failed: ") + ip;
        return false;
    }
    return true;
}

bool ftpRemoteDirListPage(const String& remoteDir, FtpRemoteEntry* out, uint16_t maxEntries,
                          uint16_t& totalEntries, String& detail) {
    totalEntries = 0;
    char norm[160];
    ftpNormalizeRemotePath(remoteDir.c_str(), norm, sizeof(norm));
    if (!ftpRemotePathSafe(norm)) { detail = "remote path invalid"; return false; }
    WiFiClient ctl;
    char resp[192];
    if (!ftpBrowserOpenCtl(ctl, resp, sizeof(resp), detail)) return false;
    if (!sendCmd(ctl, F("TYPE A"), resp, sizeof(resp), 200)) { detail = String("TYPE failed: ") + resp; ctl.stop(); return false; }
    if (strcmp(norm, "/") != 0) {
        ctl.print(String("CWD ") + norm + "\r\n");
        if (!readRespLine(ctl, resp, sizeof(resp), 8000) || !ftpReplyIs(resp, 250)) {
            detail = String("CWD failed: ") + resp;
            ctl.stop();
            return false;
        }
    }
    WiFiClient ds;
    if (!ftpBrowserPasv(ctl, ds, resp, sizeof(resp), detail)) { ctl.stop(); return false; }
    ctl.print(F("LIST\r\n"));
    if (!readRespLine(ctl, resp, sizeof(resp), 8000) || (!ftpReplyIs(resp, 150) && !ftpReplyIs(resp, 125))) {
        detail = String("LIST failed: ") + resp;
        ds.stop(); ctl.stop();
        return false;
    }
    char line[256];
    unsigned long t0 = millis();
    while (millis() - t0 < 8000UL) {
        if (!ds.available()) {
            if (!ds.connected()) break;
            ftpWdtFeed();
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }
        if (!readRespLine(ds, line, sizeof(line), 1500)) break;
        FtpRemoteEntry ent = {};
        if (!ftpParseRemoteListLine(line, ent.name, sizeof(ent.name), ent.size, ent.isDir)) continue;
        if (totalEntries < 0xFFFFu) totalEntries++;
        if (out && totalEntries <= maxEntries) out[totalEntries - 1] = ent;
    }
    ds.stop();
    (void)readRespLine(ctl, resp, sizeof(resp), 5000);
    ctl.print(F("QUIT\r\n"));
    ctl.stop();
    return true;
}

bool ftpRemoteReadFilePage(const String& remotePath, size_t offset, size_t limit,
                           String& out, size_t& totalSize, bool& truncated, String& detail) {
    out = "";
    totalSize = 0;
    truncated = false;
    char norm[200];
    ftpNormalizeRemotePath(remotePath.c_str(), norm, sizeof(norm));
    if (!norm[0] || strcmp(norm, "/") == 0) { detail = "file path required"; return false; }
    if (!ftpRemotePathSafe(norm)) { detail = "remote path invalid"; return false; }
    WiFiClient ctl;
    char resp[192];
    if (!ftpBrowserOpenCtl(ctl, resp, sizeof(resp), detail)) return false;
    if (!sendCmd(ctl, F("TYPE I"), resp, sizeof(resp), 200)) { detail = String("TYPE failed: ") + resp; ctl.stop(); return false; }

    bool sizeKnown = false;
    ctl.print(String("SIZE ") + norm + "\r\n");
    if (readRespLine(ctl, resp, sizeof(resp), 5000) && ftpReplyIs(resp, 213)) {
        const char* q = resp + 4;
        while (*q == ' ') q++;
        uint64_t v = 0;
        bool any = false;
        while (*q >= '0' && *q <= '9') { v = v * 10u + (uint64_t)(*q - '0'); q++; any = true; }
        if (any) { totalSize = (size_t)v; sizeKnown = true; }
    }

    WiFiClient ds;
    if (!ftpBrowserPasv(ctl, ds, resp, sizeof(resp), detail)) { ctl.stop(); return false; }
    ctl.print(String("RETR ") + norm + "\r\n");
    if (!readRespLine(ctl, resp, sizeof(resp), 8000) || (!ftpReplyIs(resp, 150) && !ftpReplyIs(resp, 125))) {
        detail = String("RETR failed: ") + resp;
        ds.stop(); ctl.stop();
        return false;
    }
    if (out.length() == 0 && limit > 0) out.reserve(limit < 4096 ? limit : 4096);
    uint8_t buf[1024];
    size_t pos = 0;
    bool earlyStop = false;
    unsigned long t0 = millis();
    while (millis() - t0 < 10000UL) {
        int avail = ds.available();
        if (avail <= 0) {
            if (!ds.connected()) break;
            ftpWdtFeed();
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }
        size_t want = (size_t)avail;
        if (want > sizeof(buf)) want = sizeof(buf);
        int rd = ds.read(buf, want);
        if (rd <= 0) continue;
        for (int i = 0; i < rd; ++i) {
            if (pos >= offset && out.length() < limit) out += (char)buf[i];
            pos++;
            if (pos > offset + limit) { truncated = true; earlyStop = true; break; }
        }
        if (earlyStop) break;
        if (sizeKnown && pos >= offset + limit && offset + limit < totalSize) { truncated = true; break; }
    }
    if (!sizeKnown) {
        if (earlyStop) {
            totalSize = offset + limit + 1;
            truncated = true;
        } else {
            totalSize = pos;
            truncated = (offset + limit < totalSize);
        }
    } else {
        if (offset + limit < totalSize) truncated = true;
    }
    ds.stop();
    (void)readRespLine(ctl, resp, sizeof(resp), 2000);
    ctl.print(F("QUIT\r\n"));
    ctl.stop();
    return true;
}
struct FtpMemReaderCtx { const uint8_t* data; size_t len; size_t off; };
static size_t ftpMemReaderChunk(void* ctx, uint8_t* buf, size_t maxLen) {
    FtpMemReaderCtx* c = (FtpMemReaderCtx*)ctx;
    if (!c || c->off >= c->len) return 0;
    size_t n = c->len - c->off;
    if (n > maxLen) n = maxLen;
    memcpy(buf, c->data + c->off, n);
    c->off += n;
    return n;
}

struct FtpFileHandleReaderCtx { fs::File* f; };
static size_t ftpFileHandleReaderChunk(void* ctx, uint8_t* buf, size_t maxLen) {
    FtpFileHandleReaderCtx* c = (FtpFileHandleReaderCtx*)ctx;
    if (!c || !c->f) return 0;
    return (size_t)c->f->read(buf, maxLen);
}

static bool ftpRemoteEnsureParentDirs(WiFiClient& ctl, char* resp, size_t rs,
                                      const char* norm, String& detail) {
    (void)detail;
    // Create every parent prefix of an absolute remote path (best-effort; MKD
    // may answer 550/521 when it already exists).
    char prefix[200];
    size_t plen = 0;
    for (size_t i = 0; norm[i]; ++i) {
        if (norm[i] != '/' || i == 0) continue;
        if (i >= sizeof(prefix) - 1) break;
        prefix[plen++] = 0;
        memcpy(prefix, norm, i);
        prefix[i] = '\0';
        ctl.print(String("MKD ") + prefix + "\r\n");
        if (!readRespLine(ctl, resp, rs, 5000)) return false;
    }
    return true;
}

static bool ftpRemoteStoreWithReader(const String& remotePath, size_t len,
                                     FtpChunkReader reader, void* ctx, String& detail) {
    char norm[200];
    ftpNormalizeRemotePath(remotePath.c_str(), norm, sizeof(norm));
    if (!norm[0] || strcmp(norm, "/") == 0) { detail = "file path required"; return false; }
    if (!ftpRemotePathSafe(norm)) { detail = "remote path invalid"; return false; }
    WiFiClient ctl;
    char resp[192];
    if (!ftpBrowserOpenCtl(ctl, resp, sizeof(resp), detail)) return false;
    ftpRemoteEnsureParentDirs(ctl, resp, sizeof(resp), norm, detail);
    int slash = -1;
    for (int i = (int)strlen(norm) - 1; i >= 0; --i) if (norm[i] == '/') { slash = i; break; }
    String parent = slash <= 0 ? String("/") : String(norm).substring(0, slash);
    const char* base = slash >= 0 ? norm + slash + 1 : norm;
    bool cwdOk = (parent == "/") ? true : ftpCwdTo(ctl, resp, sizeof(resp), parent);
    String storePath = cwdOk ? String(base) : String(norm);
    size_t sent = 0;
    bool ok = ftpStoreStream(ctl, len, storePath, resp, sizeof(resp), detail, sent, reader, ctx);
    if (ok) detail = String("stored (") + String((unsigned)sent) + "B)";
    ctl.print(F("QUIT\r\n"));
    ctl.stop();
    return ok;
}

bool ftpRemoteStoreBuffer(const String& remotePath, const uint8_t* data, size_t len, String& detail) {
    if (len > 0 && !data) { detail = "empty buffer"; return false; }
    if (len > 8UL * 1024UL * 1024UL) { detail = "file too large (>8MB)"; return false; }
    FtpMemReaderCtx ctx{ data, len, 0 };
    return ftpRemoteStoreWithReader(remotePath, len, ftpMemReaderChunk, &ctx, detail);
}

bool ftpRemoteStoreFile(fs::File& src, size_t totalLen, const String& remotePath, String& detail) {
    if (!src) { detail = "source file not open"; return false; }
    if (totalLen > 8UL * 1024UL * 1024UL) { detail = "file too large (>8MB)"; return false; }
    FtpFileHandleReaderCtx ctx{ &src };
    return ftpRemoteStoreWithReader(remotePath, totalLen, ftpFileHandleReaderChunk, &ctx, detail);
}

static bool ftpRemoteRetrieveChunks(const String& remotePath, size_t* totalOut,
                                    bool (*sink)(void*, const uint8_t*, size_t, String&),
                                    void* sinkCtx, String& detail) {
    char norm[200];
    ftpNormalizeRemotePath(remotePath.c_str(), norm, sizeof(norm));
    if (!norm[0] || strcmp(norm, "/") == 0) { detail = "file path required"; return false; }
    if (!ftpRemotePathSafe(norm)) { detail = "remote path invalid"; return false; }
    WiFiClient ctl;
    char resp[192];
    if (!ftpBrowserOpenCtl(ctl, resp, sizeof(resp), detail)) return false;
    if (!sendCmd(ctl, F("TYPE I"), resp, sizeof(resp), 200)) { detail = String("TYPE failed: ") + resp; ctl.stop(); return false; }
    WiFiClient ds;
    if (!ftpBrowserPasv(ctl, ds, resp, sizeof(resp), detail)) { ctl.stop(); return false; }
    ctl.print(String("RETR ") + norm + "\r\n");
    if (!readRespLine(ctl, resp, sizeof(resp), 8000) || (!ftpReplyIs(resp, 150) && !ftpReplyIs(resp, 125))) {
        detail = String("RETR failed: ") + resp;
        ds.stop(); ctl.stop();
        return false;
    }
    uint8_t buf[2048];
    size_t total = 0;
    bool ok = true;
    unsigned long t0 = millis();
    while (millis() - t0 < 30000UL) {
        int avail = ds.available();
        if (avail <= 0) {
            if (!ds.connected()) break;
            ftpWdtFeed();
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }
        size_t want = (size_t)avail;
        if (want > sizeof(buf)) want = sizeof(buf);
        int rd = ds.read(buf, want);
        if (rd <= 0) continue;
        if (!sink(sinkCtx, buf, (size_t)rd, detail)) { ok = false; break; }
        total += (size_t)rd;
        if (total > 8UL * 1024UL * 1024UL) { detail = "file too large (>8MB)"; ok = false; break; }
        if ((total & 0x3FFF) == 0) vTaskDelay(pdMS_TO_TICKS(1));
    }
    ds.stop();
    if (totalOut) *totalOut = total;
    (void)readRespLine(ctl, resp, sizeof(resp), 5000);
    ctl.print(F("QUIT\r\n"));
    ctl.stop();
    return ok;
}

struct FtpFileSinkCtx { fs::File* f; };
static bool ftpFileSink(void* ctx, const uint8_t* data, size_t len, String& detail) {
    FtpFileSinkCtx* c = (FtpFileSinkCtx*)ctx;
    if (!c || !c->f) { detail = "destination file not open"; return false; }
    size_t w = c->f->write(data, len);
    if (w != len) { detail = "local write failed"; return false; }
    return true;
}

bool ftpRemoteRetrieveToFile(const String& remotePath, fs::File& dst, String& detail) {
    FtpFileSinkCtx ctx{ &dst };
    return ftpRemoteRetrieveChunks(remotePath, nullptr, ftpFileSink, &ctx, detail);
}

struct FtpMemSinkCtx { uint8_t* buf; size_t cap; size_t len; };
static bool ftpMemSink(void* ctx, const uint8_t* data, size_t len, String& detail) {
    FtpMemSinkCtx* c = (FtpMemSinkCtx*)ctx;
    if (c->len + len > c->cap) {
        size_t newCap = c->cap ? c->cap * 2 : 8192;
        while (newCap < c->len + len) newCap *= 2;
        if (newCap > 8UL * 1024UL * 1024UL) newCap = 8UL * 1024UL * 1024UL;
        if (c->len + len > newCap) { detail = "file too large (>8MB)"; return false; }
        uint8_t* nb = (uint8_t*)heap_caps_realloc(c->buf, newCap, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!nb) { detail = "OOM (PSRAM)"; return false; }
        c->buf = nb;
        c->cap = newCap;
    }
    memcpy(c->buf + c->len, data, len);
    c->len += len;
    return true;
}

bool ftpRemoteReadAll(const String& remotePath, uint8_t*& data, size_t& len, String& detail) {
    data = nullptr;
    len = 0;
    FtpMemSinkCtx ctx{ nullptr, 0, 0 };
    bool ok = ftpRemoteRetrieveChunks(remotePath, nullptr, ftpMemSink, &ctx, detail);
    if (!ok) {
        if (ctx.buf) heap_caps_free(ctx.buf);
        return false;
    }
    data = ctx.buf;
    len = ctx.len;
    return true;
}

bool ftpRemoteMakeDir(const String& remotePath, String& detail) {
    char norm[200];
    ftpNormalizeRemotePath(remotePath.c_str(), norm, sizeof(norm));
    if (!norm[0] || strcmp(norm, "/") == 0) { detail = "dir path required"; return false; }
    if (!ftpRemotePathSafe(norm)) { detail = "remote path invalid"; return false; }
    WiFiClient ctl;
    char resp[192];
    if (!ftpBrowserOpenCtl(ctl, resp, sizeof(resp), detail)) return false;
    ctl.print(String("MKD ") + norm + "\r\n");
    bool ok = readRespLine(ctl, resp, sizeof(resp), 8000) && (ftpReplyIs(resp, 257) || ftpReplyIs(resp, 250));
    if (!ok) detail = String("MKD failed: ") + resp;
    ctl.print(F("QUIT\r\n"));
    ctl.stop();
    return ok;
}

bool ftpRemoteRename(const String& srcPath, const String& dstPath, String& detail) {
    char src[200], dst[200];
    ftpNormalizeRemotePath(srcPath.c_str(), src, sizeof(src));
    ftpNormalizeRemotePath(dstPath.c_str(), dst, sizeof(dst));
    if (!src[0] || !dst[0] || strcmp(src, "/") == 0 || strcmp(dst, "/") == 0 ||
        !ftpRemotePathSafe(src) || !ftpRemotePathSafe(dst)) {
        detail = "invalid path";
        return false;
    }
    WiFiClient ctl;
    char resp[192];
    if (!ftpBrowserOpenCtl(ctl, resp, sizeof(resp), detail)) return false;
    ctl.print(String("RNFR ") + src + "\r\n");
    bool ok = readRespLine(ctl, resp, sizeof(resp), 8000) && ftpReplyIs(resp, 350);
    if (ok) {
        ctl.print(String("RNTO ") + dst + "\r\n");
        ok = readRespLine(ctl, resp, sizeof(resp), 8000) && ftpReplyIs(resp, 250);
    }
    if (!ok) detail = String("Rename failed: ") + resp;
    ctl.print(F("QUIT\r\n"));
    ctl.stop();
    return ok;
}

bool ftpRemoteDelete(const String& remotePath, String& detail) {
    char norm[200];
    ftpNormalizeRemotePath(remotePath.c_str(), norm, sizeof(norm));
    if (!norm[0] || strcmp(norm, "/") == 0) { detail = "path required"; return false; }
    if (!ftpRemotePathSafe(norm)) { detail = "remote path invalid"; return false; }
    WiFiClient ctl;
    char resp[192];
    if (!ftpBrowserOpenCtl(ctl, resp, sizeof(resp), detail)) return false;
    ctl.print(String("DELE ") + norm + "\r\n");
    bool ok = readRespLine(ctl, resp, sizeof(resp), 8000) && ftpReplyIs(resp, 250);
    if (!ok) {
        ctl.print(String("RMD ") + norm + "\r\n");
        ok = readRespLine(ctl, resp, sizeof(resp), 8000) && (ftpReplyIs(resp, 250) || ftpReplyIs(resp, 200));
    }
    if (!ok) detail = String("Delete failed: ") + resp;
    ctl.print(F("QUIT\r\n"));
    ctl.stop();
    return ok;
}

#endif
#endif
