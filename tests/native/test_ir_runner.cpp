#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "ir_runner.h"

#include <string.h>

using namespace IrSchedule;
using namespace IrRunner;

static DateTime DT(int y, int mo, int d, int h, int mi) {
    DateTime t{};
    t.date.year = (int16_t)y; t.date.month = (uint8_t)mo; t.date.day = (uint8_t)d;
    t.time.hour = (uint8_t)h; t.time.minute = (uint8_t)mi;
    return t;
}

static Action Act(bool power, uint8_t mode, uint8_t temp, uint8_t brand = IrAc::kBrandHaier) {
    Action a{};
    a.brand = brand;
    a.state.power = power;
    a.state.mode = mode;
    a.state.tempC = temp;
    a.state.fan = IrAc::kFanAuto;
    a.state.swing = false;
    return a;
}

static ScheduleConfig CfgWithWeekly() {
    ScheduleConfig cfg;
    setDefaults(cfg);
    cfg.enabled = true;
    cfg.holidayAsSunday = false;
    WeeklyRule& w = cfg.weekly[0];
    w.used = true; w.enabled = true;
    w.daysMask = 0xFF;
    w.start = {8, 0};
    w.end = {18, 0};
    w.action = Act(true, IrAc::kModeCool, 24);
    return cfg;
}

TEST_CASE("runner: disabled config never sends") {
    ScheduleConfig cfg = CfgWithWeekly();
    cfg.enabled = false;
    State s; init(s);
    Step st = step(cfg, DT(2026, 6, 15, 10, 0), s);
    CHECK_FALSE(st.shouldSend);
    CHECK_FALSE(st.hasAction);
}

TEST_CASE("runner: invalid date/time ignored") {
    ScheduleConfig cfg = CfgWithWeekly();
    State s; init(s);
    DateTime bad = DT(2026, 13, 40, 25, 70);
    Step st = step(cfg, bad, s);
    CHECK_FALSE(st.shouldSend);
}

TEST_CASE("runner: first active action sends once") {
    ScheduleConfig cfg = CfgWithWeekly();
    State s; init(s);
    Step st = step(cfg, DT(2026, 6, 15, 10, 0), s);
    CHECK(st.shouldSend);
    CHECK(st.hasAction);
    CHECK(st.action.state.power);
    CHECK(st.action.state.tempC == 24);
    CHECK(std::string(st.reason) == "weekly");
    // same minute / same action -> no repeat
    st = step(cfg, DT(2026, 6, 15, 10, 0), s);
    CHECK_FALSE(st.shouldSend);
    st = step(cfg, DT(2026, 6, 15, 10, 1), s);
    CHECK_FALSE(st.shouldSend);
}

TEST_CASE("runner: action change sends new state") {
    ScheduleConfig cfg = CfgWithWeekly();
    State s; init(s);
    step(cfg, DT(2026, 6, 15, 8, 0), s);
    cfg.weekly[0].action = Act(true, IrAc::kModeHeat, 21);
    Step st = step(cfg, DT(2026, 6, 15, 9, 0), s);
    CHECK(st.shouldSend);
    CHECK(st.action.state.mode == IrAc::kModeHeat);
    CHECK(st.action.state.tempC == 21);
}

TEST_CASE("runner: end of block sends off transition") {
    ScheduleConfig cfg = CfgWithWeekly();
    State s; init(s);
    step(cfg, DT(2026, 6, 15, 17, 59), s);
    Step st = step(cfg, DT(2026, 6, 15, 18, 0), s);
    CHECK(st.shouldSend);
    CHECK_FALSE(st.hasAction);
    CHECK_FALSE(st.action.state.power);
    CHECK(std::string(st.reason) == "off");
    // no repeated off
    st = step(cfg, DT(2026, 6, 15, 18, 1), s);
    CHECK_FALSE(st.shouldSend);
}

TEST_CASE("runner: idle schedule with no prior action sends nothing") {
    ScheduleConfig cfg = CfgWithWeekly();
    State s; init(s);
    Step st = step(cfg, DT(2026, 6, 15, 19, 0), s);
    CHECK_FALSE(st.shouldSend);
}

TEST_CASE("runner: exception overrides weekly and reverts") {
    ScheduleConfig cfg = CfgWithWeekly();
    DateException& ex = cfg.exceptions[0];
    ex.used = true; ex.enabled = true;
    ex.date = DT(2026, 6, 15, 0, 0).date;
    ex.allDay = true;
    ex.action = Act(true, IrAc::kModeHeat, 26);
    State s; init(s);
    Step st = step(cfg, DT(2026, 6, 15, 10, 0), s);
    CHECK(st.shouldSend);
    CHECK(st.action.state.mode == IrAc::kModeHeat);
    CHECK(std::string(st.reason) == "exception");
    // next day revert to weekly cool
    st = step(cfg, DT(2026, 6, 16, 10, 0), s);
    CHECK(st.shouldSend);
    CHECK(st.action.state.mode == IrAc::kModeCool);
    CHECK(std::string(st.reason) == "weekly");
}

TEST_CASE("runner: temporary program wins over exception") {
    ScheduleConfig cfg = CfgWithWeekly();
    cfg.exceptions[0].used = true; cfg.exceptions[0].enabled = true;
    cfg.exceptions[0].date = DT(2026, 6, 15, 0, 0).date;
    cfg.exceptions[0].allDay = true;
    cfg.exceptions[0].action = Act(true, IrAc::kModeHeat, 26);
    TemporaryProgram& tmp = cfg.temporary[0];
    tmp.used = true; tmp.enabled = true;
    tmp.start = DT(2026, 6, 15, 9, 0);
    tmp.end = DT(2026, 6, 15, 11, 0);
    tmp.action = Act(true, IrAc::kModeCool, 19);
    State s; init(s);
    Step st = step(cfg, DT(2026, 6, 15, 10, 0), s);
    CHECK(st.shouldSend);
    CHECK(st.action.state.tempC == 19);
    CHECK(std::string(st.reason) == "temporary");
    st = step(cfg, DT(2026, 6, 15, 11, 0), s);
    CHECK(st.shouldSend);
    CHECK(st.action.state.mode == IrAc::kModeHeat);
    CHECK(std::string(st.reason) == "exception");
}

TEST_CASE("runner: vacation overrides weekly") {
    ScheduleConfig cfg = CfgWithWeekly();
    Vacation& v = cfg.vacations[0];
    v.used = true; v.enabled = true;
    v.startDate = DT(2026, 6, 15, 0, 0).date;
    v.endDate = DT(2026, 6, 20, 0, 0).date;
    v.action = Act(true, IrAc::kModeHeat, 18);
    State s; init(s);
    Step st = step(cfg, DT(2026, 6, 17, 10, 0), s);
    CHECK(st.shouldSend);
    CHECK(st.action.state.tempC == 18);
    CHECK(std::string(st.reason) == "vacation");
}

TEST_CASE("runner: disabled schedule resets applied state") {
    ScheduleConfig cfg = CfgWithWeekly();
    State s; init(s);
    step(cfg, DT(2026, 6, 15, 10, 0), s);
    cfg.enabled = false;
    Step st = step(cfg, DT(2026, 6, 15, 11, 0), s);
    CHECK_FALSE(st.shouldSend);
    // re-enable while active should send again
    cfg.enabled = true;
    st = step(cfg, DT(2026, 6, 15, 12, 0), s);
    CHECK(st.shouldSend);
    CHECK(st.hasAction);
}

TEST_CASE("runner: brand is preserved in off transition") {
    ScheduleConfig cfg = CfgWithWeekly();
    cfg.weekly[0].action = Act(true, IrAc::kModeCool, 24, IrAc::kBrandBekko);
    State s; init(s);
    step(cfg, DT(2026, 6, 15, 10, 0), s);
    Step st = step(cfg, DT(2026, 6, 15, 18, 0), s);
    CHECK(st.shouldSend);
    CHECK_FALSE(st.hasAction);
    CHECK(st.action.brand == IrAc::kBrandBekko);
    CHECK_FALSE(st.action.state.power);
}

TEST_CASE("runner: midnight-crossing weekly rule stays applied") {
    ScheduleConfig cfg; setDefaults(cfg);
    cfg.enabled = true;
    WeeklyRule& w = cfg.weekly[0];
    w.used = true; w.enabled = true;
    w.daysMask = 0xFF;
    w.start = {22, 0};
    w.end = {6, 0};
    w.action = Act(true, IrAc::kModeHeat, 20);
    State s; init(s);
    Step st = step(cfg, DT(2026, 6, 15, 23, 0), s);
    CHECK(st.shouldSend);
    st = step(cfg, DT(2026, 6, 16, 2, 0), s);
    CHECK_FALSE(st.shouldSend);
    st = step(cfg, DT(2026, 6, 16, 6, 0), s);
    CHECK(st.shouldSend);
    CHECK_FALSE(st.hasAction);
}

TEST_CASE("runner: holidays as Sunday respected") {
    ScheduleConfig cfg; setDefaults(cfg);
    cfg.enabled = true;
    cfg.holidayAsSunday = true;
    WeeklyRule& w = cfg.weekly[0];
    w.used = true; w.enabled = true;
    w.daysMask = 0x01; // Sunday only
    w.start = {9, 0}; w.end = {11, 0};
    w.action = Act(true, IrAc::kModeCool, 25);
    State s; init(s);
    // 2026-12-08 (Tuesday) is a Portuguese national holiday -> behaves as Sunday
    Step st = step(cfg, DT(2026, 12, 8, 10, 0), s);
    CHECK(st.shouldSend);
    CHECK(st.hasAction);
    // ordinary Tuesday -> no action
    State s2; init(s2);
    st = step(cfg, DT(2026, 12, 9, 10, 0), s2);
    CHECK_FALSE(st.shouldSend);
}
