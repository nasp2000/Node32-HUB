// test_s7_client.cpp — codec test for our own S7comm client (chatgpt/src/s7_client.cpp).
//
// Compiles the production source with ENABLE_S7_CLIENT=1 and checks the exact
// wire bytes of the three frames the client emits (COTP CR, Setup Communication,
// Read Var) plus the parsing of a Read Var acknowledgement. An optional
// end-to-end check runs when S7_TEST_HOST/S7_TEST_PORT are set (snap7 server).

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cstdlib>
#include <cstring>
#include <string>

#include "../../chatgpt/src/s7_client.cpp"

static std::string hex(const uint8_t* data, size_t len) {
    static const char* d = "0123456789abcdef";
    std::string out;
    for (size_t i = 0; i < len; ++i) {
        out.push_back(d[data[i] >> 4]);
        out.push_back(d[data[i] & 0xF]);
    }
    return out;
}

TEST_CASE("s7: COTP connection request for rack 0 slot 1") {
    uint8_t buf[64];
    const size_t n = s7BuildConnectionRequest(buf, sizeof(buf), 0, 1);
    // TPKT 22 bytes + CR + src TSAP 0x0100 + dst TSAP 0x0101 + TPDU 1024.
    CHECK(n == 22);
    CHECK(hex(buf, n) == "0300001611e00000000100c1020100c2020101c0010a");
}

TEST_CASE("s7: COTP connection request follows rack/slot") {
    uint8_t buf[64];
    const size_t n = s7BuildConnectionRequest(buf, sizeof(buf), 0, 2);
    REQUIRE(n == 22);
    CHECK(buf[17] == 0x01);
    CHECK(buf[18] == 0x02);                       // TSAP 0x0102 (rack 0, slot 2)
}

TEST_CASE("s7: setup communication asks for a 480 byte PDU") {
    uint8_t buf[64];
    const size_t n = s7BuildSetupCommunication(buf, sizeof(buf), 480, 0);
    CHECK(n == 25);
    CHECK(hex(buf, n) == "0300001902f08032010000000000080000f0000001000101e0");
}

TEST_CASE("s7: read var request lays out one DB word item in bits") {
    uint8_t buf[64];
    S7ReadItem item{S7_AREA_DB, 1, 4 /*byte 4*/, 2 /*two words*/};
    const size_t n = s7BuildReadRequest(buf, sizeof(buf), &item, 1, 2);
    // 4 TPKT + 3 COTP DT + 10 S7 header + 14 params (04 01 + 12) = 31 bytes.
    REQUIRE(n == 31);
    CHECK(buf[3] == 0x1F);
    CHECK(buf[4] == 0x02);
    CHECK(buf[5] == 0xF0);                        // COTP Data TPDU
    CHECK(buf[6] == 0x80);
    const uint8_t* s7 = buf + 7;
    CHECK(s7[0] == 0x32);
    CHECK(s7[10] == 0x04);                        // Read Var
    CHECK(s7[11] == 0x01);                        // one item
    CHECK(s7[12] == 0x12);
    CHECK(s7[13] == 0x0A);
    CHECK(s7[14] == 0x10);                        // S7ANY
    CHECK(s7[15] == 0x04);                        // WORD
    CHECK(s7[16] == 0x00);
    CHECK(s7[17] == 0x02);                        // 2 words
    CHECK(s7[18] == 0x00);
    CHECK(s7[19] == 0x01);                        // DB1
    CHECK(s7[20] == 0x84);                        // area DB
    // start = byte 4 -> bit 32 = 0x000020
    CHECK(s7[21] == 0x00);
    CHECK(s7[22] == 0x00);
    CHECK(s7[23] == 0x20);
}

// Builds a Read Var ack the way a PLC answers: TPKT + COTP DT + S7 ack/params/data.
static size_t buildReadAck(uint8_t* out, uint8_t count, const uint16_t* values, uint8_t wordsPerItem) {
    uint8_t s7[256];
    size_t at = 0;
    const size_t paramLen = 2;
    const size_t dataLen = (size_t)count * (4 + (size_t)wordsPerItem * 2);
    s7[0] = 0x32; s7[1] = 0x03; s7[2] = 0; s7[3] = 0;
    s7[4] = 0; s7[5] = 3;
    s7[6] = 0; s7[7] = (uint8_t)paramLen;
    s7[8] = (uint8_t)(dataLen >> 8); s7[9] = (uint8_t)(dataLen & 0xFF);
    s7[10] = 0x00; s7[11] = 0x00;              // error class / code (ack header)
    s7[12] = 0x04; s7[13] = count;
    at = 14;
    size_t v = 0;
    for (uint8_t i = 0; i < count; ++i) {
        s7[at++] = 0xFF;                       // success
        s7[at++] = 0x04;                       // transport WORD
        const uint16_t bits = (uint16_t)(wordsPerItem * 16);
        s7[at++] = (uint8_t)(bits >> 8);
        s7[at++] = (uint8_t)(bits & 0xFF);
        for (uint8_t w = 0; w < wordsPerItem; ++w) {
            s7[at++] = (uint8_t)(values[v] >> 8);
            s7[at++] = (uint8_t)(values[v] & 0xFF);
            ++v;
        }
    }
    // COTP DT: LI 2, PDU type 0xF0, EOT+TPDU 0x80.
    const uint8_t cotp[3] = {0x02, 0xF0, 0x80};
    uint8_t frame[300];
    memcpy(frame, cotp, 3);
    memcpy(frame + 3, s7, at);
    const size_t total = at + 3 + 4;
    out[0] = 0x03; out[1] = 0x00;
    out[2] = (uint8_t)(total >> 8); out[3] = (uint8_t)(total & 0xFF);
    memcpy(out + 4, frame, at + 3);
    return total;
}

TEST_CASE("s7: read response parses big-endian words per item") {
    const uint16_t values[4] = {0x1234, 0x5678, 0x00FF, 0x0102};
    uint8_t frame[300];
    const size_t n = buildReadAck(frame, 2, values, 2);
    S7ReadItem items[2] = {{S7_AREA_DB, 1, 0, 2}, {S7_AREA_DB, 1, 4, 2}};
    uint16_t out[4] = {0, 0, 0, 0};
    REQUIRE(s7ParseReadResponse(frame, n, items, 2, out));
    CHECK(out[0] == 0x1234);
    CHECK(out[1] == 0x5678);
    CHECK(out[2] == 0x00FF);
    CHECK(out[3] == 0x0102);
}

TEST_CASE("s7: a per-item error code fails the whole read") {
    const uint16_t values[2] = {0x1111, 0x2222};
    uint8_t frame[300];
    const size_t n = buildReadAck(frame, 1, values, 2);
    uint8_t bad[300];
    memcpy(bad, frame, n);
    bad[4 + 3 + 14] = 0x0A;                    // item return code: address out of range
    S7ReadItem items[1] = {{S7_AREA_DB, 1, 0, 2}};
    uint16_t out[2];
    CHECK(!s7ParseReadResponse(bad, n, items, 1, out));
}

TEST_CASE("s7: end to end against a live S7 server (optional)") {
    const char* host = getenv("S7_TEST_HOST");
    const char* portEnv = getenv("S7_TEST_PORT");
    if (!host || !portEnv) {
        MESSAGE("skipped: set S7_TEST_HOST/S7_TEST_PORT (e.g. snap7 server)");
        return;
    }
    S7Client c;
    REQUIRE(s7Connect(c, host, (uint16_t)atoi(portEnv), 0, 1, 3000));
    S7ReadItem item{S7_AREA_DB, 1, 0, 2};
    uint16_t words[2] = {0, 0};
    CHECK(s7Read(c, &item, 1, words));
    s7Close(c);
}

TEST_CASE("write var: frame carries area, db, bit address and the words") {
    uint8_t frame[64];
    const uint16_t words[2] = { 0x1234, 0xABCD };
    const size_t n = s7BuildWriteRequest(frame, sizeof(frame), S7_AREA_DB, 1, 4 /* byte */,
                                         words, 2, 0x0021);
    CHECK(n > 0);
    CHECK(frame[0] == 0x03);                       // TPKT
    CHECK(frame[4] == 0x02);                       // COTP data
    const size_t pdu = 4 + 1 + frame[4];           // TPKT + COTP (LI em [4])
    CHECK(frame[pdu + 10] == 0x05);                // Write Var
    CHECK(frame[pdu + 11] == 1);                   // um item
    const size_t spec = pdu + 12;
    CHECK(frame[spec + 8] == S7_AREA_DB);          // área
    CHECK(frame[spec + 6] == 0);                   // db alto
    CHECK(frame[spec + 7] == 1);                   // db baixo
    CHECK(frame[spec + 11] == 32);                 // byte 4 -> bit 32 (bit address)
    const size_t data = spec + 12;
    CHECK(frame[data + 2] == 0x00);                // length em bits (2 palavras = 32)
    CHECK(frame[data + 3] == 32);
    CHECK(frame[data + 4] == 0x12);                // 0x1234
    CHECK(frame[data + 5] == 0x34);
    CHECK(frame[data + 6] == 0xAB);                // 0xABCD
    CHECK(frame[data + 7] == 0xCD);
}

TEST_CASE("write var: rejects empty/oversized payloads") {
    uint8_t frame[64];
    const uint16_t one[1] = { 1 };
    CHECK(s7BuildWriteRequest(frame, sizeof(frame), S7_AREA_DB, 1, 0, nullptr, 1, 1) == 0);
    CHECK(s7BuildWriteRequest(frame, sizeof(frame), S7_AREA_DB, 1, 0, one, 0, 1) == 0);
    CHECK(s7BuildWriteRequest(frame, 8, S7_AREA_DB, 1, 0, one, 1, 1) == 0);   // buffer curto
}
