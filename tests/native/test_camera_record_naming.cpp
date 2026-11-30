#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <cstring>
#include <cstdlib>
#include <cstdio>

// Compiles the PRODUCTION header directly (strategy 3: compile prod source).
// camera_record_naming.h is a pure decision helper — zero ESP32 deps.
#include "../../chatgpt/src/camera_record_naming.h"

// Fixed epochs (UTC):
//   1768000000 -> 2026-01-09 23:06:40  (2026-01-09_230640)
//   1700000000 -> 2023-11-14 22:13:20  (2023-11-14_221320)
static const time_t T_SYNCED = 1768000000;
static const time_t T_SYNCED2 = 1700000000;

static void useUTC() {
#ifdef _WIN32
    _putenv_s("TZ", "UTC0");
    _tzset();
#else
    setenv("TZ", "UTC0", 1);
    tzset();
#endif
}

TEST_CASE("clock readiness: boundary at 2020-09-13, factory/pre-NTP epoch is NOT ready") {
    CHECK_FALSE(cameraClockReady(0));            // boot-time RTC = 1970
    CHECK_FALSE(cameraClockReady(1599999999L));  // one second before boundary
    CHECK(cameraClockReady(1600000000L));        // exactly the boundary
    CHECK(cameraClockReady(T_SYNCED));
}

TEST_CASE("base name pre-NTP: NOSYNC_<bootSec>, never a bogus 1970 date") {
    char out[40];
    cameraRecordBaseName(0, 1234U, out);
    CHECK(std::string(out) == "NOSYNC_1234");
    CHECK(std::strstr(out, "1970") == nullptr);
    cameraRecordBaseName(1599999999L, 7U, out);
    CHECK(std::string(out) == "NOSYNC_7");
    CHECK(std::strstr(out, "1970") == nullptr);
}

TEST_CASE("base name synced: YYYY-MM-DD_HHMMSS (UTC-dated, so TFTP/SD names are date-sorted)") {
    useUTC();
    char out[40];
    cameraRecordBaseName(T_SYNCED, 0U, out);
    CHECK(std::string(out) == "2026-01-09_230640");
    cameraRecordBaseName(T_SYNCED2, 0U, out);
    CHECK(std::string(out) == "2023-11-14_221320");
}

TEST_CASE("day/time parts: empty before sync, dated after (UTC)") {
    useUTC();
    char day[16], tim[16];
    // clock not ready -> empty strings (callers must gate on cameraClockReady)
    cameraDayTimeParts(0, day, tim);
    CHECK(day[0] == '\0');
    CHECK(tim[0] == '\0');
    cameraDayTimeParts(T_SYNCED, day, tim);
    CHECK(std::string(day) == "2026-01-09");
    CHECK(std::string(tim) == "230640");
}

TEST_CASE("folder pick: PENDING staging until clock ready, dated folder after") {
    char out[40];
    // AVI recording pre-sync -> staged (never /CAM/1970-01-01)
    cameraRecordPickFolder(0, "/CAM/1970-01-01", out);
    CHECK(std::string(out) == CAM_REC_STAGE_FOLDER);
    CHECK(std::string(out) == "/CAM/PENDING");
    // Synced -> the caller's real folder is used verbatim
    cameraRecordPickFolder(T_SYNCED, "/CAM/2026-01-09", out);
    CHECK(std::string(out) == "/CAM/2026-01-09");
    // Motion/timelapse snap shots keep their dedicated folders only when synced
    cameraRecordPickFolder(0, "/CAM/MOTION", out);
    CHECK(std::string(out) == "/CAM/PENDING");
    cameraRecordPickFolder(T_SYNCED, "/CAM/TIMELAPSE", out);
    CHECK(std::string(out) == "/CAM/TIMELAPSE");
}

TEST_CASE("res label: from live geometry, never from the legacy enum") {
    // P4 stores the legacy boot enum (framesize=6/QVGA) even at 720p, so the
    // old enum-derived label put QVGA in the name of every P4 recording.
    CHECK(std::string(cameraRecordResLabel(1280, 720)) == "HD");
    CHECK(std::string(cameraRecordResLabel(1920, 1080)) == "FHD");
    CHECK(std::string(cameraRecordResLabel(2592, 1944)) == "5MP");
    CHECK(std::string(cameraRecordResLabel(1280, 960)) == "SXGA");
    CHECK(std::string(cameraRecordResLabel(800, 640)) == "SVGA");
    CHECK(std::string(cameraRecordResLabel(800, 1280)) == "SVGA");
    CHECK(std::string(cameraRecordResLabel(800, 800)) == "SVGA");
    CHECK(std::string(cameraRecordResLabel(640, 480)) == "VGA");
    CHECK(std::string(cameraRecordResLabel(1234, 567)) == "VID");  // unknown
}

TEST_CASE("migrated prefix: dated 'YYYY-MM-DD_HHMMSS_' once synced (used for staged renames)") {
    useUTC();
    char out[40];
    cameraRecordMigratedPrefix(T_SYNCED, out);
    CHECK(std::string(out) == "2026-01-09_230640_");
    // Pre-sync prefix is empty (production callers guard with cameraClockReady)
    cameraRecordMigratedPrefix(0, out);
    CHECK(std::string(out) == "__");
}
TEST_CASE("CAM-94: the AVI declares the rate the clip was really captured at") {
    // Measured on the .18 (2026-11-22): configured 6 fps at 1280x960 q20 really
    // delivered ~1.3 fps (12 s -> 16 frames), while 800x640 q35 kept ~5.8.
    // The header must follow the measurement, or playback speed is wrong.
    CHECK(cameraAviDeclaredFps(16, 12, 6) == 1);    // heavy mode: 1.33 -> 1
    CHECK(cameraAviDeclaredFps(62, 10, 12) == 6);   // 6.2 -> 6
    CHECK(cameraAviDeclaredFps(35, 6, 6) == 6);     // honest pacing: unchanged
    CHECK(cameraAviDeclaredFps(229, 13, 6) == 18);  // burst: 17.6 -> 18
    CHECK(cameraAviDeclaredFps(140, 10, 6) == 14);  // matches the camera, not cfg
}

TEST_CASE("CAM-94: degenerate clips keep the configured rate") {
    // One frame (or none) has no measurable rate; a 0-second clip has none.
    CHECK(cameraAviDeclaredFps(0, 12, 6) == 6);
    CHECK(cameraAviDeclaredFps(1, 12, 6) == 6);
    CHECK(cameraAviDeclaredFps(50, 0, 12) == 12);
    CHECK(cameraAviDeclaredFps(0, 0, 0) == 1);      // never divides by zero
    // Clamped to the device domain (MJPEG <=12, H.264 <=30).
    CHECK(cameraAviDeclaredFps(600, 10, 12) == 30);
}

TEST_CASE("P6/CAM-80: photo stamp keeps the compact base and adds ms + seq") {
    useUTC();
    char out[40];
    cameraPhotoBaseName(T_SYNCED, 0, 0, out);
    CHECK(std::string(out) == "20260109_230640_000_0");
    cameraPhotoBaseName(T_SYNCED, 7, 7, out);
    CHECK(std::string(out) == "20260109_230640_007_7");
    cameraPhotoBaseName(T_SYNCED, 1234, 12, out);   // 1234 % 1000 = 234
    CHECK(std::string(out) == "20260109_230640_234_12");
    cameraPhotoBaseName(T_SYNCED, 999, 99, out);
    CHECK(std::string(out) == "20260109_230640_999_99");
    cameraPhotoBaseName(T_SYNCED2, 1000, 1, out);   // uptime wrap -> 000
    CHECK(std::string(out) == "20231114_221320_000_1");
    cameraPhotoBaseName(T_SYNCED, 42, 0, nullptr);  // no crash
}

TEST_CASE("P6: same-ms seq separates bursts; recordings keep their own name") {
    uint32_t lastMs = 0;
    uint16_t seq = 0;
    CHECK(cameraPhotoSeq(1234, &lastMs, &seq) == 0);  // first ms
    CHECK(cameraPhotoSeq(1234, &lastMs, &seq) == 1);  // burst in the same ms
    CHECK(cameraPhotoSeq(1234, &lastMs, &seq) == 2);
    CHECK(cameraPhotoSeq(1235, &lastMs, &seq) == 0);  // new ms resets
    seq = 99;
    CHECK(cameraPhotoSeq(1235, &lastMs, &seq) == 99); // previous 99 cap kept
    CHECK(cameraPhotoSeq(1234, nullptr, &seq) == 0);
    CHECK(cameraPhotoSeq(1234, &lastMs, nullptr) == 0);

    useUTC();
    char rec[40], photo[40];
    cameraRecordBaseName(T_SYNCED, 0, rec);
    CHECK(std::string(rec) == "2026-01-09_230640");  // dashed, no ms
    cameraPhotoBaseName(T_SYNCED, 0, 0, photo);
    CHECK(std::string(photo) == "20260109_230640_000_0");
}

TEST_CASE("P6: the photo POST uses the pure name helper (no local timestamp)") {
    FILE* f = fopen("../../chatgpt/src/webpages/handlers_unified/camera_handler.cpp", "rb");
    REQUIRE_MESSAGE(f != nullptr, "cannot read camera_handler.cpp");
    std::string src;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) src.append(buf, n);
    fclose(f);
    CHECK(src.find("cameraPhotoBaseName(time(nullptr), ms, cameraPhotoSeq(ms, &lastMs, &seq), buf)") != std::string::npos);
    CHECK(src.find("String path = folder + \"/\" + ts + \".jpg\"") != std::string::npos);
    CHECK(src.find("snprintf(buf, sizeof(buf), \"%s_%03lu_%u\"") == std::string::npos);
}
