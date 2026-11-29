#pragma once
// console_transport.h — which console may carry interactive commands (P7 of
// docs/esp32-p4-repos-analise.md).
//
// The P4 USB-Serial/JTAG has one data register for TX and RX, and the ESP-IDF
// 5.5 header our core ships (hal/esp32p4/include/hal/usb_serial_jtag_ll.h)
// writes each TX byte with HAL_FORCE_MODIFY_U32_REG_FIELD -- a read-modify-
// write. A TX byte sent while a byte waits in RX destroys that RX byte (BMDS
// measured it; the S3/C6 LLs store directly).
//
// Our P4 builds keep ARDUINO_USB_CDC_ON_BOOT=0, so Arduino `Serial` is UART0
// (its own FIFO/ISR) and USB-Serial/JTAG is only ROM/esptool + the IDF
// secondary console (ESP_LOG/panic), output-only. Commands arrive on UART0,
// Telnet and the web UI. The rule lives here so a future flip of the CDC flag
// is caught by the compile-time guard in chatgpt.ino and by these tests.
#include <stdbool.h>

typedef enum {
    CONSOLE_TRANSPORT_UART0 = 0,
    CONSOLE_TRANSPORT_USB_SERIAL_JTAG = 1,
    CONSOLE_TRANSPORT_TELNET = 2,
    CONSOLE_TRANSPORT_WEB = 3,
} ConsoleTransport;

// constexpr (single return) so chatgpt.ino can enforce it with static_assert.
constexpr bool consoleAllowsCommands(ConsoleTransport transport, bool isP4) {
    return transport == CONSOLE_TRANSPORT_UART0 ||
           transport == CONSOLE_TRANSPORT_TELNET ||
           transport == CONSOLE_TRANSPORT_WEB ||
           (transport == CONSOLE_TRANSPORT_USB_SERIAL_JTAG && !isP4);
}

// What Arduino `Serial` points at, from ARDUINO_USB_CDC_ON_BOOT.
constexpr ConsoleTransport consoleSerialTransport(bool cdcOnBoot) {
    return cdcOnBoot ? CONSOLE_TRANSPORT_USB_SERIAL_JTAG : CONSOLE_TRANSPORT_UART0;
}
