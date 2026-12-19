#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "ir_smartir.h"
#include <cstring>
#include <string>

using namespace IrSmartIr;

static const char* kSample = "{\"manufacturer\":\"Daikin\",\"supportedModels\":[\"FTXS25\",\"FTXS35\"],"
 "\"supportedController\":\"Broadlink\",\"commandsEncoding\":\"Base64\","
 "\"minTemperature\":18,\"maxTemperature\":30,\"precision\":1,"
 "\"operationModes\":[\"heat\",\"cool\"],\"fanModes\":[\"auto\",\"low\",\"mid\",\"high\"],"
 "\"commands\":{\"off\":\"JgC8AXE5\",\"heat\":{\"low\":{\"18\":\"JgHEAT18\",\"19\":\"JgHEAT19\"}},"
 "\"cool\":{\"mid\":{\"22\":\"JgCOOL22\"}}}}";

TEST_CASE("smartir: parse metadata and command lookup") {
    Meta m;
    REQUIRE(parseMeta(kSample, strlen(kSample), m));
    CHECK(m.manufacturer == "Daikin");
    CHECK(m.model == "FTXS25");
    CHECK(m.controller == "Broadlink");
    CHECK(m.encoding == "Base64");
    CHECK(m.minTemp == 18); CHECK(m.maxTemp == 30); CHECK(m.precision == 1);
    REQUIRE(m.modes.size() == 2);
    CHECK(m.modes[0] == "heat");
    REQUIRE(m.fans.size() == 4);
    CHECK(m.fans[2] == "mid");
    std::string b64;
    CHECK(findCommand(kSample, strlen(kSample), "heat", "low", 18, b64));
    CHECK(b64 == "JgHEAT18");
    CHECK(findCommand(kSample, strlen(kSample), "cool", "med", 22, b64)); // med -> mid alias
    CHECK(b64 == "JgCOOL22");
    CHECK(findCommand(kSample, strlen(kSample), "off", "auto", 24, b64));
    CHECK(b64 == "JgC8AXE5");
    CHECK_FALSE(findCommand(kSample, strlen(kSample), "heat", "high", 18, b64));
    CHECK_FALSE(findCommand(kSample, strlen(kSample), "dry", "low", 18, b64));
}

TEST_CASE("smartir: rejects invalid metadata") {
    Meta m;
    CHECK_FALSE(parseMeta("", 0, m));
    CHECK_FALSE(parseMeta("{}", 2, m));
    const char* bad = "{\"manufacturer\":\"X\",\"commands\":{},\"minTemperature\":40,\"maxTemperature\":10}";
    CHECK_FALSE(parseMeta(bad, strlen(bad), m));
}

TEST_CASE("smartir: flat command lookup for TV/fan/light profiles") {
    const char* tv = "{\"manufacturer\":\"Sony\",\"commands\":{\"power\":\"JgPOWER\",\"volume_up\":\"JgVOLUP\"}}";
    std::string b;
    CHECK(findFlatCommand(tv, strlen(tv), "power", b)); CHECK(b == "JgPOWER");
    CHECK(findFlatCommand(tv, strlen(tv), "volume_up", b)); CHECK(b == "JgVOLUP");
    CHECK_FALSE(findFlatCommand(tv, strlen(tv), "mute", b));
    CHECK_FALSE(findFlatCommand(kSample, strlen(kSample), "power", b));
}

TEST_CASE("smartir: Broadlink Base64 decodes to us timings") {
    // Build a Broadlink packet: 26 00 len len, then LE u16 raw ticks (raw*269/1000 us).
    // Real sample prefix from SmartIR (JgC8AXE5Dio...) raw first values 14705, 10766, 3599.
    const char* b64 = "JgC8AXE5DioPDg0PDQ8O";
    uint16_t t[64]; size_t n = 0;
    REQUIRE(decodeBroadlink(b64, strlen(b64), t, 64, n));
    REQUIRE(n >= 5);
    CHECK(t[0] == 3956);  // 14705*269/1000 ~ 3955.6
    CHECK(t[1] == 2896);  // 10766*0.269
    CHECK(t[2] == 968);   // 3599
    CHECK(t[3] == 1036);  // 3853
    CHECK_FALSE(decodeBroadlink("not-base64!!", 12, t, 64, n));
    CHECK_FALSE(decodeBroadlink("AAAA", 4, t, 64, n));
}

TEST_CASE("smartir: decode rejects small cap and bad base64") {
    const char* b64 = "JgC8AXE5DioPDg0PDQ8O";
    uint16_t t[2]; size_t n = 0;
    CHECK_FALSE(decodeBroadlink(b64, strlen(b64), t, 2, n));
    CHECK_FALSE(decodeBroadlink("JgC8AXE5DioPDg0PDQ8O!", strlen("JgC8AXE5DioPDg0PDQ8O!"), t, 64, n));
}
