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
