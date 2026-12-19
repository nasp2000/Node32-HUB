#pragma once
// IR schedule/calendar engine (MIT). Pure deterministic logic, host-testable.
// Covers: weekly program, date exceptions, vacations, temporary programs,
// Portuguese national holidays (fixed + Easter-based movable), Europe/Lisbon DST.

#include <stddef.h>
#include <stdint.h>

#include "ir_ac_profiles.h"

namespace IrSchedule {

static const size_t kMaxWeekly = 16;
static const size_t kMaxExceptions = 16;
static const size_t kMaxVacations = 8;
static const size_t kMaxTemporary = 8;
static const size_t kMaxMunicipal = 8;

struct Date {
    int16_t year;
    uint8_t month; // 1-12
    uint8_t day;   // 1-31
};

struct TimeHM {
    uint8_t hour;   // 0-23
    uint8_t minute; // 0-59
};

struct DateTime {
    Date date;
    TimeHM time;
};

struct Action {
    uint8_t brand; // IrAc::Brand
    IrAc::State state;
};

struct WeeklyRule {
    bool used;
    bool enabled;
    uint8_t daysMask; // bit 0=Sun .. bit 6=Sat (tm_wday)
    TimeHM start;
    TimeHM end;
    Action action;
};

struct DateException {
    bool used;
    bool enabled;
    Date date;
    bool allDay;
    TimeHM start;
    TimeHM end;
    Action action;
};

struct Vacation {
    bool used;
    bool enabled;
    Date startDate; // inclusive
    Date endDate;   // inclusive
    Action action;
};

struct TemporaryProgram {
    bool used;
    bool enabled;
    DateTime start;
    DateTime end; // exclusive end
    Action action;
};

struct ScheduleConfig {
    bool enabled;
    bool holidayAsSunday;
    uint8_t municipalCount;
    Date municipal[kMaxMunicipal];
    WeeklyRule weekly[kMaxWeekly];
    DateException exceptions[kMaxExceptions];
    Vacation vacations[kMaxVacations];
    TemporaryProgram temporary[kMaxTemporary];
};

struct Transition {
    int64_t atUtcMin; // minutes since epoch UTC
    DateTime atLocal;
    bool hasAction;
    Action action;
    char reason[16]; // "weekly","exception","vacation","temporary","holiday","off"
};

struct NextResult {
    bool ok;
    bool hasCurrent;
    Action current;
    char currentReason[16];
    uint8_t count;
    Transition next[10];
};

// --- Date/time helpers (Europe/Lisbon) ---
bool isValidDate(const Date& d);
bool isValidTime(const TimeHM& t);
int daysInMonth(int year, int month);
bool isLeapYear(int year);
int dayOfWeek(const Date& d); // 0=Sun..6=Sat
int compareDate(const Date& a, const Date& b);
int compareDateTime(const DateTime& a, const DateTime& b);
Date addDays(Date d, int delta);
int64_t dateToDays(const Date& d); // days since 1970-01-01
Date daysToDate(int64_t days);

Date easterSunday(int year);
bool isPortugueseNationalHoliday(const Date& d, bool* isMovable = nullptr);
bool isMunicipalHoliday(const ScheduleConfig& cfg, const Date& d);
bool isHoliday(const ScheduleConfig& cfg, const Date& d);

// DST: returns offset minutes east of UTC (+0 WET, +60 WEST) for a local clock reading.
int lisbonOffsetForLocal(const Date& d, const TimeHM& t);
// Convert local Lisbon time to UTC minutes since epoch. Handles spring gap by pushing forward.
int64_t localToUtcMin(const DateTime& local);
// Convert UTC minutes since epoch to Lisbon local time.
DateTime utcMinToLocal(int64_t utcMin);

void setDefaults(ScheduleConfig& cfg);

// Evaluate active action at local time. Returns true if any action applies.
bool activeAction(const ScheduleConfig& cfg, const DateTime& local, Action& out, char reasonOut[16]);

// Compute next transitions starting at local "now" (evaluated at minute precision).
NextResult nextTransitions(const ScheduleConfig& cfg, const DateTime& nowLocal, uint8_t maxCount);

} // namespace IrSchedule
