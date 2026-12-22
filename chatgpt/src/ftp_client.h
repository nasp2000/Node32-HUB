// ftp_client.h - FTP client upload (SD / PSRAM VFS / LittleFS -> FTP server)
//
// Plain FTP (PASV) with login/password or anonymous. Heap frugal: control +
// data sockets are transient; each STOR pass streams the file in 8 KB
// internal-RAM chunks (cap FTP_MAX_UPLOAD_BYTES) to the data socket in ~1460 B
// segments — never staged whole in PSRAM (SDMMC DMA into PSRAM corrupts
// memory on ESP32-S3). Disabled at compile time = zero RAM.
//
// Pure helpers in this header are host-testable (tests/native/test_ftp_client).
#pragma once

#include <stdint.h>
#include <stddef.h>

#if defined(ARDUINO)
#include <Arduino.h>
#include <FS.h>
#else
#include <string>
#endif
#include <string.h>
#include <stddef.h>

// Max files uploaded per monitor cycle (flood protection).
#define FTP_MAX_FILES_PER_CYCLE 50
// Max pending entries listed per cycle (PSRAM vector, ~80 B/entry).
#define FTP_MAX_PENDING 64
// Files at/above this size are skipped, never uploaded (upload holds the
// exclusive SD lock for the whole STOR; larger would starve writers).
#define FTP_MAX_UPLOAD_BYTES (200UL * 1024UL * 1024UL)

// Local source selector. Values of the `ftp_local_dir` config field carry a
// filesystem prefix: "SD:/logs", "PSRAM:/", "LFS:/logs", "USB:/logs". FTP_FS_AUTO
// is a legacy bare path (e.g. "/logs") resolved at runtime by ftpResolveLocalFs.
enum FtpLocalFs { FTP_FS_SD = 0, FTP_FS_PSRAM, FTP_FS_LFS, FTP_FS_AUTO, FTP_FS_USB };

// The PSU daily CSV carries the system first, then the module:
// "<sys>_TDK_DD-MM-YYYY.csv" (or the capture "<sys>_RS232_..."). The legacy
// names "TDK_..." / "RS232_..." are still accepted (days written before the
// rename). The FTP client flushes the PSU buffer before streaming such a file,
// so the upload carries every row and the journal records the size really sent.
inline bool ftpIsTdkCsvName(const char* relPath) {
    if (!relPath) return false;
    const char* base = relPath;
    for (const char* q = relPath; *q; q++) if (*q == '/' || *q == '\\') base = q + 1;
    const size_t n = strlen(base);
    if (n < 9) return false;                       // shortest: "TDK_x.csv"
    const char* ext = base + n - 4;                // ".csv"
    if (!(ext[0] == '.' && (ext[1] == 'c' || ext[1] == 'C') &&
          (ext[2] == 's' || ext[2] == 'S') && (ext[3] == 'v' || ext[3] == 'V'))) return false;
    // Anywhere in the stem: "_TDK_" (system-prefixed) or "_RS232_" (capture).
    for (const char* q = base; q + 5 < ext; q++) {
        if (strncmp(q, "_TDK_", 5) == 0 || strncmp(q, "_tdk_", 5) == 0) return true;
        if (strncmp(q, "_RS232_", 7) == 0 || strncmp(q, "_rs232_", 7) == 0) return true;
    }
    // Legacy (no system prefix).
    return strncmp(base, "TDK_", 4) == 0 || strncmp(base, "tdk_", 4) == 0 ||
           strncmp(base, "RS232_", 6) == 0 || strncmp(base, "rs232_", 6) == 0;
}

// Split a local_dir ref into filesystem + path part.
//   "SD:/logs"       -> FTP_FS_SD, outPath "/logs"
//   "PSRAM:/"        -> FTP_FS_PSRAM, outPath "/"
//   "LFS:/config"    -> FTP_FS_LFS, outPath "/config"
//   "USB:/logs"      -> FTP_FS_USB, outPath "/logs"
//   "/logs" (legacy) -> FTP_FS_AUTO, outPath "/logs"
// outPath points inside ref (no copy) — valid while ref is alive.
FtpLocalFs ftpParseLocalRef(const char* ref, const char*& outPath);

// Resolve FTP_FS_AUTO to an explicit filesystem given SD activity;
// explicit values pass through unchanged. Pure/host-testable.
// NOTE: AUTO without SD resolves to PSRAM (hot tier) here; ftpListCandidates
// additionally merges the LittleFS mirrors (durable tier) so no-SD uploads
// cover the same content SD would hold. See the parity rule below.
FtpLocalFs ftpResolveLocalFs(FtpLocalFs fs, bool sdActive, bool usbActive = false);

// /config (all of LittleFS /config, any backend) is NEVER uploaded: it holds
// system configuration (passwords live in NVS, but nothing in /config may
// leave the device). Applies to explicit refs AND bare paths, on every
// backend. Pure/host-testable.
bool ftpIsProtectedUploadPath(const char* path);

// Parse PASV response "227 Entering Passive Mode (h1,h2,h3,h4,p1,p2)".
// Returns true and fills outIp (dotted) + outPort on success.
bool ftpParsePasvResponse(const char* resp, char* outIp, size_t ipSize, uint16_t* outPort);

// Check 3-digit FTP reply code prefix, e.g. ftpReplyIs(resp, 227).
bool ftpReplyIs(const char* resp, int code);

// Clamp helpers (also used by ConfigManager setters).
int ftpClampPort(int p);
int ftpClampIntervalMin(int m);
int ftpClampMaxFiles(int m);

// Normalize remote path: empty -> "/", ensure leading slash, no trailing
// slash (except root). out must hold outSize bytes.
void ftpNormalizeRemotePath(const char* in, char* out, size_t outSize);

// Cumulative directory prefixes that must exist for a remote base path, so the
// uploader can MKD them before STOR (a missing target folder returns 553).
//   "/Equip15" -> {"/Equip15"}
//   "/a/b"     -> {"/a", "/a/b"}
//   "/" or ""  -> none (FTP root/home already exists)
// Each entry is NUL-terminated and <= 63 chars. Returns the number written
// (<= maxOut). Pure/host-testable.
int ftpRemoteDirList(const char* remotePath, char out[][64], int maxOut);

// Extension filter: "(*.csv;*.log)" list, case-insensitive. Empty filter = match all.
bool ftpMatchFilter(const char* filename, const char* filter);

// Decide if a file should be uploaded: 0 < size < FTP_MAX_UPLOAD_BYTES,
// matches filter, and (when onlyNew) not present in sent list ("name:size"
// lines, exact line match — no fixed-size buffer, so deep relPaths skip
// correctly instead of re-uploading every cycle).
bool ftpShouldUpload(const char* filename, size_t fileSize, const char* filter,
                     bool onlyNew, const char* sentList);

// Offset of the first whole line within the last keepMax bytes of a sent-log
// buffer (for log rotation): never cut a "name:size" entry in half. Returns 0
// when everything fits or no newline exists in the window (keep all).
// Pure/host-testable.
size_t ftpSentKeepOffset(const char* buf, size_t len, size_t keepMax);

// Byte window to read from the sent journal on flash: the NEWEST `want` bytes
// (plus `slack` for line alignment, applied afterwards with
// ftpSentKeepOffset). The trim keeps the tail, so the read must too —
// reading the head silently forgets recent entries and re-uploads them.
// Pure/host-testable.
void ftpSentTailWindow(size_t fileSize, size_t want, size_t slack,
                       size_t* seekOut, size_t* lenOut);

// True when an upload detail line means the SESSION is unusable (control
// connect / greeting / login failures): the cycle must stop and retry next
// interval. Anything else (TYPE/PASV-data/STOR/size/read problems) is a
// per-file problem: skip that file and continue with the rest of the queue
// instead of wedging behind it. Pure/host-testable.
bool ftpIsConnectFailure(const char* detail);

// One entry returned by the remote FTP browser panel (caller allocates in PSRAM).
struct FtpRemoteEntry {
    char name[128];
    uint32_t size;
    bool isDir;
};

// Parse one LIST line (Unix `ls -l` or DOS/Windows listing). Returns false for
// blank/total/skip lines; otherwise fills name (clamped), size and isDir.
inline bool ftpParseRemoteListLine(const char* line, char* nameOut, size_t nameSize,
                                   uint32_t& sizeOut, bool& isDirOut) {
    if (!line || !nameOut || nameSize == 0) return false;
    nameOut[0] = '\0';
    sizeOut = 0;
    isDirOut = false;
    while (*line == ' ' || *line == '\t' || *line == '\r' || *line == '\n') line++;
    if (!*line) return false;
    if (strncmp(line, "total ", 6) == 0) return false;

    const char* starts[10];
    size_t lens[10];
    int nt = 0;
    const char* p = line;
    const char* nameStart = nullptr;
    while (*p && nt < 9) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        const char* st = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;
        starts[nt] = st;
        lens[nt] = (size_t)(p - st);
        nt++;
    }
    // p now points just after the 9th token (or end).
    const char* unixNamePtr = nullptr;
    if ((line[0] == 'd' || line[0] == '-' || line[0] == 'l' || line[0] == 'c' ||
         line[0] == 'b' || line[0] == 'p' || line[0] == 's') && nt >= 8) {
        // Unix: perms links owner group size month day time/year name...
        isDirOut = (line[0] == 'd');
        // find the start of the 9th token (name) if present, else name from token 8
        const char* q = line;
        for (int t = 0; t < 8; ++t) {
            while (*q == ' ' || *q == '\t') q++;
            while (*q && *q != ' ' && *q != '\t' && *q != '\r' && *q != '\n') q++;
        }
        while (*q == ' ' || *q == '\t') q++;
        unixNamePtr = q;
        // size token is index 4
        uint64_t v = 0;
        const char* sz = starts[4];
        size_t szl = lens[4];
        for (size_t i = 0; i < szl; ++i) {
            if (sz[i] < '0' || sz[i] > '9') { v = 0; break; }
            v = v * 10u + (uint64_t)(sz[i] - '0');
            if (v > 0xFFFFFFFFu) v = 0xFFFFFFFFu;
        }
        sizeOut = (uint32_t)v;
        nameStart = unixNamePtr;
    } else if (nt >= 4 && starts[0][0] >= '0' && starts[0][0] <= '9' &&
               lens[1] >= 4 && memchr(starts[1], ':', lens[1]) != nullptr) {
        // DOS/Windows: MM-DD-YY  HH:MMAM  <DIR>|size  name...
        sizeOut = 0;
        if (lens[2] >= 5 && starts[2][0] == '<') {
            isDirOut = true;
        } else {
            uint64_t v = 0;
            for (size_t i = 0; i < lens[2]; ++i) {
                char c = starts[2][i];
                if (c >= '0' && c <= '9') {
                    v = v * 10u + (uint64_t)(c - '0');
                    if (v > 0xFFFFFFFFu) v = 0xFFFFFFFFu;
                }
            }
            sizeOut = (uint32_t)v;
        }
        const char* q = starts[2] + lens[2];
        while (*q == ' ' || *q == '\t') q++;
        nameStart = q;
    } else {
        // Fallback: whole trimmed line as a file name.
        nameStart = line;
    }
    if (!nameStart || !*nameStart) return false;
    // Trim trailing CR/LF/spaces and symlink target " -> ...".
    char tmp[256];
    size_t n = 0;
    while (*nameStart && *nameStart != '\r' && *nameStart != '\n' && n + 1 < sizeof(tmp)) {
        tmp[n++] = *nameStart++;
    }
    tmp[n] = '\0';
    while (n > 0 && (tmp[n - 1] == ' ' || tmp[n - 1] == '\t')) tmp[--n] = '\0';
    char* arrow = strstr(tmp, " -> ");
    if (arrow) *arrow = '\0';
    if (!tmp[0]) return false;
    if (strcmp(tmp, ".") == 0 || strcmp(tmp, "..") == 0) return false;
    strncpy(nameOut, tmp, nameSize - 1);
    nameOut[nameSize - 1] = '\0';
    return nameOut[0] != '\0';
}

#if defined(ARDUINO)
#include "feature_flags.h"
#if ENABLE_FTP_CLIENT==1

#include "ftp_status_store.h"   // FtpStatusStore (persisted last sends)

struct FtpStatus {
    bool enabled = false;
    bool autoUpload = false;
    char lastFile[64] = {0};
    char lastResult[96] = {0};
    int lastCode = 0;
    unsigned long lastTime = 0;
    uint32_t okCount = 0;
    uint32_t failCount = 0;
    bool busy = false;
    char activeSource[8] = {0};  // "SD", "PSRAM" or "LFS"
    uint16_t monitorStackFree = 0;  // peak stack left in ftpMon after the last auto cycle (bytes)
};

void ftpClientInit();
bool ftpIsAvailable();
void ftpGetStatus(FtpStatus& out);
// Persisted summary + newest sends (LittleFS /config/ftp_status.json): what the
// FTP page shows after a reboot, when the RAM status is gone.
void ftpGetStatusStore(FtpStatusStore& out);
// Non-blocking busy peek for 1s-tick gates (graceful reboot): try-take the
// status mutex with zero wait instead of ftpGetStatus()'s 2s blocking take.
bool ftpIsBusy();
#if ENABLE_FTP_CLIENT==1
// Drop journal entries for a file/dir removed by storage cleanup (so a recreated
// same-name+size file can be uploaded again). No-op if journal missing.
void ftpForgetSentPath(const char* path);
#else
static inline void ftpForgetSentPath(const char*) {}
#endif
// Stepwise connection test (greeting + login + PWD + PASV probe, no file
// written; also reports whether the remote base folder exists). Fills detail.
bool ftpTestConnection(String& detail);

// Remote FTP browser panel (read-only listing/text view over PASV).
bool ftpRemoteDirListPage(const String& remoteDir, FtpRemoteEntry* out, uint16_t maxEntries,
                          uint16_t& totalEntries, String& detail);
bool ftpRemoteReadFilePage(const String& remotePath, size_t offset, size_t limit,
                           String& out, size_t& totalSize, bool& truncated, String& detail);
bool ftpRemoteStoreBuffer(const String& remotePath, const uint8_t* data, size_t len, String& detail);
bool ftpRemoteStoreFile(fs::File& src, size_t totalLen, const String& remotePath, String& detail);
bool ftpRemoteRetrieveToFile(const String& remotePath, fs::File& dst, String& detail);
bool ftpRemoteReadAll(const String& remotePath, uint8_t*& data, size_t& len, String& detail);
bool ftpRemoteMakeDir(const String& remotePath, String& detail);
bool ftpRemoteRename(const String& srcPath, const String& dstPath, String& detail);
bool ftpRemoteDelete(const String& remotePath, String& detail);
// Upload one file from a resolved local source (SD / PSRAM VFS / LittleFS).
// localPath is the full read path (absolute for SD/LFS, "folder/file" for
// PSRAM VFS); remoteName is the mirror name under the remote path. The file
// is streamed in internal-RAM chunks (cap FTP_MAX_UPLOAD_BYTES), never staged
// whole in PSRAM. When deleteAfter and server SIZE matches, removes local file.
// fs selects the filesystem to read from.
// sentOut (optional) receives the bytes actually streamed: the file can grow
// between the directory scan and the open (PSU CSV flush), and the journal must
// record what was sent, not what was scanned.
bool ftpUploadFileImpl(FtpLocalFs fs, const String& localPath, const String& remoteName,
                       String& detail, bool deleteAfter, size_t* sentOut = nullptr);
// Monitor tick: every interval_min, uploads up to max_files new files.
void ftpMonitorTick();
// Force immediate cycle (web "Upload now"). Returns files uploaded.
int ftpUploadNow(String& detail);

#endif
#endif
