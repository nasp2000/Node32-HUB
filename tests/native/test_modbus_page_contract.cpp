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

TEST_CASE("the TCP page links the charts and not the other Modbus views") {
    const std::string page = tcpPage();
    CHECK(has(page, "href='/sensor-charts'"));
    CHECK(!has(page, "/modbus-live"));
    CHECK(!has(page, "href='/modbus-rtu'"));
}

TEST_CASE("the live page keeps the charts link and drops the RTU cross-link") {
    const std::string page = std::string(PAGE_MODBUS_LIVE);
    CHECK(has(page, "href='/sensor-charts'"));
    CHECK(!has(page, "/modbus-live"));
    CHECK(!has(page, "href='/modbus-rtu'"));
}

TEST_CASE("the TCP page exposes the USB pen support toggle only when the API reports it") {
    const std::string page = tcpPage();
    CHECK(has(page, "id='mb_usb_pen'"));
    CHECK(has(page, "id='mb_usb_pen_row'"));
    CHECK(has(page, "typeof cfg.usb_pen_enabled!=='undefined'"));
    CHECK(has(page, "out.usb_pen_enabled=_gc('mb_usb_pen')"));
}

TEST_CASE("the module switches are plain checkboxes") {
    const std::string page = tcpPage();
    CHECK(has(page, "id='mb_enabled'"));
    CHECK(has(page, "id='mb_tcp_en'"));
    CHECK(!has(page, "mb-state"));
    CHECK(!has(page, "mbBindStates"));
}

TEST_CASE("S7 and Omron devices stay out of the Modbus editor and survive a save") {
    const std::string page = tcpPage();
    CHECK(has(page, "function mbOwnDev(d){var p=(d&&d.protocol)|0;return p!==1&&p!==2;}"));
    CHECK(has(page, "return !!d.isTcp && mbOwnDev(d)"));
    CHECK(has(page, "filter(function(d){return !mbOwnDev(d);})"));
}

TEST_CASE("the live page hides S7 and Omron devices") {
    const std::string live = std::string(PAGE_MODBUS_LIVE);
    CHECK(has(live, "devs=(devs||[]).filter(mbOwnDev)"));
    CHECK(has(live, "function mbOwnDev(d)"));
}

TEST_CASE("the TCP page carries the collapsed connection hint") {
    const std::string page = tcpPage();
    CHECK(has(page, "<details"));
    CHECK(has(page, "data-i18n='mbWhyTitle'"));
    CHECK(has(page, "data-i18n='mbWhy1'"));
}

TEST_CASE("TCP page still starts from the shared shell") {
    const std::string page = tcpPage();
    CHECK(has(page, "class='page"));
    CHECK(has(page, "class='wrap'"));
    CHECK(has(page, "href='/'"));
}
