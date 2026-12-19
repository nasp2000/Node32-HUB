#pragma once
// IR runtime: periodic CSV sample + RX line, manual send action logging.
#include "feature_flags.h"

#ifndef IR_LOG_INTERVAL_S
#define IR_LOG_INTERVAL_S 300
#endif

#if ENABLE_IR_CLIMATE==1
#include "ir_ac_profiles.h"
void irRuntimeNoteAction(const IrAc::State& st, bool sent);
void irRuntimeTick();
#else
static inline void irRuntimeNoteAction(const IrAc::State&, bool) {}
static inline void irRuntimeTick() {}
#endif
