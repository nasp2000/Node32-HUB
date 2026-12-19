#pragma once
// IR log sink: shared day CSV (/{sys}/{sys}_IR_DD-MM-YYYY.csv) + RX line for alerts.
#include "feature_flags.h"
#include "ir_log.h"

#if ENABLE_IR_CLIMATE==1
bool irLogAppend(const IrLog::Entry& e);
void irLogPublish(const IrLog::Entry& e);
#else
static inline bool irLogAppend(const IrLog::Entry&) { return false; }
static inline void irLogPublish(const IrLog::Entry&) {}
#endif
