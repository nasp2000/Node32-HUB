#pragma once
// IR config (/config/ir.json): profiles + learned commands.
// Atomic save (tmp + rename). Host-testable via file backend.

#include <stddef.h>
#include <stdint.h>
#include <string>

#include "ir_ac_profiles.h"
#include "ir_control.h"
#include "ir_learning.h"
#include "ir_schedule.h"

namespace IrConfigStore {

#ifndef IR_CONFIG_DEFAULT_PATH
#define IR_CONFIG_DEFAULT_PATH "/config/ir.json"
#endif

static const uint8_t kProfileCount = 5;

struct IrConfig {
    bool haierEnabled;
    bool bekkoEnabled;
    IrAc::State haier;
    IrAc::State bekko;
    IrLearning::Catalog learned;
    IrSchedule::ScheduleConfig schedule;
    bool controlEnabled;
    uint8_t activeProfile;
    uint8_t adaptiveMaxMin; // 0 = adaptive start disabled (0..60)
    IrControl::Profile profiles[kProfileCount];
};

struct FileBackend {
    bool (*readFile)(const char* path, std::string& out, void* ctx);
    bool (*writeFile)(const char* path, const char* data, size_t len, void* ctx);
    bool (*renameFile)(const char* from, const char* to, void* ctx);
    void* ctx;
};

void setDefaults(IrConfig& cfg);
std::string toJson(const IrConfig& cfg);
bool fromJson(const char* json, size_t len, IrConfig& out);
// Schedule-only helpers (used by /api/ir/config to validate/edit calendar).
bool parseScheduleJson(const char* json, size_t len, IrSchedule::ScheduleConfig& out);
// Control base + temperature profiles helper (used by /api/ir/config).
bool parseControlJson(const char* json, size_t len, IrConfig& cfg);
bool load(const char* path, IrConfig& out, const FileBackend& fb);
bool saveAtomic(const char* path, const IrConfig& cfg, const FileBackend& fb);

} // namespace IrConfigStore
