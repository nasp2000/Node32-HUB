#include "ir_control.h"

namespace IrControl {

static int16_t clampTemp(int16_t t) {
    if (t < kTempMinDeci) return kTempMinDeci;
    if (t > kTempMaxDeci) return kTempMaxDeci;
    return t;
}

static uint8_t clampFan(uint8_t fan) {
    return (fan < IrAc::kFanCount) ? fan : (uint8_t)IrAc::kFanAuto;
}

static bool isControlMode(uint8_t m) {
    return m == kModeOff || m == kModeCool || m == kModeHeat || m == kModeAuto;
}

void initMemory(Memory& m) {
    m.initialized = false;
    m.power = false;
    m.lastMode = kModeCool;
    m.lastOnS = 0;
    m.lastOffS = 0;
    m.hasOnTime = false;
    m.hasOffTime = false;
}

bool validProfile(const Profile& p) {
    if (!isControlMode(p.mode)) return false;
    if (p.targetDeci < kTempMinDeci || p.targetDeci > kTempMaxDeci) return false;
    if (p.hystDeci < kHystMinDeci || p.hystDeci > kHystMaxDeci) return false;
    if (p.fan >= IrAc::kFanCount) return false;
    return true;
}

const char* reasonName(uint8_t r) {
    switch (r) {
        case kReasonOff: return "off";
        case kReasonProfileOff: return "profile_off";
        case kReasonNoProfile: return "no_profile";
        case kReasonSensorFault: return "sensor_fault";
        case kReasonInvalidProfile: return "invalid_profile";
        case kReasonManual: return "manual";
        case kReasonMinOn: return "min_on";
        case kReasonMinOff: return "min_off";
        case kReasonHeatOn: return "heat_on";
        case kReasonHeatOff: return "heat_off";
        case kReasonCoolOn: return "cool_on";
        case kReasonCoolOff: return "cool_off";
        case kReasonHold: return "hold";
        default: return "unknown";
    }
}

static Decision baseDecision(const Profile& p) {
    Decision d;
    d.power = false;
    d.mode = p.mode;
    d.targetDeci = clampTemp(p.targetDeci);
    d.fan = clampFan(p.fan);
    d.swing = p.swing;
    d.reason = kReasonOff;
    return d;
}

static bool canTurnOn(const Memory& m, uint32_t nowS, uint32_t minOffS) {
    if (!m.initialized || m.power) return true;
    if (!m.hasOffTime) return true; // never turned off -> no min_off to enforce
    if (nowS < m.lastOffS) return true; // monotonic wrap -> don't block
    return (nowS - m.lastOffS) >= minOffS;
}

static bool canTurnOff(const Memory& m, uint32_t nowS, uint32_t minOnS) {
    if (!m.initialized || !m.power) return true;
    if (!m.hasOnTime) return true;
    if (nowS < m.lastOnS) return true;
    return (nowS - m.lastOnS) >= minOnS;
}

static void applyPower(Memory& m, bool wantPower, uint32_t nowS) {
    if (!m.initialized) {
        m.initialized = true;
        m.power = wantPower;
        if (wantPower) { m.lastOnS = nowS; m.hasOnTime = true; }
        // initial off: no off timestamp (never was on), so min_off won't block first start
        return;
    }
    if (wantPower != m.power) {
        m.power = wantPower;
        if (wantPower) { m.lastOnS = nowS; m.hasOnTime = true; }
        else { m.lastOffS = nowS; m.hasOffTime = true; }
    }
}

static uint8_t chooseAutoMode(const Profile& p, const Input& in, Memory& m) {
    int16_t t = in.tempDeci;
    int16_t hi = (int16_t)(p.targetDeci + p.hystDeci);
    int16_t lo = (int16_t)(p.targetDeci - p.hystDeci);
    uint8_t last = (m.lastMode == kModeHeat) ? kModeHeat : kModeCool;
    if (t > hi) return kModeCool;
    if (t < lo) return kModeHeat;
    // at/inside deadband: keep previous active mode to avoid oscillation
    return last;
}

Decision decide(const Input& in, Memory& mem) {
    Profile p = in.profile;
    bool hasProfile = in.hasProfile;
    if (!hasProfile) {
        Profile offP; offP.valid=false; offP.mode=kModeOff; offP.targetDeci=240; offP.hystDeci=5; offP.minOnS=0; offP.minOffS=0; offP.fan=IrAc::kFanAuto; offP.swing=false;
        Decision d = baseDecision(offP);
        d.reason = kReasonNoProfile;
        applyPower(mem, false, in.nowS);
        return d;
    }

    Decision d = baseDecision(p);

    if (!validProfile(p)) {
        d.power = false; d.mode = kModeOff; d.reason = kReasonInvalidProfile;
        applyPower(mem, false, in.nowS);
        return d;
    }

    // manual override (active and not expired) has priority
    bool overrideActive = in.manual.active && isControlMode(in.manual.mode) &&
                          (in.manual.expiresAtS == 0 || in.nowS < in.manual.expiresAtS);
    if (overrideActive) {
        d.mode = in.manual.mode;
        d.reason = kReasonManual;
        if (d.mode == kModeOff) {
            if (mem.power && !canTurnOff(mem, in.nowS, p.minOnS)) { d.power = true; d.reason = kReasonMinOn; }
            else { d.power = false; applyPower(mem, false, in.nowS); }
            return d;
        }
        // forced cool/heat/auto -> on
        if (!mem.power && !canTurnOn(mem, in.nowS, p.minOffS)) { d.power = false; d.reason = kReasonMinOff; return d; }
        if (d.mode == kModeAuto) d.mode = chooseAutoMode(p, in, mem);
        d.power = true;
        mem.lastMode = (d.mode == kModeHeat) ? kModeHeat : kModeCool;
        applyPower(mem, true, in.nowS);
        return d;
    }

    if (p.mode == kModeOff) {
        d.power = false; d.reason = kReasonProfileOff; applyPower(mem, false, in.nowS); return d;
    }

    if (!in.sensorOk) {
        d.power = false; d.reason = kReasonSensorFault; applyPower(mem, false, in.nowS); return d;
    }

    int16_t t = in.tempDeci;
    int16_t target = p.targetDeci;
    int16_t hyst = p.hystDeci;
    uint8_t mode = p.mode;
    if (mode == kModeAuto) mode = chooseAutoMode(p, in, mem);

    bool wantPower = mem.power;
    uint8_t reason = kReasonHold;
    if (mode == kModeCool) {
        if (!mem.power) {
            if (t >= (int16_t)(target + hyst)) { wantPower = true; reason = kReasonCoolOn; }
            else { wantPower = false; reason = kReasonOff; }
        } else {
            if (t <= (int16_t)(target - hyst)) { wantPower = false; reason = kReasonCoolOff; }
            else { wantPower = true; reason = kReasonHold; }
        }
    } else { // heat
        if (!mem.power) {
            if (t <= (int16_t)(target - hyst)) { wantPower = true; reason = kReasonHeatOn; }
            else { wantPower = false; reason = kReasonOff; }
        } else {
            if (t >= (int16_t)(target + hyst)) { wantPower = false; reason = kReasonHeatOff; }
            else { wantPower = true; reason = kReasonHold; }
        }
    }

    // protections
    if (wantPower && !mem.power && !canTurnOn(mem, in.nowS, p.minOffS)) {
        d.power = false; d.mode = mode; d.reason = kReasonMinOff; return d;
    }
    if (!wantPower && mem.power && !canTurnOff(mem, in.nowS, p.minOnS)) {
        d.power = true; d.mode = mode; d.reason = kReasonMinOn; mem.lastMode = (mode == kModeHeat) ? kModeHeat : kModeCool; return d;
    }

    d.power = wantPower;
    d.mode = mode;
    d.reason = reason;
    if (wantPower) mem.lastMode = (mode == kModeHeat) ? kModeHeat : kModeCool;
    applyPower(mem, wantPower, in.nowS);
    if (!wantPower && reason == kReasonHold) d.reason = kReasonOff;
    return d;
}

} // namespace IrControl
