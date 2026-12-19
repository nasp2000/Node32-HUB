#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "ir_schedule.h"
#include "ir_config.h"

#include <string.h>

using namespace IrSchedule;

static Date D(int y, int m, int d) { Date x; x.year=(int16_t)y; x.month=(uint8_t)m; x.day=(uint8_t)d; return x; }
static TimeHM Tm(int h, int m) { TimeHM t; t.hour=(uint8_t)h; t.minute=(uint8_t)m; return t; }
static DateTime DT(int y,int mo,int d,int h,int mi){ DateTime x; x.date=D(y,mo,d); x.time=Tm(h,mi); return x; }
static Action Act(bool power, uint8_t mode, uint8_t temp, uint8_t fan=IrAc::kFanAuto, uint8_t brand=IrAc::kBrandHaier) {
    Action a; a.brand=brand; a.state={power, mode, temp, fan, false}; return a;
}
static ScheduleConfig baseCfg() { ScheduleConfig c; setDefaults(c); c.enabled=true; return c; }

TEST_CASE("schedule: Easter Sunday and Portuguese movable holidays") {
    CHECK(compareDate(easterSunday(2024), D(2024,3,31)) == 0);
    CHECK(compareDate(easterSunday(2025), D(2025,4,20)) == 0);
    CHECK(compareDate(easterSunday(2026), D(2026,4,5)) == 0);
    bool movable = false;
    CHECK(isPortugueseNationalHoliday(D(2026,4,3), &movable));  CHECK(movable == true);  // Good Friday
    CHECK(isPortugueseNationalHoliday(D(2026,4,5), &movable));  CHECK(movable == true);  // Easter
    CHECK(isPortugueseNationalHoliday(D(2026,6,4), &movable));  CHECK(movable == true);  // Corpus Christi
    CHECK(isPortugueseNationalHoliday(D(2026,12,25), &movable)); CHECK(movable == false); // fixed
    CHECK(isPortugueseNationalHoliday(D(2026,6,10), &movable)); CHECK(movable == false);
    CHECK_FALSE(isPortugueseNationalHoliday(D(2026,12,24), &movable));
}

TEST_CASE("schedule: leap year 29 Feb valid and next day") {
    CHECK(isLeapYear(2024) == true);
    CHECK(isLeapYear(2025) == false);
    CHECK(isValidDate(D(2024,2,29)) == true);
    CHECK(isValidDate(D(2025,2,29)) == false);
    Date d = addDays(D(2024,2,29), 1);
    CHECK(compareDate(d, D(2024,3,1)) == 0);
}

TEST_CASE("schedule: Europe/Lisbon DST spring forward") {
    // 2026-03-29: 00:30 WET (+0), 01:30 is in gap -> treated as WEST (+60) by helper, 02:30 WEST (+60)
    CHECK(lisbonOffsetForLocal(D(2026,3,29), Tm(0,30)) == 0);
    CHECK(lisbonOffsetForLocal(D(2026,3,29), Tm(1,30)) == 60); // gap pushed
    CHECK(lisbonOffsetForLocal(D(2026,3,29), Tm(2,30)) == 60);
    // localToUtc: 01:00 WET exists (UTC+0) -> 01:00 UTC; 02:00 WEST (UTC+1) -> 01:00 UTC means gap
    int64_t before = localToUtcMin(DT(2026,3,29,0,30));
    int64_t at2 = localToUtcMin(DT(2026,3,29,2,30)); // 02:30 WEST = 01:30 UTC
    CHECK(at2 - before == 60); // only 60 minutes real time apart
    DateTime back = utcMinToLocal(at2);
    CHECK(back.date.month == 3); CHECK(back.date.day == 29);
    CHECK(back.time.hour == 2); CHECK(back.time.minute == 30);
}

TEST_CASE("schedule: Europe/Lisbon DST fall back") {
    // 2026-10-25: 01:30 treated as post-transition WET (+0) for determinism
    CHECK(lisbonOffsetForLocal(D(2026,10,25), Tm(0,30)) == 60);
    CHECK(lisbonOffsetForLocal(D(2026,10,25), Tm(1,30)) == 0);
    CHECK(lisbonOffsetForLocal(D(2026,10,25), Tm(2,30)) == 0);
    int64_t pre = localToUtcMin(DT(2026,10,25,0,30));  // 00:30 WEST = 23:30 UTC prev day
    int64_t post = localToUtcMin(DT(2026,10,25,2,30)); // 02:30 WET = 02:30 UTC
    CHECK(post - pre == 180);
}

TEST_CASE("schedule: weekly rule active on matching day/time") {
    ScheduleConfig cfg = baseCfg();
    WeeklyRule& r = cfg.weekly[0];
    r.used = true; r.enabled = true; r.daysMask = (uint8_t)(1u << 1); // Monday
    r.start = Tm(9,0); r.end = Tm(18,0); r.action = Act(true, IrAc::kModeCool, 24);
    Action out; char reason[16];
    CHECK(activeAction(cfg, DT(2026,12,21,10,0), out, reason)); // Monday
    CHECK(strcmp(reason, "weekly") == 0);
    CHECK(out.state.tempC == 24);
    CHECK_FALSE(activeAction(cfg, DT(2026,12,21,8,59), out, reason));
    CHECK_FALSE(activeAction(cfg, DT(2026,12,22,10,0), out, reason)); // Tuesday
}

TEST_CASE("schedule: midnight crossing") {
    ScheduleConfig cfg = baseCfg();
    WeeklyRule& r = cfg.weekly[0];
    r.used = true; r.enabled = true; r.daysMask = (uint8_t)(1u << 5); // Friday start
    r.start = Tm(22,0); r.end = Tm(2,0); r.action = Act(true, IrAc::kModeHeat, 20);
    Action out; char reason[16];
    CHECK(activeAction(cfg, DT(2026,12,18,23,0), out, reason)); // Fri night
    CHECK(activeAction(cfg, DT(2026,12,19,1,30), out, reason));  // Sat early (continuation)
    CHECK_FALSE(activeAction(cfg, DT(2026,12,19,2,0), out, reason)); // end boundary
    CHECK_FALSE(activeAction(cfg, DT(2026,12,19,23,0), out, reason)); // Sat night (not started Fri)
}

TEST_CASE("schedule: week boundary Sunday->Monday") {
    ScheduleConfig cfg = baseCfg();
    WeeklyRule& r = cfg.weekly[0];
    r.used = true; r.enabled = true; r.daysMask = (uint8_t)(1u << 0); // Sunday
    r.start = Tm(23,0); r.end = Tm(1,0); r.action = Act(true, IrAc::kModeCool, 23);
    Action out; char reason[16];
    CHECK(activeAction(cfg, DT(2026,12,20,23,30), out, reason)); // Sunday
    CHECK(activeAction(cfg, DT(2026,12,21,0,30), out, reason));  // Monday early
    CHECK_FALSE(activeAction(cfg, DT(2026,12,21,1,0), out, reason));
}

TEST_CASE("schedule: date exception overrides weekly") {
    ScheduleConfig cfg = baseCfg();
    WeeklyRule& r = cfg.weekly[0];
    r.used = true; r.enabled = true; r.daysMask = 0x7F; r.start = Tm(8,0); r.end = Tm(20,0);
    r.action = Act(true, IrAc::kModeCool, 24);
    DateException& e = cfg.exceptions[0];
    e.used = true; e.enabled = true; e.date = D(2026,12,24); e.allDay = false;
    e.start = Tm(14,0); e.end = Tm(18,0); e.action = Act(true, IrAc::kModeHeat, 21);
    Action out; char reason[16];
    CHECK(activeAction(cfg, DT(2026,12,24,15,0), out, reason));
    CHECK(strcmp(reason, "exception") == 0);
    CHECK(out.state.tempC == 21);
    CHECK(activeAction(cfg, DT(2026,12,24,10,0), out, reason));
    CHECK(strcmp(reason, "weekly") == 0);
}

TEST_CASE("schedule: vacation overrides weekly") {
    ScheduleConfig cfg = baseCfg();
    WeeklyRule& r = cfg.weekly[0];
    r.used = true; r.enabled = true; r.daysMask = 0x7F; r.start = Tm(0,0); r.end = Tm(23,59);
    r.action = Act(true, IrAc::kModeCool, 24);
    Vacation& v = cfg.vacations[0];
    v.used = true; v.enabled = true; v.startDate = D(2026,8,1); v.endDate = D(2026,8,15);
    v.action = Act(false, IrAc::kModeCool, 26);
    Action out; char reason[16];
    CHECK(activeAction(cfg, DT(2026,8,10,12,0), out, reason));
    CHECK(strcmp(reason, "vacation") == 0);
    CHECK(out.state.power == false);
    CHECK(activeAction(cfg, DT(2026,8,16,12,0), out, reason));
    CHECK(strcmp(reason, "weekly") == 0);
}

TEST_CASE("schedule: temporary program overrides exception and vacation") {
    ScheduleConfig cfg = baseCfg();
    Vacation& v = cfg.vacations[0];
    v.used = true; v.enabled = true; v.startDate = D(2026,12,20); v.endDate = D(2026,12,31);
    v.action = Act(false, IrAc::kModeCool, 26);
    TemporaryProgram& tp = cfg.temporary[0];
    tp.used = true; tp.enabled = true; tp.start = DT(2026,12,24,18,0); tp.end = DT(2026,12,25,2,0);
    tp.action = Act(true, IrAc::kModeHeat, 22);
    Action out; char reason[16];
    CHECK(activeAction(cfg, DT(2026,12,24,20,0), out, reason));
    CHECK(strcmp(reason, "temporary") == 0);
    CHECK(out.state.tempC == 22);
    CHECK(activeAction(cfg, DT(2026,12,25,1,0), out, reason)); // crosses midnight
    CHECK(strcmp(reason, "temporary") == 0);
    CHECK(activeAction(cfg, DT(2026,12,25,2,0), out, reason)); // end exclusive
    CHECK(strcmp(reason, "vacation") == 0);
}

TEST_CASE("schedule: holiday-as-Sunday mapping") {
    ScheduleConfig cfg = baseCfg();
    cfg.holidayAsSunday = true;
    WeeklyRule& r = cfg.weekly[0];
    r.used = true; r.enabled = true; r.daysMask = (uint8_t)(1u << 0); // Sunday only
    r.start = Tm(10,0); r.end = Tm(12,0); r.action = Act(true, IrAc::kModeAuto, 23);
    Action out; char reason[16];
    // 2026-12-25 is a Friday but a national holiday -> treated as Sunday
    CHECK(dayOfWeek(D(2026,12,25)) == 5);
    CHECK(activeAction(cfg, DT(2026,12,25,11,0), out, reason));
    CHECK(strcmp(reason, "weekly") == 0);
    // regular Friday (not holiday) should not match
    CHECK_FALSE(activeAction(cfg, DT(2026,12,18,11,0), out, reason));
}

TEST_CASE("schedule: nextTransitions returns first change and reason") {
    ScheduleConfig cfg = baseCfg();
    WeeklyRule& r = cfg.weekly[0];
    r.used = true; r.enabled = true; r.daysMask = (uint8_t)(1u << 1); // Monday
    r.start = Tm(9,0); r.end = Tm(10,0); r.action = Act(true, IrAc::kModeCool, 24);
    NextResult nr = nextTransitions(cfg, DT(2026,12,21,8,30), 5); // Monday 08:30
    CHECK(nr.ok);
    CHECK(nr.hasCurrent == false);
    REQUIRE(nr.count >= 2);
    CHECK(nr.next[0].atLocal.time.hour == 9);
    CHECK(nr.next[0].atLocal.time.minute == 0);
    CHECK(nr.next[0].hasAction == true);
    CHECK(strcmp(nr.next[0].reason, "weekly") == 0);
    CHECK(nr.next[1].atLocal.time.hour == 10);
    CHECK(nr.next[1].hasAction == false);
}

TEST_CASE("schedule: nextTransitions across DST spring forward") {
    ScheduleConfig cfg = baseCfg();
    WeeklyRule& r = cfg.weekly[0];
    r.used = true; r.enabled = true; r.daysMask = (uint8_t)(1u << 0); // Sunday 2026-03-29
    r.start = Tm(1,30); r.end = Tm(3,30); r.action = Act(true, IrAc::kModeHeat, 20);
    // 01:30 local is in spring gap -> our localToUtc pushes; schedule still produces transitions
    NextResult nr = nextTransitions(cfg, DT(2026,3,29,0,0), 5);
    CHECK(nr.ok);
    REQUIRE(nr.count >= 1);
    // should find an end transition at 03:30 local
    bool foundEnd = false;
    for (uint8_t i = 0; i < nr.count; i++) {
        if (nr.next[i].atLocal.time.hour == 3 && nr.next[i].atLocal.time.minute == 30) { foundEnd = true; break; }
    }
    CHECK(foundEnd);
}

TEST_CASE("schedule: config JSON round-trip preserves schedule and keeps backward compat") {
    IrConfigStore::IrConfig cfg;
    IrConfigStore::setDefaults(cfg);
    cfg.schedule.enabled = true;
    cfg.schedule.holidayAsSunday = false;
    cfg.schedule.weekly[0].used = true;
    cfg.schedule.weekly[0].enabled = true;
    cfg.schedule.weekly[0].daysMask = (uint8_t)(1u << 2); // Tuesday
    cfg.schedule.weekly[0].start = Tm(8,30);
    cfg.schedule.weekly[0].end = Tm(17,45);
    cfg.schedule.weekly[0].action = Act(true, IrAc::kModeHeat, 21, IrAc::kFanLow, IrAc::kBrandBekko);
    cfg.schedule.exceptions[0].used = true;
    cfg.schedule.exceptions[0].enabled = true;
    cfg.schedule.exceptions[0].date = D(2026,12,24);
    cfg.schedule.exceptions[0].allDay = true;
    cfg.schedule.exceptions[0].action = Act(false, IrAc::kModeCool, 26);
    cfg.schedule.vacations[0].used = true;
    cfg.schedule.vacations[0].enabled = true;
    cfg.schedule.vacations[0].startDate = D(2026,8,1);
    cfg.schedule.vacations[0].endDate = D(2026,8,15);
    cfg.schedule.vacations[0].action = Act(false, IrAc::kModeAuto, 25);
    cfg.schedule.temporary[0].used = true;
    cfg.schedule.temporary[0].enabled = true;
    cfg.schedule.temporary[0].start = DT(2026,12,31,22,0);
    cfg.schedule.temporary[0].end = DT(2027,1,1,2,0);
    cfg.schedule.temporary[0].action = Act(true, IrAc::kModeHeat, 22);

    std::string json = IrConfigStore::toJson(cfg);
    CHECK(json.find("\"schedule\"") != std::string::npos);
    IrConfigStore::IrConfig out;
    CHECK(IrConfigStore::fromJson(json.c_str(), json.size(), out));
    CHECK(out.schedule.enabled == true);
    CHECK(out.schedule.holidayAsSunday == false);
    CHECK(out.schedule.weekly[0].used == true);
    CHECK(out.schedule.weekly[0].daysMask == (uint8_t)(1u << 2));
    CHECK(out.schedule.weekly[0].start.hour == 8);
    CHECK(out.schedule.weekly[0].end.minute == 45);
    CHECK(out.schedule.weekly[0].action.brand == IrAc::kBrandBekko);
    CHECK(out.schedule.weekly[0].action.state.tempC == 21);
    CHECK(out.schedule.exceptions[0].used == true);
    CHECK(compareDate(out.schedule.exceptions[0].date, D(2026,12,24)) == 0);
    CHECK(out.schedule.vacations[0].used == true);
    CHECK(compareDate(out.schedule.vacations[0].endDate, D(2026,8,15)) == 0);
    CHECK(out.schedule.temporary[0].used == true);
    CHECK(out.schedule.temporary[0].end.date.year == 2027);

    // backward compat: old config without "schedule"
    const char* oldJson = "{\"haierEnabled\":true,\"bekkoEnabled\":true,\"haier\":{\"power\":true,\"mode\":0,\"tempC\":24,\"fan\":0,\"swing\":false},\"bekko\":{\"power\":false,\"mode\":1,\"tempC\":20,\"fan\":1,\"swing\":true},\"learned\":[]}";
    IrConfigStore::IrConfig old;
    CHECK(IrConfigStore::fromJson(oldJson, strlen(oldJson), old));
    CHECK(old.schedule.enabled == false);
    CHECK(old.schedule.holidayAsSunday == true);
    CHECK(old.schedule.weekly[0].used == false);
}

TEST_CASE("schedule: parseScheduleJson validates config API payload and rejects bad data") {
    const char* good = "{\"enabled\":true,\"holidayAsSunday\":false,\"weekly\":[{\"enabled\":true,\"daysMask\":5,\"start\":{\"hour\":7,\"minute\":15},\"end\":{\"hour\":19,\"minute\":0},\"action\":{\"brand\":1,\"state\":{\"power\":true,\"mode\":1,\"tempC\":22,\"fan\":2,\"swing\":false}}}]}";
    IrSchedule::ScheduleConfig sc;
    CHECK(IrConfigStore::parseScheduleJson(good, strlen(good), sc));
    CHECK(sc.enabled);
    CHECK_FALSE(sc.holidayAsSunday);
    CHECK(sc.weekly[0].used);
    CHECK(sc.weekly[0].start.hour == 7);
    CHECK(sc.weekly[0].action.brand == IrAc::kBrandBekko);
    CHECK(sc.weekly[0].action.state.tempC == 22);

    const char* bad = "{\"enabled\":true,\"weekly\":[{\"enabled\":true,\"daysMask\":5,\"start\":{\"hour\":25,\"minute\":0},\"end\":{\"hour\":19,\"minute\":0}}]}";
    IrSchedule::ScheduleConfig out;
    CHECK_FALSE(IrConfigStore::parseScheduleJson(bad, strlen(bad), out));
    CHECK_FALSE(IrConfigStore::parseScheduleJson(nullptr, 0, out));
}

TEST_CASE("schedule: municipal holiday behaves as Sunday and round-trips in config") {
    IrSchedule::ScheduleConfig cfg;
    IrSchedule::setDefaults(cfg);
    cfg.enabled = true;
    cfg.holidayAsSunday = true;
    // Sunday-only rule 09:00-11:00
    auto& w = cfg.weekly[0];
    w.used = true; w.enabled = true; w.daysMask = 0x01;
    w.start = {9, 0}; w.end = {11, 0};
    w.action.brand = IrAc::kBrandHaier;
    w.action.state = {true, IrAc::kModeCool, 24, IrAc::kFanAuto, false};
    // Municipal holiday on a Wednesday (2026-06-17)
    cfg.municipal[0] = {2026, 6, 17};
    cfg.municipalCount = 1;
    CHECK(IrSchedule::isMunicipalHoliday(cfg, cfg.municipal[0]));
    CHECK(IrSchedule::isHoliday(cfg, cfg.municipal[0]));
    IrSchedule::DateTime wed = {{2026, 6, 17}, {10, 0}};
    IrSchedule::Action act; char reason[16];
    CHECK(IrSchedule::activeAction(cfg, wed, act, reason));
    CHECK(std::string(reason) == "weekly");
    // Adjacent Wednesday is a normal weekday -> no match
    CHECK_FALSE(IrSchedule::isHoliday(cfg, {2026, 6, 24}));
    IrSchedule::DateTime wed2 = {{2026, 6, 24}, {10, 0}};
    CHECK_FALSE(IrSchedule::activeAction(cfg, wed2, act, reason));

    IrConfigStore::IrConfig icfg;
    IrConfigStore::setDefaults(icfg);
    icfg.schedule = cfg;
    std::string json = IrConfigStore::toJson(icfg);
    CHECK(json.find("municipalHolidays") != std::string::npos);
    IrConfigStore::IrConfig out;
    CHECK(IrConfigStore::fromJson(json.c_str(), json.size(), out));
    CHECK(out.schedule.municipalCount == 1);
    CHECK(out.schedule.municipal[0].year == 2026);
    CHECK(out.schedule.municipal[0].month == 6);
    CHECK(out.schedule.municipal[0].day == 17);

    const char* apiJson = "{\"enabled\":true,\"holidayAsSunday\":true,\"municipalHolidays\":[{\"year\":2026,\"month\":6,\"day\":13}],\"weekly\":[]}";
    IrSchedule::ScheduleConfig parsed;
    CHECK(IrConfigStore::parseScheduleJson(apiJson, strlen(apiJson), parsed));
    CHECK(parsed.municipalCount == 1);
    CHECK(parsed.municipal[0].day == 13);
}

TEST_CASE("config: control base profiles defaults and round-trip") {
    IrConfigStore::IrConfig cfg;
    IrConfigStore::setDefaults(cfg);
    CHECK(cfg.controlEnabled == false);
    CHECK(cfg.activeProfile == 0);
    CHECK(cfg.profiles[0].valid);
    CHECK(cfg.profiles[0].targetDeci == 240);
    CHECK(cfg.profiles[4].mode == IrControl::kModeOff);
    std::string json = IrConfigStore::toJson(cfg);
    CHECK(json.find("\"profiles\"") != std::string::npos);
    CHECK(json.find("\"control\"") != std::string::npos);
    IrConfigStore::IrConfig out;
    CHECK(IrConfigStore::fromJson(json.c_str(), json.size(), out));
    CHECK(out.controlEnabled == false);
    CHECK(out.profiles[1].targetDeci == 260);
    CHECK(out.profiles[2].fan == IrAc::kFanLow);

    const char* frag = "{\"control\":{\"enabled\":true,\"activeProfile\":3},\"profiles\":[{\"mode\":1,\"targetDeci\":240,\"hystDeci\":5,\"minOnS\":180,\"minOffS\":180,\"fan\":0,\"swing\":false},{\"mode\":1,\"targetDeci\":260,\"hystDeci\":5,\"minOnS\":180,\"minOffS\":300,\"fan\":0,\"swing\":false},{\"mode\":1,\"targetDeci\":250,\"hystDeci\":5,\"minOnS\":180,\"minOffS\":180,\"fan\":1,\"swing\":false},{\"mode\":2,\"targetDeci\":220,\"hystDeci\":10,\"minOnS\":120,\"minOffS\":240,\"fan\":0,\"swing\":true},{\"mode\":0,\"targetDeci\":240,\"hystDeci\":5,\"minOnS\":0,\"minOffS\":0,\"fan\":0,\"swing\":false}]}";
    IrConfigStore::IrConfig parsed;
    IrConfigStore::setDefaults(parsed);
    CHECK(IrConfigStore::parseControlJson(frag, strlen(frag), parsed));
    CHECK(parsed.controlEnabled);
    CHECK(parsed.activeProfile == 3);
    CHECK(parsed.profiles[3].mode == IrControl::kModeHeat);
    CHECK(parsed.profiles[3].targetDeci == 220);
    CHECK(parsed.profiles[3].swing == true);
    const char* bad = "{\"control\":{\"enabled\":true,\"activeProfile\":9}}";
    CHECK_FALSE(IrConfigStore::parseControlJson(bad, strlen(bad), parsed));
}
