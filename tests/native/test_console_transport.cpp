#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Compiles the production header directly (pure, zero ESP32 deps).
#include "../../chatgpt/src/console_transport.h"

TEST_CASE("console: UART0, Telnet and web always carry commands") {
    for (int p4 = 0; p4 <= 1; p4++) {
        CHECK(consoleAllowsCommands(CONSOLE_TRANSPORT_UART0, p4 != 0) == true);
        CHECK(consoleAllowsCommands(CONSOLE_TRANSPORT_TELNET, p4 != 0) == true);
        CHECK(consoleAllowsCommands(CONSOLE_TRANSPORT_WEB, p4 != 0) == true);
    }
}

TEST_CASE("console: P4 USB-Serial/JTAG is output-only") {
    // The RMW FIFO loses an RX byte per TX byte on the P4: never a command path.
    CHECK(consoleAllowsCommands(CONSOLE_TRANSPORT_USB_SERIAL_JTAG, true) == false);
    // Other targets have the direct-store LL, so it stays usable there.
    CHECK(consoleAllowsCommands(CONSOLE_TRANSPORT_USB_SERIAL_JTAG, false) == true);
    // An unknown transport is refused (fail closed).
    CHECK(consoleAllowsCommands((ConsoleTransport)99, true) == false);
    CHECK(consoleAllowsCommands((ConsoleTransport)99, false) == false);
}

TEST_CASE("console: Serial maps to UART0 unless CDC-on-boot is set") {
    CHECK(consoleSerialTransport(false) == CONSOLE_TRANSPORT_UART0);
    CHECK(consoleSerialTransport(true) == CONSOLE_TRANSPORT_USB_SERIAL_JTAG);
    // The P4 builds pin CDC-on-boot to 0, so Serial is UART0 there.
    CHECK(consoleAllowsCommands(consoleSerialTransport(false), true) == true);
    CHECK(consoleAllowsCommands(consoleSerialTransport(true), true) == false);
}
