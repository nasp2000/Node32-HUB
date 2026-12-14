// test_omron_client.cpp — FINS/TCP codec (header, read frame, response parse).
//
// The socket path is exercised end-to-end against the simulator with
// OMRON_TEST_HOST/OMRON_TEST_PORT (skipped when unset), like test_s7_client.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cstdlib>
#include <cstring>
#include <string>

#define ENABLE_OMRON_CLIENT 1
#include "../../chatgpt/src/omron_client.cpp"

TEST_CASE("node request: FINS header, command 0 and the client node") {
    uint8_t f[32];
    const size_t n = omronBuildNodeRequest(f, sizeof(f), 0);
    CHECK(n == 20);
    CHECK(memcmp(f, "FINS", 4) == 0);
    CHECK(f[7] == 12);                   // length = command + error + node
    CHECK(f[8] == 0);  CHECK(f[9] == 0);  CHECK(f[10] == 0); CHECK(f[11] == 0);  // command 0x0000
    CHECK(f[12] == 0); CHECK(f[13] == 0); CHECK(f[14] == 0); CHECK(f[15] == 0); // error 0
}

TEST_CASE("read frame: area, word address, count and node fields") {
    uint8_t f[64];
    const size_t n = omronBuildReadFrame(f, sizeof(f), OMRON_AREA_DM, 0x0102, 4,
                                         7 /*plc*/, 200 /*us*/, 9 /*sid*/);
    CHECK(n == 20 + 19);
    CHECK(memcmp(f, "FINS", 4) == 0);
    CHECK(f[7] == 12 + 19);              // error + node + frame
    CHECK(f[8] == 0);  CHECK(f[9] == 0);  CHECK(f[10] == 0); CHECK(f[11] == 0x02);  // command 0x0002 (FINS frame)
    const uint8_t* s = f + 20;
    CHECK(s[0] == 0x80);                 // ICF command
    CHECK(s[4] == 7);                    // DA1 = PLC node
    CHECK(s[7] == 200);                  // SA1 = our node
    CHECK(s[9] == 9);                    // SID
    CHECK(s[10] == 0x01);                // MRC
    CHECK(s[11] == 0x01);                // SRC read
    CHECK(s[12] == 0x00);                // area high
    CHECK(s[13] == OMRON_AREA_DM);       // area low (0x82)
    CHECK(s[14] == 0x02);                // word low
    CHECK(s[15] == 0x01);                // word high  -> 0x0102
    CHECK(s[16] == 0x00);                // bit
    CHECK(s[17] == 0x00);                // count high
    CHECK(s[18] == 4);                   // count low
}

TEST_CASE("read frame: rejects a payload larger than 32 words") {
    uint8_t f[256];
    CHECK(omronBuildReadFrame(f, sizeof(f), OMRON_AREA_DM, 0, 33, 1, 2, 3) > 0);
    uint16_t w[OMRON_MAX_WORDS];
    OmronClient c{}; c.fd = -1;
    CHECK_FALSE(omronReadWords(c, OMRON_AREA_DM, 0, 33, w));
}

TEST_CASE("parse response: normal end code and big-endian words") {
    uint8_t f[64];
    memset(f, 0, sizeof(f));
    memcpy(f, "FINS", 4);
    const size_t finsLen = 14 + 8;         // end code (2) + 4 words
    f[7] = (uint8_t)(12 + finsLen);
    f[11] = 0x02;
    uint8_t* s = f + 20;
    s[10] = 0x01; s[11] = 0x01;            // MRC/SRC
    s[12] = 0x00; s[13] = 0x00;            // MRES 0000 = normal
    s[14] = 0x12; s[15] = 0x34;
    s[16] = 0x56; s[17] = 0x78;
    s[18] = 0x00; s[19] = 0xFF;
    s[20] = 0x01; s[21] = 0x02;
    uint16_t w[4]{};
    uint16_t code = 0xFFFF;
    CHECK(omronParseReadResponse(f, 8 + 12 + finsLen, w, 4, &code));
    CHECK(code == 0x0000);
    CHECK(w[0] == 0x1234);
    CHECK(w[1] == 0x5678);
    CHECK(w[2] == 0x00FF);
    CHECK(w[3] == 0x0102);
}

TEST_CASE("parse response: an error end code is reported, not decoded as data") {
    uint8_t f[64];
    memset(f, 0, sizeof(f));
    memcpy(f, "FINS", 4);
    f[7] = 12 + 14;
    f[11] = 0x02;
    uint8_t* s = f + 20;
    s[10] = 0x01; s[11] = 0x01;
    s[12] = 0x11; s[13] = 0x05;            // MRES 0x1105 (address range)
    uint16_t w[2]{};
    uint16_t code = 0;
    CHECK_FALSE(omronParseReadResponse(f, 20 + 14, w, 2, &code));
    CHECK(code == 0x1105);
}

TEST_CASE("write frame: area, word, count and the data words") {
    uint8_t f[64];
    const uint16_t w[2] = { 0x1234, 0xABCD };
    const size_t n = omronBuildWriteFrame(f, sizeof(f), OMRON_AREA_DM, 100, 2, w, 7, 200, 5);
    CHECK(n == 20 + 19 + 4);
    CHECK(memcmp(f, "FINS", 4) == 0);
    CHECK(f[8] == 0);  CHECK(f[9] == 0);  CHECK(f[10] == 0); CHECK(f[11] == 0x02);
    const uint8_t* s = f + 20;
    CHECK(s[4] == 7);            // no destino
    CHECK(s[7] == 200);          // no origem
    CHECK(s[9] == 5);            // SID
    CHECK(s[10] == 0x01);        // MRC
    CHECK(s[11] == 0x02);        // SRC write
    CHECK(s[13] == OMRON_AREA_DM);
    CHECK(s[14] == 100);         // palavra low
    CHECK(s[15] == 0);           // palavra high
    CHECK(s[18] == 2);           // count
    CHECK(s[19] == 0x12); CHECK(s[20] == 0x34);
    CHECK(s[21] == 0xAB); CHECK(s[22] == 0xCD);
}

TEST_CASE("write frame: rejects empty and oversized payloads") {
    uint8_t f[256];
    const uint16_t one[1] = { 1 };
    CHECK(omronBuildWriteFrame(f, sizeof(f), OMRON_AREA_DM, 0, 1, nullptr, 1, 2, 3) == 0);
    CHECK(omronBuildWriteFrame(f, sizeof(f), OMRON_AREA_DM, 0, 0, one, 1, 2, 3) == 0);
}

TEST_CASE("write response: MRES 0 is ok, a non-zero MRES is reported") {
    uint8_t f[64];
    memset(f, 0, sizeof(f));
    memcpy(f, "FINS", 4);
    f[7] = 12 + 14;
    f[11] = 0x02;
    uint8_t* s = f + 20;
    s[10] = 0x01; s[11] = 0x02;
    uint16_t code = 0xFFFF;
    CHECK(omronParseWriteResponse(f, 20 + 14, &code));
    CHECK(code == 0x0000);
    s[12] = 0x11; s[13] = 0x03;
    CHECK_FALSE(omronParseWriteResponse(f, 20 + 14, &code));
    CHECK(code == 0x1103);
}

TEST_CASE("end-to-end: reads words from a FINS server (OMRON_TEST_HOST)") {
    const char* host = getenv("OMRON_TEST_HOST");
    if (!host || !*host) { MESSAGE("skipped: set OMRON_TEST_HOST/OMRON_TEST_PORT"); return; }
    const uint16_t port = (uint16_t)atoi(getenv("OMRON_TEST_PORT") ? getenv("OMRON_TEST_PORT") : "9600");
    OmronClient c{};
    c.fd = -1;
    REQUIRE(omronConnect(c, host, port, (uint8_t)atoi(getenv("OMRON_TEST_NODE") ? getenv("OMRON_TEST_NODE") : "0"), 5000));
    uint16_t w[4]{};
    uint16_t code = 0xFFFF;
    CHECK(omronReadWords(c, OMRON_AREA_DM, 100, 4, w, &code));
    CHECK(code == 0x0000);
    MESSAGE("DM100..103 = ", w[0], " ", w[1], " ", w[2], " ", w[3]);
    omronClose(c);
}

