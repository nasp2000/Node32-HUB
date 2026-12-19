#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "ir_control.h"

using namespace IrControl;

static Profile P(uint8_t mode, int16_t targetDeci, int16_t hystDeci, uint32_t minOnS=0, uint32_t minOffS=0) {
    Profile p{}; p.valid=true; p.mode=mode; p.targetDeci=targetDeci; p.hystDeci=hystDeci; p.minOnS=minOnS; p.minOffS=minOffS; p.fan=IrAc::kFanAuto; p.swing=false; return p;
}
static Input In(uint32_t nowS, int16_t tempDeci, const Profile& p) {
    Input i{}; i.nowS=nowS; i.tempDeci=tempDeci; i.sensorOk=true; i.hasProfile=true; i.profile=p; i.manual={false,kModeOff,0}; return i;
}

TEST_CASE("control: cool turns on at upper threshold and off at lower (exact)") {
    Memory m; initMemory(m);
    Profile p = P(kModeCool, 240, 5);
    Decision d = decide(In(0, 244, p), m); // below on threshold
    CHECK(d.power == false);
    d = decide(In(10, 245, p), m); // >= 24.0+0.5
    CHECK(d.power == true);
    CHECK(d.reason == kReasonCoolOn);
    d = decide(In(20, 236, p), m); // still on (hysteresis)
    CHECK(d.power == true);
    d = decide(In(30, 235, p), m); // <= 24.0-0.5
    CHECK(d.power == false);
    CHECK(d.reason == kReasonCoolOff);
}

TEST_CASE("control: cool hysteresis holds inside band") {
    Memory m; initMemory(m);
    Profile p = P(kModeCool, 240, 10); // 23.0..25.0
    Decision d = decide(In(0, 250, p), m); CHECK(d.power == true);
    d = decide(In(10, 245, p), m); CHECK(d.power == true);
    d = decide(In(20, 236, p), m); CHECK(d.power == true);
    d = decide(In(30, 230, p), m); CHECK(d.power == false);
    d = decide(In(40, 244, p), m); CHECK(d.power == false); // still below on
}

TEST_CASE("control: heat turns on/off inverse") {
    Memory m; initMemory(m);
    Profile p = P(kModeHeat, 220, 5);
    Decision d = decide(In(0, 216, p), m);
    CHECK(d.power == false);
    d = decide(In(10, 215, p), m); // <= 21.5
    CHECK(d.power == true);
    CHECK(d.reason == kReasonHeatOn);
    d = decide(In(20, 224, p), m);
    CHECK(d.power == true);
    d = decide(In(30, 225, p), m); // >= 22.5
    CHECK(d.power == false);
    CHECK(d.reason == kReasonHeatOff);
}

TEST_CASE("control: auto chooses mode and does not oscillate in deadband") {
    Memory m; initMemory(m);
    Profile p = P(kModeAuto, 240, 10); // band 23.0..25.0
    Decision d = decide(In(0, 260, p), m); // hot
    CHECK(d.power == true);
    CHECK(d.mode == kModeCool);
    d = decide(In(10, 245, p), m); // inside band -> keep cool
    CHECK(d.power == true);
    CHECK(d.mode == kModeCool);
    d = decide(In(20, 230, p), m); // crosses low -> turns off (cool off at 23.0)
    CHECK(d.power == false);
    d = decide(In(30, 225, p), m); // now cold enough -> heat on
    CHECK(d.power == true);
    CHECK(d.mode == kModeHeat);
    d = decide(In(40, 245, p), m); // inside band -> keep heat (no oscillation)
    CHECK(d.power == true);
    CHECK(d.mode == kModeHeat);
}

TEST_CASE("control: min_on blocks turning off") {
    Memory m; initMemory(m);
    Profile p = P(kModeCool, 240, 5, /*minOn*/120, /*minOff*/0);
    Decision d = decide(In(0, 250, p), m); CHECK(d.power == true);
    d = decide(In(30, 200, p), m); // wants off but min_on not met
    CHECK(d.power == true);
    CHECK(d.reason == kReasonMinOn);
    d = decide(In(121, 200, p), m);
    CHECK(d.power == false);
    CHECK(d.reason == kReasonCoolOff);
}

TEST_CASE("control: min_off blocks turning on") {
    Memory m; initMemory(m);
    Profile p = P(kModeHeat, 220, 5, /*minOn*/0, /*minOff*/120);
    Decision d = decide(In(0, 230, p), m); CHECK(d.power == false); // ensure init off
    d = decide(In(10, 210, p), m); CHECK(d.power == true); // first on allowed (never been on)
    d = decide(In(20, 230, p), m); CHECK(d.power == false); // off
    d = decide(In(80, 210, p), m); // wants on but min_off not met
    CHECK(d.power == false);
    CHECK(d.reason == kReasonMinOff);
    d = decide(In(141, 210, p), m);
    CHECK(d.power == true);
    CHECK(d.reason == kReasonHeatOn);
}

TEST_CASE("control: manual override forces mode and expires") {
    Memory m; initMemory(m);
    Profile p = P(kModeCool, 240, 5);
    Input i = In(0, 230, p);
    i.manual = {true, kModeHeat, 100};
    Decision d = decide(i, m);
    CHECK(d.power == true);
    CHECK(d.mode == kModeHeat);
    CHECK(d.reason == kReasonManual);
    i.nowS = 50; i.tempDeci = 260; // would be cool, but manual heat still active
    d = decide(i, m);
    CHECK(d.reason == kReasonManual);
    CHECK(d.mode == kModeHeat);
    i.nowS = 100; i.manual.expiresAtS = 100; // expired (now >= exp not; use < exp)
    d = decide(i, m); // expired -> falls back to profile (cool, temp high)
    CHECK(d.reason != kReasonManual);
    CHECK(d.mode == kModeCool);
    CHECK(d.power == true);
}

TEST_CASE("control: manual off respected then returns to profile") {
    Memory m; initMemory(m);
    Profile p = P(kModeCool, 240, 5);
    Input i = In(0, 260, p);
    i.manual = {true, kModeOff, 50};
    Decision d = decide(i, m);
    CHECK(d.power == false);
    CHECK(d.reason == kReasonManual);
    i.nowS = 60; // expired
    d = decide(i, m);
    CHECK(d.power == true);
    CHECK(d.reason == kReasonCoolOn);
}

TEST_CASE("control: profile off forces OFF") {
    Memory m; initMemory(m);
    Profile p = P(kModeOff, 240, 5);
    Decision d = decide(In(0, 260, p), m);
    CHECK(d.power == false);
    CHECK(d.reason == kReasonProfileOff);
}

TEST_CASE("control: no profile -> OFF") {
    Memory m; initMemory(m);
    Input i{}; i.nowS=0; i.tempDeci=260; i.sensorOk=true; i.hasProfile=false; i.manual={false,kModeOff,0};
    Decision d = decide(i, m);
    CHECK(d.power == false);
    CHECK(d.reason == kReasonNoProfile);
}

TEST_CASE("control: sensor fault -> OFF") {
    Memory m; initMemory(m);
    Profile p = P(kModeCool, 240, 5);
    Input i = In(0, 260, p); i.sensorOk = false;
    Decision d = decide(i, m);
    CHECK(d.power == false);
    CHECK(d.reason == kReasonSensorFault);
}

TEST_CASE("control: invalid profile -> OFF") {
    Memory m; initMemory(m);
    Profile p = P(kModeCool, 240, 1 /* hyst too small */);
    Decision d = decide(In(0, 260, p), m);
    CHECK(d.power == false);
    CHECK(d.reason == kReasonInvalidProfile);
}

TEST_CASE("control: target clamped to IrAc limits and validation accepts edges") {
    Memory m; initMemory(m);
    Profile p = P(kModeCool, 160, 2);
    CHECK(validProfile(p) == true);
    p.targetDeci = 300; p.hystDeci = 30;
    CHECK(validProfile(p) == true);
    p.targetDeci = 150; CHECK(validProfile(p) == false);
    p.targetDeci = 310; CHECK(validProfile(p) == false);
    p.targetDeci = 240; p.hystDeci = 1; CHECK(validProfile(p) == false);
    p.hystDeci = 31; CHECK(validProfile(p) == false);

    // clamping in decision
    Profile p2 = P(kModeCool, 160, 5);
    Decision d = decide(In(0, 200, p2), m);
    CHECK(d.targetDeci == 160);
}

TEST_CASE("control: simulated cool sequence") {
    Memory m; initMemory(m);
    Profile p = P(kModeCool, 240, 5, 60, 60);
    // simulate warming up then cooling
    const int16_t temps[] = {230, 238, 244, 246, 248, 244, 240, 236, 234, 232, 238, 246};
    bool sawOn=false, sawOff=false;
    for (int k=0; k<12; k++) {
        Decision d = decide(In((uint32_t)k*120, temps[k], p), m);
        if (d.power) sawOn=true;
        if (sawOn && !d.power) sawOff=true;
    }
    CHECK(sawOn);
    CHECK(sawOff);
}
