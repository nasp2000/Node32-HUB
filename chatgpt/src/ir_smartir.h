#pragma once
// SmartIR (Home Assistant/Broadlink) JSON metadata, command lookup and
// Broadlink Base64 -> microsecond timings (MIT, pure C++, host-testable).
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace IrSmartIr {

struct Meta {
    std::string manufacturer;
    std::string model;
    std::string controller;
    std::string encoding;
    int minTemp;
    int maxTemp;
    int precision;
    std::vector<std::string> modes;
    std::vector<std::string> fans;
};

bool parseMeta(const char* json, size_t len, Meta& out);
// Finds commands[<mode>][<fan>][<tempKey>] (or commands.<off> for mode "off").
bool findCommand(const char* json, size_t len, const char* mode, const char* fan,
                 int tempC, std::string& b64Out);
// Flat SmartIR commands (media_player/fan/light): commands[<command>] -> Base64.
bool findFlatCommand(const char* json, size_t len, const char* command, std::string& b64Out);
// Decodes Base64 Broadlink IR packet (0x26 0x00 ...) to IR timings in microseconds.
bool decodeBroadlink(const char* b64, size_t b64Len, uint16_t* out, size_t cap, size_t& countOut);

} // namespace IrSmartIr
