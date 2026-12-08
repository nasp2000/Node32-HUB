// test_modbus_page_contract.cpp — TCP editor markup/wiring contract.
//
// The page is one PROGMEM blob whose fields are read by id from JS: a renamed
// id or a field the collect step does not read silently sends the wrong config
// (the TCP unit ID used to be hardcoded to 1 with no input at all).
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <Arduino.h>

#include "webpages/assets/page_modbus_asset.h"

#include <string>

namespace {

std::string tcpPage() { return std::string(PAGE_MODBUS_TCP); }

bool has(const std::string& hay, const std::string& needle) {
    return hay.find(needle) != std::string::npos;
}

} // namespace

TEST_CASE("TCP device row exposes a unit ID field") {
    const std::string page = tcpPage();
    CHECK(has(page, "Unit ID"));
    CHECK(has(page, "'_sid\" value=\"'+(d.slaveId||1)"));
    CHECK(has(page, "min=\"1\" max=\"255\""));
}

TEST_CASE("the unit ID field is the one the form sends") {
    const std::string page = tcpPage();
    CHECK(has(page, "slaveId:parseInt(_gv('d_'+di+'_sid'))||1"));
    // A hardcoded 1 here would drop whatever the operator typed.
    CHECK(has(page, "tcpHost:_gv('d_'+di+'_host')"));
}

TEST_CASE("register cap matches MODBUS_MAX_REGISTERS") {
    const std::string page = tcpPage();
    CHECK(has(page, "regs.length>=32"));
    CHECK(!has(page, "regs.length>=16"));
}

TEST_CASE("the RTU entries carry the class the renderer hides in TCP-only builds") {
    const std::string page = tcpPage();
    CHECK(has(page, "class='mb-rtu'"));
    CHECK(has(page, "class='mb-rtu-sep'"));
    CHECK(has(page, "href='/modbus-rtu'"));
}

TEST_CASE("the live page marks both RTU links (nav + empty state)") {
    const std::string page = std::string(PAGE_MODBUS_LIVE);
    CHECK(has(page, "class='mb-rtu'"));
    CHECK(has(page, "class='mb-rtu-sep'"));
    CHECK(has(page, "class=\"mb-rtu\" href=\"/modbus-rtu\""));
}

TEST_CASE("TCP page still starts from the shared shell") {
    const std::string page = tcpPage();
    CHECK(has(page, "class='page"));
    CHECK(has(page, "class='wrap'"));
    CHECK(has(page, "href='/'"));
}
