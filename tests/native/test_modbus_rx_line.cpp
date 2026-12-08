// test_modbus_rx_line.cpp — the line that feeds bufferDados ("Receção de Dados").
//
// Alerts/recipients filter whatever lands in the RX buffer, so a register that
// read OK must appear there even when its CSV "Log" tick is off, and a failed
// read must never appear as a value.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cstring>
#include <string>

#define FEATURE_FLAGS_H
#define ENABLE_MODBUS 1
#include "modbus_rx_line.h"

namespace {

ModbusRegister reg(const char* label, const char* unit, float value, bool ok,
                   bool logToSd, ModbusDataType type = MB_TYPE_UINT16) {
    ModbusRegister r = {};
    snprintf(r.label, sizeof(r.label), "%s", label);
    snprintf(r.unit, sizeof(r.unit), "%s", unit);
    r.lastValue = value;
    r.lastOk = ok;
    r.logToSd = logToSd;
    r.dataType = type;
    return r;
}

} // namespace

TEST_CASE("every register that read OK reaches the RX line, Log flag is irrelevant") {
    ModbusRegister regs[3] = {
        reg("Temperatura", "C", 23.5f, true, false),
        reg("Pressao", "hPa", 933.0f, true, true),
        reg("Rampa", "", 12.34f, true, false),
    };
    char out[256];
    const int n = modbusBuildRxLine(out, sizeof(out), "Simulador .4", regs, 3);

    CHECK(n > 0);
    const std::string line(out);
    CHECK(line.find("Simulador .4") != std::string::npos);
    CHECK(line.find("Temperatura: 23.5 C") != std::string::npos);
    CHECK(line.find("Pressao: 933 hPa") != std::string::npos);
    CHECK(line.find("Rampa: 12.34") != std::string::npos);
    CHECK(line.find(" | ") != std::string::npos);
}

TEST_CASE("failed reads are never reported as values") {
    ModbusRegister regs[2] = {
        reg("Boa", "C", 10.0f, true, false),
        reg("Morta", "C", 0.0f, false, true),
    };
    char out[256];
    const int n = modbusBuildRxLine(out, sizeof(out), "PLC", regs, 2);
    CHECK(n > 0);
    CHECK(std::string(out).find("Boa: 10") != std::string::npos);
    CHECK(std::string(out).find("Morta") == std::string::npos);
}

TEST_CASE("no successful read means no line at all") {
    ModbusRegister regs[1] = { reg("X", "", 0.0f, false, true) };
    char out[32] = { 'x' };
    CHECK(modbusBuildRxLine(out, sizeof(out), "PLC", regs, 1) == 0);
    CHECK(out[0] == '\0');
}

TEST_CASE("a short buffer truncates but stays NUL-terminated") {
    ModbusRegister regs[2] = {
        reg("Temperatura", "C", 23.5f, true, false),
        reg("Pressao", "hPa", 933.0f, true, false),
    };
    char out[24];
    memset(out, 'x', sizeof(out));
    const int n = modbusBuildRxLine(out, sizeof(out), "Dev", regs, 2);
    CHECK(n > 0);
    CHECK(n == (int)sizeof(out) - 1);
    CHECK(out[sizeof(out) - 1] == '\0');
    CHECK(strlen(out) < sizeof(out));
}
