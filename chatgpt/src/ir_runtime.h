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
#else
static inline void irRuntimeNoteAction(const IrAc::State&, bool) {}
static inline void irRuntimeReloadConfig() {}
static inline void irRuntimeTick() {}
#endif
