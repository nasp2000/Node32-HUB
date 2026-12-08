// tdk_lambda_handler.cpp — unified handlers for the /tdk-lambda page.
// Registered with registerApiRoute() so WiFi and Ethernet (W5500) both serve
// them: ethernet_bootstrap_routes.h dispatches unknown /api/ paths through
// findApiRouteHandler().
//
// String building rule (Arduino WString): never start an expression with
// F("...") — append pieces to a String instead, or the operands are ambiguous.
#include "tdk_lambda_handler.h"

#include "../../feature_flags.h"
#include "../../ConfigManager.h"
#include <ArduinoJson.h>
#include "../../psram_helpers.h"   // SpiRamJsonDocument for the program JSON

extern ConfigManager configManager;

#if ENABLE_TDK_LAMBDA == 1
#include "../../tdk_lambda.h"
#include "../../tdk_endurance.h"
#include "../../storage_paths.h"   // LittleFS keeps the SD tree under /data
#include "../../sdcard.h"
#include "../../littlefs_manager.h"
#if ENABLE_RS232 == 1
#include "../../web_shared_logic.h"        // rs232_* runtime globals + RS232_BAUDRATES
#include "../../system_status_payload.h"   // rs232_data_bits / parity / stop_bits
#include "../../commands.h"                 // setRS232BaudrateByIndex()
#include "../../rs232_modules.h"           // shared UART2 owner (activate/release)
void applyRS232Config();                   // re-reads the globals and restarts the UART
extern int rs232_read_timeout_ms;
#endif
#include <esp_heap_caps.h>
#include <esp_task_wdt.h>

static String tdkJsonEscape(const char* s) {
    String o;
    if (!s) return o;
    for (const char* p = s; *p; ++p) {
        char c = *p;
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if (c == '\n') o += F("\\n");
        else if (c == '\r') { /* skip */ }
        else if ((unsigned char)c < 0x20) { /* skip */ }
        else o += c;
    }
    return o;
}

// Read-only commands the console may send with allow_write off. Everything
// else (PV, PC, OUT, OVP, UVL, RMT, SAV, RCL, global G*, MD bytes) changes the
// unit and needs the explicit "allow write" toggle.
static bool tdkIsReadOnlyCommand(const String& command) {
    static const char* const kReadOnly[] = {
        "IDN?", "REV?", "SN?", "DATE?", "MDAV?", "RMT?", "MS?", "FILTER?",
        "MV?", "MC?", "PV?", "PC?", "DVC?", "MODE?", "OUT?", "FLD?", "AST?",
        "OVP?", "UVL?", "FBD?", "STT?", "STAT?", "FLT?", "SEVE?", "FEVE?",
        "SENA?", "FENA?", nullptr
    };
    char up[16];
    tdkUpperTrim(command.c_str(), up, sizeof(up));
    for (size_t i = 0; kReadOnly[i]; ++i) {
        if (!strcmp(up, kReadOnly[i])) return true;
    }
    return false;
}

// Minimal form-field reader: "a=1&b=2" (the dispatcher already url-encodes).
static String tdkFormValue(const String& body, const char* key) {
    String k = String(key) + "=";
    int i = body.indexOf(k);
    if (i < 0) return String();
    i += k.length();
    int j = body.indexOf('&', i);
    String v = (j < 0) ? body.substring(i) : body.substring(i, j);
    v.replace("+", " ");
    v.replace("%20", " ");
    return v;
}

static bool tdkTruthy(const String& v) {
    return (v == "1" || v == "true" || v == "on");
}
#endif

void handleTdkLambdaAvailableGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_TDK_LAMBDA == 1
    res.sendJson(F("{\"available\":true,\"message\":\"TDK-Lambda module is enabled.\"}"));
#else
    res.sendJson(F("{\"available\":false,\"message\":\"TDK-Lambda module is disabled. Enable ENABLE_TDK_LAMBDA in user_config.h.\"}"));
#endif
}

void handleTdkLambdaStatusGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_TDK_LAMBDA == 1
    TdkStatus st = tdkLambdaGetStatus();
    TdkValues v  = tdkLambdaGetValues();

    String j;
    j.reserve(1400);
    j += F("{\"success\":true,\"status\":{");
    j += F("\"enabled\":");           j += st.enabled ? F("true") : F("false");
    j += F(",\"polling\":");          j += st.polling ? F("true") : F("false");
    j += F(",\"csvEnabled\":");       j += st.csvEnabled ? F("true") : F("false");
    j += F(",\"csvSensorFormat\":");  j += st.csvSensorFormat ? F("true") : F("false");
    j += F(",\"autoMap\":");          j += st.autoMap ? F("true") : F("false");
    j += F(",\"listen\":");           j += st.listen ? F("true") : F("false");
    j += F(",\"allowWrite\":");       j += tdkLambdaAllowWrite() ? F("true") : F("false");
    j += F(",\"pollIntervalMs\":");   j += String(st.pollIntervalMs);
    j += F(",\"lastRxAgeMs\":");      j += String(st.lastRxAgeMs);
    j += F(",\"logCount\":");         j += String(st.logCount);
    j += F(",\"csvRows\":");          j += String(st.csvRows);
    j += F(",\"csvOnSd\":");          j += st.csvOnSd ? F("true") : F("false");
    j += F(",\"address\":");          j += String(st.address);
    j += F(",\"inject\":");           j += st.inject ? F("true") : F("false");
    j += F(",\"alertActive\":");      j += st.alertActive ? F("true") : F("false");
    j += F(",\"lastErrorAgeMs\":");   j += String(st.lastErrorAgeMs);
    j += F(",\"scaleVUsed\":");       j += String(st.scaleVUsed, 4);
    j += F(",\"scaleIUsed\":");       j += String(st.scaleIUsed, 4);
    j += F(",\"kwhPrice\":");          j += String(st.kwhPrice, 4);
    j += F(",\"sessionCostEur\":");    j += String((float)st.sessionCostEur, 6);
    j += F(",\"dayWh\":");             j += String((float)st.dayWh, 6);
    j += F(",\"dayCostEur\":");        j += String((float)st.dayCostEur, 6);
    j += F(",\"totalWh\":");           j += String((float)st.totalWh, 6);
    j += F(",\"totalCostEur\":");      j += String((float)st.totalCostEur, 6);
    j += F(",\"enduranceTargetH\":"); j += String((unsigned)st.enduranceTargetH);
    j += F(",\"enduranceStartTs\":"); j += String((long)st.enduranceStartTs);
    j += F(",\"enduranceElapsedH\":"); j += String(st.enduranceElapsedH, 2);
    j += F(",\"endurancePct\":");     j += String(st.endurancePct, 1);
    j += F(",\"daySamples\":");      j += String(st.daySamples);
    j += F(",\"dayPollFails\":");    j += String(st.dayPollFails);

    j += F(",\"csvPath\":\"");        j += tdkJsonEscape(st.csvPath);     j += '"';
    j += F(",\"csvEvery\":");        j += String(st.csvEvery);
    // Days available for download: today..-4 that actually exist (≤5 exists()
    // checks per poll — no listing, no content read; page stays light).
    j += F(",\"csvDays\":[");
    {
        String recent[5];
        uint8_t nRecent = tdkLambdaCsvRecentSuffixes(recent, 5);
        for (uint8_t i = 0; i < nRecent; i++) {
            if (i) j += ',';
            j += '"'; j += recent[i]; j += '"';
        }
    }
    j += F("]");
    j += F(",\"csvRowMs\":");        j += String(st.csvRowMs);
    j += F(",\"aggCount\":");        j += String(st.aggCount);
    j += F(",\"sessionWh\":");       j += String(st.sessionWh, 3);
    j += F(",\"sessionCcMs\":");     j += String(st.sessionCcMs);
    j += F(",\"sessionLimitMs\":");  j += String(st.sessionLimitMs);
    j += F(",\"sessionOffMs\":");    j += String(st.sessionOffMs);
    j += F(",\"cvccTransitions\":"); j += String(st.cvccTransitions);
    j += F(",\"rateV\":");           j += String(st.rateV, 2);
    j += F(",\"rateI\":");           j += String(st.rateI, 3);
    j += F(",\"unattributed\":");    j += String(st.unattributed);
    j += F(",\"selfTest\":{\"running\":"); j += st.selfTestActive ? F("true") : F("false");
    j += F(",\"step\":");   j += String((unsigned)st.selfTestStep);
    j += F(",\"steps\":");  j += String((unsigned)st.selfTestTotal);
    j += F(",\"ok\":");     j += String((unsigned)st.selfTestOk);
    j += F(",\"fail\":");   j += String((unsigned)st.selfTestFail);
    j += F(",\"result\":\""); j += tdkJsonEscape(st.selfTestVerdict); j += '"';
    j += F(",\"detail\":\""); j += tdkJsonEscape(st.selfTestDetail); j += '"';
    j += F("}");
    j += F(",\"program\":{\"state\":\""); j += tdkJsonEscape(st.progState); j += '"';
    j += F(",\"name\":\"");      j += tdkJsonEscape(st.progName);    j += '"';
    j += F(",\"step\":");        j += String((unsigned)st.progStep);
    j += F(",\"steps\":");       j += String((unsigned)st.progSteps);
    j += F(",\"repeat\":");      j += String((unsigned)st.progRepeat);
    j += F(",\"repeats\":");     j += String((unsigned)st.progRepeats);
    j += F(",\"stepMs\":");      j += String(st.progStepMs);
    j += F(",\"runMs\":");       j += String(st.progRunMs);
    j += F(",\"runAgeMs\":");    j += String(st.progRunAgeMs);
    j += F(",\"targetV\":");     j += String(st.progTargetV, 2);
    j += F(",\"targetI\":");     j += String(st.progTargetI, 3);
    j += F(",\"energyWh\":");    j += String(st.progEnergyWh, 3);
    j += F(",\"totalMs\":");     j += String(st.progTotalMs);
    j += F(",\"reason\":\"");    j += tdkJsonEscape(st.progReason);  j += '"';
    j += F("}");
    j += F(",\"lastCommand\":\"");    j += tdkJsonEscape(st.lastCommand); j += '"';
    j += F(",\"lastLine\":\"");       j += tdkJsonEscape(st.lastLine);    j += '"';
    j += F(",\"profileMode\":\"");    j += tdkJsonEscape(st.profileMode); j += '"';
    j += F(",\"autoNote\":\"");       j += tdkJsonEscape(st.autoNote);    j += '"';
    j += F(",\"mapUsed\":\"");        j += tdkJsonEscape(st.mapUsed);     j += '"';
    j += F(",\"idn\":\"");            j += tdkJsonEscape(st.idn);         j += '"';
    j += F(",\"rev\":\"");            j += tdkJsonEscape(st.rev);         j += '"';
    j += F(",\"sn\":\"");             j += tdkJsonEscape(st.sn);          j += '"';
    j += F(",\"lastError\":\"");      j += tdkJsonEscape(st.lastError);   j += '"';
    j += F(",\"alertText\":\"");      j += tdkJsonEscape(st.alertText);   j += '"';

    j += F("},\"values\":{");
    j += F("\"valid\":");   j += v.valid ? F("true") : F("false");
    j += F(",\"vMeas\":");  j += String(v.vMeas, 2);
    j += F(",\"vSet\":");   j += String(v.vSet, 2);
    j += F(",\"iMeas\":");  j += String(v.iMeas, 3);
    j += F(",\"iSet\":");   j += String(v.iSet, 3);
    j += F(",\"ovp\":");    j += String(v.ovp, 1);
    j += F(",\"uvl\":");    j += String(v.uvl, 1);
    j += F(",\"mode\":\""); j += tdkJsonEscape(v.mode); j += '"';
    j += F(",\"outOn\":");  j += v.outOn ? F("true") : F("false");
    j += F("}}");
    res.sendJson(j);
#else
    res.sendJson(F("{\"success\":false,\"message\":\"TDK-Lambda module disabled\"}"));
#endif
}

void handleTdkLambdaCommandsGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_TDK_LAMBDA == 1
    size_t n = 0;
    const TdkCommandInfo* cat = tdkLambdaCatalog(&n);
    String j;
    j.reserve(256 + n * 220);
    j += F("{\"success\":true,\"commands\":[");
    for (size_t i = 0; i < n; ++i) {
        if (i) j += ',';
        j += F("{\"cmd\":\"");     j += tdkJsonEscape(cat[i].cmd);   j += '"';
        j += F(",\"group\":\"");   j += tdkJsonEscape(cat[i].group); j += '"';
        j += F(",\"usage\":\"");   j += tdkJsonEscape(cat[i].usage); j += '"';
        j += F(",\"desc\":\"");    j += tdkJsonEscape(cat[i].desc);  j += '"';
        j += F(",\"reply\":\"");   j += tdkJsonEscape(cat[i].reply); j += '"';
        j += F(",\"notes\":\"");   j += tdkJsonEscape(cat[i].notes); j += F("\"}");
    }
    j += F("]}");
    res.sendJson(j);
#else
    res.sendJson(F("{\"success\":false,\"commands\":[]}"));
#endif
}

void handleTdkLambdaLogGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_TDK_LAMBDA == 1
    static TdkLogEntry entries[32];
    const uint16_t n = tdkLambdaCopyLog(entries, 32);
    String j;
    j.reserve(128 + n * 190);
    j += F("{\"success\":true,\"entries\":[");
    for (uint16_t i = 0; i < n; ++i) {
        if (i) j += ',';
        j += F("{\"dir\":\"");  j += tdkJsonEscape(entries[i].direction); j += '"';
        j += F(",\"ageMs\":");  j += String(entries[i].ageMs);
        j += F(",\"text\":\""); j += tdkJsonEscape(entries[i].text);      j += F("\"}");
    }
    j += F("]}");
    res.sendJson(j);
#else
    res.sendJson(F("{\"success\":false,\"entries\":[]}"));
#endif
}

void handleTdkLambdaSendPost(HttpRequest& req, HttpResponse& res) {
#if ENABLE_TDK_LAMBDA == 1
    String cmd = tdkFormValue(req.body, "cmd");
    cmd.trim();
    if (cmd.isEmpty()) {
        res.code = 400;
        res.sendJson(F("{\"success\":false,\"message\":\"missing cmd\"}"));
        return;
    }
    if (cmd.length() > 32) cmd = cmd.substring(0, 32);
    if (configManager.getTdkLambdaListen()) {
        res.code = 409;
        res.sendJson(F("{\"success\":false,\"message\":\"listen mode: TX disabled (the PLC owns the line)\"}"));
        return;
    }
    if (!tdkLambdaAllowWrite() && !tdkIsReadOnlyCommand(cmd)) {
        res.code = 403;
#if TDK_READ_ONLY
        res.sendJson(F("{\"success\":false,\"message\":\"read-only module: only queries are sent\"}"));
#else
        res.sendJson(F("{\"success\":false,\"message\":\"write command blocked (enable 'allow write')\"}"));
#endif
        return;
    }
    const bool ok = tdkLambdaSend(cmd);
    res.sendJson(ok ? F("{\"success\":true,\"message\":\"queued\"}")
                    : F("{\"success\":false,\"message\":\"queue full or RS232 disabled\"}"));
#else
    (void)req;
    res.code = 503;
    res.sendJson(F("{\"success\":false,\"message\":\"module disabled\"}"));
#endif
}

void handleTdkLambdaClearPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_TDK_LAMBDA == 1
    tdkLambdaClearLog();
    res.sendJson(F("{\"success\":true,\"message\":\"log cleared\"}"));
#else
    res.code = 503;
    res.sendJson(F("{\"success\":false,\"message\":\"module disabled\"}"));
#endif
}

void handleTdkLambdaConfigGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_TDK_LAMBDA == 1
    String j;
    j.reserve(768);
    j += F("{\"success\":true");
    j += F(",\"enabled\":");     j += configManager.getTdkLambdaEnabled() ? F("true") : F("false");
    j += F(",\"poll\":");        j += configManager.getTdkLambdaPoll() ? F("true") : F("false");
    j += F(",\"poll_s\":");      j += String(configManager.getTdkLambdaPollSec());
    j += F(",\"csv_every\":");   j += String(configManager.getTdkLambdaCsvEvery());
    j += F(",\"csv\":");         j += configManager.getTdkLambdaCsv() ? F("true") : F("false");
    j += F(",\"format\":\"");    j += configManager.getTdkLambdaCsvFormat() ? F("sensor") : F("table");  j += '"';
    j += F(",\"auto_map\":");    j += configManager.getTdkLambdaAutoMap() ? F("true") : F("false");
    j += F(",\"listen\":");      j += configManager.getTdkLambdaListen() ? F("true") : F("false");
    j += F(",\"allow_write\":"); j += tdkLambdaAllowWrite() ? F("true") : F("false");
#if TDK_READ_ONLY
    j += F(",\"ro\":true");     // this build never writes: the page hides the switch
#else
    j += F(",\"ro\":false");
#endif
    j += F(",\"addr\":");        j += String(configManager.getTdkLambdaAddr());
    j += F(",\"kwh_price\":");   j += String(configManager.getTdkLambdaKwhPrice(), 4);
    j += F(",\"inject\":");      j += configManager.getTdkLambdaInject() ? F("true") : F("false");
    j += F(",\"endurance_target_h\":"); j += String((unsigned)configManager.getTdkLambdaEnduranceTargetH());
    j += F(",\"endurance_start_ts\":"); j += String((long)configManager.getTdkLambdaEnduranceStartTs());
    j += F(",\"endurance_label\":\""); j += tdkJsonEscape(configManager.getTdkLambdaEnduranceLabel().c_str()); j += '"';
    j += F(",\"mode\":\"");      j += configManager.getTdkLambdaMode();                    j += '"';
    j += F(",\"cmd_v\":\"");     j += tdkJsonEscape(configManager.getTdkLambdaCmdV().c_str());     j += '"';
    j += F(",\"cmd_i\":\"");     j += tdkJsonEscape(configManager.getTdkLambdaCmdI().c_str());     j += '"';
    j += F(",\"cmd_state\":\""); j += tdkJsonEscape(configManager.getTdkLambdaCmdState().c_str()); j += '"';
    j += F(",\"map\":\"");       j += tdkJsonEscape(configManager.getTdkLambdaMap().c_str());      j += '"';
    j += F(",\"scale_v\":");     j += String(configManager.getTdkLambdaScaleV(), 4);
    j += F(",\"scale_i\":");     j += String(configManager.getTdkLambdaScaleI(), 4);
    j += F(",\"off_v\":");       j += String(configManager.getTdkLambdaOffV(), 4);
    j += F(",\"off_i\":");       j += String(configManager.getTdkLambdaOffI(), 4);
    j += F(",\"rate_v\":");      j += String(configManager.getTdkLambdaRateV(), 2);
    j += F(",\"rate_i\":");      j += String(configManager.getTdkLambdaRateI(), 3);
    j += F(",\"limits\":{");
    j += F("\"enabled\":");      j += configManager.getTdkLambdaLimitsEnabled() ? F("true") : F("false");
    j += F(",\"v_min\":");       j += String(configManager.getTdkLambdaLimitVMin(), 2);
    j += F(",\"v_max\":");       j += String(configManager.getTdkLambdaLimitVMax(), 2);
    j += F(",\"i_max\":");       j += String(configManager.getTdkLambdaLimitIMax(), 3);
    j += F("}}");
    res.sendJson(j);
#else
    res.sendJson(F("{\"success\":false}"));
#endif
}

void handleTdkLambdaConfigPost(HttpRequest& req, HttpResponse& res) {
#if ENABLE_TDK_LAMBDA == 1
    // --- extras: multi-drop address, monitor injection, limit alerts ---------
    const String addrS = tdkFormValue(req.body, "addr");
    const String injS  = tdkFormValue(req.body, "inject");
    const String limS  = tdkFormValue(req.body, "limits_enabled");
    if (addrS.length() || injS.length() || limS.length() ||
        req.body.indexOf("limit_v_min=") >= 0) {
        const int  addr = addrS.length() ? addrS.toInt() : configManager.getTdkLambdaAddr();
        const bool inj  = injS.length() ? tdkTruthy(injS) : configManager.getTdkLambdaInject();
        const bool lim  = limS.length() ? tdkTruthy(limS) : configManager.getTdkLambdaLimitsEnabled();
        const String vmin = tdkFormValue(req.body, "limit_v_min");
        const String vmax = tdkFormValue(req.body, "limit_v_max");
        const String imax = tdkFormValue(req.body, "limit_i_max");
        const float fvmin = vmin.length() ? vmin.toFloat() : configManager.getTdkLambdaLimitVMin();
        const float fvmax = vmax.length() ? vmax.toFloat() : configManager.getTdkLambdaLimitVMax();
        const float fimax = imax.length() ? imax.toFloat() : configManager.getTdkLambdaLimitIMax();
        configManager.setTdkLambdaExtras(addr, inj, lim, fvmin, fvmax, fimax);
        tdkLambdaSetAddress((uint8_t)addr);
        tdkLambdaSetInject(inj);
        tdkLambdaSetLimits(fvmin, fvmax, fimax, lim);
    }

    const String priceS = tdkFormValue(req.body, "kwh_price");
    if (priceS.length()) tdkLambdaSetKwhPrice(priceS.toFloat());

    // --- endurance run: hour target, run name and start/stop/reset ---------
    // start: stamps the wall clock (needs NTP) and reserves the CSV name; stop:
    // writes the last partial day and clears the start; reset: starts a new run.
    const String endHS    = tdkFormValue(req.body, "endurance_target_h");
    const String endAct   = tdkFormValue(req.body, "endurance_action");
    const String endLabel = tdkFormValue(req.body, "endurance_label");
    if (endHS.length() || endAct.length()) {
        int  target = endHS.length() ? endHS.toInt() : configManager.getTdkLambdaEnduranceTargetH();
        long start  = configManager.getTdkLambdaEnduranceStartTs();
        String label = configManager.getTdkLambdaEnduranceLabel();
        if (endLabel.length()) label = endLabel;

        if (endAct == F("stop")) {
            if (start > 0) (void)tdkEnduranceFinalize(start, (long)time(nullptr));
            start = 0;
            label = configManager.getTdkLambdaEnduranceLabel();   // keep the run's own name
        } else if (endAct == F("start") && start != 0) {
            // Already running: the name of a run cannot change halfway.
            label = configManager.getTdkLambdaEnduranceLabel();
        } else if (endAct == F("start") || endAct == F("reset")) {
            const char* why = nullptr;
            if (!tdkEnduranceCanStart(label.c_str(), label.length(), &why)) {
                String j = F("{\"success\":false,\"error\":\"");
                j += (why && why[0]) ? why : "cannot start the endurance run";
                j += F("\"}");
                res.sendJson(j);
                return;
            }
            start = (long)time(nullptr);
        } else {
            label = configManager.getTdkLambdaEnduranceLabel();
        }
        tdkLambdaSetEndurance(target, start, label.c_str());
    }

    // --- safety: listen / allow-write --------------------------------------
    const String listenS = tdkFormValue(req.body, "listen");
    const String allowS  = tdkFormValue(req.body, "allow_write");
    if (listenS.length() || allowS.length()) {
        const bool listenOn = listenS.length() ? tdkTruthy(listenS) : configManager.getTdkLambdaListen();
        const bool allowOn  = allowS.length()  ? tdkTruthy(allowS)  : configManager.getTdkLambdaAllowWrite();
        configManager.setTdkLambdaSafety(listenOn, allowOn);
        tdkLambdaSetListen(listenOn);
    }

    // --- auto-detect toggle ------------------------------------------------
    const String autoS = tdkFormValue(req.body, "auto_map");
    if (autoS.length()) {
        const bool autoOn = tdkTruthy(autoS);
        configManager.setTdkLambdaAutoMap(autoOn);
        tdkLambdaSetAutoMap(autoOn);
    }

    // --- module switch -----------------------------------------------------
    const String enabledS = tdkFormValue(req.body, "enabled");
    if (enabledS.length()) {
        const bool on = tdkTruthy(enabledS);
        configManager.setTdkLambdaEnabled(on);
        tdkLambdaSetEnabled(on);
#if ENABLE_RS232 == 1
        // The page switch is the same decision as the /rs232 registry: one owner.
        if (on) {
            if (!rs232ModuleIsActive(RS232_MOD_TDK)) rs232ModulesActivate(RS232_MOD_TDK);
        } else if (rs232ModuleIsActive(RS232_MOD_TDK)) {
            rs232ModulesDeactivate();
        }
#endif
    }

    // --- polling / CSV -----------------------------------------------------
    const String pollS   = tdkFormValue(req.body, "poll");
    const String pollSec = tdkFormValue(req.body, "poll_s");
    const String csvS    = tdkFormValue(req.body, "csv");
    const String fmtS    = tdkFormValue(req.body, "format");
    // A partial POST must not reset what it does not mention: saving only the
    // format used to switch polling and CSV off (empty string is falsy).
    const bool poll = pollS.length() ? tdkTruthy(pollS) : configManager.getTdkLambdaPoll();
    const int  sec  = pollSec.length() ? pollSec.toInt() : configManager.getTdkLambdaPollSec();
    const bool csv  = csvS.length() ? tdkTruthy(csvS) : configManager.getTdkLambdaCsv();
    const String fmt = fmtS.length()
        ? ((fmtS == "table") ? String("table") : String("sensor"))
        : (configManager.getTdkLambdaCsvFormat() ? String("sensor") : String("table"));
    const String everyS = tdkFormValue(req.body, "csv_every");
    if (everyS.length()) {
        int n = everyS.toInt();
        if (n < 1) n = 1;
        if (n > 60) n = 60;
        configManager.setTdkLambdaCsvEvery(n);
        tdkLambdaSetCsvEvery((uint16_t)n);
    }

    if (pollS.length() || pollSec.length() || csvS.length() || fmtS.length()) {
        configManager.setTdkLambda(poll, sec, csv, fmt);
        tdkLambdaSetPoll(poll, (uint32_t)((sec < 60 ? 60 : (sec > 3600 ? 3600 : sec))) * 1000UL);
        tdkLambdaSetCsvFormat(fmt == "sensor");
        tdkLambdaSetCsv(csv);
    }

    // --- device profile (optional fields) ----------------------------------
    const String pMode = tdkFormValue(req.body, "mode");
    const String pV    = tdkFormValue(req.body, "cmd_v");
    const String pI    = tdkFormValue(req.body, "cmd_i");
    const String pSt   = tdkFormValue(req.body, "cmd_state");
    const String pMap  = tdkFormValue(req.body, "map");
    if (pMode.length() || pV.length() || pI.length() || pSt.length() || pMap.length()) {
        const String mode = pMode.length() ? pMode : configManager.getTdkLambdaMode();
        const String cmdV = pV.length()    ? pV    : configManager.getTdkLambdaCmdV();
        const String cmdI = pI.length()    ? pI    : configManager.getTdkLambdaCmdI();
        const String cmdS = pSt.length()   ? pSt   : configManager.getTdkLambdaCmdState();
        const String map  = pMap.length()  ? pMap  : configManager.getTdkLambdaMap();
        const String sv = tdkFormValue(req.body, "scale_v");
        const String si = tdkFormValue(req.body, "scale_i");
        const String ov = tdkFormValue(req.body, "off_v");
        const String oi = tdkFormValue(req.body, "off_i");
        const float fsv = sv.length() ? sv.toFloat() : configManager.getTdkLambdaScaleV();
        const float fsi = si.length() ? si.toFloat() : configManager.getTdkLambdaScaleI();
        const float fov = ov.length() ? ov.toFloat() : configManager.getTdkLambdaOffV();
        const float foi = oi.length() ? oi.toFloat() : configManager.getTdkLambdaOffI();
        configManager.setTdkLambdaProfile(mode, cmdV, cmdI, cmdS, map, fsv, fsi, fov, foi);
        tdkLambdaApplyProfile(mode.c_str(), cmdV.c_str(), cmdI.c_str(), cmdS.c_str(),
                              map.c_str(), fsv, fsi, fov, foi);
    }

    // --- unit rating (used by the layout detection, never to clamp readings) --
    const String rateVS = tdkFormValue(req.body, "rate_v");
    const String rateIS = tdkFormValue(req.body, "rate_i");
    if (rateVS.length() || rateIS.length()) {
        const float rv = rateVS.length() ? rateVS.toFloat() : configManager.getTdkLambdaRateV();
        const float ri = rateIS.length() ? rateIS.toFloat() : configManager.getTdkLambdaRateI();
        if (rv > 0.0f && rv <= 2000.0f && ri > 0.0f && ri <= 5000.0f) {
            configManager.setTdkLambdaRates(rv, ri);
            tdkLambdaSetRates(rv, ri);
        }
    }

    // Persist now: every control on this page is a saved choice, and a reboot
    // right after a click must keep it. The section has its own file
    // (/config/tdklambda.json), so this is a small synchronous write.
    configManager.saveSection("tdklambda");

    String j;
    j.reserve(160);
    j += F("{\"success\":true");
    j += F(",\"poll\":");    j += poll ? F("true") : F("false");
    j += F(",\"poll_s\":");  j += String(sec);
    j += F(",\"csv\":");     j += csv ? F("true") : F("false");
    j += F(",\"format\":\""); j += fmt; j += '"';
    j += F(",\"csv_every\":"); j += String(configManager.getTdkLambdaCsvEvery());
    j += F("}");
    res.sendJson(j);
#else
    (void)req;
    res.code = 503;
    res.sendJson(F("{\"success\":false,\"message\":\"module disabled\"}"));
#endif
}

void handleTdkLambdaCsvFlushPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_TDK_LAMBDA == 1
    const bool ok = tdkLambdaCsvFlushNow();
    res.sendJson(ok ? F("{\"success\":true,\"message\":\"flushed\"}")
                    : F("{\"success\":false,\"message\":\"write failed (SD/flash)\"}"));
#else
    res.code = 503;
    res.sendJson(F("{\"success\":false,\"message\":\"module disabled\"}"));
#endif
}

void handleTdkLambdaSamplesGet(HttpRequest& req, HttpResponse& res) {
#if ENABLE_TDK_LAMBDA == 1
    int want = 60;
    const int q = req.query.indexOf("n=");
    if (q >= 0) want = req.query.substring(q + 2).toInt();
    if (want < 2) want = 2;
    if (want > TDK_SAMPLES_MAX) want = TDK_SAMPLES_MAX;   // 4 h at 1/min

    // Static, not stack/heap: the ring is copied here and freed with the TU.
    static TdkSample samples[TDK_SAMPLES_MAX];
    const uint16_t n = tdkLambdaCopySamples(samples, (uint16_t)want);
    const uint32_t now = millis();
    String j;
    j.reserve(64 + n * 26);
    j += F("{\"success\":true,\"samples\":[");
    for (uint16_t i = 0; i < n; ++i) {
        if (i) j += ',';
        j += '['; j += String((now - samples[i].ts) / 1000UL);
        j += ','; j += String(samples[i].v, 2);
        j += ','; j += String(samples[i].i, 3);
        j += ']';
    }
    j += F("]}");
    res.sendJson(j);
#else
    (void)req;
    res.sendJson(F("{\"success\":false,\"samples\":[]}"));
#endif
}

void handleTdkLambdaCsvGet(HttpRequest& req, HttpResponse& res) {
#if ENABLE_TDK_LAMBDA == 1
    // The rows wait in the module's RAM buffer until the configured window:
    // flush first so a download carries everything up to now (no-op when empty).
    (void)tdkLambdaCsvFlushNow();

    // Last-5-days window (owner 2026-12-07): ?date=DD-MM-YYYY must be today or
    // one of the 4 previous days; older files go through the file explorer.
    // Server-side whitelist — the page offering the slots is not the guard.
    // GET params arrive in req.query (the dispatcher only puts form params in
    // req.body for POST/PUT/PATCH/DELETE); fall back to body for robustness.
    String day = tdkFormValue(req.query, "date");
    if (!day.length()) day = tdkFormValue(req.body, "date");
    String suffix = String(csvDateSuffixAgo(0));
    if (day.length()) {
        // Whitelist = the 5 most recent EXISTING day files (same walk the page
        // offers). Anything else belongs to the SD file explorer.
        String recent[5];
        uint8_t nRecent = tdkLambdaCsvRecentSuffixes(recent, 5);
        bool okDay = false;
        for (uint8_t i = 0; i < nRecent; i++) {
            if (day == recent[i]) { okDay = true; suffix = day; break; }
        }
        if (!okDay) {
            res.send(400, "application/json",
                     F("{\"success\":false,\"message\":\"only the 5 most recent CSV files can be downloaded — use /files for older days\"}"));
            return;
        }
    }
    const String path = day.length() ? csvPathForSuffix(suffix) : tdkLambdaCsvPath();
    const size_t kMaxCsvBytes = 1024UL * 1024UL;   // a full day at 1/min fits

    File f;
    bool lockedSd = false, lockedFs = false;
    if (sdcardShouldUseSD()) {
#if ENABLE_SDCARD==1
        if (sdMutexLock(pdMS_TO_TICKS(1500))) {
            f = SD_MMC.open(path.c_str(), FILE_READ);
            lockedSd = true;
        }
#endif
    } else {
#if ENABLE_FILESYSTEM==1
        if (lfsMutexLock(pdMS_TO_TICKS(2000))) {
            // The LittleFS mirror stores the SD tree under /data (storage_paths.h):
            // the raw /<sys>/... path 404s without the mapping (download bug on
            // SD-less boards, 2026-12-07).
            f = LittleFS.open(storageOnLittleFs(path).c_str(), FILE_READ);
            lockedFs = true;
        }
#endif
    }

    const size_t fileSize = (f && !f.isDirectory()) ? (size_t)f.size() : 0;
    if (fileSize == 0) {
        if (f) f.close();
#if ENABLE_SDCARD==1
        if (lockedSd) sdMutexUnlock();
#endif
#if ENABLE_FILESYSTEM==1
        if (lockedFs) { extern void lfsMutexUnlock(); lfsMutexUnlock(); }
#endif
        res.code = 404;
        res.sendJson(F("{\"success\":false,\"message\":\"no CSV for today yet\"}"));
        return;
    }

    // One PSRAM buffer (internal RAM only as a last resort, capped): never a
    // 200 KB+ String on the heap.
    size_t want = (fileSize > kMaxCsvBytes) ? kMaxCsvBytes : fileSize;
    uint8_t* buf = (uint8_t*)heap_caps_malloc(want + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) {
        want = (want > (256UL * 1024UL)) ? (256UL * 1024UL) : want;
        buf = (uint8_t*)heap_caps_malloc(want + 1, MALLOC_CAP_8BIT);
    }
    if (!buf) {
        if (f) f.close();
#if ENABLE_SDCARD==1
        if (lockedSd) sdMutexUnlock();
#endif
#if ENABLE_FILESYSTEM==1
        if (lockedFs) { extern void lfsMutexUnlock(); lfsMutexUnlock(); }
#endif
        res.code = 503;
        res.sendJson(F("{\"success\":false,\"message\":\"not enough memory for the CSV\"}"));
        return;
    }

    size_t got = 0;
    while (got < want && f.available()) {
        const int n = f.read(buf + got, want - got);
        if (n <= 0) break;
        got += (size_t)n;
        esp_task_wdt_reset();
    }
    f.close();
#if ENABLE_SDCARD==1
    if (lockedSd) sdMutexUnlock();
#endif
#if ENABLE_FILESYSTEM==1
    if (lockedFs) { extern void lfsMutexUnlock(); lfsMutexUnlock(); }
#endif

    if (got == 0) {
        heap_caps_free(buf);
        res.code = 404;
        res.sendJson(F("{\"success\":false,\"message\":\"no CSV for today yet\"}"));
        return;
    }

    // Truncated (beyond the cap or short of memory): end on a line boundary so
    // the last row is never half a row, and say so on the monitor.
    if (got < fileSize) {
        size_t cut = got;
        while (cut > 0 && buf[cut - 1] != '\n') --cut;
        if (cut > 0) got = cut;
        char msg[96];
        snprintf(msg, sizeof(msg), "CSV download truncated: %u of %u bytes",
                 (unsigned)got, (unsigned)fileSize);
        sendVirtualMessage(String(F("[TDK] ")) + msg, 1, true, false);
    }

    res.code = 200;
    res.contentType = F("text/csv");
    res.isBinary = true;
    res.binaryData = buf;
    res.binaryLen = got;
    res.freeFn = [](const uint8_t* p) { heap_caps_free((void*)p); };
#else
    res.code = 503;
    res.sendJson(F("{\"success\":false,\"message\":\"module disabled\"}"));
#endif
}

void handleTdkLambdaSelfTestPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_TDK_LAMBDA == 1
    if (configManager.getTdkLambdaListen()) {
        res.code = 409;
        res.sendJson(F("{\"success\":false,\"message\":\"listen mode: the line test needs TX\"}"));
        return;
    }
    if (!tdkLambdaStartSelfTest()) {
        res.code = 409;
        res.sendJson(F("{\"success\":false,\"message\":\"a line test is already running\"}"));
        return;
    }
    res.sendJson(F("{\"success\":true,\"running\":true}"));
#else
    res.code = 503;
    res.sendJson(F("{\"success\":false,\"message\":\"module disabled\"}"));
#endif
}

void handleTdkLambdaRs232DefaultsPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_TDK_LAMBDA == 1
#if ENABLE_RS232 == 1
    // The link the module documents for a Genesys: 9600 8N1, no flow control,
    // 1.5 s read timeout, pins not inverted. Written to the RS232 section (the
    // same one /rs232 edits) and applied to the live port immediately.
    configManager.setRs232BaudrateIndex(3);        // 9600 in RS232_BAUDRATES
    configManager.setRs232DataBits(8);
    configManager.setRs232Parity("none");
    configManager.setRs232StopBits(1);
    configManager.setRs232UseXonXoff(false);
    configManager.setRs232ReadTimeoutMs(1500);
    configManager.setRs232InvertPins(false);
    configManager.setRs232Enabled(true);

    rs232_baudrate_index = 3;
    rs232_data_bits = 8;
    rs232_parity = "none";
    rs232_stop_bits = 1;
    rs232_read_timeout_ms = 1500;
    rs232_enabled = true;
    rs232_invert_pins = false;
    setRS232BaudrateByIndex(3);
    applyRS232Config();
    configManager.markDirtyAndScheduleSave();
    const bool saved = configManager.saveSection("rs232");
    tdkLambdaSetEnabled(true);                     // the link only makes sense on

    String j;
    j.reserve(200);
    j += F("{\"success\":true");
    j += F(",\"saved\":");   j += saved ? F("true") : F("false");
    j += F(",\"baudrate\":"); j += String(rs232_baudrate);
    j += F(",\"frame\":\"8N1\",\"flow\":\"off\",\"timeout_ms\":1500");
    j += F(",\"message\":\"RS232 set to 9600 8N1, no flow, 1.5 s (saved)\""); 
    j += F("}");
    res.sendJson(j);
#else
    res.code = 409;
    res.sendJson(F("{\"success\":false,\"message\":\"this pack has no RS232 port\"}"));
#endif
#else
    res.code = 503;
    res.sendJson(F("{\"success\":false,\"message\":\"module disabled\"}"));
#endif
}

// ========== Program sequencer ================================================
// GET  /api/tdk-program        -> {success, exists, program}
// POST /api/tdk-program        -> {"program":{...}} (or the bare object): validate
//                                 against the unit rating, persist, replace
// POST /api/tdk-program-start  -> run the saved program (409 with the reason)
// POST /api/tdk-program-stop   -> abort now (OUT 0 when the program says so)
void handleTdkProgramGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_TDK_LAMBDA == 1
    const String pj = tdkLambdaProgramGetJson();
    String j;
    j.reserve(pj.length() + 64);
    j += F("{\"success\":true,\"exists\":");
    j += pj.isEmpty() ? F("false") : F("true");
    j += F(",\"program\":");
    if (pj.isEmpty()) j += F("null"); else j += pj;
    j += F("}");
    res.sendJson(j);
#else
    res.code = 503;
    res.sendJson(F("{\"success\":false,\"message\":\"module disabled\"}"));
#endif
}

void handleTdkProgramPost(HttpRequest& req, HttpResponse& res) {
#if ENABLE_TDK_LAMBDA == 1
    String body = req.body;
    body.trim();
    if (body.isEmpty()) {
        res.code = 400;
        res.sendJson(F("{\"success\":false,\"message\":\"missing program\"}"));
        return;
    }
    String progJson;
    if (body.startsWith("{")) {
        SpiRamJsonDocument doc(4096);
        if (deserializeJson(doc, body) != DeserializationError::Ok) {
            res.code = 400;
            res.sendJson(F("{\"success\":false,\"message\":\"program JSON is not valid\"}"));
            return;
        }
        if (doc["clear"] | false) {
            tdkLambdaProgramClear();
            res.sendJson(F("{\"success\":true,\"message\":\"program cleared\"}"));
            return;
        }
        JsonVariant pv = doc["program"];
        if (pv.isNull()) pv = doc.as<JsonVariant>();   // accept the bare program too
        serializeJson(pv, progJson);
    } else {
        progJson = tdkFormValue(body, "program");
    }
    progJson.trim();
    if (progJson.isEmpty() || progJson == "null") {
        res.code = 400;
        res.sendJson(F("{\"success\":false,\"message\":\"missing program\"}"));
        return;
    }
    char err[64];
    if (!tdkLambdaProgramSetJson(progJson, err, sizeof(err))) {
        res.code = 400;
        String j = F("{\"success\":false,\"message\":\"");
        j += tdkJsonEscape(err);
        j += F("\"}");
        res.sendJson(j);
        return;
    }
    res.sendJson(F("{\"success\":true,\"message\":\"program saved\"}"));
#else
    (void)req;
    res.code = 503;
    res.sendJson(F("{\"success\":false,\"message\":\"module disabled\"}"));
#endif
}

void handleTdkProgramStartPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_TDK_LAMBDA == 1
    char err[64];
    if (!tdkLambdaProgramStart(err, sizeof(err))) {
        res.code = 409;
        String j = F("{\"success\":false,\"message\":\"");
        j += tdkJsonEscape(err);
        j += F("\"}");
        res.sendJson(j);
        return;
    }
    res.sendJson(F("{\"success\":true,\"message\":\"program started\"}"));
#else
    res.code = 503;
    res.sendJson(F("{\"success\":false,\"message\":\"module disabled\"}"));
#endif
}

void handleTdkProgramStopPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_TDK_LAMBDA == 1
    tdkLambdaProgramStop("stopped by user");
    res.sendJson(F("{\"success\":true,\"message\":\"stop requested\"}"));
#else
    res.code = 503;
    res.sendJson(F("{\"success\":false,\"message\":\"module disabled\"}"));
#endif
}
