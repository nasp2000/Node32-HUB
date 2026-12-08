#pragma once
// TDK-Lambda / Genesys SCPI console + CSV module (page /tdk-lambda).
//
// Design rules (see docs/Fonte/COMANDOS.md §9):
//  - The module NEVER consumes serial bytes: loop_impl.h copies each RS232 byte
//    in here (tdkLambdaOnRxByte) so /monitor keeps showing every line.
//  - TX goes through the shared RS232 queue, and the sent line is echoed into
//    the monitor buffer (TX visible next to RX).
//  - CSV follows the telemetry standard: dual sink (SD, else LittleFS at the
//    identical path /{sys}/TDK_DD-MM-YYYY.csv), configured cadence, ring-free
//    (rows are tiny), cleanup-covered by the dynamic /{sys}/ root.

#include <Arduino.h>
#include "feature_flags.h"
#include "tdk_lambda_scpi.h"   // pure parsers/helpers (dependency-free)
#include "tdk_program.h"       // program model + maths (pure, native-tested)

#if ENABLE_TDK_LAMBDA == 1

struct TdkCommandInfo {
    const char* cmd;      // "DVC?"
    const char* group;    // "Monitor"
    const char* usage;    // "DVC?"
    const char* desc;     // what it does
    const char* reply;    // typical reply
    const char* notes;    // caveats
};

struct TdkLogEntry {
    uint32_t ageMs;
    char direction[4];   // "TX" / "RX" / "SYS"
    char text[160];
};

// Hard read-only lock. 0 (default) = the page offers "Allow write", OFF by
// default and behind a confirmation with examples; the toggle is still enforced
// server-side (403 outside the read allow-list). 1 = the switch never appears
// and nothing can write, whatever the saved config says.
#ifndef TDK_READ_ONLY
#define TDK_READ_ONLY 0
#endif

// Samples kept in RAM for the trend (the endpoint serves at most this many).
// 4 h at the 1-minute poll floor; 240 x 12 B = 2.9 KB of .bss, no heap.
#define TDK_SAMPLES_MAX 240

struct TdkSample {
    uint32_t ts;   // millis()
    float    v;
    float    i;
};

struct TdkValues {
    bool    valid;
    float   vMeas;
    float   vSet;
    float   iMeas;
    float   iSet;
    float   ovp;
    float   uvl;
    char    mode[4];     // "CV" / "CC" / "OFF" / "--"
    bool    outOn;
    uint32_t lastUpdateMs;
};

struct TdkStatus {
    bool     enabled;
    bool     polling;
    bool     csvEnabled;
    bool     csvSensorFormat;   // true = key/value line like the sensor CSV
    uint32_t pollIntervalMs;
    uint32_t lastRxAgeMs;
    uint32_t csvRows;
    uint16_t logCount;
    char     lastCommand[32];
    char     profileMode[8];     // "dvc" | "split"
    bool     autoMap;            // automatic layout detection enabled
    bool     listen;             // true = no TX at all (passive listener)
    char     autoNote[64];       // last automatic adjustment
    char     mapUsed[20];        // effective map ("0,1,2,3,4,5")
    float    scaleVUsed;
    float    scaleIUsed;
    char     lastLine[96];
    char     idn[64];        // IDN? reply (model, vendor, serial: real units are longer than the simulator)
    char     rev[16];        // REV? reply (firmware)
    char     sn[24];         // SN? reply (serial)
    char     lastError[8];   // last C0x/E0x seen
    uint32_t lastErrorAgeMs;
    uint8_t  address;        // multi-drop address (0 = point-to-point)
    bool     inject;         // sensor-style line into the monitor pipeline
    bool     alertActive;    // a limit is being exceeded right now
    char     alertText[64];  // which limit (for the page badge)
    char     csvPath[64];
    bool     csvOnSd;
    uint16_t csvEvery;          // polls per CSV row (1 = every poll)
    uint32_t csvRowMs;          // nominal row cadence = poll * csvEvery
    uint16_t aggCount;          // samples accumulated in the open row
    // Session counters since boot (RAM): what the CSV tab shows as "since boot".
    double   sessionWh;         // energy, Wh
    uint32_t sessionCcMs;       // time in current limit (CC)
    uint32_t sessionLimitMs;    // time with I at the setpoint
    uint32_t sessionOffMs;      // time with the output off
    uint32_t cvccTransitions;   // CV <-> CC changes
    float    rateV;             // unit rating used by the layout detection
    float    rateI;
    uint16_t unattributed;      // listen mode: single values ignored (no way to tell V from I)
    // First-contact line test (button "Test the line").
    bool     selfTestActive;
    uint8_t  selfTestStep;      // 0..5 (done)
    uint8_t  selfTestTotal;     // number of queries in the test
    uint8_t  selfTestOk;
    uint8_t  selfTestFail;
    char     selfTestVerdict[12];  // "" | "ok" | "partial" | "no reply"
    char     selfTestDetail[96];   // "IDN? ok · REV? ok · ..."
    // Program sequencer (Program tab). The run state is RAM only: a reboot
    // never resumes a program.
    char     progState[10];       // idle | running | done | aborted
    char     progName[TDK_PROG_NAME_LEN];
    uint8_t  progStep;            // 1-based, 0 when idle
    uint8_t  progSteps;
    uint8_t  progRepeat;          // 1-based
    uint8_t  progRepeats;
    uint32_t progStepMs;
    uint32_t progRunMs;
    uint32_t progRunAgeMs;        // 0 = no run yet (chart overlay anchor)
    float    progTargetV;
    float    progTargetI;
    float    progEnergyWh;
    uint32_t progTotalMs;         // estimated duration of the saved program
    char     progReason[40];      // abort reason / completion note
    float    kwhPrice;            // EUR per kWh (0 = cost off)
    double   sessionCostEur;      // sessionWh/1000 * price
    double   dayWh;               // energy accumulated today (persisted daily)
    double   dayCostEur;
    double   totalWh;             // energy since install (persisted)
    // Endurance run (owner 2026-12-06): configurable target, wall-clock start.
    uint16_t enduranceTargetH;    // target hours (0 = off; 250/500/2000/...)
    long     enduranceStartTs;    // epoch of the run start (0 = not started)
    float    enduranceElapsedH;   // hours since the start (wall clock)
    float    endurancePct;        // elapsed / target * 100 (0 when off)
    uint32_t daySamples;          // CSV samples today
    uint32_t dayPollFails;        // poll timeouts today
    double   totalCostEur;
};

void tdkLambdaBegin();
void tdkLambdaUpdate();
void tdkLambdaOnRxByte(char c);
bool tdkLambdaSend(const String& command);
void tdkLambdaClearLog();
TdkStatus tdkLambdaGetStatus();
TdkValues tdkLambdaGetValues();
uint16_t tdkLambdaCopyLog(TdkLogEntry* out, uint16_t maxEntries);
// Recent samples (in-memory ring, newest last). Returns the copied count.
uint16_t tdkLambdaCopySamples(TdkSample* out, uint16_t maxEntries);
// One sensor-style line pending for the monitor/chart pipeline (opt-in).
bool tdkLambdaTakeInjectLine(char* out, size_t maxLen);
const TdkCommandInfo* tdkLambdaCatalog(size_t* count);
bool tdkLambdaCsvFlushNow();
String tdkLambdaCsvPath();
String csvDateSuffixAgo(int daysAgo);          // DD-MM-YYYY, daysAgo days back
String csvPathForSuffix(const String& suffix); // storage path for that day
bool   tdkLambdaCsvExistsForSuffix(const String& suffix);
uint8_t tdkLambdaCsvRecentSuffixes(String out[5], uint8_t maxOut); // 5 most recent existing day files (newest first)
// Effective permission: false in read-only builds, otherwise the saved toggle.
bool tdkLambdaAllowWrite();
void tdkLambdaSetPoll(bool enabled, uint32_t intervalMs);
void tdkLambdaSetCsvEvery(uint16_t polls);   // one CSV row per N polls
void tdkLambdaSetCsv(bool enabled);
void tdkLambdaSetKwhPrice(float price);       // EUR per kWh (0 = cost off)
void tdkLambdaPersistEnergyNow();             // day rollover / before OTA/reboot
void tdkLambdaSetEndurance(int targetH, long startTs, const char* label = nullptr); // target h (0 = off), start epoch (0 = not started), run name
void tdkLambdaSetCsvFormat(bool sensorFormat);
void tdkLambdaSetAutoMap(bool enabled);
// Module switch: false stops the poll, the CSV rows and every transmission (the
// port keeps working for the rest of the pack). Persisted by ConfigManager.
void tdkLambdaSetEnabled(bool enabled);
void tdkLambdaSetRates(float rateV, float rateI);
// Sends IDN?, REV?, SN?, DVC?, MODE? one at a time and reports which answered.
// Refuses while listening (no TX) or when a test is already running.
bool tdkLambdaStartSelfTest();
void tdkLambdaSetListen(bool listen);
void tdkLambdaSetAddress(uint8_t address);
void tdkLambdaSetInject(bool enabled);
void tdkLambdaSetLimits(float vMin, float vMax, float iMax, bool enabled);
// Device profile: which queries to poll and how to map the reply fields.
//   mode      "dvc"  -> one query returns several numbers (default DVC?)
//             "split"-> separate voltage and current queries
//   map       "0,1,2,3,4,5" = indexes of Vmeas,Vset,Imeas,Iset,OVP,UVL
//   scale/off applied after the map (mV->V, calibration)
void tdkLambdaApplyProfile(const char* mode, const char* vCmd, const char* iCmd,
                           const char* stateCmd, const char* map,
                           float scaleV, float scaleI, float offV, float offI);
// ── program sequencer ─────────────────────────────────────────────────────
// JSON in/out live here so the model has one owner (the page only edits it).
// Set validates against the unit rating and limits, persists to tdklambda.json
// and replaces the saved program; a running program is refused.
bool   tdkLambdaProgramSetJson(const String& json, char* err, size_t errLen);
String tdkLambdaProgramGetJson();
// Start refuses with a human message when: module off, listen mode, allow-write
// off, line test running, a run already active, invalid program or no link.
bool   tdkLambdaProgramStart(char* err, size_t errLen);
// Stop is safe at any time: aborts, sends OUT 0 when the program says so.
void   tdkLambdaProgramStop(const char* reason);
bool   tdkLambdaProgramRunning();
// Remove the saved program (refused while a run is active).
void   tdkLambdaProgramClear();

#endif // ENABLE_TDK_LAMBDA == 1
