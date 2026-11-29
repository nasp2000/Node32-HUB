#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <string>

#include "tdk_program.h"

namespace {

TdkProgStep step(float v, float i, uint16_t ramp, uint16_t hold,
                 uint8_t until = TDK_UNTIL_NONE, float untilVal = 0.0f,
                 uint16_t stable = 0) {
    TdkProgStep s;
    s.v = v; s.i = i; s.ramp_s = ramp; s.hold_s = hold;
    s.until = until; s.until_val = untilVal; s.until_stable_s = stable;
    return s;
}

TdkProgram base() {
    TdkProgram p;
    memset(&p, 0, sizeof(p));
    strcpy(p.name, "bench");
    p.n = 2;
    p.steps[0] = step(0.0f, 0.5f, 0, 5);
    p.steps[1] = step(10.0f, 0.5f, 10, 10);
    p.lim.vmax = 20.0f;
    p.lim.imax = 1.0f;
    p.lim.pmax = 20.0f;
    p.lim.whmax = 5.0f;
    p.repeat = 1;
    p.out_off_end = 1;
    p.tick_ms = 2000;
    return p;
}

} // namespace

TEST_CASE("validation accepts a normal program") {
    TdkProgram p = base();
    char err[64];
    CHECK(tdkProgValidate(p, 600.0f, 1.3f, err, sizeof(err)));
    CHECK(std::string(err).empty());
}

TEST_CASE("validation rejects each unsafe edge") {
    char err[64];

    TdkProgram p = base();
    p.n = 0;
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));
    CHECK(std::string(err).find("steps") != std::string::npos);

    p = base();
    p.n = TDK_PROG_MAX_STEPS + 1;
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));

    p = base();
    p.steps[1].v = 21.0f;                     // above V max
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));
    CHECK(std::string(err).find("voltage") != std::string::npos);

    p = base();
    p.steps[1].i = 1.1f;                      // above I max
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));

    p = base();
    p.lim.vmax = 700.0f;                      // above the unit rating
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));

    p = base();
    p.lim.imax = 2.0f;                        // above the unit rating
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));

    p = base();
    p.lim.pmax = 1000.0f;                     // above V*I
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));

    p = base();
    p.tick_ms = 200;                          // too fast
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));

    p = base();
    p.repeat = 0;
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));

    p = base();
    p.name[0] = '\0';
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));

    p = base();
    p.steps[0].ramp_s = 0;
    p.steps[0].hold_s = 0;
    p.steps[1].ramp_s = 0;
    p.steps[1].hold_s = 0;
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));
    CHECK(std::string(err).find("duration") != std::string::npos);
}

TEST_CASE("condition thresholds are validated against the limits") {
    char err[64];
    TdkProgram p = base();
    p.steps[0] = step(0, 0.5f, 0, 5, TDK_UNTIL_I_BELOW, 0.1f, 30);
    CHECK(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));

    p.steps[0].until_val = 2.0f;              // above I max
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));

    p = base();
    p.steps[0] = step(0, 0.5f, 0, 5, TDK_UNTIL_V_ABOVE, 25.0f, 10); // above V max
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));

    p = base();
    p.steps[0] = step(0, 0.5f, 0, 5, 9, 1.0f, 10); // unknown mode
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));

    p = base();
    p.steps[0] = step(0, 0.5f, 0, 5, TDK_UNTIL_V_BELOW, 1.0f, 4000); // window too long
    CHECK_FALSE(tdkProgValidate(p, 600, 1.3f, err, sizeof(err)));
}

TEST_CASE("ramp targets are linear and clamp at both ends") {
    const TdkProgStep s = step(10.0f, 1.0f, 10, 0);
    float v = 0, i = 0;

    tdkProgTargets(s, 0, 0.0f, 0.0f, &v, &i);
    CHECK(v == doctest::Approx(0.0));
    CHECK(i == doctest::Approx(0.0));

    tdkProgTargets(s, 5000, 0.0f, 0.0f, &v, &i);
    CHECK(v == doctest::Approx(5.0));
    CHECK(i == doctest::Approx(0.5));

    tdkProgTargets(s, 10000, 0.0f, 0.0f, &v, &i);
    CHECK(v == doctest::Approx(10.0));
    CHECK(i == doctest::Approx(1.0));

    tdkProgTargets(s, 25000, 0.0f, 0.0f, &v, &i);   // past the ramp: hold
    CHECK(v == doctest::Approx(10.0));
    CHECK(i == doctest::Approx(1.0));

    // Ramp from a non-zero previous setpoint, downwards.
    const TdkProgStep down = step(0.0f, 0.2f, 10, 0);
    tdkProgTargets(down, 2500, 10.0f, 1.0f, &v, &i);
    CHECK(v == doctest::Approx(7.5));
    CHECK(i == doctest::Approx(0.8));
}

TEST_CASE("a zero ramp jumps to the target") {
    const TdkProgStep s = step(5.0f, 0.25f, 0, 3);
    float v = -1, i = -1;
    tdkProgTargets(s, 0, 0.0f, 0.0f, &v, &i);
    CHECK(v == doctest::Approx(5.0));
    CHECK(i == doctest::Approx(0.25));
}

TEST_CASE("step completion: ramp + hold, and condition steps wait for stable") {
    const TdkProgStep timed = step(10, 1, 10, 5);
    CHECK_FALSE(tdkProgStepDone(timed, 14999, 0));
    CHECK(tdkProgStepDone(timed, 15000, 0));

    const TdkProgStep cond = step(10, 1, 10, 5, TDK_UNTIL_I_BELOW, 0.1f, 20);
    CHECK_FALSE(tdkProgStepDone(cond, 15000, 19999));
    CHECK(tdkProgStepDone(cond, 15000, 20000));
    CHECK_FALSE(tdkProgStepDone(cond, 14999, 60000));   // condition alone is not enough
}

TEST_CASE("until conditions compare the measured value") {
    CHECK(tdkProgUntilMet(TDK_UNTIL_I_BELOW, 0.10f, 12.0f, 0.09f));
    CHECK_FALSE(tdkProgUntilMet(TDK_UNTIL_I_BELOW, 0.10f, 12.0f, 0.11f));
    CHECK(tdkProgUntilMet(TDK_UNTIL_V_ABOVE, 13.8f, 13.9f, 0.5f));
    CHECK_FALSE(tdkProgUntilMet(TDK_UNTIL_V_ABOVE, 13.8f, 13.7f, 0.5f));
    CHECK(tdkProgUntilMet(TDK_UNTIL_V_BELOW, 5.0f, 4.9f, 0.5f));
    CHECK(tdkProgUntilMet(TDK_UNTIL_I_ABOVE, 0.5f, 12.0f, 0.6f));
    CHECK_FALSE(tdkProgUntilMet(TDK_UNTIL_NONE, 0.0f, 0.0f, 0.0f));
}

TEST_CASE("hard limits trip with ripple tolerance") {
    const TdkProgram p = base();
    char why[32];

    CHECK_FALSE(tdkProgLimitBreach(p, 20.3f, 0.5f, 0.0, why, sizeof(why)));  // inside 2%+0.05
    CHECK(tdkProgLimitBreach(p, 21.0f, 0.5f, 0.0, why, sizeof(why)));
    CHECK(std::string(why) == "over-voltage");

    CHECK_FALSE(tdkProgLimitBreach(p, 1.0f, 1.04f, 0.0, why, sizeof(why)));
    CHECK(tdkProgLimitBreach(p, 1.0f, 1.2f, 0.0, why, sizeof(why)));
    CHECK(std::string(why) == "over-current");

    TdkProgram lowPower = base();
    lowPower.lim.pmax = 10.0f;               // below Vmax*Imax on purpose
    CHECK_FALSE(tdkProgLimitBreach(lowPower, 12.0f, 0.5f, 0.0, why, sizeof(why)));  // 6 W
    CHECK(tdkProgLimitBreach(lowPower, 19.0f, 0.6f, 0.0, why, sizeof(why)));        // 11.4 W
    CHECK(std::string(why) == "over-power");

    CHECK_FALSE(tdkProgLimitBreach(p, 5.0f, 0.5f, 4.9, why, sizeof(why)));
    CHECK(tdkProgLimitBreach(p, 5.0f, 0.5f, 5.1, why, sizeof(why)));
    CHECK(std::string(why) == "energy limit");

    TdkProgram noEnergy = base();
    noEnergy.lim.whmax = 0.0f;                 // 0 disables the energy cap
    CHECK_FALSE(tdkProgLimitBreach(noEnergy, 5.0f, 0.5f, 1e9, why, sizeof(why)));
}

TEST_CASE("energy integration is per hour and ignores bad samples") {
    double wh = 0.0;
    wh = tdkProgEnergyAdd(wh, 10.0f, 1.0f, 30000UL);     // 10 W for 30 s
    CHECK(wh == doctest::Approx(10.0 * 30.0 / 3600.0));

    wh = 0.0;
    wh = tdkProgEnergyAdd(wh, 10.0f, 1.0f, 3600000UL);   // a stalled loop is clamped to 30 s
    CHECK(wh == doctest::Approx(10.0 * 30.0 / 3600.0));

    wh = 5.0;
    CHECK(tdkProgEnergyAdd(wh, 0.0f, 1.0f, 1000) == doctest::Approx(5.0));
    CHECK(tdkProgEnergyAdd(wh, 10.0f, 0.0f, 1000) == doctest::Approx(5.0));
    CHECK(tdkProgEnergyAdd(wh, 10.0f, 1.0f, 0) == doctest::Approx(5.0));
}

TEST_CASE("estimated duration adds every repeat") {
    TdkProgram p = base();          // 5 s + 20 s
    CHECK(tdkProgTotalMs(p) == 25000UL);
    p.repeat = 3;
    CHECK(tdkProgTotalMs(p) == 75000UL);
}

TEST_CASE("clamp keeps values inside the requested window") {
    CHECK(tdkProgClampF(-1.0f, 0.0f, 10.0f) == doctest::Approx(0.0));
    CHECK(tdkProgClampF(11.0f, 0.0f, 10.0f) == doctest::Approx(10.0));
    CHECK(tdkProgClampF(4.0f, 0.0f, 10.0f) == doctest::Approx(4.0));
}
