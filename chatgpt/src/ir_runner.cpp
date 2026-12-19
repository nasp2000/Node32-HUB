#include "ir_runner.h"

#include <string.h>

namespace IrRunner {

static void copyReason(char dst[16], const char* src) {
    if (!dst) return;
    if (!src) src = "";
    size_t i = 0;
    for (; i + 1 < 16 && src[i]; i++) dst[i] = src[i];
    dst[i] = '\0';
}

static bool sameAction(const IrSchedule::Action& a, const IrSchedule::Action& b) {
    return a.brand == b.brand && a.state.power == b.state.power && a.state.mode == b.state.mode &&
           a.state.tempC == b.state.tempC && a.state.fan == b.state.fan && a.state.swing == b.state.swing;
}

static IrSchedule::Action makeOff(const IrSchedule::Action* prev) {
    IrSchedule::Action a{};
    if (prev) {
        a = *prev;
    } else {
        a.brand = IrAc::kBrandHaier;
        a.state.power = false;
        a.state.mode = IrAc::kModeCool;
        a.state.tempC = 24;
        a.state.fan = IrAc::kFanAuto;
        a.state.swing = false;
    }
    a.state.power = false;
    return a;
}

void init(State& s) {
    memset(&s, 0, sizeof(s));
    s.applied.brand = IrAc::kBrandHaier;
    s.applied.state.power = false;
    s.applied.state.mode = IrAc::kModeCool;
    s.applied.state.tempC = 24;
    s.applied.state.fan = IrAc::kFanAuto;
    s.applied.state.swing = false;
}

Step step(const IrSchedule::ScheduleConfig& cfg, const IrSchedule::DateTime& now, State& s) {
    Step out;
    memset(&out, 0, sizeof(out));
    copyReason(out.reason, "none");
    if (!IrSchedule::isValidDate(now.date) || !IrSchedule::isValidTime(now.time)) return out;
    s.initialized = true;

    if (!cfg.enabled) {
        s.hasApplied = false;
        s.appliedActive = false;
        return out;
    }

    IrSchedule::Action active;
    char reason[16];
    bool has = IrSchedule::activeAction(cfg, now, active, reason);
    if (has) {
        if (!s.hasApplied || !s.appliedActive || !sameAction(active, s.applied)) {
            out.shouldSend = true;
            out.hasAction = true;
            out.action = active;
            copyReason(out.reason, reason);
            s.applied = active;
            s.hasApplied = true;
            s.appliedActive = true;
        }
        return out;
    }

    if (s.hasApplied && s.appliedActive) {
        out.shouldSend = true;
        out.hasAction = false;
        out.action = makeOff(&s.applied);
        copyReason(out.reason, "off");
        s.applied = out.action;
        s.appliedActive = false;
    }
    return out;
}

} // namespace IrRunner
