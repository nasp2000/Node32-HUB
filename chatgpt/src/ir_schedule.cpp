#include "ir_schedule.h"

#include <string.h>

namespace IrSchedule {

static void copyReason(char dst[16], const char* src) {
    if (!dst) return;
    size_t i = 0;
    if (!src) src = "";
    for (; i + 1 < 16 && src[i]; i++) dst[i] = src[i];
    dst[i] = '\0';
}

bool isLeapYear(int year) {
    if (year % 4 != 0) return false;
    if (year % 100 != 0) return true;
    return (year % 400 == 0);
}

int daysInMonth(int year, int month) {
    switch (month) {
        case 1: return 31;
        case 2: return isLeapYear(year) ? 29 : 28;
        case 3: return 31;
        case 4: return 30;
        case 5: return 31;
        case 6: return 30;
        case 7: return 31;
        case 8: return 31;
        case 9: return 30;
        case 10: return 31;
        case 11: return 30;
        case 12: return 31;
        default: return 0;
    }
}

bool isValidDate(const Date& d) {
    if (d.year < 2000 || d.year > 2099) return false;
    if (d.month < 1 || d.month > 12) return false;
    int dim = daysInMonth(d.year, d.month);
    return d.day >= 1 && d.day <= (uint8_t)dim;
}

bool isValidTime(const TimeHM& t) {
    return t.hour <= 23 && t.minute <= 59;
}

int compareDate(const Date& a, const Date& b) {
    if (a.year != b.year) return (a.year < b.year) ? -1 : 1;
    if (a.month != b.month) return (a.month < b.month) ? -1 : 1;
    if (a.day != b.day) return (a.day < b.day) ? -1 : 1;
    return 0;
}

int compareDateTime(const DateTime& a, const DateTime& b) {
    int c = compareDate(a.date, b.date);
    if (c != 0) return c;
    if (a.time.hour != b.time.hour) return (a.time.hour < b.time.hour) ? -1 : 1;
    if (a.time.minute != b.time.minute) return (a.time.minute < b.time.minute) ? -1 : 1;
    return 0;
}

int64_t dateToDays(const Date& d) {
    // days since 1970-01-01 (civil)
    int y = d.year;
    unsigned m = d.month;
    unsigned day = d.day;
    y -= (m <= 2);
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);      // [0, 399]
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + day - 1; // [0, 365]
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;           // [0, 146096]
    return (int64_t)era * 146097 + (int64_t)doe - 719468;
}

Date daysToDate(int64_t days) {
    days += 719468;
    const int era = (days >= 0 ? (int)(days / 146097) : (int)((days - 146096) / 146097));
    const unsigned doe = (unsigned)(days - era * 146097);                 // [0, 146096]
    const unsigned yoe = (doe - doe/1460 + doe/36524 - doe/146096) / 365; // [0, 399]
    int y = (int)yoe + era * 400;
    const unsigned doy = doe - (365*yoe + yoe/4 - yoe/100);               // [0, 365]
    const unsigned mp = (5*doy + 2)/153;                                  // [0, 11]
    const unsigned day = doy - (153*mp + 2)/5 + 1;                        // [1, 31]
    const unsigned month = mp + (mp < 10 ? 3 : -9);                       // [1, 12]
    y += (month <= 2);
    Date d; d.year = (int16_t)y; d.month = (uint8_t)month; d.day = (uint8_t)day;
    return d;
}

Date addDays(Date d, int delta) {
    int64_t days = dateToDays(d) + delta;
    return daysToDate(days);
}

int dayOfWeek(const Date& d) {
    // 0=Sun..6=Sat. 1970-01-01 was Thursday (4).
    int64_t days = dateToDays(d);
    int w = (int)((days + 4) % 7);
    if (w < 0) w += 7;
    return w;
}

// Meeus/Jones/Butcher Gregorian algorithm
Date easterSunday(int year) {
    int a = year % 19;
    int b = year / 100;
    int c = year % 100;
    int d = b / 4;
    int e = b % 4;
    int f = (b + 8) / 25;
    int g = (b - f + 1) / 3;
    int h = (19 * a + b - d - g + 15) % 30;
    int i = c / 4;
    int k = c % 4;
    int l = (32 + 2 * e + 2 * i - h - k) % 7;
    int m = (a + 11 * h + 22 * l) / 451;
    int month = (h + l - 7 * m + 114) / 31;
    int day = ((h + l - 7 * m + 114) % 31) + 1;
    Date out; out.year = (int16_t)year; out.month = (uint8_t)month; out.day = (uint8_t)day;
    return out;
}

static bool sameDate(const Date& a, const Date& b) {
    return a.year == b.year && a.month == b.month && a.day == b.day;
}

bool isMunicipalHoliday(const ScheduleConfig& cfg, const Date& d) {
    if (!isValidDate(d)) return false;
    size_t n = cfg.municipalCount;
    if (n > kMaxMunicipal) n = kMaxMunicipal;
    for (size_t i = 0; i < n; i++) {
        if (sameDate(cfg.municipal[i], d)) return true;
    }
    return false;
}

bool isHoliday(const ScheduleConfig& cfg, const Date& d) {
    if (!isValidDate(d)) return false;
    return isPortugueseNationalHoliday(d) || isMunicipalHoliday(cfg, d);
}



bool isPortugueseNationalHoliday(const Date& d, bool* isMovable) {
    if (isMovable) *isMovable = false;
    if (!isValidDate(d)) return false;
    // Fixed: 1 jan, 25 abr, 1 mai, 10 jun, 15 ago, 5 out, 1 nov, 1 dez, 8 dez, 25 dez
    const uint8_t m = d.month;
    const uint8_t day = d.day;
    if ((m == 1 && day == 1) || (m == 4 && day == 25) || (m == 5 && day == 1) ||
        (m == 6 && day == 10) || (m == 8 && day == 15) || (m == 10 && day == 5) ||
        (m == 11 && day == 1) || (m == 12 && day == 1) || (m == 12 && day == 8) ||
        (m == 12 && day == 25)) {
        return true;
    }
    Date easter = easterSunday(d.year);
    Date goodFriday = addDays(easter, -2);
    Date corpusChristi = addDays(easter, 60);
    if (sameDate(d, easter) || sameDate(d, goodFriday) || sameDate(d, corpusChristi)) {
        if (isMovable) *isMovable = true;
        return true;
    }
    return false;
}

static Date lastSundayOfMonth(int year, int month) {
    Date d; d.year = (int16_t)year; d.month = (uint8_t)month; d.day = (uint8_t)daysInMonth(year, month);
    while (dayOfWeek(d) != 0) {
        d = addDays(d, -1);
    }
    return d;
}

// Europe/Lisbon DST (EU rules): starts last Sunday of March at 01:00 UTC (local jumps 01:00->02:00),
// ends last Sunday of October at 01:00 UTC (local jumps 02:00->01:00).
// Returns +60 during WEST (summer), +0 during WET.

int lisbonOffsetForLocal(const Date& d, const TimeHM& t) {
    if (!isValidDate(d) || !isValidTime(t)) return 0;
    int year = d.year;
    Date marchSun = lastSundayOfMonth(year, 3);
    Date octSun = lastSundayOfMonth(year, 10);

    int64_t localMin = dateToDays(d) * 1440 + (int64_t)t.hour * 60 + t.minute;
    int64_t marchStartLocal = dateToDays(marchSun) * 1440 + 60;   // 01:00 local (gap starts)
    int64_t marchEndLocal = dateToDays(marchSun) * 1440 + 120;    // 02:00 local (first valid WEST)

    if (compareDate(d, marchSun) == 0) {
        if (localMin >= marchStartLocal && localMin < marchEndLocal) return 60; // spring gap: treat as WEST
        if (localMin >= marchEndLocal) return 60;
        return 0;
    }
    if (compareDate(d, octSun) == 0) {
        // 01:00-01:59 occurs twice (WEST then WET). Treat as WET (post-transition) for determinism.
        // 02:00+ is WET.
        if (localMin >= dateToDays(octSun) * 1440 + 60) return 0; // 01:00 local and after -> WET
        return 60;
    }
    // normal days: WEST between last Sunday March and last Sunday October
    if (compareDate(d, marchSun) > 0 && compareDate(d, octSun) < 0) return 60;
    return 0;
}

int64_t localToUtcMin(const DateTime& local) {
    if (!isValidDate(local.date) || !isValidTime(local.time)) return 0;
    int off = lisbonOffsetForLocal(local.date, local.time);
    // Spring gap handling: 01:30 local on DST start does not exist; push to 02:30 WEST equivalent.
    Date marchSun = lastSundayOfMonth(local.date.year, 3);
    if (compareDate(local.date, marchSun) == 0) {
        int64_t localMin = dateToDays(local.date) * 1440 + (int64_t)local.time.hour * 60 + local.time.minute;
        int64_t gapStart = dateToDays(marchSun) * 1440 + 60;
        int64_t gapEnd = dateToDays(marchSun) * 1440 + 120;
        if (localMin >= gapStart && localMin < gapEnd) {
            // push forward by 60 minutes (becomes WEST valid time)
            return localMin + 60 - 60; // 02:xx local WEST = 01:xx UTC
        }
    }
    int64_t localMin = dateToDays(local.date) * 1440 + (int64_t)local.time.hour * 60 + local.time.minute;
    return localMin - off;
}

DateTime utcMinToLocal(int64_t utcMin) {
    // determine offset by probing: compute offset using UTC instant
    // We need lisbonOffsetForUtc but avoid recursion; implement directly.
    int64_t days = utcMin / 1440;
    int rem = (int)(utcMin % 1440);
    if (rem < 0) { rem += 1440; days -= 1; }
    Date utcDate = daysToDate(days);
    int year = utcDate.year;
    Date marchSun = lastSundayOfMonth(year, 3);
    Date octSun = lastSundayOfMonth(year, 10);
    int64_t startUtc = dateToDays(marchSun) * 1440 + 60;  // 01:00 UTC
    int64_t endUtc = dateToDays(octSun) * 1440 + 60;      // 01:00 UTC
    int off = (utcMin >= startUtc && utcMin < endUtc) ? 60 : 0;
    // also handle case where utc falls in previous year's window? not possible with EU rules
    int64_t localMin = utcMin + off;
    int64_t ldays = localMin / 1440;
    int lrem = (int)(localMin % 1440);
    if (lrem < 0) { lrem += 1440; ldays -= 1; }
    DateTime out;
    out.date = daysToDate(ldays);
    out.time.hour = (uint8_t)(lrem / 60);
    out.time.minute = (uint8_t)(lrem % 60);
    return out;
}

void setDefaults(ScheduleConfig& cfg) {
    memset(&cfg, 0, sizeof(cfg));
    cfg.enabled = false;
    cfg.holidayAsSunday = true;
}

static bool timeInRange(const TimeHM& t, const TimeHM& start, const TimeHM& end) {
    // half-open [start, end), supports midnight crossing when end <= start
    int tm = (int)t.hour * 60 + t.minute;
    int sm = (int)start.hour * 60 + start.minute;
    int em = (int)end.hour * 60 + end.minute;
    if (sm == em) return false; // empty
    if (sm < em) return tm >= sm && tm < em;
    // crosses midnight: active if >= start or < end
    return (tm >= sm) || (tm < em);
}

static bool dateInRange(const Date& d, const Date& start, const Date& end) {
    return compareDate(d, start) >= 0 && compareDate(d, end) <= 0;
}

static bool actionValid(const Action& a) {
    return a.brand < IrAc::kBrandCount && IrAc::validState(a.state);
}


static bool exceptionMatches(const DateException& e, const DateTime& local) {
    if (!e.used || !e.enabled) return false;
    if (!isValidDate(e.date) || !actionValid(e.action)) return false;
    if (compareDate(e.date, local.date) != 0) return false;
    if (e.allDay) return true;
    if (!isValidTime(e.start) || !isValidTime(e.end)) return false;
    return timeInRange(local.time, e.start, e.end);
}

static bool vacationMatches(const Vacation& v, const DateTime& local) {
    if (!v.used || !v.enabled) return false;
    if (!isValidDate(v.startDate) || !isValidDate(v.endDate)) return false;
    if (!actionValid(v.action)) return false;
    return dateInRange(local.date, v.startDate, v.endDate);
}

static bool temporaryMatches(const TemporaryProgram& t, const DateTime& local) {
    if (!t.used || !t.enabled) return false;
    if (!isValidDate(t.start.date) || !isValidDate(t.end.date)) return false;
    if (!isValidTime(t.start.time) || !isValidTime(t.end.time)) return false;
    if (!actionValid(t.action)) return false;
    int64_t now = localToUtcMin(local);
    int64_t s = localToUtcMin(t.start);
    int64_t e = localToUtcMin(t.end);
    return now >= s && now < e;
}

static bool weeklyMatchesDay(const WeeklyRule& r, const Date& startDate, const DateTime& local, const ScheduleConfig& cfg) {
    // rule starts on startDate; does it cover local?
    if (!r.used || !r.enabled) return false;
    if (!isValidTime(r.start) || !isValidTime(r.end)) return false;
    if (!actionValid(r.action)) return false;
    int dow = dayOfWeek(startDate);
    bool isHol = isHoliday(cfg, startDate);
    int effectiveDow = (isHol && cfg.holidayAsSunday) ? 0 : dow;
    if ((r.daysMask & (uint8_t)(1u << effectiveDow)) == 0) return false;
    int sm = (int)r.start.hour * 60 + r.start.minute;
    int em = (int)r.end.hour * 60 + r.end.minute;
    if (sm == em) return false;
    int64_t startMin = localToUtcMin(DateTime{startDate, r.start});
    int64_t localMin = localToUtcMin(local);
    int64_t endMin;
    if (sm < em) {
        endMin = localToUtcMin(DateTime{startDate, r.end});
    } else {
        endMin = localToUtcMin(DateTime{addDays(startDate, 1), r.end});
    }
    return localMin >= startMin && localMin < endMin;
}

static bool weeklyActive(const ScheduleConfig& cfg, const DateTime& local, Action& out) {
    // check today and yesterday as start days (for midnight crossing)
    for (int delta = 0; delta >= -1; delta--) {
        Date startDate = addDays(local.date, delta);
        for (size_t i = 0; i < kMaxWeekly; i++) {
            if (weeklyMatchesDay(cfg.weekly[i], startDate, local, cfg)) {
                out = cfg.weekly[i].action;
                return true;
            }
        }
    }
    return false;
}

bool activeAction(const ScheduleConfig& cfg, const DateTime& local, Action& out, char reasonOut[16]) {
    if (reasonOut) copyReason(reasonOut, "none");
    if (!cfg.enabled) return false;
    // priority: temporary > exception > vacation > weekly
    for (size_t i = 0; i < kMaxTemporary; i++) {
        if (temporaryMatches(cfg.temporary[i], local)) { out = cfg.temporary[i].action; if (reasonOut) copyReason(reasonOut, "temporary"); return true; }
    }
    for (size_t i = 0; i < kMaxExceptions; i++) {
        if (exceptionMatches(cfg.exceptions[i], local)) { out = cfg.exceptions[i].action; if (reasonOut) copyReason(reasonOut, "exception"); return true; }
    }
    for (size_t i = 0; i < kMaxVacations; i++) {
        if (vacationMatches(cfg.vacations[i], local)) { out = cfg.vacations[i].action; if (reasonOut) copyReason(reasonOut, "vacation"); return true; }
    }
    if (weeklyActive(cfg, local, out)) { if (reasonOut) copyReason(reasonOut, "weekly"); return true; }
    return false;
}

static bool sameAction(const Action& a, const Action& b) {
    return a.brand == b.brand && a.state.power == b.state.power && a.state.mode == b.state.mode &&
           a.state.tempC == b.state.tempC && a.state.fan == b.state.fan && a.state.swing == b.state.swing;
}

NextResult nextTransitions(const ScheduleConfig& cfg, const DateTime& nowLocal, uint8_t maxCount) {
    NextResult r;
    memset(&r, 0, sizeof(r));
    r.ok = isValidDate(nowLocal.date) && isValidTime(nowLocal.time);
    if (!r.ok) return r;
    if (maxCount > 10) maxCount = 10;

    Action cur; char curReason[16];
    r.hasCurrent = activeAction(cfg, nowLocal, cur, curReason);
    if (r.hasCurrent) { r.current = cur; copyReason(r.currentReason, curReason); }
    else { copyReason(r.currentReason, "none"); }

    bool hasPrev = r.hasCurrent;
    Action prev = cur;
    // scan minute by minute for up to 14 days
    int64_t startUtc = localToUtcMin(nowLocal);
    for (int i = 1; i <= 14 * 24 * 60 && r.count < maxCount; i++) {
        int64_t utcMin = startUtc + i;
        DateTime local = utcMinToLocal(utcMin);
        Action a; char reason[16];
        bool has = activeAction(cfg, local, a, reason);
        bool changed = (has != hasPrev) || (has && hasPrev && !sameAction(a, prev));
        if (changed) {
            Transition& t = r.next[r.count++];
            memset(&t, 0, sizeof(t));
            t.atUtcMin = utcMin;
            t.atLocal = local;
            t.hasAction = has;
            if (has) { t.action = a; copyReason(t.reason, reason); }
            else { copyReason(t.reason, "off"); }
            hasPrev = has;
            prev = a;
        }
    }
    return r;
}

} // namespace IrSchedule
