// tdk_lambda.cpp — TDK-Lambda / Genesys SCPI console + CSV module.
//
// See tdk_lambda.h for the design rules. Everything here is compiled out when
// ENABLE_TDK_LAMBDA is 0 (zero RAM, zero code).
#include "tdk_lambda.h"
#include "storage_paths.h" // one LittleFS data root (T52 standard)
#include "tdk_lambda_scpi.h"

#include "feature_flags.h"
#if ENABLE_TDK_LAMBDA == 1

#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>

#include "ConfigManager.h"
#include "log.h"
#include "runtime_rs232_queue.h"
#include "sdcard.h"
#include "littlefs_manager.h"
#include "sd_layout.h"
#include <ArduinoJson.h>
#include "psram_helpers.h"

extern ConfigManager configManager;

namespace {

// ── Catalogue (manual cap. 7; group/usage/desc/reply/notes) ─────────────────
static const TdkCommandInfo kCatalog[] = {
    // Identify
    {"IDN?",  "Identify", "IDN?",  "Model identification.",              "LAMBDA,GEN600-1.3", "Put this first in a handshake."},
    {"REV?",  "Identify", "REV?",  "Firmware version.",                  "1.xx",              "Varies per unit."},
    {"SN?",   "Identify", "SN?",   "Serial number (up to 12 chars).",    "ABCD1234",          "Matches the rear label."},
    {"DATE?", "Identify", "DATE?", "Date of last test (yyyy/mm/dd).",    "2026/01/01",        ""},
    {"MDAV?", "Identify", "MDAV?", "Multi-drop option installed?",       "0 or 1",            "1 = MD option fitted."},
    {"RMT?",  "Identify", "RMT?",  "Local/remote state.",                "LOC / REM / LLO",   ""},
    {"MS?",   "Identify", "MS?",   "Master/slave (advanced parallel).",  "0..4",              "0 = slave."},
    {"FILTER?","Identify","FILTER?","ADC low-pass filter frequency.",     "18 / 23 / 46",      "Hz."},

    // Monitor (read only)
    {"MV?",   "Monitor",  "MV?",   "Measured output voltage.",           "599.99",            "5 significant digits."},
    {"MC?",   "Monitor",  "MC?",   "Measured output current.",           "000.50",            "Advanced parallel: system total."},
    {"PV?",   "Monitor",  "PV?",   "Programmed voltage.",                "600.00",            "In Local returns the PREVIEW setting."},
    {"PC?",   "Monitor",  "PC?",   "Programmed current.",                "001.30",            ""},
    {"DVC?",  "Monitor",  "DVC?",  "V/I measured+programmed, OVP, UVL.", "599.99,600.00,000.50,001.30,660.0,0.000", "Six comma separated fields."},
    {"MODE?", "Monitor",  "MODE?", "Operating mode.",                    "CV / CC / OFF",     "CC = current limiting."},
    {"OUT?",  "Monitor",  "OUT?",  "Output on/off.",                     "ON / OFF",          ""},
    {"FLD?",  "Monitor",  "FLD?",  "Foldback armed?",                    "ON / OFF",          ""},
    {"AST?",  "Monitor",  "AST?",  "Auto-restart mode.",                 "ON / OFF",          ""},
    {"OVP?",  "Monitor",  "OVP?",  "Over-voltage setting.",              "660.0",             ""},
    {"UVL?",  "Monitor",  "UVL?",  "Under-voltage limit.",               "0.000",             ""},
    {"FBD?",  "Monitor",  "FBD?",  "Extra foldback delay.",              "0",                 "x0.1 s."},
    {"STT?",  "Monitor",  "STT?",  "Full status in one line.",           "MV(..),PV(..),MC(..),PC(..),SR(xx),FR(xx)", "Hex registers inside."},
    {"STAT?", "Monitor",  "STAT?", "Status condition register.",         "30",                "2 hex digits."},
    {"FLT?",  "Monitor",  "FLT?",  "Fault condition register.",          "00",                "2 hex digits."},
    {"SEVE?", "Monitor",  "SEVE?", "Status event register (clears).",    "00",                "Reading clears it."},
    {"FEVE?", "Monitor",  "FEVE?", "Fault event register (clears).",     "00",                "Reading clears it."},
    {"SENA?", "Monitor",  "SENA?", "Status enable mask.",                "00",                ""},
    {"FENA?", "Monitor",  "FENA?", "Fault enable mask.",                 "00",                ""},

    // Control
    {"PV",    "Control",  "PV n",   "Set output voltage (V).",           "OK",                "Switches the unit to Remote."},
    {"PC",    "Control",  "PC n",   "Set current limit (A).",            "OK",                ""},
    {"OUT",   "Control",  "OUT 1|0","Output on/off.",                    "OK",                "E07 if a latching fault is active."},
    {"RMT",   "Control",  "RMT 0|1|2","Local / Remote / Local Lockout.","OK",                "RMT? to read back."},
    {"FILTER","Control",  "FILTER nn","ADC filter: 18 / 23 / 46 Hz.",    "OK",                ""},

    // Protect
    {"OVP",   "Protect",  "OVP n",  "Set over-voltage level.",           "OK",                "Must be >=105% of PV (else E04)."},
    {"OVM",   "Protect",  "OVM",    "OVP to maximum.",                   "OK",                ""},
    {"UVL",   "Protect",  "UVL n",  "Set under-voltage limit.",          "OK",                "Above PV -> E06."},
    {"FLD",   "Protect",  "FLD 1|0","Arm/cancel foldback.",              "OK",                ""},
    {"FBD",   "Protect",  "FBD nn", "Add nn x0.1 s foldback delay.",     "OK",                "0..255."},
    {"FBDRST","Protect",  "FBDRST", "Reset the added foldback delay.",   "OK",                ""},
    {"AST",   "Protect",  "AST 1|0","Auto-restart on/off.",              "OK",                ""},

    // Status / housekeeping
    {"SENA",  "Status",   "SENA xx", "Set status enable mask (hex).",    "OK",                ""},
    {"FENA",  "Status",   "FENA xx", "Set fault enable mask (hex).",     "OK",                ""},
    {"CLS",   "Status",   "CLS",     "Clear status/fault events.",       "OK",                ""},
    {"RST",   "Status",   "RST",     "Safe reset (V=0,I=0,OUT off).",    "OK",                "Remote lockout released."},

    // Save / recall
    {"SAV",   "Store",    "SAV",     "Save present settings.",           "OK",                ""},
    {"RCL",   "Store",    "RCL",     "Recall last settings.",            "OK",                "From last SAV or power-down."},

    // Global (multi-unit, no response)
    {"GRST",  "Global",   "GRST",    "Global safe reset.",               "(none)",            "All units on the bus; wait >=200 ms."},
    {"GPV",   "Global",   "GPV n",   "Global output voltage.",           "(none)",            ""},
    {"GPC",   "Global",   "GPC n",   "Global current limit.",            "(none)",            ""},
    {"GOUT",  "Global",   "GOUT",    "Global output on/off.",            "(none)",            ""},
    {"GSAV",  "Global",   "GSAV",    "Global save settings.",            "(none)",            "Address/baud not saved."},
    {"GRCL",  "Global",   "GRCL",    "Global recall settings.",          "(none)",            ""},
};

static const uint8_t TDK_LOG_MAX = 32;
static const uint8_t TDK_LINE_MAX = 95;

typedef TdkPending PendingQuery;
static const PendingQuery P_NONE = TDK_P_NONE, P_DVC = TDK_P_DVC, P_MV = TDK_P_MV,
    P_MC = TDK_P_MC, P_MODE = TDK_P_MODE, P_OUT = TDK_P_OUT, P_STT = TDK_P_STT,
    P_STAT = TDK_P_STAT, P_FLT = TDK_P_FLT, P_OTHER = TDK_P_OTHER;

struct LogSlot {
    uint32_t ts;
    char dir[4];
    char text[160];
};

// Big rings live in PSRAM (heap), not in .bss: the internal DRAM is the scarce
// pool (40 KB for TLS) while the packs have 8 MB of PSRAM. Allocated in
// tdkLambdaBegin() with an internal fallback; null-safe everywhere (the module
// compiles into builds where it may never be enabled).
LogSlot*      s_log = nullptr;
uint8_t       s_logStart = 0;
uint8_t       s_logCount = 0;

char          s_line[TDK_LINE_MAX + 1];
uint8_t       s_lineLen = 0;
bool          s_inEscape = false;

TdkValues     s_values = {false, 0, 0, 0, 0, 0, 0, "--", false, 0};
uint32_t      s_lastRxMs = 0;
char          s_lastCmd[32] = {0};
char          s_lastLine[96] = {0};
char          s_idn[64] = {0};
char          s_rev[16] = {0};
char          s_sn[24] = {0};
char          s_lastError[8] = {0};
uint32_t      s_lastErrorMs = 0;

// Always-on sample ring (RAM only, newest last): TDK_SAMPLES_MAX = 4 h at the
// 1-minute poll floor. No heap and no file write for the chart.
static const uint16_t TDK_RING_MAX = TDK_SAMPLES_MAX;
TdkSample*    s_ring = nullptr;
uint16_t      s_ringStart = 0;
uint16_t      s_ringCount = 0;

void buildInjectLine();   // defined below (after the globals they use)
void checkLimits();

// Endurance run (owner 2026-12-06): configurable target in hours; the start is a
// wall-clock epoch so progress survives reboots. Target 0 = feature off.
uint16_t      s_endTargetH = 0;
long          s_endStartTs = 0;
uint32_t      s_daySamples = 0;       // CSV samples written today
uint32_t      s_dayPollFails = 0;     // poll timeouts today

void pushSample() {
    if (!s_values.valid) return;
    s_daySamples++;
    TdkSample smp;
    smp.ts = millis();
    smp.v = s_values.vMeas;
    smp.i = s_values.iMeas;
    buildInjectLine();
    checkLimits();
    if (s_ringCount < TDK_RING_MAX) {
        if (!s_ring) return;
        s_ring[(s_ringStart + s_ringCount) % TDK_RING_MAX] = smp;
        s_ringCount++;
    } else {
        if (!s_ring) return;
        s_ring[s_ringStart] = smp;
        s_ringStart = (uint16_t)((s_ringStart + 1) % TDK_RING_MAX);
    }
}
PendingQuery  s_pending = P_NONE;
uint32_t      s_pendingSinceMs = 0;      // when the pending request was queued
char          s_pendingCmd[16] = {0};

bool          s_polling = true;
uint32_t      s_pollMs = 60000UL;
uint32_t      s_lastPollMs = 0;
uint8_t       s_pollStep = 0;
// CSV batch buffer: same size as the pack-wide RS232 buffer
// (BUFFER_DATA_SIZE = 131072 in diagnostics_impl.h) so every pack behaves alike.
static const size_t TDK_CSV_BUF_BYTES = 131072UL;   // 128 KB capacity (PSRAM)
static const size_t TDK_CSV_FLUSH_BYTES = 98304UL;  // 96 KB high-watermark: write now
bool          s_csvBufReserved = false;
bool          s_csvEnabled = true;
uint16_t      s_csvEvery = 1;        // one CSV row per N polls (1 = every poll)
TdkAgg        s_agg;                 // window being accumulated for the next row
TdkSession    s_session;             // since boot: Wh, CC, limit, off, transitions
uint32_t      s_sessionLastMs = 0;   // millis() of the previous session sample
// Energy cost counters. Day/total are persisted only at day rollover and before
// OTA/reboot; the session Wh already comes from s_session.
double        s_dayWh = 0.0;
double        s_totalWh = 0.0;
double        s_energyLastWh = 0.0;  // s_session.wh at the previous sample
int           s_dayKey = 0;           // YYYYMMDD
float         s_kwhPrice = 0.0f;      // EUR per kWh (0 = cost off)
bool          s_energyDirty = false;
// ── device profile (which queries, how to read the reply) ──────────────────
bool          s_profileDvc = true;          // "dvc" (one query, N fields) vs "split"
char          s_cmdV[16]   = "DVC?";        // dvc mode: the only query; split: voltage
char          s_cmdI[16]   = "MC?";         // split mode only
char          s_cmdState[16] = "MODE?";     // CV/CC/OFF
uint8_t       s_map[6]     = {0, 1, 2, 3, 4, 5};
float         s_scaleV = 1.0f, s_scaleI = 1.0f, s_offV = 0.0f, s_offI = 0.0f;
bool          s_enabled = true;          // module switch (page); false = idle
bool          s_autoMap = true;          // adopt the layout found in a real reply
bool          s_listen = false;          // passive listener: never transmit
uint8_t       s_addr = 0;                // multi-drop address (0 = none)
bool          s_inject = false;          // push a sensor-style line each sample
char          s_injectLine[220] = {0};   // pending line for loop_impl to inject
bool          s_injectPending = false;

// Limit alerts (warn on the monitor + badge on the page).
bool          s_limitsEnabled = false;
float         s_limitVMin = 0.0f, s_limitVMax = 0.0f, s_limitIMax = 0.0f;
bool          s_alertActive = false;
char          s_alertText[64] = {0};
uint32_t      s_alertSinceMs = 0;
float         s_rateV = 600.0f, s_rateI = 1.3f;
char          s_autoNote[64] = {0};      // last automatic adjustment (for the page)
uint16_t      s_unattributed = 0;        // listen mode: single values ignored
uint32_t      s_unattributedLogMs = 0;

// ── protection poll (STAT?/FLT?, once per hour) ────────────────────────────
// The fault register is latched, so hourly is enough to date an event without
// putting extra traffic on the measurement cycle.
#define TDK_FAULT_POLL_MS 3600000UL
uint32_t      s_lastFaultMs = 0;
uint8_t       s_faultStep = 0;           // 0 idle, 1 STAT? sent, 2 FLT? sent
uint8_t       s_lastFltMask = 0;
uint8_t       s_lastStatMask = 0;

// ── first-contact line test ────────────────────────────────────────────────
// One query at a time, only queries, never while listen mode is on. It fills the
// same values the page shows, so a pass means the real poll will work too.
static const char* const kSelfTestCmds[] = {"IDN?", "REV?", "SN?", "DVC?", "MODE?"};
static const uint8_t kSelfTestCount = sizeof(kSelfTestCmds) / sizeof(kSelfTestCmds[0]);
bool          s_selfTestActive = false;
uint8_t       s_selfTestStep = 0;        // steps already sent
bool          s_selfTestAnswered[kSelfTestCount] = {false};
uint32_t      s_selfTestSentMs = 0;
uint32_t      s_selfTestRxMark = 0;
char          s_selfTestVerdict[12] = {0};
char          s_selfTestDetail[96] = {0};

// ── program sequencer ──────────────────────────────────────────────────────
// Saved program (loaded from tdklambda.json["program_json"] at boot) + the RAM
// run state. A reboot never resumes a run: the output stays wherever the supply
// was left and the page shows "idle".
TdkProgram    s_prog;                  // n == 0 -> nothing saved yet
enum { PROG_IDLE = 0, PROG_RUN = 1, PROG_DONE = 2, PROG_ABORT = 3 };
enum { PH_OUT = 0, PH_V, PH_I, PH_READ, PH_FINISH };
struct ProgRun {
    bool     active;           // a run is in progress (including the OUT 0 tail)
    uint8_t  outcome;          // PROG_* (DONE / ABORT set by the tail)
    uint8_t  phase;
    uint8_t  step;             // 0-based
    uint8_t  repeatIdx;        // 0-based
    uint8_t  readSub;          // split profile: 0 = V query, 1 = I query
    uint8_t  timeouts;         // consecutive reads without a parsed reply
    uint8_t  confirmMiss;      // reads whose setpoints did not match
    uint32_t stepStartMs;
    uint32_t runStartMs;
    uint32_t runEndMs;         // 0 while running
    uint32_t lastTickMs;       // read cadence
    uint32_t lastCmdMs;        // minimum gap between commands
    uint32_t untilSinceMs;     // condition met since (0 = not met)
    uint32_t readSentMs;       // last read accepted by the queue
    uint32_t lastEnergyMs;     // last measured sample counted
    uint32_t finishAtMs;
    uint32_t confirmCheckedMs;
    float    fromV, fromI;     // setpoints the current step ramps from
    float    sentV, sentI;     // last setpoints actually written
    float    targetV, targetI; // live target of the current step
    double   energyWh;
    char     reason[40];
};
ProgRun       s_progRun = {};

void pushLog(const char* dir, const char* text);   // defined below
void tdkLogSys(const char* text) {
    if (!text || !text[0]) return;
    pushLog("SYS", text);
    sendVirtualMessage(String(F("[TDK] ")) + text, INFO);
}

bool          s_csvSensorFmt = true;   // default: sensor-style key/value (see PAGES/tdk_lambda.md)
bool          s_csvFmtDirty = false;    // format changed: rotate the day file, never mix layouts
uint32_t      s_csvRows = 0;

String        s_csvPending;          // LittleFS rows buffered until the window
uint32_t      s_csvLastFlushMs = 0;

// One # FAULT note per newly-set protection bit. The reader folds `new=` into
// per-day OT/OVP/SO/AC counts, so a latched bit does not repeat every hour.
static void tdkCsvAppendFault(uint8_t fresh, uint8_t flt) {
    time_t now = time(nullptr);
    if (s_csvEnabled && now > 1000000000L) {
        struct tm ti = {};
        localtime_r(&now, &ti);
        char note[96];
        snprintf(note, sizeof(note),
                 "# FAULT %04d-%02d-%02d %02d:%02d:%02d flt=%02X stat=%02X new=%02X\n",
                 ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
                 ti.tm_hour, ti.tm_min, ti.tm_sec,
                 (unsigned)flt, (unsigned)s_lastStatMask, (unsigned)fresh);
        s_csvPending += note;
    }
    char why[64];
    snprintf(why, sizeof(why), "protection: %s%s%s%s(flt=0x%02X)",
             (fresh & TDK_FLT_OT) ? "OT " : "",
             (fresh & TDK_FLT_OVP) ? "OVP " : "",
             (fresh & TDK_FLT_SO) ? "SO " : "",
             (fresh & TDK_FLT_AC) ? "AC-fail " : "",
             (unsigned)flt);
    pushLog("SYS", why);
    sendVirtualMessage(String(F("[TDK] ")) + why, WARN);
}

// ── helpers ────────────────────────────────────────────────────────────────
void buildInjectLine() {
    if (!s_inject || !s_values.valid) return;
    time_t now = time(nullptr);
    struct tm ti = {};
    localtime_r(&now, &ti);
    char ts[24];
    snprintf(ts, sizeof(ts), "%04d-%02d-%02d %02d:%02d:%02d",
             ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday, ti.tm_hour, ti.tm_min, ti.tm_sec);
    snprintf(s_injectLine, sizeof(s_injectLine),
             "TDK %s, vout, %.2f, vset, %.2f, iout, %.3f, iset, %.3f, power, %.2f, mode, %s",
             ts, s_values.vMeas, s_values.vSet, s_values.iMeas, s_values.iSet,
             s_values.vMeas * s_values.iMeas, s_values.mode);
    s_injectPending = true;
}

void checkLimits() {
    if (!s_limitsEnabled || !s_values.valid) { s_alertActive = false; s_alertText[0] = '\0'; return; }
    const char* why = nullptr;
    if (s_limitVMax > 0.0f && s_values.vMeas > s_limitVMax)      why = "voltage above limit";
    else if (s_limitVMin > 0.0f && s_values.vMeas < s_limitVMin) why = "voltage below limit";
    else if (s_limitIMax > 0.0f && s_values.iMeas > s_limitIMax) why = "current above limit";

    if (why) {
        if (!s_alertActive) {
            s_alertSinceMs = millis();
            snprintf(s_alertText, sizeof(s_alertText), "%s (%.2f V / %.3f A)", why, s_values.vMeas, s_values.iMeas);
            tdkLogSys((String(F("ALERT: ")) + String(s_alertText)).c_str());
        }
        s_alertActive = true;
    } else if (s_alertActive) {
        s_alertActive = false;
        s_alertText[0] = '\0';
        tdkLogSys("alert cleared");
    }
}

void pushLog(const char* dir, const char* text) {
    if (!text || !text[0]) return;
    uint8_t slot;
    if (s_logCount < TDK_LOG_MAX) {
        slot = (uint8_t)((s_logStart + s_logCount) % TDK_LOG_MAX);
        s_logCount++;
    } else {
        slot = s_logStart;
        s_logStart = (uint8_t)((s_logStart + 1) % TDK_LOG_MAX);
    }
    if (!s_log) return;
    s_log[slot].ts = millis();
    strncpy(s_log[slot].dir, dir, sizeof(s_log[slot].dir) - 1);
    s_log[slot].dir[sizeof(s_log[slot].dir) - 1] = '\0';
    strncpy(s_log[slot].text, text, sizeof(s_log[slot].text) - 1);
    s_log[slot].text[sizeof(s_log[slot].text) - 1] = '\0';
}

void parseMap(const char* in, uint8_t out[6]) {
    uint8_t i = 0;
    const char* p = in;
    while (p && *p && i < 6) {
        while (*p == ' ') ++p;
        char* end = nullptr;
        long v = strtol(p, &end, 10);
        if (end == p) break;
        out[i++] = (uint8_t)((v < 0) ? 0 : (v > 15 ? 15 : v));
        p = end;
        while (*p == ' ') ++p;
        if (*p == ',') ++p;
    }
    while (i < 6) out[i++] = (uint8_t)(i);   // missing entries: identity
}

const char* csvDateSuffix() {
    static char buf[12];
    time_t now = time(nullptr);
    struct tm ti = {};
    localtime_r(&now, &ti);
    snprintf(buf, sizeof(buf), "%02d-%02d-%04d", ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
    return buf;
}


String csvPathNow() {
    // ONE .csv per module per day (UID368): the file carries the module name
    // (TDK_<date>.csv, AMADA_<date>.csv, IPG_<date>.csv). The module writes its
    // standard table rows; the passive capture stays silent while it does
    // (rs232_capture_policy.h), so a day never holds two files for one source.
    String sys = configManager.getSdcardName();
    if (sys.isEmpty()) sys = configManager.getSystemName();
    if (sys.isEmpty()) sys = "SD_LOG";
    return sd_layout::dayDataFile(sys, "TDK", String(csvDateSuffix()), "csv");
}

static int tdkDayKey() {
    time_t now = time(nullptr);
    struct tm ti = {};
    localtime_r(&now, &ti);
    return (ti.tm_year + 1900) * 10000 + (ti.tm_mon + 1) * 100 + ti.tm_mday;
}

static void tdkEnergyAdd(double wh) {
    if (!(wh > 0.0)) return;
    s_dayWh += wh;
    s_totalWh += wh;
    s_energyDirty = true;
}

// One line per day in the CSV series. It is appended to the new day's file,
// labelled with the day it totals, so a single file does not need reopening.
static void tdkEnergyAppendDayTotal() {
    // A day with polls but no energy (output off) still needs its coverage line:
    // poll_fail is what the endurance reader uses for the link.
    if (!s_csvEnabled || s_dayKey == 0 ||
        (s_dayWh <= 0.0 && s_daySamples == 0 && s_dayPollFails == 0)) {
        s_daySamples = 0;
        s_dayPollFails = 0;
        return;
    }
    const int y = s_dayKey / 10000;
    const int m = (s_dayKey / 100) % 100;
    const int d = s_dayKey % 100;
    const double cost = (s_dayWh / 1000.0) * (double)s_kwhPrice;
    // samples/poll_fail: how complete the day was (endurance gap analysis).
    char line[192];
    snprintf(line, sizeof(line),
             "# DAILY_TOTAL %04d-%02d-%02d wh=%.6f kwh=%.6f cost_eur=%.6f samples=%lu poll_fail=%lu\n",
             y, m, d, s_dayWh, s_dayWh / 1000.0, cost,
             (unsigned long)s_daySamples, (unsigned long)s_dayPollFails);
    s_csvPending += line;
    s_daySamples = 0;
    s_dayPollFails = 0;
}



unsigned long csvWindowMs() {
    String v = configManager.getSdcardFlushInterval();
    if (v == "10m") return 600000UL;
    if (v == "60m") return 3600000UL;
    return 1800000UL;
}

void csvHeader(File& f) {
    if (f.size() != 0) return;
    // First line of a new file: the timestamp plus what each column is. The
    // sensor-style row is key/value, so its header is a "#" comment (the report
    // tool and a spreadsheet both skip it).
    if (s_csvSensorFmt) {
        f.println(tdkCsvHeader(true));
    } else {
        // v2: the row is a window (csv_every polls) — averages plus the min/max
        // inside the window and its energy, so a spike cannot hide between rows.
        f.println(tdkCsvHeader(false));
    }
}

// Switching format mid-day used to append rows of the new shape to the old
// file: two layouts in one CSV. Rename the old file and start a fresh one.
void rotateCsvIfFormatChanged(const String& path) {
    if (!s_csvFmtDirty) return;
    s_csvFmtDirty = false;
#if ENABLE_SDCARD==1 || ENABLE_FILESYSTEM==1
    // SD_MMC only exists when the SD pipeline is compiled; the RS232 pack runs
    // the LittleFS mirror alone (same rule as appendBlockSd/appendRowsFlash).
#if ENABLE_SDCARD==1
    const bool sd = sdcardShouldUseSD();
#else
    const bool sd = false;
#endif
    // LittleFS keeps the SD tree under /data (storage_paths.h).
    const String fsPath = storageOnLittleFs(path);
    auto fileExists = [&](const String& p) -> bool {
#if ENABLE_SDCARD==1
        if (sd) return SD_MMC.exists(p.c_str());
#endif
        return LittleFS.exists(storageOnLittleFs(p).c_str());
    };
    if (!fileExists(path)) return;
    char head[48] = {0};
    size_t got = 0;
#if ENABLE_SDCARD==1
    if (sd) {
        File f = SD_MMC.open(path.c_str(), FILE_READ);
        if (f) { got = f.read((uint8_t*)head, sizeof(head) - 1); f.close(); }
    } else
#endif
    {
        File f = LittleFS.open(fsPath.c_str(), "r");
        if (f) { got = f.read((uint8_t*)head, sizeof(head) - 1); f.close(); }
    }
    if (!got) return;
    head[got] = '\0';
    const bool fileIsTable = tdkCsvFileIsTable(head);
    if (fileIsTable == !s_csvSensorFmt) return;    // already the same shape
    const String tag = fileIsTable ? "_table" : "_sensor";
    String target = path;
    target.replace(".csv", tag + ".csv");
    for (int n = 2; n <= 9; ++n) {
        if (!fileExists(target)) break;
        target = path;
        target.replace(".csv", tag + "_" + String(n) + ".csv");
    }
#if ENABLE_SDCARD==1
    const bool ok = sd ? SD_MMC.rename(path.c_str(), target.c_str())
                       : LittleFS.rename(fsPath.c_str(), storageOnLittleFs(target).c_str());
#else
    const bool ok = LittleFS.rename(fsPath.c_str(), storageOnLittleFs(target).c_str());
#endif
    tdkLogSys(ok ? "CSV format changed: previous file kept with a format suffix"
                 : "CSV format changed: could not rotate the previous file");
#endif
}

bool appendBlockSd(const String& path, const String& rows) {
#if ENABLE_SDCARD==1
    if (!sdMutexLock(pdMS_TO_TICKS(1500))) return false;
    const int slash = path.lastIndexOf('/');
    if (slash > 0) {
        const String dir = path.substring(0, slash);
        if (!SD_MMC.exists(dir.c_str())) SD_MMC.mkdir(dir.c_str());
    }
    const bool isNew = !SD_MMC.exists(path.c_str());
    File f = SD_MMC.open(path.c_str(), isNew ? FILE_WRITE : FILE_APPEND);
    if (!f) { sdMutexUnlock(); return false; }
    csvHeader(f);
    f.print(rows);
    if (!rows.endsWith("\n")) f.println();
    f.close();
    sdMutexUnlock();
    return true;
#else
    (void)path; (void)rows;
    return false;   // no SD slot on this build: LittleFS mirror owns persistence
#endif
}

bool appendRowsFlash(const String& path, const String& rows) {
#if ENABLE_FILESYSTEM==1
    if (!littlefsBegin() || !littlefsMounted()) return false;
    if (littlefsFreeBytes() < (1024ULL * 1024ULL)) return false;   // /config reserve
    if (!lfsMutexLock(pdMS_TO_TICKS(2000))) return false;
    // The no-SD pack has no /data tree yet: create /data and /data/<system>
    // before opening the daily file, otherwise FILE_APPEND fails silently and
    // every TDK/CSV write is lost (the SD writer already does this).
    const String fsPath = storageOnLittleFs(path);
    if (!LittleFS.exists(STORAGE_DATA_ROOT)) LittleFS.mkdir(STORAGE_DATA_ROOT);
    int slash = fsPath.lastIndexOf('/');
    if (slash > 0) {
        String dir = fsPath.substring(0, slash);
        int second = dir.indexOf('/', 1);
        if (second > 0) {
            String lvl1 = dir.substring(0, second);
            if (!LittleFS.exists(lvl1.c_str())) LittleFS.mkdir(lvl1.c_str());
        }
        if (!LittleFS.exists(dir.c_str())) LittleFS.mkdir(dir.c_str());
    }
    File f = LittleFS.open(fsPath.c_str(), FILE_APPEND);
    if (!f) { lfsMutexUnlock(); return false; }
    csvHeader(f);
    f.print(rows);
    if (!rows.endsWith("\n")) f.println();
    f.close();
    lfsMutexUnlock();
    return true;
#else
    (void)path; (void)rows;
    return false;
#endif
}

bool tdkCsvFlushPending();   // defined below (used on overflow)

// Every poll feeds this: the session counters always run (they are what the
// page shows), and the CSV row is emitted once per `s_csvEvery` polls.
void csvAppendSample() {
    if (!s_values.valid) return;
    const uint32_t nowMs = millis();

    // Session counters: the elapsed time is attributed to this sample's state.
    // The gap is capped so a silent line (listen mode, PLC idle, long poll) does
    // not credit an hour of "in CC" to a single sample.
    uint32_t dt = (s_sessionLastMs && nowMs > s_sessionLastMs) ? (nowMs - s_sessionLastMs) : 0;
    const uint32_t dtCap = (s_pollMs > 120000UL) ? (s_pollMs * 3UL) : 600000UL;
    if (dt > dtCap) dt = dtCap;
    const bool atLimit = (s_values.iSet > 0.0f && s_values.iMeas >= 0.98f * s_values.iSet);
    s_session.add(s_values.vMeas, s_values.iMeas, s_values.mode, s_values.outOn, atLimit, dt);
    s_sessionLastMs = nowMs;

    // Day/total counters follow the session integral; this is cheap RAM work.
    const double deltaWh = s_session.wh - s_energyLastWh;
    if (deltaWh > 0.0) {
        s_energyLastWh = s_session.wh;
        tdkEnergyAdd(deltaWh);
    }
    {
        const int today = tdkDayKey();
        if (s_dayKey == 0) s_dayKey = today;
        else if (today != s_dayKey) {
            tdkEnergyAppendDayTotal();   // one total line per day, at rollover
            s_dayWh = 0.0;
            s_dayKey = today;
            s_energyDirty = true;
            tdkLambdaPersistEnergyNow(); // 1 config write/day
        }
    }

    if (!s_csvEnabled) { s_agg.clear(nowMs); return; }
    if (s_csvEvery < 1) s_csvEvery = 1;
    s_agg.add(s_values.vMeas, s_values.iMeas, nowMs);
    if (s_agg.n < s_csvEvery) return;          // window still open

    time_t now = time(nullptr);
    struct tm ti = {};
    localtime_r(&now, &ti);
    char ts[24];
    snprintf(ts, sizeof(ts), "%04d-%02d-%02d %02d:%02d:%02d",
             ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday, ti.tm_hour, ti.tm_min, ti.tm_sec);
    s_agg.close(nowMs);                        // integrate the tail of the window
    char row[320];
    const size_t made = tdkFormatCsvRow(row, sizeof(row), ts, s_csvSensorFmt,
                                        s_values.vMeas, s_values.vSet, s_values.iMeas, s_values.iSet,
                                        s_values.ovp, s_values.uvl, s_values.mode, s_values.outOn,
                                        &s_agg);
    s_agg.clear(nowMs);
    if (made == 0) {
        return;
    }

    // Both backends write in batches at the configured window (30 min default):
    // less flash wear and one predictable cadence (ARCHITECTURE §6.1 rule 2).
    if (!s_csvBufReserved) {
        s_csvBufReserved = s_csvPending.reserve(TDK_CSV_BUF_BYTES);
        if (!s_csvBufReserved) tdkLogSys("CSV buffer: 128 KB reserve failed (will grow on demand)");
    }
    s_csvPending += row;
    s_csvPending += "\n";
    // A fast poll can outgrow one window: write at the 96 KB watermark (capacity
    // is 128 KB, so there is always headroom for the row in flight) instead of
    // dropping rows — the window is a wear/cadence rule, not a hard limit.
    if (s_csvPending.length() >= TDK_CSV_FLUSH_BYTES) (void)tdkCsvFlushPending();
}

// Adopt the layout/scale found in a real multi-field reply when the profile
// allows it. Used by the bulk query and by any unrequested multi-field line
// (listener mode), so both read the same way.
void applyAutoMap(const float* f, uint8_t n) {
    if (!f || n < 4 || !s_autoMap) return;
    uint8_t sug[6];
    float sv = 1.0f, si = 1.0f;
    char why[64] = {0};
    if (!tdkSuggestMap(f, n, s_rateV, s_rateI, sug, &sv, &si, why, sizeof(why))) return;
    bool differs = (fabsf(sv - s_scaleV) > 1e-6f) || (fabsf(si - s_scaleI) > 1e-6f);
    for (uint8_t k = 0; k < 6; ++k) if (sug[k] != s_map[k]) differs = true;
    if (!differs) return;
    // Keep the layout in use when it already explains the reply: at CV the two
    // voltage orders are separated by ripple alone, and flipping them on every
    // poll only makes vMeas/vSet jitter and the monitor noisy.
    if (tdkMapPlausible(f, n, s_map, s_scaleV, s_scaleI, s_rateV, s_rateI)) return;
    for (uint8_t k = 0; k < 6; ++k) s_map[k] = sug[k];
    s_scaleV = sv;
    s_scaleI = si;
    snprintf(s_autoNote, sizeof(s_autoNote), "%s", why);
    tdkLogSys((String(F("perfil ajustado automaticamente: ")) + String(why)).c_str());
}

// Did the step that was just sent get its own reply? Identity steps compare the
// string (a cached value from an earlier read is still a valid answer for the
// link); DVC? needs four fields; MODE? needs a mode other than the default.
bool selfTestStepAnswered(uint8_t step) {
    if (s_lastRxMs == s_selfTestRxMark) return false;   // nothing arrived
    switch (step) {
        case 0: return s_idn[0] != '\0';
        case 1: return s_rev[0] != '\0';
        case 2: return s_sn[0] != '\0';
        case 3: { float f[16]; return tdkParseFloats(s_lastLine, f, 16) >= 4; }
        case 4: return strcmp(s_values.mode, "--") != 0;
        default: return false;
    }
}

void selfTestFinish() {
    uint8_t answered = 0;
    for (uint8_t i = 0; i < kSelfTestCount; ++i) if (s_selfTestAnswered[i]) answered++;
    const char* verdict = tdkSelfTestVerdict(answered, kSelfTestCount, s_selfTestAnswered[3]);
    snprintf(s_selfTestVerdict, sizeof(s_selfTestVerdict), "%s", verdict);
    char detail[sizeof(s_selfTestDetail)] = {0};
    for (uint8_t i = 0; i < kSelfTestCount; ++i) {
        if (i) strncat(detail, " | ", sizeof(detail) - strlen(detail) - 1);
        strncat(detail, kSelfTestCmds[i], sizeof(detail) - strlen(detail) - 1);
        strncat(detail, s_selfTestAnswered[i] ? " ok" : " no reply",
                sizeof(detail) - strlen(detail) - 1);
    }
    snprintf(s_selfTestDetail, sizeof(s_selfTestDetail), "%s", detail);
    s_selfTestActive = false;
    char msg[128];
    snprintf(msg, sizeof(msg), "line test: %s (%u/%u) %s",
             verdict, (unsigned)answered, (unsigned)kSelfTestCount, detail);
    tdkLogSys(msg);
}

// Called with the slot free: records the previous step and sends the next one
// (or finishes when there is no next).
void selfTestAdvance(bool previousAnswered) {
    if (s_selfTestStep > 0) {
        const uint8_t prev = (uint8_t)(s_selfTestStep - 1);
        s_selfTestAnswered[prev] = previousAnswered && selfTestStepAnswered(prev);
    }
    if (s_selfTestStep >= kSelfTestCount) { selfTestFinish(); return; }
    const uint8_t step = s_selfTestStep;
    s_selfTestRxMark = s_lastRxMs;
    s_selfTestSentMs = millis();
    s_selfTestStep++;
    if (!tdkLambdaSend(String(kSelfTestCmds[step]))) {
        s_selfTestAnswered[step] = false;   // could not queue: next tick moves on
    }
}

// ── RX parsing ─────────────────────────────────────────────────────────────
void handleLine(char* line) {
    while (*line == ' ' || *line == '\t') ++line;
    if (!*line) return;
    strncpy(s_lastLine, line, sizeof(s_lastLine) - 1);
    s_lastLine[sizeof(s_lastLine) - 1] = '\0';
    pushLog("RX", line);

    // Error replies (C01..C05, E01..E07) are surfaced as a badge on the page.
    if ((line[0] == 'C' || line[0] == 'E') && isdigit((unsigned char)line[1]) && isdigit((unsigned char)line[2])) {
        strncpy(s_lastError, line, sizeof(s_lastError) - 1);
        s_lastError[sizeof(s_lastError) - 1] = '\0';
        s_lastErrorMs = millis();
    }

    switch (s_pending) {
        case P_DVC: {
            float f[16];
            const uint8_t n = tdkParseFloats(line, f, 16);
            applyAutoMap(f, n);
            if (n > 0) {
                tdkApplyMap(f, n, s_map, s_scaleV, s_scaleI, s_offV, s_offI,
                            &s_values.vMeas, &s_values.vSet, &s_values.iMeas,
                            &s_values.iSet, &s_values.ovp, &s_values.uvl);
                s_values.valid = true;
                s_values.lastUpdateMs = millis();
                pushSample();
                csvAppendSample();
            }
            break;
        }
        case P_MV: {
            float v = 0;
            if (tdkParseFloat(line, &v)) {
                s_values.vMeas = v * s_scaleV + s_offV;
                s_values.valid = true;
                s_values.lastUpdateMs = millis();
                pushSample();
                csvAppendSample();
            }
            break;
        }
        case P_MC: {
            float i = 0;
            if (tdkParseFloat(line, &i)) {
                s_values.iMeas = i * s_scaleI + s_offI;
                s_values.valid = true;
                s_values.lastUpdateMs = millis();
                pushSample();
            }
            break;
        }
        case P_MODE:
            strncpy(s_values.mode, line, sizeof(s_values.mode) - 1);
            s_values.mode[sizeof(s_values.mode) - 1] = '\0';
            // CV/CC = output on, OFF = disabled (the cycle does not ask OUT?).
            s_values.outOn = tdkOutFromMode(s_values.mode, s_values.outOn);
            break;
        case P_OUT:
            s_values.outOn = (toupper((unsigned char)line[0]) == 'O' &&
                              toupper((unsigned char)line[1]) == 'N');
            break;
        case P_STAT: {
            uint8_t mask = 0;
            if (tdkParseHexByte(line, &mask)) s_lastStatMask = mask;
            break;
        }
        case P_FLT: {
            uint8_t mask = 0;
            if (!tdkParseHexByte(line, &mask)) break;
            const uint8_t fresh = (uint8_t)(mask & ~s_lastFltMask);
            s_lastFltMask = mask;
            if (fresh) tdkCsvAppendFault(fresh, mask);
            break;
        }
        default: {
            // Identity replies (Identify button / manual queries).
            if (!strcmp(s_pendingCmd, "IDN?")) {
                strncpy(s_idn, line, sizeof(s_idn) - 1); s_idn[sizeof(s_idn) - 1] = '\0';
            } else if (!strcmp(s_pendingCmd, "REV?")) {
                strncpy(s_rev, line, sizeof(s_rev) - 1); s_rev[sizeof(s_rev) - 1] = '\0';
            } else if (!strcmp(s_pendingCmd, "SN?")) {
                strncpy(s_sn, line, sizeof(s_sn) - 1); s_sn[sizeof(s_sn) - 1] = '\0';
            }
            // Listener mode: a multi-field line arrives without us asking it.
            float f[16];
            const uint8_t n = tdkParseFloats(line, f, 16);
            if (s_listen && n == 1 && tdkIsSingleNumber(line)) {
                // A lone number is a reply to MV? or MC? on the master's TX line,
                // which we cannot see: guessing V or I would invent data.
                if (s_unattributed < 0xFFFF) s_unattributed++;
                if (s_unattributedLogMs == 0 || (millis() - s_unattributedLogMs) > 60000UL) {
                    s_unattributedLogMs = millis();
                    tdkLogSys("listen: single value ignored (cannot tell V from I) - use DVC? on the master");
                }
            }
            if (n >= 4) {
                applyAutoMap(f, n);
                tdkApplyMap(f, n, s_map, s_scaleV, s_scaleI, s_offV, s_offI,
                            &s_values.vMeas, &s_values.vSet, &s_values.iMeas,
                            &s_values.iSet, &s_values.ovp, &s_values.uvl);
                s_values.valid = true;
                s_values.lastUpdateMs = millis();
                csvAppendSample();
            }
            break;
        }
    }
    s_pending = P_NONE;
}

bool tdkCsvFlushPending() {
    const String path = csvPathNow();
    // The rotation does not need a pending row: a manual flush right after a
    // format switch must already move the old file away.
    rotateCsvIfFormatChanged(path);
    if (s_csvPending.isEmpty()) return true;
    // One rule for every day file: only after NTP or the battery RTC has set
    // the system clock (no 1970 files, no dependence on WiFi itself).
    if (!sd_layout::clockReady(time(nullptr))) return false;
    if (sdcardShouldUseSD()) {
        if (appendBlockSd(path, s_csvPending)) {
            for (size_t i = 0; i < s_csvPending.length(); ++i) if (s_csvPending[i] == '\n') s_csvRows++;
            s_csvPending = "";
            return true;
        }
        return false;
    }
    if (appendRowsFlash(path, s_csvPending)) {
        for (size_t i = 0; i < s_csvPending.length(); ++i) if (s_csvPending[i] == '\n') s_csvRows++;
        s_csvPending = "";
        return true;
    }
    return false;
}


// ── program sequencer ──────────────────────────────────────────────────────
// JSON is the only persisted form: the page posts it, the module validates it
// against the unit rating, stores it in tdklambda.json and runs the in-RAM copy.

bool progParse(const String& js, TdkProgram& out, char* err, size_t errLen) {
    memset(&out, 0, sizeof(out));
    if (js.isEmpty()) { tdkProgSetErr(err, errLen, "no program saved"); return false; }
    SpiRamJsonDocument doc(4096);
    if (deserializeJson(doc, js) != DeserializationError::Ok) {
        tdkProgSetErr(err, errLen, "program JSON is not valid");
        return false;
    }
    JsonObject o = doc.as<JsonObject>();
    if (o.isNull()) { tdkProgSetErr(err, errLen, "program JSON must be an object"); return false; }
    const char* nm = o["name"] | "Program";
    snprintf(out.name, sizeof(out.name), "%s", nm);
    out.repeat = (uint8_t)(o["repeat"] | 1);
    out.out_off_end = (o["out_off_end"] | true) ? 1 : 0;
    out.tick_ms = (uint16_t)(o["tick_ms"] | 2000);
    JsonObject lim = o["limits"].as<JsonObject>();
    if (!lim.isNull()) {
        out.lim.vmax  = lim["vmax"]  | 0.0f;
        out.lim.imax  = lim["imax"]  | 0.0f;
        out.lim.pmax  = lim["pmax"]  | 0.0f;
        out.lim.whmax = lim["whmax"] | 0.0f;
    }
    JsonArray arr = o["steps"].as<JsonArray>();
    uint8_t n = 0;
    for (JsonVariant sv : arr) {
        if (n >= TDK_PROG_MAX_STEPS) break;
        JsonObject so = sv.as<JsonObject>();
        TdkProgStep& st = out.steps[n];
        st.v = so["v"] | 0.0f;
        st.i = so["i"] | 0.0f;
        st.ramp_s = (uint32_t)(so["ramp"] | 0);
        st.hold_s = (uint32_t)(so["hold"] | 0);
        st.until = (uint8_t)(so["until"] | 0);
        st.until_val = so["until_val"] | 0.0f;
        st.until_stable_s = (uint16_t)(so["stable"] | 0);
        n++;
    }
    out.n = n;
    return true;
}

String progJson(const TdkProgram& p) {
    SpiRamJsonDocument doc(4096);
    doc["name"] = p.name;
    doc["tick_ms"] = p.tick_ms;
    doc["repeat"] = p.repeat;
    doc["out_off_end"] = (p.out_off_end != 0);
    JsonObject lim = doc["limits"].to<JsonObject>();
    lim["vmax"] = p.lim.vmax;
    lim["imax"] = p.lim.imax;
    lim["pmax"] = p.lim.pmax;
    lim["whmax"] = p.lim.whmax;
    JsonArray arr = doc["steps"].to<JsonArray>();
    for (uint8_t k = 0; k < p.n && k < TDK_PROG_MAX_STEPS; ++k) {
        const TdkProgStep& st = p.steps[k];
        JsonObject so = arr.createNestedObject();
        so["v"] = st.v;
        so["i"] = st.i;
        so["ramp"] = st.ramp_s;
        so["hold"] = st.hold_s;
        so["until"] = st.until;
        so["until_val"] = st.until_val;
        so["stable"] = st.until_stable_s;
    }
    String out;
    serializeJson(doc, out);
    return out;
}

void progLog(const char* text) {
    if (text && text[0]) tdkLogSys(text);
}

// Queue one program line; the caller updates its own gap timestamp.
bool progSend(const char* cmd, uint32_t now) {
    if (!tdkLambdaSend(String(cmd))) return false;
    s_progRun.lastCmdMs = now;
    return true;
}

void progFinish(uint32_t now, const char* why, bool aborted) {
    if (!s_progRun.active) return;
    s_progRun.outcome = aborted ? PROG_ABORT : PROG_DONE;
    snprintf(s_progRun.reason, sizeof(s_progRun.reason), "%s", why && why[0] ? why : (aborted ? "aborted" : "completed"));
    s_progRun.phase = PH_FINISH;
    s_progRun.finishAtMs = now;
    s_progRun.runEndMs = now;
    char line[96];
    if (aborted) {
        snprintf(line, sizeof(line), "program aborted: %s", s_progRun.reason);
        progLog(line);
    }
    // The output is opened by the run, so closing it is the default on both
    // completion and abort. A unit with writes revoked mid-run cannot be told.
    if (s_prog.out_off_end && tdkLambdaAllowWrite() && !s_listen && s_enabled) {
        progSend("OUT 0", now);
    }
}

// Advance to the next step / repeat / the end. Called once per completed step.
void progNextStep(uint32_t now) {
    if (s_progRun.step + 1 < s_prog.n) {
        s_progRun.fromV = s_progRun.targetV;
        s_progRun.fromI = s_progRun.targetI;
        s_progRun.step++;
        s_progRun.stepStartMs = now;
        s_progRun.untilSinceMs = 0;
        s_progRun.readSub = 0;
        s_progRun.lastTickMs = now - s_prog.tick_ms;   // read and write the new target now
        char line[48];
        snprintf(line, sizeof(line), "program: step %u/%u",
                 (unsigned)(s_progRun.step + 1), (unsigned)s_prog.n);
        progLog(line);
        return;
    }
    if (s_progRun.repeatIdx + 1 < s_prog.repeat) {
        s_progRun.repeatIdx++;
        s_progRun.fromV = s_progRun.targetV;
        s_progRun.fromI = s_progRun.targetI;
        s_progRun.step = 0;
        s_progRun.stepStartMs = now;
        s_progRun.untilSinceMs = 0;
        s_progRun.readSub = 0;
        s_progRun.lastTickMs = now - s_prog.tick_ms;
        char line[48];
        snprintf(line, sizeof(line), "program: repeat %u/%u",
                 (unsigned)(s_progRun.repeatIdx + 1), (unsigned)s_prog.repeat);
        progLog(line);
        return;
    }
    progFinish(now, "completed", false);
}

void progTick(uint32_t now) {
    if (!s_progRun.active) return;
    if (s_progRun.phase == PH_FINISH) {
        if ((now - s_progRun.finishAtMs) >= 600UL) {
            s_progRun.active = false;
            s_progRun.phase = PH_OUT;
            char line[112];
            snprintf(line, sizeof(line), "program %s: %.3f Wh, %u s",
                     s_progRun.outcome == PROG_ABORT ? "aborted" : "done",
                     s_progRun.energyWh,
                     (unsigned)((s_progRun.runEndMs - s_progRun.runStartMs) / 1000UL));
            progLog(line);
        }
        return;
    }

    // Safety: the toggles are enforced again here, not only at start.
    if (!tdkLambdaAllowWrite() || s_listen || !s_enabled) {
        progFinish(now, "writes disabled", true);
        return;
    }

    // Energy + hard limits on every new measured sample.
    if (s_values.valid && s_values.lastUpdateMs != 0 &&
        s_values.lastUpdateMs != s_progRun.lastEnergyMs) {
        if (s_progRun.lastEnergyMs == 0) {
            // First sample of the run: start the clock here, never integrate
            // from a pre-run timestamp (that would invent up to 30 s of Wh).
            s_progRun.lastEnergyMs = s_values.lastUpdateMs;
        } else {
            const uint32_t dt = s_values.lastUpdateMs - s_progRun.lastEnergyMs;
            s_progRun.energyWh = tdkProgEnergyAdd(s_progRun.energyWh, s_values.vMeas,
                                                  s_values.iMeas, dt);
            s_progRun.lastEnergyMs = s_values.lastUpdateMs;
        }
        char why[24];
        if (tdkProgLimitBreach(s_prog, s_values.vMeas, s_values.iMeas,
                               s_progRun.energyWh, why, sizeof(why))) {
            progFinish(now, why, true);
            return;
        }
    }

    // Read watchdog: two reads in a row without a parsed reply stop the run
    // (the line may have been taken over by a PLC).
    if (s_progRun.readSentMs != 0 && s_pending == P_NONE) {
        if (s_values.lastUpdateMs >= s_progRun.readSentMs) {
            s_progRun.timeouts = 0;
            s_progRun.readSentMs = 0;
        } else if ((now - s_progRun.readSentMs) > 2000UL) {
            s_progRun.readSentMs = 0;
            if (++s_progRun.timeouts >= 2) {
                progFinish(now, "no reply", true);
                return;
            }
        }
    }

    // Step timing: ramp + minimum hold (+ the condition held long enough).
    const uint32_t elapsed = now - s_progRun.stepStartMs;
    TdkProgStep& st = s_prog.steps[s_progRun.step];
    const bool cond = s_values.valid &&
        tdkProgUntilMet(st.until, st.until_val, s_values.vMeas, s_values.iMeas);
    if (st.until == TDK_UNTIL_NONE) {
        s_progRun.untilSinceMs = 0;
    } else if (cond) {
        if (s_progRun.untilSinceMs == 0) s_progRun.untilSinceMs = now;
    } else {
        s_progRun.untilSinceMs = 0;
    }
    const uint32_t held = s_progRun.untilSinceMs ? (now - s_progRun.untilSinceMs) : 0;
    if (tdkProgStepDone(st, elapsed, held)) {
        progNextStep(now);
        return;
    }

    tdkProgTargets(st, elapsed, s_progRun.fromV, s_progRun.fromI,
                   &s_progRun.targetV, &s_progRun.targetI);

    // Setpoint confirmation (dvc profiles expose programmed V/I): after a few
    // reads that disagree with what we wrote, the supply is not following.
    if (s_profileDvc && s_values.valid && s_progRun.readSentMs == 0 &&
        s_values.lastUpdateMs > s_progRun.confirmCheckedMs &&
        (now - s_values.lastUpdateMs) < 4000UL) {
        s_progRun.confirmCheckedMs = s_values.lastUpdateMs;
        const float dv = fabsf(s_progRun.sentV - s_values.vSet);
        const float di = fabsf(s_progRun.sentI - s_values.iSet);
        const float tolV = 0.5f + fabsf(s_progRun.sentV) * 0.02f;
        const float tolI = 0.02f + fabsf(s_progRun.sentI) * 0.05f;
        if (s_progRun.sentV > -1000.0f && s_progRun.sentI > -1000.0f &&
            (dv > tolV || di > tolI)) {
            if (++s_progRun.confirmMiss >= 4) {
                progFinish(now, "setpoint ignored", true);
                return;
            }
        } else {
            s_progRun.confirmMiss = 0;
        }
    }

    // One command at a time, 350 ms apart; setpoints only at the tick cadence.
    if (s_pending != P_NONE) return;
    if (s_progRun.lastCmdMs != 0 && (now - s_progRun.lastCmdMs) < 350UL) return;

    if (s_progRun.phase == PH_OUT) {
        progSend("OUT 1", now);
        s_progRun.phase = PH_V;
        s_progRun.lastTickMs = now - s_prog.tick_ms;   // first targets immediately
        return;
    }
    // Setpoints follow the ramp whenever they differ, one command at a time and
    // >=350 ms apart (the gap above is the real limiter; a separate "setpoint
    // tick" made PV and PC mutually exclusive and could leave PC never sent).
    // Reads keep their own cadence.
    const bool readDue = (now - s_progRun.lastTickMs) >= s_prog.tick_ms;
    if (s_progRun.phase == PH_V) {
        if (s_progRun.sentV < -1000.0f ||
            fabsf(s_progRun.targetV - s_progRun.sentV) >= 0.099f) {
            char c[24];
            snprintf(c, sizeof(c), "PV %.3f", s_progRun.targetV);
            if (progSend(c, now)) s_progRun.sentV = s_progRun.targetV;
        }
        s_progRun.phase = PH_I;
        return;
    }
    if (s_progRun.phase == PH_I) {
        if (s_progRun.sentI < -1000.0f ||
            fabsf(s_progRun.targetI - s_progRun.sentI) >= 0.0099f) {
            char c[24];
            snprintf(c, sizeof(c), "PC %.3f", s_progRun.targetI);
            if (progSend(c, now)) s_progRun.sentI = s_progRun.targetI;
        }
        s_progRun.phase = PH_READ;
        return;
    }
    // PH_READ: one feedback read per tick (DVC? carries V, I and both setpoints).
    if (!readDue) return;
    const char* q = s_profileDvc ? s_cmdV : (s_progRun.readSub ? s_cmdI : s_cmdV);
    if (!tdkIsQueryCmd(q)) q = "DVC?";
    s_progRun.readSub ^= 1;
    if (progSend(q, now)) s_progRun.readSentMs = now;
    s_progRun.lastTickMs = now;
    s_progRun.phase = PH_V;
}

} // namespace

// --- CSV download window (public: the /api handler uses these) -------------
// 5 most recent EXISTING day files (one per day), newest first: walk back from
// today until 5 hits, capped at 30 days. Cheap exists() checks, no directory
// listing — the page stays light; everything older lives on the SD (/files).
String csvDateSuffixAgo(int daysAgo) {
    static char buf[12];
    time_t now = time(nullptr) - (time_t)daysAgo * 86400L;
    struct tm ti = {};
    localtime_r(&now, &ti);
    snprintf(buf, sizeof(buf), "%02d-%02d-%04d", ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
    return String(buf);
}

String csvPathForSuffix(const String& suffix) {
    String sys = configManager.getSdcardName();
    if (sys.isEmpty()) sys = configManager.getSystemName();
    if (sys.isEmpty()) sys = "SD_LOG";
    return sd_layout::dayDataFile(sys, "TDK", suffix, "csv");
}

bool tdkLambdaCsvExistsForSuffix(const String& suffix) {
    if (suffix.length() != 10) return false;
    const String path = csvPathForSuffix(suffix);
#if ENABLE_SDCARD==1
    if (sdcardShouldUseSD()) return SD_MMC.exists(path.c_str());
#endif
#if ENABLE_FILESYSTEM==1
    return LittleFS.exists(storageOnLittleFs(path).c_str());
#else
    return false;
#endif
}

uint8_t tdkLambdaCsvRecentSuffixes(String out[5], uint8_t maxOut) {
    uint8_t n = 0;
    for (int i = 0; i < 30 && n < maxOut; i++) {
        String d = csvDateSuffixAgo(i);
        if (tdkLambdaCsvExistsForSuffix(d)) out[n++] = d;
    }
    return n;
}


void tdkLambdaPersistEnergyNow() {
    if (!s_energyDirty) return;
    configManager.setTdkLambdaEnergy(s_dayWh, s_dayKey, s_totalWh);
    configManager.saveSection("tdklambda");
    s_energyDirty = false;
}

void tdkLambdaSetEndurance(int targetH, long startTs, const char* label) {
    if (targetH < 0) targetH = 0;
    if (targetH > 87600) targetH = 87600;
    s_endTargetH = (uint16_t)targetH;
    s_endStartTs = startTs;
    configManager.setTdkLambdaEndurance(s_endTargetH, s_endStartTs, label);
    configManager.saveSection("tdklambda");
}

// ── public API ─────────────────────────────────────────────────────────────
// PSRAM-first allocation for the day logs/rings (internal fallback).
static void* tdkAllocPsram(size_t bytes) {
#if defined(CONFIG_SPIRAM) || defined(BOARD_HAS_PSRAM)
    void* p = heap_caps_calloc(1, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (p) return p;
#endif
    return heap_caps_calloc(1, bytes, MALLOC_CAP_8BIT);
}

void tdkLambdaBegin() {
    if (!s_log) s_log = (LogSlot*)tdkAllocPsram(sizeof(LogSlot) * TDK_LOG_MAX);
    if (!s_ring) s_ring = (TdkSample*)tdkAllocPsram(sizeof(TdkSample) * TDK_RING_MAX);
    s_lineLen = 0;
    s_line[0] = '\0';
    s_pending = P_NONE;
    // Persisted settings (safe defaults when the section is absent).
    s_polling = configManager.getTdkLambdaPoll();
    const int sec = configManager.getTdkLambdaPollSec();
    s_pollMs = (uint32_t)sec * 1000UL;
    s_csvEnabled = configManager.getTdkLambdaCsv();
    s_autoMap = configManager.getTdkLambdaAutoMap();
    s_listen = configManager.getTdkLambdaListen();
    s_addr = (uint8_t)configManager.getTdkLambdaAddr();
    s_inject = configManager.getTdkLambdaInject();
    s_limitsEnabled = configManager.getTdkLambdaLimitsEnabled();
    s_limitVMin = configManager.getTdkLambdaLimitVMin();
    s_limitVMax = configManager.getTdkLambdaLimitVMax();
    s_limitIMax = configManager.getTdkLambdaLimitIMax();
    s_rateV = configManager.getTdkLambdaRateV();
    s_rateI = configManager.getTdkLambdaRateI();
    s_enabled = configManager.getTdkLambdaEnabled();
    s_csvSensorFmt = configManager.getTdkLambdaCsvFormat();
    // Validate the day file's shape on the first flush: the format may have been
    // changed while the module was off or by a config save just before a reboot.
    s_csvFmtDirty = true;
    s_csvEvery = (uint16_t)configManager.getTdkLambdaCsvEvery();
    s_agg.clear(millis());
    s_session.clear();
    s_sessionLastMs = millis();
    s_kwhPrice = configManager.getTdkLambdaKwhPrice();
    s_dayWh = configManager.getTdkLambdaEnergyDayWh();
    s_totalWh = configManager.getTdkLambdaEnergyTotalWh();
    s_dayKey = configManager.getTdkLambdaEnergyDayKey();
    s_energyLastWh = 0.0;
    {
        const int today = tdkDayKey();
        if (s_dayKey == 0) s_dayKey = today;
        else if (s_dayKey != today) {
            tdkEnergyAppendDayTotal();   // close the previous day in the CSV series
            s_dayWh = 0.0;
            s_dayKey = today;
            s_energyDirty = true;
        }
    }
    s_endTargetH = (uint16_t)configManager.getTdkLambdaEnduranceTargetH();
    s_endStartTs = configManager.getTdkLambdaEnduranceStartTs();
    // Protection probe: first pass one hour after boot; a latched fault found
    // then is still reported (with the boot marker as the outage record).
    s_faultStep = 0;
    s_lastFaultMs = millis();
    s_lastFltMask = 0;
    s_lastStatMask = 0;
    // Boot marker: one line per boot, so gap analysis over a long run (250..2000 h)
    // knows exactly when the recorder itself restarted. Lands in today's file.
    {
        time_t nowB = time(nullptr);
        struct tm tb = {};
        if (nowB > 1000000000L) localtime_r(&nowB, &tb);
        char bootLine[128];
        snprintf(bootLine, sizeof(bootLine),
                 "# BOOT %04d-%02d-%02d %02d:%02d:%02d uptime_s=%lu target_h=%u\n",
                 tb.tm_year + 1900, tb.tm_mon + 1, tb.tm_mday,
                 tb.tm_hour, tb.tm_min, tb.tm_sec,
                 (unsigned long)(millis() / 1000UL), (unsigned)s_endTargetH);
        s_csvPending += bootLine;
        s_energyDirty = true;
    }
    tdkLambdaApplyProfile(configManager.getTdkLambdaMode().c_str(),
                          configManager.getTdkLambdaCmdV().c_str(),
                          configManager.getTdkLambdaCmdI().c_str(),
                          configManager.getTdkLambdaCmdState().c_str(),
                          configManager.getTdkLambdaMap().c_str(),
                          configManager.getTdkLambdaScaleV(),
                          configManager.getTdkLambdaScaleI(),
                          configManager.getTdkLambdaOffV(),
                          configManager.getTdkLambdaOffI());
    // Saved program. It is validated again on every start, so an old blob
    // cannot run after a rating change; an invalid one is simply not loaded.
    {
        const String pj = configManager.getTdkLambdaProgramJson();
        if (!pj.isEmpty()) {
            char perr[48];
            TdkProgram p;
            if (progParse(pj, p, perr, sizeof(perr)) &&
                tdkProgValidate(p, s_rateV, s_rateI, perr, sizeof(perr))) {
                s_prog = p;
            } else {
                tdkLogSys("saved program ignored (invalid)");
            }
        }
    }
    s_lastPollMs = millis();
    s_csvLastFlushMs = millis();
    pushLog("SYS", "TDK-Lambda module ready (SCPI console, read-only by default)");
}

void tdkLambdaOnRxByte(char c) {
    if (!s_enabled) return;   // module off: the rest of the RS232 pipeline is untouched
    // Non-destructive copy: loop_impl.h keeps feeding the normal RS232 pipeline.
    if (c == '\n') return;
    if (c == '\r') {
        s_line[s_lineLen] = '\0';
        if (s_lineLen > 0) handleLine(s_line);
        s_lineLen = 0;
        s_line[0] = '\0';
        s_lastRxMs = millis();
        return;
    }
    if (s_lineLen < TDK_LINE_MAX) s_line[s_lineLen++] = c;
}

bool tdkLambdaSend(const String& command) {
    String cmd = command;
    cmd.trim();
    if (cmd.isEmpty()) return false;
    if (!s_enabled) return false; // module off: nothing leaves the port
    if (s_listen) return false;   // passive listener: never transmit
#if ENABLE_RS232!=1
    // The module has no UART of its own: it talks through the pack's RS232 port.
    // A pack that enables TDK_LAMBDA without RS232 compiles, but cannot send.
    tdkLogSys("pack has no RS232 port - command not sent");
    return false;
#endif
    char upper[32];
    tdkUpperTrim(cmd.c_str(), upper, sizeof(upper));
    strncpy(s_pendingCmd, upper, sizeof(s_pendingCmd) - 1);
    s_pendingCmd[sizeof(s_pendingCmd) - 1] = '\0';
    // Only a QUERY occupies the pending slot. A write answers "OK" (or C0x/E0x)
    // and that reply needs no parsing; treating the write as pending wedged the
    // whole module for the reply timeout when a reply was lost (the program
    // sequencer then stalled on OUT 1/PV for up to 15 s). DVC? must still be
    // recognised as the bulk query even though it occupies the "voltage" slot
    // in dvc mode.
    if (tdkIsQueryCmd(upper)) {
        s_pending = (PendingQuery)tdkPendingForSend(upper, s_cmdV, s_cmdI, s_cmdState);
        s_pendingSinceMs = millis();
    }
    strncpy(s_lastCmd, upper, sizeof(s_lastCmd) - 1);
    s_lastCmd[sizeof(s_lastCmd) - 1] = '\0';
    pushLog("TX", cmd.c_str());
    return enqueueRS232Command(cmd, String(), String("TDK"), String("rs232"));
}

void tdkLambdaUpdate() {
    if (!s_enabled) return;   // off: no poll, no CSV window, no line test
    const uint32_t now = millis();

    // First-contact line test: one query at a time, 4 s per step at most.
    if (s_selfTestActive) {
        if (s_pending != P_NONE) {
            if ((now - s_selfTestSentMs) > 4000UL) {
                s_pending = P_NONE;             // free the slot for the next step
                selfTestAdvance(false);
            }
        } else if ((now - s_selfTestSentMs) >= 300UL) {
            selfTestAdvance(true);
        }
    }

    // A request without a reply must not wedge the poller: on a silent line the
    // cycle would stop at the first command and never send another one (measured
    // on the bench: a single TX per boot). Drop it and retry next interval.
    // The clock starts when the request is queued, not at the last poll: with
    // polling paused the old stamp is already past the timeout, so every manual
    // query was expired before its reply could arrive.
    if (!s_listen && s_pending != P_NONE &&
        tdkReplyExpired(now, s_pendingSinceMs, tdkReplyTimeoutMs(s_pollMs))) {
        const bool faultProbe = (s_pending == P_STAT || s_pending == P_FLT);
        s_pending = P_NONE;
        if (!faultProbe) {
            s_pollStep = 0;
            s_lastPollMs = now;
            s_dayPollFails++;
            tdkLogSys("no reply (timeout) - retrying next interval");
        }
    }

    // Program sequencer: while a run is active it owns the line and reads at
    // its own cadence; the telemetry poll waits (CSV rows still come from the
    // program's reads).
    if (s_progRun.active) {
        progTick(now);
    }

    // Poll cycle: DVC? -> MODE? -> OUT? then wait the configured interval.
    if (!s_progRun.active && !s_listen && !s_selfTestActive && s_polling &&
        s_pending == P_NONE && (now - s_lastPollMs) >= s_pollMs) {
        // Profile-driven cycle:
        //   dvc   -> <query>            then <state>
        //   split -> <V query>, <I query> then <state>
        // Multi-drop: address the unit first (its "OK" is ignored).
        if (s_addr > 0 && s_pollStep == 0) {
            char adr[12];
            snprintf(adr, sizeof(adr), "ADR %u", (unsigned)s_addr);
            tdkLambdaSend(String(adr));
            s_pollStep = 9;   // sentinel: next tick starts the real cycle
            return;
        }
        if (s_pollStep == 9) s_pollStep = 0;
        switch (s_pollStep) {
            case 0: tdkLambdaSend(String(s_cmdV));     s_pollStep = 1; break;
            case 1:
                if (!s_profileDvc) { tdkLambdaSend(String(s_cmdI)); s_pollStep = 2; break; }
                tdkLambdaSend(String(s_cmdState)); s_pollStep = 0; s_lastPollMs = now; break;
            default: tdkLambdaSend(String(s_cmdState)); s_pollStep = 0; s_lastPollMs = now; break;
        }
        return;
    }

    // Slow protection poll: STAT? then FLT?, once per hour, outside the
    // measurement cycle (the fault register is latched; hourly dates an event
    // without polluting the telemetry cadence).
    if (!s_progRun.active && !s_listen && !s_selfTestActive && s_polling &&
        s_pending == P_NONE) {
        if (s_faultStep == 0 &&
            (s_lastFaultMs == 0 || (now - s_lastFaultMs) >= TDK_FAULT_POLL_MS)) {
            s_lastFaultMs = now;
            if (tdkLambdaSend(String(F("STAT?")))) s_faultStep = 1;
        } else if (s_faultStep == 1) {
            if (tdkLambdaSend(String(F("FLT?")))) s_faultStep = 2;
            else s_faultStep = 0;
        } else if (s_faultStep == 2) {
            s_faultStep = 0;
        }
    }

    // Buffered CSV flush at the configured window (SD or LittleFS: same rule).
    if (s_csvPending.length() > 0 && (now - s_csvLastFlushMs) >= csvWindowMs()) {
        (void)tdkCsvFlushPending();
        s_csvLastFlushMs = now;
    }
}

void tdkLambdaClearLog() {
    s_logStart = 0;
    s_logCount = 0;
}

TdkStatus tdkLambdaGetStatus() {
    TdkStatus st = {};
    st.enabled = s_enabled;
    st.polling = s_polling && s_enabled;
    st.csvEnabled = s_csvEnabled && s_enabled;
    st.csvSensorFormat = s_csvSensorFmt;
    st.pollIntervalMs = s_pollMs;
    st.lastRxAgeMs = (s_lastRxMs == 0) ? 0 : (millis() - s_lastRxMs);
    st.csvRows = s_csvRows;
    st.logCount = s_logCount;
    strncpy(st.lastCommand, s_lastCmd, sizeof(st.lastCommand) - 1);
    st.autoMap = s_autoMap;
    st.listen = s_listen;
    snprintf(st.mapUsed, sizeof(st.mapUsed), "%u,%u,%u,%u,%u,%u",
             s_map[0], s_map[1], s_map[2], s_map[3], s_map[4], s_map[5]);
    strncpy(st.idn, s_idn, sizeof(st.idn) - 1);
    strncpy(st.rev, s_rev, sizeof(st.rev) - 1);
    strncpy(st.sn, s_sn, sizeof(st.sn) - 1);
    strncpy(st.lastError, s_lastError, sizeof(st.lastError) - 1);
    st.lastErrorAgeMs = (s_lastErrorMs == 0) ? 0 : (millis() - s_lastErrorMs);
    st.address = s_addr;
    st.inject = s_inject;
    st.alertActive = s_alertActive;
    strncpy(st.alertText, s_alertText, sizeof(st.alertText) - 1);
    st.scaleVUsed = s_scaleV;
    st.scaleIUsed = s_scaleI;
    strncpy(st.autoNote, s_autoNote, sizeof(st.autoNote) - 1);
    strncpy(st.profileMode, s_profileDvc ? "dvc" : "split", sizeof(st.profileMode) - 1);
    st.profileMode[sizeof(st.profileMode) - 1] = '\0';
    strncpy(st.lastLine, s_lastLine, sizeof(st.lastLine) - 1);
    String p = csvPathNow();
    strncpy(st.csvPath, p.c_str(), sizeof(st.csvPath) - 1);
    st.csvOnSd = sdcardShouldUseSD();
    st.csvEvery = s_csvEvery;
    st.csvRowMs = s_pollMs * (uint32_t)(s_csvEvery ? s_csvEvery : 1);
    st.aggCount = s_agg.n;
    st.sessionWh = s_session.wh;
    st.kwhPrice = s_kwhPrice;
    st.sessionCostEur = (s_session.wh / 1000.0) * (double)s_kwhPrice;
    st.dayWh = s_dayWh;
    st.dayCostEur = (s_dayWh / 1000.0) * (double)s_kwhPrice;
    st.totalWh = s_totalWh;
    st.totalCostEur = (s_totalWh / 1000.0) * (double)s_kwhPrice;
    // Endurance progress from the wall clock (survives reboots via startTs).
    st.enduranceTargetH = s_endTargetH;
    st.enduranceStartTs = s_endStartTs;
    st.enduranceElapsedH = 0.0f;
    st.endurancePct = 0.0f;
    if (s_endStartTs > 1000000000L) {
        time_t nowE = time(nullptr);
        if (nowE > (time_t)s_endStartTs) {
            st.enduranceElapsedH = (float)(nowE - (time_t)s_endStartTs) / 3600.0f;
            if (s_endTargetH > 0) st.endurancePct = st.enduranceElapsedH * 100.0f / (float)s_endTargetH;
        }
    }
    st.daySamples = s_daySamples;
    st.dayPollFails = s_dayPollFails;
    st.sessionCcMs = s_session.ccMs;
    st.sessionLimitMs = s_session.limMs;
    st.sessionOffMs = s_session.offMs;
    st.cvccTransitions = s_session.transitions;
    st.rateV = s_rateV;
    st.rateI = s_rateI;
    st.unattributed = s_unattributed;
    st.selfTestActive = s_selfTestActive;
    st.selfTestStep = s_selfTestStep;
    st.selfTestTotal = kSelfTestCount;
    uint8_t okCount = 0;
    for (uint8_t i = 0; i < kSelfTestCount; ++i) if (s_selfTestAnswered[i]) okCount++;
    // Before the first test there is no result: report 0/0, not "all failed".
    const bool ran = s_selfTestVerdict[0] != '\0';
    st.selfTestOk = ran ? okCount : 0;
    st.selfTestFail = ran ? (uint8_t)(kSelfTestCount - okCount) : 0;
    strncpy(st.selfTestVerdict, s_selfTestVerdict, sizeof(st.selfTestVerdict) - 1);
    strncpy(st.selfTestDetail, s_selfTestDetail, sizeof(st.selfTestDetail) - 1);
    // Program sequencer: state, progress and the live target (chart overlay).
    const char* pstate = "idle";
    if (s_progRun.active) pstate = "running";
    else if (s_progRun.outcome == PROG_DONE) pstate = "done";
    else if (s_progRun.outcome == PROG_ABORT) pstate = "aborted";
    snprintf(st.progState, sizeof(st.progState), "%s", pstate);
    snprintf(st.progName, sizeof(st.progName), "%s", s_prog.name);
    st.progStep = s_progRun.active ? (uint8_t)(s_progRun.step + 1)
                                   : (uint8_t)(s_progRun.outcome ? s_progRun.step + 1 : 0);
    st.progSteps = s_prog.n;
    st.progRepeat = (uint8_t)(s_progRun.repeatIdx + 1);
    st.progRepeats = s_prog.repeat;
    st.progStepMs = s_progRun.active ? (millis() - s_progRun.stepStartMs) : 0;
    st.progRunMs = (s_progRun.runStartMs == 0) ? 0
        : ((s_progRun.runEndMs ? s_progRun.runEndMs : millis()) - s_progRun.runStartMs);
    // Frozen when the run ends, so the chart overlay stops cycling after DONE.
    st.progRunAgeMs = (s_progRun.runStartMs == 0) ? 0
        : ((s_progRun.runEndMs ? s_progRun.runEndMs : millis()) - s_progRun.runStartMs);
    st.progTargetV = s_progRun.active ? s_progRun.targetV : 0.0f;
    st.progTargetI = s_progRun.active ? s_progRun.targetI : 0.0f;
    st.progEnergyWh = (float)s_progRun.energyWh;
    st.progTotalMs = (s_prog.n > 0) ? tdkProgTotalMs(s_prog) : 0;
    snprintf(st.progReason, sizeof(st.progReason), "%s", s_progRun.reason);
    return st;
}

TdkValues tdkLambdaGetValues() { return s_values; }

uint16_t tdkLambdaCopyLog(TdkLogEntry* out, uint16_t maxEntries) {
    if (!s_log) return 0;
    if (!out || maxEntries == 0) return 0;
    uint16_t n = (s_logCount < maxEntries) ? s_logCount : maxEntries;
    uint32_t now = millis();
    for (uint16_t i = 0; i < n; ++i) {
        uint8_t idx = (uint8_t)((s_logStart + (s_logCount - n + i)) % TDK_LOG_MAX);
        out[i].ageMs = now - s_log[idx].ts;
        strncpy(out[i].direction, s_log[idx].dir, sizeof(out[i].direction) - 1);
        out[i].direction[sizeof(out[i].direction) - 1] = '\0';
        strncpy(out[i].text, s_log[idx].text, sizeof(out[i].text) - 1);
        out[i].text[sizeof(out[i].text) - 1] = '\0';
    }
    return n;
}

bool tdkLambdaTakeInjectLine(char* out, size_t maxLen) {
    if (!s_injectPending || !out || maxLen == 0) return false;
    snprintf(out, maxLen, "%s", s_injectLine);
    s_injectPending = false;
    return true;
}

uint16_t tdkLambdaCopySamples(TdkSample* out, uint16_t maxEntries) {
    if (!s_ring) return 0;
    if (!out || maxEntries == 0) return 0;
    const uint16_t n = (s_ringCount < maxEntries) ? s_ringCount : maxEntries;
    for (uint16_t k = 0; k < n; ++k) {
        const uint16_t idx = (uint16_t)((s_ringStart + (s_ringCount - n + k)) % TDK_RING_MAX);
        out[k] = s_ring[idx];
    }
    return n;
}

const TdkCommandInfo* tdkLambdaCatalog(size_t* count) {
    if (count) *count = sizeof(kCatalog) / sizeof(kCatalog[0]);
    return kCatalog;
}

String tdkLambdaCsvPath() { return csvPathNow(); }

bool tdkLambdaCsvFlushNow() {
    const bool ok = tdkCsvFlushPending();
    s_csvLastFlushMs = millis();
    return ok;
}

bool tdkLambdaAllowWrite() {
#if TDK_READ_ONLY
    return false;   // poll + receive only
#else
    return configManager.getTdkLambdaAllowWrite();
#endif
}

void tdkLambdaSetCsvEvery(uint16_t polls) {
    s_csvEvery = (polls < 1) ? 1 : polls;
    s_agg.clear(millis());   // the open window restarts with the new cadence
}

void tdkLambdaSetPoll(bool enabled, uint32_t intervalMs) {
    s_polling = enabled;
    if (intervalMs >= 60000UL) s_pollMs = intervalMs;   // 1 min floor
    s_lastPollMs = millis();
    s_pollStep = 0;
}

void tdkLambdaApplyProfile(const char* mode, const char* vCmd, const char* iCmd,
                           const char* stateCmd, const char* map,
                           float scaleV, float scaleI, float offV, float offI) {
    s_profileDvc = !(mode && !strcmp(mode, "split"));
    tdkUpperTrim(vCmd ? vCmd : "DVC?", s_cmdV, sizeof(s_cmdV));
    tdkUpperTrim(iCmd ? iCmd : "MC?",  s_cmdI, sizeof(s_cmdI));
    tdkUpperTrim(stateCmd ? stateCmd : "MODE?", s_cmdState, sizeof(s_cmdState));
    if (!s_cmdV[0])     tdkUpperTrim("DVC?",  s_cmdV, sizeof(s_cmdV));
    if (!s_cmdI[0])     tdkUpperTrim("MC?",   s_cmdI, sizeof(s_cmdI));
    if (!s_cmdState[0]) tdkUpperTrim("MODE?", s_cmdState, sizeof(s_cmdState));
    // The poll sends these without going through the send guard: with "allow
    // write" off, a setter typed into the profile would change the supply every
    // cycle. Only queries are accepted then; anything else falls back and says so.
    if (!tdkLambdaAllowWrite()) {
        if (!tdkIsQueryCmd(s_cmdV)) {
            tdkLogSys("profile: V command is not a query, using DVC?");
            tdkUpperTrim("DVC?", s_cmdV, sizeof(s_cmdV));
        }
        if (!tdkIsQueryCmd(s_cmdI)) {
            tdkLogSys("profile: I command is not a query, using MC?");
            tdkUpperTrim("MC?", s_cmdI, sizeof(s_cmdI));
        }
        if (!tdkIsQueryCmd(s_cmdState)) {
            tdkLogSys("profile: state command is not a query, using MODE?");
            tdkUpperTrim("MODE?", s_cmdState, sizeof(s_cmdState));
        }
    }
    parseMap(map ? map : "0,1,2,3,4,5", s_map);
    s_scaleV = (scaleV == 0.0f) ? 1.0f : scaleV;
    s_scaleI = (scaleI == 0.0f) ? 1.0f : scaleI;
    s_offV = offV;
    s_offI = offI;
    s_pollStep = 0;
}

void tdkLambdaSetAddress(uint8_t address) {
    s_addr = (address > 30) ? 0 : address;
    s_pollStep = 0;
}

void tdkLambdaSetInject(bool enabled) {
    s_inject = enabled;
    if (!enabled) { s_injectPending = false; s_injectLine[0] = '\0'; }
}

void tdkLambdaSetLimits(float vMin, float vMax, float iMax, bool enabled) {
    s_limitVMin = (vMin < 0) ? 0 : vMin;
    s_limitVMax = (vMax < 0) ? 0 : vMax;
    s_limitIMax = (iMax < 0) ? 0 : iMax;
    s_limitsEnabled = enabled;
    s_alertActive = false;
    s_alertText[0] = '\0';
}

void tdkLambdaSetListen(bool listen) {
    s_listen = listen;
    if (listen) {
        if (s_progRun.active) progFinish(millis(), "listen mode", true);
        if (s_selfTestActive) { s_selfTestActive = false; s_pending = P_NONE; }
        tdkLogSys("modo escuta: TX desactivado (o mestre da linha e o PLC)");
    } else {
        tdkLogSys("modo mestre: o hub passa a perguntar");
    }
}

void tdkLambdaSetAutoMap(bool enabled) {
    s_autoMap = enabled;
    if (!enabled) s_autoNote[0] = '\0';
}

void tdkLambdaSetEnabled(bool enabled) {
    if (s_enabled == enabled) return;
    s_enabled = enabled;
    if (!enabled) {
        if (s_progRun.active) progFinish(millis(), "module disabled", true);
        s_selfTestActive = false;
        s_pending = P_NONE;
        s_pollStep = 0;
        if (s_csvPending.length() > 0) (void)tdkLambdaCsvFlushNow();   // don't leave rows in RAM
        tdkLogSys("module disabled (no poll, no CSV, no SCPI)");
    } else {
        s_lastPollMs = millis();   // full interval before the first poll
        tdkLogSys("module enabled");
    }
}

void tdkLambdaSetRates(float rateV, float rateI) {
    if (rateV > 0.0f) s_rateV = rateV;
    if (rateI > 0.0f) s_rateI = rateI;
}

bool tdkLambdaStartSelfTest() {
    if (s_listen) {
        tdkLogSys("line test refused: listen mode never transmits");
        return false;
    }
    if (s_selfTestActive) return false;
    s_selfTestActive = true;
    s_selfTestStep = 0;
    for (uint8_t i = 0; i < kSelfTestCount; ++i) s_selfTestAnswered[i] = false;
    s_selfTestSentMs = millis();
    s_selfTestRxMark = s_lastRxMs;
    s_selfTestVerdict[0] = '\0';
    s_selfTestDetail[0] = '\0';
    tdkLogSys("line test started: IDN? REV? SN? DVC? MODE?");
    return true;
}

void tdkLambdaSetCsvFormat(bool sensorFormat) {
    if (s_csvSensorFmt == sensorFormat) return;
    // The rows already in the buffer were formatted for the OLD shape: write
    // them before switching, or they would land under the new header. The next
    // row sees s_csvFmtDirty and rotates the day file instead of mixing.
    if (s_csvPending.length() > 0) (void)tdkLambdaCsvFlushNow();
    s_csvSensorFmt = sensorFormat;
    s_csvFmtDirty = true;
}

void tdkLambdaSetCsv(bool enabled) {
    s_csvEnabled = enabled;
    if (!enabled) s_csvPending = "";
}

void tdkLambdaSetKwhPrice(float price) {
    s_kwhPrice = (price > 0.0f) ? price : 0.0f;
    configManager.setTdkLambdaKwhPrice(s_kwhPrice);
}


// ── program sequencer: public API ─────────────────────────────────────────
bool tdkLambdaProgramSetJson(const String& json, char* err, size_t errLen) {
    if (err && errLen) err[0] = '\0';
    if (s_progRun.active) {
        tdkProgSetErr(err, errLen, "stop the running program first");
        return false;
    }
    TdkProgram p;
    char perr[64];
    if (!progParse(json, p, perr, sizeof(perr))) {
        tdkProgSetErr(err, errLen, perr);
        return false;
    }
    if (!tdkProgValidate(p, s_rateV, s_rateI, perr, sizeof(perr))) {
        tdkProgSetErr(err, errLen, perr);
        return false;
    }
    s_prog = p;
    configManager.setTdkLambdaProgramJson(progJson(s_prog));
    char line[80];
    snprintf(line, sizeof(line), "program saved: %s (%u steps)", s_prog.name, (unsigned)s_prog.n);
    progLog(line);
    return true;
}

String tdkLambdaProgramGetJson() {
    if (s_prog.n < 1) return String();
    return progJson(s_prog);
}

bool tdkLambdaProgramStart(char* err, size_t errLen) {
    if (err && errLen) err[0] = '\0';
    if (s_progRun.active) { tdkProgSetErr(err, errLen, "a program is already running"); return false; }
    if (!s_enabled)       { tdkProgSetErr(err, errLen, "module is disabled"); return false; }
    if (s_listen)         { tdkProgSetErr(err, errLen, "listen mode: TX disabled"); return false; }
    if (!tdkLambdaAllowWrite()) { tdkProgSetErr(err, errLen, "allow writes is off"); return false; }
    if (s_selfTestActive) { tdkProgSetErr(err, errLen, "line test is running"); return false; }
    if (s_prog.n < 1)     { tdkProgSetErr(err, errLen, "save a program first"); return false; }
    char perr[64];
    if (!tdkProgValidate(s_prog, s_rateV, s_rateI, perr, sizeof(perr))) {
        tdkProgSetErr(err, errLen, perr);
        return false;
    }
    // A pending poll reply does not block the start: progTick() waits for the
    // slot (and the normal poll stops) before its first command, and the reply
    // is parsed by the usual state machine. Refusing here made the page fail
    // right after a poll cycle with "line busy" for no benefit.
    // No proof the supply is there (never answered and no recent read): refuse
    // instead of running blind. The run itself aborts after two missed reads.
    const uint32_t now = millis();
    const uint32_t rxAge = (s_lastRxMs == 0) ? 0xFFFFFFFFUL : (now - s_lastRxMs);
    if (!s_values.valid && rxAge > 120000UL) {
        tdkProgSetErr(err, errLen, "no reply from the supply yet (use Test the line)");
        return false;
    }

    memset(&s_progRun, 0, sizeof(s_progRun));
    s_progRun.active = true;
    s_progRun.outcome = PROG_RUN;
    s_progRun.phase = PH_OUT;
    s_progRun.step = 0;
    s_progRun.repeatIdx = 0;
    s_progRun.stepStartMs = now;
    s_progRun.runStartMs = now;
    s_progRun.lastTickMs = now;
    s_progRun.lastCmdMs = now - 1000UL;      // first command goes immediately
    s_progRun.lastEnergyMs = s_values.lastUpdateMs;   // no energy invented from before the run
    s_progRun.confirmCheckedMs = 0;
    s_progRun.sentV = -9999.0f;              // force the first PV/PC
    s_progRun.sentI = -9999.0f;
    s_progRun.fromV = s_values.valid ? s_values.vSet : 0.0f;
    s_progRun.fromI = s_values.valid ? s_values.iSet : 0.0f;
    s_progRun.targetV = s_progRun.fromV;
    s_progRun.targetI = s_progRun.fromI;
    char line[80];
    snprintf(line, sizeof(line), "program started: %s (%u steps x %u)", s_prog.name,
             (unsigned)s_prog.n, (unsigned)s_prog.repeat);
    progLog(line);
    return true;
}

void tdkLambdaProgramStop(const char* reason) {
    if (!s_progRun.active) return;
    progFinish(millis(), (reason && reason[0]) ? reason : "stopped by user", true);
}

bool tdkLambdaProgramRunning() { return s_progRun.active; }

void tdkLambdaProgramClear() {
    if (s_progRun.active) return;               // never pull the program from under a run
    memset(&s_prog, 0, sizeof(s_prog));
    memset(&s_progRun, 0, sizeof(s_progRun));   // the page goes back to "idle"
    configManager.setTdkLambdaProgramJson("");
    tdkLogSys("program cleared");
}

#endif // ENABLE_TDK_LAMBDA == 1
