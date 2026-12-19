#pragma once
// Learned IR command catalog (max 16). Stores raw timings validated via ir_rx limits.

#include <stddef.h>
#include <stdint.h>

#include "ir_tx.h"
#include "ir_rx.h"

namespace IrLearning {

static const size_t kMaxCommands = 16;
static const size_t kMaxNameLen = 24;
static const size_t kMaxButtonLen = 32;
static const size_t kMaxTimings = IrRx::kMaxCapture; // same limit as IrTx::kRawMaxTimings

struct Command {
    char name[kMaxNameLen + 1];
    char button[kMaxButtonLen + 1]; // what the button does, e.g. "Power on" / "Volume up"
    uint16_t timings[kMaxTimings];
    uint16_t count;
    bool used;
};

struct Catalog {
    Command items[kMaxCommands];
    size_t count;
};

void init(Catalog& c);
int find(const Catalog& c, const char* name);
bool add(Catalog& c, const char* name, const char* button, const uint16_t* timings, size_t count);
bool remove(Catalog& c, const char* name);
const Command* get(const Catalog& c, const char* name);
bool validTimings(const uint16_t* timings, size_t count);

} // namespace IrLearning
