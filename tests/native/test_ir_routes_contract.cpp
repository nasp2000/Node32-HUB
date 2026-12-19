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
    CHECK(has(p, "data-tab='acir'"));
    CHECK(has(p, "data-tab='calendar'"));
    CHECK(has(p, "data-i18n='irPageTitle'"));
    CHECK(has(p, "data-i18n='irBtnSave'"));
    CHECK(has(p, "/api/ir/status"));
    CHECK(has(p, "/api/ir/ac/send"));
}
