// modbus_block.h
// Groups a device's configured registers into contiguous reads.
//
// One Modbus request per register is wasteful (a TCP connect per tag per poll);
// registers that share a function code and are adjacent can be read with a
// single FC01-FC04 request and sliced afterwards. This header holds only the
// pure grouping maths, so it can be unit-tested without the network stack.

#pragma once

#include <stdint.h>

#include "modbus_core.h"

// One contiguous read: [start, start + count) for a single function code.
struct ModbusBlock {
    uint8_t  fc;     // FC01-FC04
    uint16_t start;  // first address
    uint8_t  count;  // words (FC03/04) or coils (FC01/02)
    uint8_t  first;  // index into order[]
    uint8_t  last;   // one past the last index in order[]
};

// Width in 16-bit words of a register (2 for the 32-bit types).
static inline uint8_t modbusRegisterWidth(uint8_t dataType) {
    return (dataType == MB_TYPE_UINT32 ||
            dataType == MB_TYPE_INT32  ||
            dataType == MB_TYPE_FLOAT32) ? 2 : 1;
}

// Sorts register indices by (function code, address) into order[] and writes
// the resulting contiguous blocks into blocks[]. Addresses may overlap (two
// tags on the same register with different types): a block only ends on a gap
// or when it would exceed MODBUS_MAX_REGISTERS items.
//
// Returns the number of blocks written (0 when count == 0 or maxBlocks == 0).
static inline uint8_t modbusBuildBlocks(const ModbusRegister* regs, uint8_t count,
                                        uint8_t* order, ModbusBlock* blocks,
                                        uint8_t maxBlocks) {
    if (!regs || !order || !blocks || count == 0 || maxBlocks == 0) return 0;

    for (uint8_t i = 0; i < count; ++i) order[i] = i;
    // Insertion sort: count is tiny (<= MODBUS_MAX_REGISTERS) and this keeps
    // the header dependency-free.
    for (uint8_t i = 1; i < count; ++i) {
        uint8_t k = order[i];
        uint8_t j = i;
        while (j > 0) {
            const ModbusRegister& prev = regs[order[j - 1]];
            const ModbusRegister& cur  = regs[k];
            bool ordered = (prev.fc < cur.fc) ||
                           (prev.fc == cur.fc && prev.address <= cur.address);
            if (ordered) break;
            order[j] = order[j - 1];
            --j;
        }
        order[j] = k;
    }

    uint8_t nb = 0;
    uint8_t i = 0;
    while (i < count && nb < maxBlocks) {
        const uint8_t fc = regs[order[i]].fc;
        const uint16_t start = regs[order[i]].address;
        uint16_t end = (uint16_t)(start + modbusRegisterWidth((uint8_t)regs[order[i]].dataType));
        uint8_t j = (uint8_t)(i + 1);
        while (j < count && regs[order[j]].fc == fc) {
            const uint16_t a = regs[order[j]].address;
            const uint16_t w = modbusRegisterWidth((uint8_t)regs[order[j]].dataType);
            if (a > end) break;  // gap: a separate request is cheaper than reading it
            const uint16_t merged = (uint16_t)(a + w);
            const uint16_t newEnd = merged > end ? merged : end;
            if ((uint16_t)(newEnd - start) > MODBUS_MAX_REGISTERS) break;  // request cap
            end = newEnd;
            ++j;
        }
        blocks[nb].fc    = fc;
        blocks[nb].start = start;
        blocks[nb].count = (uint8_t)(end - start);
        blocks[nb].first = i;
        blocks[nb].last  = j;
        ++nb;
        i = j;
    }
    return nb;
}
