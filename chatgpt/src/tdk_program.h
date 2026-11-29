#pragma once
// TDK-Lambda program sequencer: pure model + maths (no Arduino, no globals).
//
// A program is a list of steps (target V/I, ramp, minimum hold, optional end
// condition) plus hard limits. The runtime in tdk_lambda.cpp walks it: ramps are
// linear from the setpoints of the previous step, every step ends after
// ramp+hold, and a step with `until` also waits for its condition to hold for
// `until_stable_s`. Everything here is native-tested (test_tdk_program.cpp).
//
// Safety rules encoded here (server-side validation, never only in the page):
//  - target V/I inside the program limits and inside the unit rating;
//  - limits inside the unit rating; power/energy caps positive;
//  - tick within 1..10 s (faster only adds line traffic on a shared RS232);
//  - at least one step and at least one non-zero duration.

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define TDK_PROG_MAX_STEPS   12
#define TDK_PROG_NAME_LEN    24
#define TDK_PROG_TICK_MIN_MS 1000
#define TDK_PROG_TICK_MAX_MS 10000
#define TDK_PROG_RAMP_MAX_S  3600
#define TDK_PROG_HOLD_MAX_S  86400
#define TDK_PROG_STABLE_MAX_S 3600
#define TDK_PROG_REPEAT_MAX  20

// Step end condition (all zero-safe).
enum TdkProgUntil {
    TDK_UNTIL_NONE    = 0,  // time only (ramp + hold)
    TDK_UNTIL_I_BELOW = 1,  // end when current falls below the threshold (CC-CV)
    TDK_UNTIL_V_ABOVE = 2,  // end when voltage rises above the threshold
    TDK_UNTIL_V_BELOW = 3,  // end when voltage falls below the threshold
    TDK_UNTIL_I_ABOVE = 4   // end when current rises above the threshold
};

struct TdkProgStep {
    float    v;               // target volts for this step
    float    i;               // target amps (current limit) for this step
    uint32_t ramp_s;          // linear ramp from the previous setpoints (0 = step)
    uint32_t hold_s;          // minimum dwell after the ramp
    uint8_t  until;           // TdkProgUntil
    float    until_val;       // threshold for `until`
    uint16_t until_stable_s;  // condition must hold this long
};

struct TdkProgLimits {
    float vmax;   // hard ceiling used by the runtime and validated here
    float imax;
    float pmax;   // watts
    float whmax;  // energy for the whole run (0 = no energy cap)
};

struct TdkProgram {
    char         name[TDK_PROG_NAME_LEN];
    uint8_t      n;                              // steps in use (1..TDK_PROG_MAX_STEPS)
    TdkProgStep  steps[TDK_PROG_MAX_STEPS];
    TdkProgLimits lim;
    uint8_t      repeat;       // 1..TDK_PROG_REPEAT_MAX
    uint8_t      out_off_end;  // 1 = OUT 0 when the program ends or aborts
    uint16_t     tick_ms;      // setpoint update cadence
};

static inline float tdkProgClampF(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline float tdkProgLerp(float a, float b, float f) {
    if (f <= 0.0f) return a;
    if (f >= 1.0f) return b;
    return a + (b - a) * f;
}

// Setpoint at `elapsedMs` into a step, ramping from the previous setpoints.
static inline void tdkProgTargets(const TdkProgStep& st, uint32_t elapsedMs,
                                  float fromV, float fromI,
                                  float* outV, float* outI) {
    float f = 1.0f;
    if (st.ramp_s > 0) {
        const uint32_t rampMs = (uint32_t)st.ramp_s * 1000UL;
        f = (elapsedMs >= rampMs) ? 1.0f : ((float)elapsedMs / (float)rampMs);
    }
    if (outV) *outV = tdkProgLerp(fromV, st.v, f);
    if (outI) *outI = tdkProgLerp(fromI, st.i, f);
}

static inline bool tdkProgUntilMet(uint8_t until, float untilVal,
                                   float vMeas, float iMeas) {
    switch (until) {
        case TDK_UNTIL_I_BELOW: return iMeas <= untilVal;
        case TDK_UNTIL_V_ABOVE: return vMeas >= untilVal;
        case TDK_UNTIL_V_BELOW: return vMeas <= untilVal;
        case TDK_UNTIL_I_ABOVE: return iMeas >= untilVal;
        default: return false;
    }
}

// A step is done once the ramp is complete, the minimum hold elapsed and (for
// condition steps) the condition has held long enough.
static inline bool tdkProgStepDone(const TdkProgStep& st, uint32_t elapsedMs,
                                   uint32_t untilHeldMs) {
    const uint32_t needMs = ((uint32_t)st.ramp_s + (uint32_t)st.hold_s) * 1000UL;
    if (elapsedMs < needMs) return false;
    if (st.until == TDK_UNTIL_NONE) return true;
    return untilHeldMs >= (uint32_t)st.until_stable_s * 1000UL;
}

// Estimated duration (condition steps count only ramp+hold; the real run can be
// longer). Used by the page summary, never by the runtime.
static inline uint32_t tdkProgTotalMs(const TdkProgram& p) {
    uint64_t ms = 0;
    for (uint8_t k = 0; k < p.n && k < TDK_PROG_MAX_STEPS; ++k) {
        ms += ((uint32_t)p.steps[k].ramp_s + (uint32_t)p.steps[k].hold_s) * 1000ULL;
    }
    uint32_t rep = (p.repeat < 1) ? 1 : p.repeat;
    ms *= rep;
    return (ms > 0xFFFFFFFFULL) ? 0xFFFFFFFFUL : (uint32_t)ms;
}

static inline void tdkProgSetErr(char* err, size_t n, const char* text) {
    if (!err || n == 0) return;
    snprintf(err, n, "%s", text ? text : "");
}

static inline bool tdkProgValidate(const TdkProgram& p, float rateV, float rateI,
                                   char* err, size_t errLen) {
    if (err && errLen) err[0] = '\0';
    if (p.n < 1 || p.n > TDK_PROG_MAX_STEPS) {
        tdkProgSetErr(err, errLen, "program needs 1..12 steps");
        return false;
    }
    if (p.repeat < 1 || p.repeat > TDK_PROG_REPEAT_MAX) {
        tdkProgSetErr(err, errLen, "repeat must be 1..20");
        return false;
    }
    if (p.tick_ms < TDK_PROG_TICK_MIN_MS || p.tick_ms > TDK_PROG_TICK_MAX_MS) {
        tdkProgSetErr(err, errLen, "tick must be 1..10 s");
        return false;
    }
    if (!(rateV > 0.0f) || !(rateI > 0.0f)) {
        tdkProgSetErr(err, errLen, "unit rating not set");
        return false;
    }
    if (!(p.lim.vmax > 0.0f) || p.lim.vmax > rateV + 0.001f) {
        tdkProgSetErr(err, errLen, "V max outside the unit rating");
        return false;
    }
    if (!(p.lim.imax > 0.0f) || p.lim.imax > rateI + 0.0001f) {
        tdkProgSetErr(err, errLen, "I max outside the unit rating");
        return false;
    }
    if (!(p.lim.pmax > 0.0f) || p.lim.pmax > rateV * rateI + 0.01f) {
        tdkProgSetErr(err, errLen, "P max outside the unit rating");
        return false;
    }
    if (p.lim.whmax < 0.0f || p.lim.whmax > 1000000.0f) {
        tdkProgSetErr(err, errLen, "energy limit out of range");
        return false;
    }
    if (p.name[0] == '\0') {
        tdkProgSetErr(err, errLen, "program name is empty");
        return false;
    }

    uint64_t totalMs = 0;
    for (uint8_t k = 0; k < p.n; ++k) {
        const TdkProgStep& st = p.steps[k];
        if (st.v < 0.0f || st.v > p.lim.vmax + 0.001f) {
            tdkProgSetErr(err, errLen, "step voltage above V max");
            return false;
        }
        if (st.i < 0.0f || st.i > p.lim.imax + 0.0001f) {
            tdkProgSetErr(err, errLen, "step current above I max");
            return false;
        }
        if (st.ramp_s > TDK_PROG_RAMP_MAX_S) {
            tdkProgSetErr(err, errLen, "step ramp above 3600 s");
            return false;
        }
        if (st.hold_s > TDK_PROG_HOLD_MAX_S) {
            tdkProgSetErr(err, errLen, "step hold above 86400 s");
            return false;
        }
        if (st.until != TDK_UNTIL_NONE) {
            if (st.until > TDK_UNTIL_I_ABOVE) {
                tdkProgSetErr(err, errLen, "unknown step condition");
                return false;
            }
            if (st.until == TDK_UNTIL_I_BELOW || st.until == TDK_UNTIL_I_ABOVE) {
                if (st.until_val < 0.0f || st.until_val > p.lim.imax + 0.0001f) {
                    tdkProgSetErr(err, errLen, "current condition out of range");
                    return false;
                }
            } else {
                if (st.until_val < 0.0f || st.until_val > p.lim.vmax + 0.001f) {
                    tdkProgSetErr(err, errLen, "voltage condition out of range");
                    return false;
                }
            }
            if (st.until_stable_s > TDK_PROG_STABLE_MAX_S) {
                tdkProgSetErr(err, errLen, "condition window above 3600 s");
                return false;
            }
        }
        totalMs += ((uint32_t)st.ramp_s + (uint32_t)st.hold_s) * 1000ULL;
    }
    if (totalMs == 0) {
        tdkProgSetErr(err, errLen, "program has no duration");
        return false;
    }
    return true;
}

// v*i integrated over dt; dtMs is clamped to the tick so a stalled loop cannot
// invent energy.
static inline double tdkProgEnergyAdd(double wh, float v, float i, uint32_t dtMs) {
    if (!(v > 0.0f) || !(i > 0.0f) || dtMs == 0) return wh;
    if (dtMs > 30000UL) dtMs = 30000UL;
    return wh + (double)v * (double)i * ((double)dtMs / 3600000.0);
}

// Hard-limit breach while running. Tolerances absorb ripple and display
// rounding: 2% + one display step.
static inline bool tdkProgLimitBreach(const TdkProgram& p, float vMeas, float iMeas,
                                      double energyWh, char* why, size_t whyLen) {
    if (why && whyLen) why[0] = '\0';
    if (vMeas > p.lim.vmax * 1.02f + 0.05f) {
        tdkProgSetErr(why, whyLen, "over-voltage");
        return true;
    }
    if (iMeas > p.lim.imax * 1.05f + 0.01f) {
        tdkProgSetErr(why, whyLen, "over-current");
        return true;
    }
    if (p.lim.pmax > 0.0f && vMeas * iMeas > p.lim.pmax * 1.05f + 0.5f) {
        tdkProgSetErr(why, whyLen, "over-power");
        return true;
    }
    if (p.lim.whmax > 0.0f && energyWh > (double)p.lim.whmax) {
        tdkProgSetErr(why, whyLen, "energy limit");
        return true;
    }
    return false;
}
