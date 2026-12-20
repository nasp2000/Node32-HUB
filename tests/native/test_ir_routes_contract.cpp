// test_ir_routes_contract.cpp — static contract for /api/ir routes and page.
// Ensures IR API surface exists and handlers keep JSON/validation guards.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cstdio>
#include <string>

#ifndef SRC_DIR_PATH
#define SRC_DIR_PATH "../../chatgpt/src"
#endif

static std::string readSrc(const char* rel) {
    std::string path = std::string(SRC_DIR_PATH) + "/" + rel;
    FILE* f = fopen(path.c_str(), "rb");
    REQUIRE_MESSAGE(f != nullptr, "cannot read " << path);
    std::string out; char buf[4096]; size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

static bool has(const std::string& s, const char* needle) {
    return s.find(needle) != std::string::npos;
}

TEST_CASE("IR routes register page and API endpoints") {
    std::string r = readSrc("webpages/routes/web_routes_ir.cpp");
    CHECK(has(r, "registerPageGet(\"/ir\""));
    CHECK(has(r, "\"/api/ir/status\""));
    CHECK(has(r, "\"/api/ir/config\""));
    CHECK(has(r, "\"/api/ir/ac/send\""));
    CHECK(has(r, "\"/api/ir/learn/start\""));
    CHECK(has(r, "\"/api/ir/learn/stop\""));
    CHECK(has(r, "\"/api/ir/learn/save\""));
    CHECK(has(r, "\"/api/ir/schedule/next\""));
    CHECK(has(r, "handleIrStatusGet"));
    CHECK(has(r, "handleIrConfigPost"));
}

TEST_CASE("IR handler has validation and atomic save") {
    std::string h = readSrc("webpages/handlers_unified/ir_handler.cpp");
    CHECK(has(h, "deserializeJson"));
    CHECK(has(h, "invalid json"));
    CHECK(has(h, "IrConfigStore::saveAtomic"));
    CHECK(has(h, "IrAc::validState"));
    CHECK(has(h, "sendBadRequest"));
    CHECK(has(h, "IR_CONFIG_DEFAULT_PATH"));
    CHECK(has(h, "res.code = 400"));
    CHECK(has(h, "res.code = 500"));
}

TEST_CASE("IR page asset has tabs and data-i18n") {
    std::string p = readSrc("webpages/assets/page_ir_asset.h");
    CHECK(has(p, "data-tab='room'"));
    CHECK(has(p, "data-tab='program'"));
    CHECK(has(p, "data-tab='profiles'"));
    CHECK(has(p, "data-tab='calendar'"));
    CHECK(has(p, "data-tab='calendar'"));
    CHECK(has(p, "data-i18n='irPageTitle'"));
    CHECK(has(p, "data-i18n='irBtnSave'"));
    CHECK(has(p, "/api/ir/status"));
    CHECK(has(p, "/api/ir/ac/send"));
}

TEST_CASE("IR integration hooks: CSV sink, RX line, runtime tick and EMAILDAY") {
    std::string sink = readSrc("ir_log_sink.cpp");
    CHECK(has(sink, "modbusCsvAppendRowsForDay"));
    CHECK(has(sink, "\"IR\""));
    CHECK(has(sink, "[IR]"));
    CHECK(has(sink, "injectDataToRXBuffer"));

    std::string runtime = readSrc("ir_runtime.cpp");
    CHECK(has(runtime, "irLogPublish"));
    CHECK(has(runtime, "kActionSample"));
    CHECK(has(runtime, "kActionManual"));
    CHECK(has(runtime, "kActionError"));

    std::string loop = readSrc("loop_impl.h");
    CHECK(has(loop, "ir_runtime.h"));
    CHECK(has(loop, "irRuntimeTick();"));

    std::string handler = readSrc("webpages/handlers_unified/ir_handler.cpp");
    CHECK(has(handler, "ir_runtime.h"));
    CHECK(has(handler, "irRuntimeNoteAction"));

    std::string report = readSrc("ir_report.h");
    CHECK(has(report, "IrLog::buildReportLine"));
    CHECK(has(report, "dayDataFile(sys, \"IR\""));

    std::string cmd = readSrc("command_executor.cpp");
    CHECK(has(cmd, "ir_report.h"));
    CHECK(has(cmd, "irDayReportBuild"));

    std::string csvh = readSrc("modbus_csv.h");
    CHECK(has(csvh, "ENABLE_MODBUS==1 || ENABLE_IR_CLIMATE==1"));
}

TEST_CASE("IR scheduling: config API persists schedule and runtime executes transitions") {
    std::string h = readSrc("webpages/handlers_unified/ir_handler.cpp");
    CHECK(has(h, "parseScheduleJson"));
    CHECK(has(h, "irRuntimeReloadConfig"));
    CHECK(has(h, "schedule"));
    CHECK(has(h, "invalid schedule"));

    std::string rt = readSrc("ir_runtime.cpp");
    CHECK(has(rt, "IrRunner::step"));
    CHECK(has(rt, "IrTx::sendRaw"));
    CHECK(has(rt, "irRuntimePollSchedule"));
    CHECK(has(rt, "kActionSchedule"));
    CHECK(has(rt, "kActionOff"));

    std::string cfgc = readSrc("ir_config.cpp");
    CHECK(has(cfgc, "parseScheduleJson"));
}

TEST_CASE("IR completeness: next_event, next 10, municipal holidays, control runtime and schedule UI") {
    std::string h = readSrc("webpages/handlers_unified/ir_handler.cpp");
    CHECK(has(h, "next_event"));
    CHECK(has(h, "nextTransitions(cfg.schedule, nowLocal, 10)"));
    CHECK(has(h, "municipalHolidays"));
    CHECK(has(h, "irNowLocalTime"));

    std::string rt = readSrc("ir_runtime.cpp");
    CHECK(has(rt, "ir_control.h"));
    CHECK(has(rt, "IrControl::decide"));
    CHECK(has(rt, "s_ctrlMem"));
    CHECK(has(rt, "minOnS = 180"));
    CHECK(has(rt, "minOffS = 180"));

    std::string page = readSrc("webpages/assets/page_ir_asset.h");
    CHECK(has(page, "</div>\n  <div id='tab-calendar' class='tab-panel'>"));
    CHECK(has(page, "id='irBrandConfig'"));
    CHECK(has(page, ".ir-cal button.d{"));
    CHECK(has(page, "color:#f8fafc"));
    CHECK(has(page, "input::-webkit-calendar-picker-indicator{filter:invert(1)"));
    CHECK_FALSE(has(page, "id='irHaierEn'"));
    CHECK_FALSE(has(page, "id='irBekoEn'"));
    CHECK_FALSE(has(page, "id='irActiveBrand'"));
    CHECK_FALSE(has(page, "href='/ir-config'"));
    CHECK(has(page, "irRoomTitle'>Room</h3>"));
    CHECK_FALSE(has(page, "🏠 Room"));
    CHECK(has(page, "id='irWeeklyBody'"));
    CHECK(has(page, "id='irCalEvents'"));
    CHECK(has(page, "id='irCalType'"));
    CHECK(has(page, "id='irSavedProfile'"));
    CHECK(has(page, "id='irCalGrid'"));
    CHECK(has(page, "loadNextEvents"));

    std::string sched = readSrc("ir_schedule.h");
    CHECK(has(sched, "municipalCount"));
    CHECK(has(sched, "isMunicipalHoliday"));
}

TEST_CASE("IR manual override: route, handler, runtime expiry and room UI") {
    std::string r = readSrc("webpages/routes/web_routes_ir.cpp");
    CHECK(has(r, "\"/api/ir/override\""));
    CHECK(has(r, "handleIrOverridePost"));
    std::string h = readSrc("webpages/handlers_unified/ir_handler.cpp");
    CHECK(has(h, "handleIrOverridePost"));
    CHECK(has(h, "irRuntimeSetOverride"));
    CHECK(has(h, "irRuntimeOverrideActive"));
    CHECK(has(h, "override"));
    std::string rt = readSrc("ir_runtime.cpp");
    CHECK(has(rt, "irOverrideStillActive"));
    CHECK(has(rt, "s_overrideDurMs"));
    CHECK(has(rt, "irRuntimeSetOverride"));
    std::string page = readSrc("webpages/assets/page_ir_asset.h");
    CHECK(has(page, "id='irOver30'"));
    CHECK(has(page, "id='irOver60'"));
    CHECK(has(page, "id='irOver120'"));
    CHECK(has(page, "sendOverride"));
}

TEST_CASE("IR control profiles: config persistence, API, UI and base control runtime") {
    std::string cfg = readSrc("ir_config.h");
    CHECK(has(cfg, "kProfileCount = 5"));
    CHECK(has(cfg, "controlEnabled"));
    CHECK(has(cfg, "parseControlJson"));
    std::string ccpp = readSrc("ir_config.cpp");
    CHECK(has(ccpp, "defaultProfile"));
    CHECK(has(ccpp, "parseControlJson"));
    std::string h = readSrc("webpages/handlers_unified/ir_handler.cpp");
    CHECK(has(h, "invalid control"));
    CHECK(has(h, "activeProfile"));
    CHECK(has(h, "\"profiles\""));
    std::string rt = readSrc("ir_runtime.cpp");
    CHECK(has(rt, "s_cfg.controlEnabled"));
    CHECK(has(rt, "s_cfg.profiles[idx]"));
    CHECK(has(rt, "IrLog::kActionAuto"));
    std::string page = readSrc("webpages/assets/page_ir_asset.h");
    CHECK(has(page, "id='irCtlEn'"));
    CHECK(has(page, "id='irProfBody'"));
    CHECK(has(page, "saveProfiles"));
    std::string home = readSrc("webpages/renderers/home_page_renderer.h");
    CHECK(has(home, "href='/ir-config'"));
    CHECK(has(home, "data-i18n='homeIrConfig'"));
    CHECK(has(home, "IR Automation Node"));
}

TEST_CASE("IR adaptive start and weather delta-trends") {
    std::string rt = readSrc("ir_runtime.cpp");
    CHECK(has(rt, "ir_adaptive.h"));
    CHECK(has(rt, "IrAdaptive::observe"));
    CHECK(has(rt, "IrAdaptive::leadMinutes"));
    CHECK(has(rt, "s_cfg.adaptiveMaxMin"));
    CHECK(has(rt, "s_prestartKey"));
    std::string cfg = readSrc("ir_config.cpp");
    CHECK(has(cfg, "adaptiveMaxMin"));
    std::string page = readSrc("webpages/assets/page_ir_asset.h");
    CHECK(has(page, "id='irAdaptiveMax'"));
    std::string wh = readSrc("webpages/handlers_unified/weather_handler.cpp");
    CHECK(has(wh, "temp_30m_c"));
    CHECK(has(wh, "temp_1h_c"));
    CHECK(has(wh, "temp_30m"));
    std::string wp = readSrc("webpages/assets/page_weather_asset.h");
    CHECK(has(wp, "id='wTrend30'"));
    CHECK(has(wp, "id='wTrend60'"));
}


TEST_CASE("IR split: /ir serves climate config, /ir-config serves shared learning") {
    std::string r = readSrc("webpages/routes/web_routes_ir.cpp");
    CHECK(has(r, "registerPageGet(\"/ir\""));
    CHECK(has(r, "registerPageGet(\"/ir-config\""));
    CHECK(has(r, "streamIrPageToPrint"));
    CHECK(has(r, "streamIrConfigPageToPrint"));
    CHECK(has(r, "\"/api/ir/remotes\""));
    CHECK(has(r, "\"/api/ir/holidays\""));
    std::string cfg = readSrc("webpages/assets/page_ir_config_asset.h");
    CHECK(has(cfg, "PAGE_IR_CONFIG"));
    CHECK(has(cfg, "irLearnProfileLbl"));
    CHECK(has(cfg, "irRemBody"));
    CHECK(has(cfg, "id='irLearnSave'"));
    CHECK(has(cfg, "id='irRemSave'"));
    CHECK_FALSE(has(cfg, "id='irCfgSave'"));
    CHECK(has(cfg, "id='irLearnBtn' type='text'"));
    CHECK_FALSE(has(cfg, "href='/ir'"));
    std::string lrn = readSrc("ir_learning.cpp");
    CHECK(has(lrn, "validButton"));
    std::string h = readSrc("webpages/handlers_unified/ir_handler.cpp");
    CHECK(has(h, "class IrCfgHolder"));
    CHECK(has(h, "ps_malloc(sizeof(IrConfigStore::IrConfig))"));
    CHECK_FALSE(has(h, "IrConfigStore::IrConfig cfg;"));
    std::string cfgc = readSrc("ir_config.cpp");
    CHECK(has(cfgc, "IrConfig& cfg = out;"));
    CHECK_FALSE(has(cfgc, "    IrConfig cfg;"));
    CHECK(has(readSrc("ir_learning.h"), "kMaxButtonLen = 32"));
    std::string clim = readSrc("webpages/assets/page_ir_asset.h");
    CHECK(has(clim, "irSavedProfile"));
    CHECK_FALSE(has(clim, "tab-acir"));
    std::string wp = readSrc("webpages/assets/page_weather_asset.h");
    CHECK(has(wp, "wOutTemp"));
    CHECK_FALSE(has(wp, "csv"));
}


TEST_CASE("SmartIR import endpoints, separate storage and pack has no OLED") {
    std::string r = readSrc("webpages/routes/web_routes_ir.cpp");
    CHECK(has(r, "\"/api/ir/smartir\""));
    CHECK(has(r, "\"/api/ir/smartir/import\""));
    CHECK(has(r, "\"/api/ir/smartir/delete\""));
    CHECK(has(r, "\"/api/ir/smartir/send\""));
    std::string h = readSrc("webpages/handlers_unified/ir_handler.cpp");
    CHECK(has(h, "ir_smartir.h"));
    CHECK(has(h, "/config/ir_smartir/"));
    CHECK(has(h, "IrSmartIr::parseMeta"));
    CHECK(has(h, "IrSmartIr::findCommand"));
    CHECK(has(h, "IrSmartIr::decodeBroadlink"));
    CHECK(has(h, "DeserializationOption::Filter(filter)"));
    CHECK(has(h, "http.useHTTP10(true)"));
    CHECK(has(h, "SpiRamJsonDocument src(32768)"));
    CHECK(has(h, "kIrSmartIrMaxJson = 2000000"));
    CHECK(has(h, "type != \"media_player\""));
    CHECK(has(h, "url.indexOf(\"/media_player/\") >= 0"));
    CHECK(has(h, "findFlatCommand(payload.c_str(), payload.length(), \"on\", b64)"));
    std::string cfg = readSrc("webpages/assets/page_ir_config_asset.h");
    CHECK(has(cfg, "irSmartBody"));
    CHECK(has(cfg, "irSmartImport"));
    std::string page = readSrc("webpages/assets/page_ir_asset.h");
    CHECK(has(page, "irSmartProfile"));
    CHECK(has(page, "/api/ir/smartir/send"));
    std::string pin = readSrc("../../PINOUT.html");
    CHECK_FALSE(has(pin, "OLED SDA/SCL (optional)"));
}
