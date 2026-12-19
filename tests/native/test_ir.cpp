#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "ir_tx.h"
#include "ir_rx.h"

#include <string.h>

TEST_CASE("IR NEC frame composition") {
    uint32_t f = IrTx::necFrame(0x00, 0xA5);
    CHECK((f & 0xFF) == 0x00);
    CHECK(((f >> 8) & 0xFF) == 0xFF);
    CHECK(((f >> 16) & 0xFF) == 0xA5);
    CHECK(((f >> 24) & 0xFF) == 0x5A);
}

TEST_CASE("IR NEC encode produces expected shape") {
    uint16_t t[IrTx::kNecMaxTimings];
    size_t n = IrTx::encodeNec(0x10, 0x20, t, IrTx::kNecMaxTimings);
    CHECK(n == 67);
    CHECK(t[0] == 9000);
    CHECK(t[1] == 4500);
    CHECK(t[n - 1] == 560); // trailing mark
    CHECK(IrTx::validNecTimings(t, n));
}

TEST_CASE("IR NEC encode rejects small buffer") {
    uint16_t t[10];
    CHECK(IrTx::encodeNec(0x00, 0x00, t, 10) == 0);
    CHECK(IrTx::encodeNec(0x00, 0x00, nullptr, 100) == 0);
}

TEST_CASE("IR NEC round-trip encode/decode") {
    const uint8_t addr = 0x55;
    const uint8_t cmd = 0x3C;
    uint16_t t[IrTx::kNecMaxTimings];
    size_t n = IrTx::encodeNec(addr, cmd, t, IrTx::kNecMaxTimings);
    REQUIRE(n == 67);
    IrRx::NecResult r = IrRx::decodeNec(t, n);
    CHECK(r.ok);
    CHECK(r.address == addr);
    CHECK(r.command == cmd);
}

TEST_CASE("IR NEC round-trip multiple values") {
    const uint8_t pairs[][2] = {
        {0x00, 0x00}, {0xFF, 0xFF}, {0x01, 0xFE}, {0x80, 0x7F}, {0x4C, 0xB2}
    };
    for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
        uint16_t t[IrTx::kNecMaxTimings];
        size_t n = IrTx::encodeNec(pairs[i][0], pairs[i][1], t, IrTx::kNecMaxTimings);
        REQUIRE(n == 67);
        IrRx::NecResult r = IrRx::decodeNec(t, n);
        CHECK(r.ok);
        CHECK(r.address == pairs[i][0]);
        CHECK(r.command == pairs[i][1]);
    }
}

TEST_CASE("IR NEC decode rejects bad length") {
    uint16_t t[10] = {9000, 4500, 560, 560};
    IrRx::NecResult r = IrRx::decodeNec(t, 4);
    CHECK_FALSE(r.ok);
}

TEST_CASE("IR NEC decode rejects bad header") {
    uint16_t t[IrTx::kNecMaxTimings];
    size_t n = IrTx::encodeNec(0x11, 0x22, t, IrTx::kNecMaxTimings);
    REQUIRE(n == 67);
    t[0] = 1000; // broken header mark
    IrRx::NecResult r = IrRx::decodeNec(t, n);
    CHECK_FALSE(r.ok);
}

TEST_CASE("IR NEC decode rejects inverted address/command mismatch") {
    uint16_t t[IrTx::kNecMaxTimings];
    size_t n = IrTx::encodeNec(0x11, 0x22, t, IrTx::kNecMaxTimings);
    REQUIRE(n == 67);
    // corrupt by making space invalid
    t[5] = 1000;
    IrRx::NecResult r = IrRx::decodeNec(t, n);
    CHECK_FALSE(r.ok);
}

TEST_CASE("IR raw builder copies and validates") {
    uint16_t in[6] = {9000, 4500, 560, 560, 560, 560};
    uint16_t out[6] = {0};
    size_t n = IrTx::buildRaw(in, 6, out, 6);
    CHECK(n == 6);
    CHECK(out[0] == 9000);
    CHECK(out[5] == 560);
}

TEST_CASE("IR raw builder rejects invalid input") {
    uint16_t out[6] = {0};
    CHECK(IrTx::buildRaw(nullptr, 6, out, 6) == 0);
    uint16_t in[2] = {100, 0};
    CHECK(IrTx::buildRaw(in, 2, out, 6) == 0); // zero duration
    uint16_t big[2] = {1, 2};
    CHECK(IrTx::buildRaw(big, 2, out, 1) == 0); // cap too small
    CHECK(IrTx::buildRaw(big, 0, out, 6) == 0); // empty
}

TEST_CASE("IR capture buffer push/reset") {
    IrRx::Capture c;
    c.reset();
    CHECK(c.count == 0);
    CHECK_FALSE(c.done);
    CHECK(c.push(9000));
    CHECK(c.push(4500));
    CHECK(c.count == 2);
    CHECK(c.timingsUs[0] == 9000);
    c.reset();
    CHECK(c.count == 0);
}

TEST_CASE("IR NEC-ext decode accepts 16-bit address") {
    // build 32-bit data: addr lo=0x34, hi=0x12, cmd=0x56, ~cmd=0xA9
    uint32_t data = 0x34u | (0x12u << 8) | (0x56u << 16) | (0xA9u << 24);
    uint16_t t[67]; size_t n = 0;
    t[n++] = 9000; t[n++] = 4500;
    for (uint8_t i = 0; i < 32; i++) { t[n++] = 560; t[n++] = (data & (1UL << i)) ? 1690 : 560; }
    t[n++] = 560;
    IrRx::NecExtResult r = IrRx::decodeNecExt(t, n);
    CHECK(r.ok); CHECK(r.address == 0x1234); CHECK(r.command == 0x56);
    // reject bad complement
    data = 0x34u | (0x12u << 8) | (0x56u << 16) | (0x00u << 24);
    n = 0; t[n++] = 9000; t[n++] = 4500;
    for (uint8_t i = 0; i < 32; i++) { t[n++] = 560; t[n++] = (data & (1UL << i)) ? 1690 : 560; }
    t[n++] = 560;
    CHECK_FALSE(IrRx::decodeNecExt(t, n).ok);
}

TEST_CASE("IR Samsung decode valid and invalid header") {
    uint32_t data = 0x07u | (0xF8u << 8) | (0x02u << 16) | (0xFDu << 24);
    uint16_t t[67]; size_t n = 0;
    t[n++] = 4500; t[n++] = 4500;
    for (uint8_t i = 0; i < 32; i++) { t[n++] = 560; t[n++] = (data & (1UL << i)) ? 1690 : 560; }
    t[n++] = 560;
    IrRx::SamsungResult r = IrRx::decodeSamsung(t, n);
    CHECK(r.ok); CHECK(r.address == 0x07); CHECK(r.command == 0x02);
    t[0] = 9000;
    CHECK_FALSE(IrRx::decodeSamsung(t, n).ok);
}

TEST_CASE("IR Sony SIRC 12/15 bit decode") {
    uint16_t t[64]; size_t n = 0;
    t[n++] = 2400; t[n++] = 600;
    // 12-bit: cmd 0x15 (7 bits), device 0x0A (5 bits)
    uint32_t data = 0x15u | (0x0Au << 7);
    for (uint8_t i = 0; i < 12; i++) { t[n++] = 600; t[n++] = (data & (1UL << i)) ? 1200 : 600; }
    IrRx::SonyResult r = IrRx::decodeSony(t, n);
    CHECK(r.ok); CHECK(r.bits == 12); CHECK(r.command == 0x15); CHECK(r.device == 0x0A);
    // 15 bit: cmd 0x9A, device 0x2B
    n = 0; t[n++] = 2400; t[n++] = 600;
    uint32_t d15 = 0x9Au | (0x2Bu << 8);
    for (uint8_t i = 0; i < 15; i++) { t[n++] = 600; t[n++] = (d15 & (1UL << i)) ? 1200 : 600; }
    r = IrRx::decodeSony(t, n);
    CHECK(r.ok); CHECK(r.bits == 15); CHECK(r.command == 0x9A); CHECK(r.device == 0x2B);
    t[0] = 1000;
    CHECK_FALSE(IrRx::decodeSony(t, n).ok);
}

static size_t buildManchesterTimings(const uint8_t* levels, size_t nCells, uint32_t halfUs, uint16_t* out) {
    size_t n = 0, i = 0;
    while (i < nCells) {
        size_t j = i;
        while (j < nCells && levels[j] == levels[i]) j++;
        out[n++] = (uint16_t)((j - i) * halfUs);
        i = j;
    }
    return n;
}

TEST_CASE("IR RC5 decode Manchester frame and reject bad start") {
    // bits: S1=1,S2=1,toggle=1,addr=0x12 (10010),cmd=0x2A (101010)
    uint8_t bits[14] = {1,1,1, 1,0,0,1,0, 1,0,1,0,1,0};
    uint8_t cells[64]; size_t nc = 0;
    for (int i = 0; i < 14; i++) {
        if (bits[i]) { cells[nc++] = 1; cells[nc++] = 0; }
        else { cells[nc++] = 0; cells[nc++] = 1; }
    }
    // Start bit cells begin with mark? bits[0]=1 -> [1,0]; yes.
    uint16_t timings[64];
    size_t nt = buildManchesterTimings(cells, nc, 889, timings);
    IrRx::Rc5Result r = IrRx::decodeRc5(timings, nt);
    CHECK(r.ok); CHECK(r.toggle); CHECK(r.address == 0x12); CHECK(r.command == 0x2A);
    // break start bit S2=0
    bits[1] = 0; nc = 0;
    for (int i = 0; i < 14; i++) {
        if (bits[i]) { cells[nc++] = 1; cells[nc++] = 0; }
        else { cells[nc++] = 0; cells[nc++] = 1; }
    }
    nt = buildManchesterTimings(cells, nc, 889, timings);
    CHECK_FALSE(IrRx::decodeRc5(timings, nt).ok);
}

TEST_CASE("IR RC6 mode 0 decode") {
    // leader 6T/2T, then start=1, mode=000, trailer=0, addr=0xA5, cmd=0x3C
    uint16_t timings[96]; size_t nt = 0;
    timings[nt++] = 2666; timings[nt++] = 889;
    uint8_t bits[21];
    bits[0] = 1; bits[1] = 0; bits[2] = 0; bits[3] = 0; bits[4] = 0;
    for (int i = 0; i < 8; i++) bits[5 + i] = (0xA5 >> (7 - i)) & 1;
    for (int i = 0; i < 8; i++) bits[13 + i] = (0x3C >> (7 - i)) & 1;
    uint8_t cells[96]; size_t nc = 0;
    for (int i = 0; i < 21; i++) {
        if (bits[i]) { cells[nc++] = 1; cells[nc++] = 0; }
        else { cells[nc++] = 0; cells[nc++] = 1; }
    }
    uint16_t body[96];
    size_t nb = buildManchesterTimings(cells, nc, 444, body);
    for (size_t i = 0; i < nb; i++) timings[nt++] = body[i];
    IrRx::Rc6Result r = IrRx::decodeRc6(timings, nt);
    CHECK(r.ok); CHECK(r.mode == 0); CHECK(r.address == 0xA5); CHECK(r.command == 0x3C); CHECK_FALSE(r.toggle);
    timings[0] = 9000;
    CHECK_FALSE(IrRx::decodeRc6(timings, nt).ok);
}
