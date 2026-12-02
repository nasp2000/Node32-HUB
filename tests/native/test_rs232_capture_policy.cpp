#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// ONE .csv per port (T52 follow-up / UID368): when a module owns the UART and
// writes its own standard day CSV, the passive capture must not add a second
// file with the same bytes and no columns.
#include "Arduino.h"
#include "rs232_capture_policy.h"
#include "rs232_modules.h" // rs232ModuleFileTag (pure)

TEST_CASE("a module that owns the port and writes its CSV suppresses the capture") {
    CHECK(rs232CaptureKeepsDayFile(true, true) == false);
}

TEST_CASE("the capture stays when nobody else writes a day CSV") {
    CHECK(rs232CaptureKeepsDayFile(true, false) == true);   // module owns, CSV off
    CHECK(rs232CaptureKeepsDayFile(false, false) == true);  // plain RS232/Amada/IPG
    CHECK(rs232CaptureKeepsDayFile(false, true) == true);   // never both flags by accident
}

TEST_CASE("the day file carries the module name") {
    // One .csv per module: the tag is the file prefix (TDK_/AMADA_/IPG_/RAMBOX_).
    CHECK(String(rs232ModuleFileTag(RS232_MOD_TDK)) == String("TDK"));
    CHECK(String(rs232ModuleFileTag(RS232_MOD_STRUCTURES)) == String("AMADA"));
    CHECK(String(rs232ModuleFileTag(RS232_MOD_IPG)) == String("IPG"));
    CHECK(String(rs232ModuleFileTag(RS232_MOD_RAMBOX)) == String("RAMBOX"));
    CHECK(String(rs232ModuleFileTag(RS232_MOD_NONE)) == String(""));
}
