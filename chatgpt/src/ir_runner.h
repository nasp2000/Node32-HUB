#pragma once
// IR schedule runner (MIT pure C++): turns the calendar into send decisions.
// Deterministic and host-testable; Arduino runtime does the actual IR TX/log.

#include <stdint.h>
#include "ir_schedule.h"

namespace IrRunner {

struct State {
    bool initialized;
    bool hasApplied;     // a schedule action/off has been applied at least once
    bool appliedActive;  // last applied state is an active schedule action
    IrSchedule::Action applied;
};

struct Step {
    bool shouldSend;
    bool hasAction;      // false = off transition
    IrSchedule::Action action;
    char reason[16];
};

void init(State& s);
Step step(const IrSchedule::ScheduleConfig& cfg, const IrSchedule::DateTime& now, State& s);

} // namespace IrRunner
