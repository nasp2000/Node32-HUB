#pragma once
// IR runtime: periodic CSV sample + RX line, manual send action logging.
#include "feature_flags.h"

#ifndef IR_LOG_INTERVAL_S
#define IR_LOG_INTERVAL_S 300
#endif
#ifndef IR_SCHEDULE_POLL_S
#define IR_SCHEDULE_POLL_S 30
#endif

#include "ir_ac_profiles.h"
#if ENABLE_IR_CLIMATE==1
void irRuntimeNoteAction(const IrAc::State& st, bool sent);
void irRuntimeReloadConfig();
void irRuntimeTick();
bool irRuntimeSetOverride(const IrAc::State& st, IrAc::Brand brand, uint32_t minutes);
void irRuntimeClearOverride();
bool irRuntimeOverrideActive(uint32_t* remainingS = nullptr, IrAc::State* stateOut = nullptr);
#else
static inline void irRuntimeNoteAction(const IrAc::State&, bool) {}
static inline void irRuntimeReloadConfig() {}
static inline void irRuntimeTick() {}
static inline bool irRuntimeSetOverride(const IrAc::State&, IrAc::Brand, uint32_t) { return false; }
static inline void irRuntimeClearOverride() {}
static inline bool irRuntimeOverrideActive(uint32_t* = nullptr, IrAc::State* = nullptr) { return false; }
#endif
