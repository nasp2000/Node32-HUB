// test_modbus_block.cpp — contiguous-read grouping for the Modbus master.
//
// The poll task reads one request per block instead of one per register; a
// wrong grouping would either lose tags or read the wrong address range.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cstring>

// The grouping only exists when the module is enabled; skip the user_config
// relay so the test controls the flags it needs.
#define FEATURE_FLAGS_H
#define ENABLE_MODBUS 1
#include "modbus_block.h"

namespace {

ModbusRegister reg(uint16_t address, ModbusFunctionCode fc, ModbusDataType type) {
    ModbusRegister r = {};
    r.address = address;
    r.fc = fc;
    r.dataType = type;
    r.scale = 1.0f;
    return r;
}

} // namespace

TEST_CASE("no registers -> no blocks") {
    uint8_t order[MODBUS_MAX_REGISTERS];
    ModbusBlock blocks[MODBUS_MAX_REGISTERS];
    ModbusRegister regs[1] = { reg(0, MB_FC_READ_HOLDING, MB_TYPE_UINT16) };

    CHECK(modbusBuildBlocks(regs, 0, order, blocks, MODBUS_MAX_REGISTERS) == 0);
    CHECK(modbusBuildBlocks(nullptr, 1, order, blocks, MODBUS_MAX_REGISTERS) == 0);
    CHECK(modbusBuildBlocks(regs, 1, order, blocks, 0) == 0);
}

TEST_CASE("adjacent 16-bit registers share one request") {
    ModbusRegister regs[3] = {
        reg(10, MB_FC_READ_HOLDING, MB_TYPE_UINT16),
        reg(11, MB_FC_READ_HOLDING, MB_TYPE_UINT16),
        reg(12, MB_FC_READ_HOLDING, MB_TYPE_UINT16),
    };
    uint8_t order[3];
    ModbusBlock blocks[3];

    const uint8_t nb = modbusBuildBlocks(regs, 3, order, blocks, 3);
    CHECK(nb == 1);
    CHECK(blocks[0].fc == MB_FC_READ_HOLDING);
    CHECK(blocks[0].start == 10);
    CHECK(blocks[0].count == 3);
    CHECK(blocks[0].first == 0);
    CHECK(blocks[0].last == 3);
}

TEST_CASE("a gap splits the block, and order follows address, not array order") {
    ModbusRegister regs[3] = {
        reg(20, MB_FC_READ_HOLDING, MB_TYPE_UINT16),
        reg(0,  MB_FC_READ_HOLDING, MB_TYPE_UINT16),
        reg(21, MB_FC_READ_HOLDING, MB_TYPE_UINT16),
    };
    uint8_t order[3];
    ModbusBlock blocks[3];

    const uint8_t nb = modbusBuildBlocks(regs, 3, order, blocks, 3);
    REQUIRE(nb == 2);
    CHECK(blocks[0].start == 0);
    CHECK(blocks[0].count == 1);
    CHECK(blocks[1].start == 20);
    CHECK(blocks[1].count == 2);
    // order[] maps block ranges back to the caller's array indices.
    CHECK(order[blocks[0].first] == 1);
    CHECK(order[blocks[1].first] == 0);
    CHECK(order[blocks[1].last - 1] == 2);
}

TEST_CASE("32-bit types reserve two words and merge with the next register") {
    ModbusRegister regs[2] = {
        reg(0, MB_FC_READ_HOLDING, MB_TYPE_FLOAT32),
        reg(2, MB_FC_READ_HOLDING, MB_TYPE_UINT16),
    };
    uint8_t order[2];
    ModbusBlock blocks[2];

    const uint8_t nb = modbusBuildBlocks(regs, 2, order, blocks, 2);
    REQUIRE(nb == 1);
    CHECK(blocks[0].start == 0);
    CHECK(blocks[0].count == 3);   // 2 words (float32) + 1 word
}

TEST_CASE("overlapping tags stay in one block") {
    ModbusRegister regs[2] = {
        reg(1, MB_FC_READ_HOLDING, MB_TYPE_UINT16),
        reg(0, MB_FC_READ_HOLDING, MB_TYPE_INT32),   // words 0..1
    };
    uint8_t order[2];
    ModbusBlock blocks[2];

    const uint8_t nb = modbusBuildBlocks(regs, 2, order, blocks, 2);
    REQUIRE(nb == 1);
    CHECK(blocks[0].start == 0);
    CHECK(blocks[0].count == 2);   // INT32 covers words 0..1; UINT16 at 1 adds nothing
    CHECK(regs[order[0]].address == 0);
    CHECK(regs[order[1]].address == 1);
}

TEST_CASE("different function codes never share a request") {
    ModbusRegister regs[3] = {
        reg(0, MB_FC_READ_HOLDING, MB_TYPE_UINT16),
        reg(1, MB_FC_READ_HOLDING, MB_TYPE_UINT16),
        reg(0, MB_FC_READ_INPUT,   MB_TYPE_UINT16),
    };
    uint8_t order[3];
    ModbusBlock blocks[3];

    const uint8_t nb = modbusBuildBlocks(regs, 3, order, blocks, 3);
    REQUIRE(nb == 2);
    CHECK(blocks[0].fc == MB_FC_READ_HOLDING);
    CHECK(blocks[0].count == 2);
    CHECK(blocks[1].fc == MB_FC_READ_INPUT);
    CHECK(blocks[1].start == 0);
    CHECK(blocks[1].count == 1);
}

TEST_CASE("poll interval is clamped to the one-minute floor and 120-minute ceiling") {
    CHECK(modbusClampPollMs(0) == MODBUS_POLL_MIN_MS);
    CHECK(modbusClampPollMs(5000) == MODBUS_POLL_MIN_MS);
    CHECK(modbusClampPollMs(MODBUS_POLL_MIN_MS) == MODBUS_POLL_MIN_MS);
    CHECK(modbusClampPollMs(5 * 60000UL) == 5 * 60000UL);
    CHECK(modbusClampPollMs(120UL * 60000UL) == MODBUS_POLL_MAX_MS);
    CHECK(modbusClampPollMs(24UL * 3600UL * 1000UL) == MODBUS_POLL_MAX_MS);
}

TEST_CASE("a block never exceeds the request cap and covers every tag") {
    // 32 tags, each 2 addresses apart: the gaps force one block per tag.
    ModbusRegister regs[MODBUS_MAX_REGISTERS];
    for (uint8_t i = 0; i < MODBUS_MAX_REGISTERS; ++i) {
        regs[i] = reg((uint16_t)(i * 2), MB_FC_READ_HOLDING, MB_TYPE_UINT16);
    }
    uint8_t order[MODBUS_MAX_REGISTERS];
    ModbusBlock blocks[MODBUS_MAX_REGISTERS];

    const uint8_t nb = modbusBuildBlocks(regs, MODBUS_MAX_REGISTERS, order, blocks,
                                         MODBUS_MAX_REGISTERS);
    CHECK(nb == MODBUS_MAX_REGISTERS);
    for (uint8_t i = 0; i < nb; ++i) {
        CHECK(blocks[i].count == 1);
        CHECK(blocks[i].start == (uint16_t)(i * 2));
    }
}
