#include "ir_config.h"
#include "ir_adaptive.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

namespace IrConfigStore {


static const char* skipWs(const char* p, const char* end) {
    while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++;
    return p;
}

static bool parseBool(const char* p, const char* end, bool& out, const char** next) {
    p = skipWs(p, end);
    if (end - p >= 4 && strncmp(p, "true", 4) == 0) { out = true; *next = p + 4; return true; }
    if (end - p >= 5 && strncmp(p, "false", 5) == 0) { out = false; *next = p + 5; return true; }
    return false;
}

static bool parseInt(const char* p, const char* end, long& out, const char** next) {
    p = skipWs(p, end);
    char* e = nullptr;
    long v = strtol(p, &e, 10);
    if (e == p || e > end) return false;
    out = v; *next = e; return true;
}

static bool parseString(const char* p, const char* end, std::string& out, const char** next) {
    p = skipWs(p, end);
    if (p >= end || *p != '"') return false;
    p++;
    std::string s;
    while (p < end) {
        char c = *p++;
        if (c == '"') { out = s; *next = p; return true; }
        if (c == '\\' && p < end) {
            char e = *p++;
            if (e == '"' || e == '\\' || e == '/') s.push_back(e);
            else if (e == 'n') s.push_back('\n');
            else if (e == 't') s.push_back('\t');
            else return false;
            continue;
        }
        if ((unsigned char)c < 0x20) return false;
        s.push_back(c);
    }
    return false;
}

static const char* findKey(const char* json, size_t len, const char* key) {
    std::string needle = std::string("\"") + key + "\"";
    const char* p = strstr(json, needle.c_str());
    if (!p || p >= json + len) return nullptr;
    p += needle.size();
    const char* end = json + len;
    p = skipWs(p, end);
    if (p >= end || *p != ':') return nullptr;
    return skipWs(p + 1, end);
}

static bool extractObjectRange(const char* p, const char* end, const char** objStart, const char** objEnd) {
    p = skipWs(p, end);
    if (p >= end || *p != '{') return false;
    int depth = 0;
    const char* start = p;
    while (p < end) {
        if (*p == '"') {
            p++;
            while (p < end) { if (*p == '\\') { p += 2; continue; } if (*p == '"') { p++; break; } p++; }
            continue;
        }
        if (*p == '{') depth++;
        else if (*p == '}') { depth--; if (depth == 0) { *objEnd = p + 1; *objStart = start; return true; } }
        p++;
    }
    return false;
}

static bool parseStateObj(const char* obj, size_t len, IrAc::State& st) {
    const char* end = obj + len;
    const char* p; long v; bool b;
    IrAc::State tmp = st;
    p = findKey(obj, len, "power"); if (!p || !parseBool(p, end, b, &p)) return false; tmp.power = b;
    p = findKey(obj, len, "mode"); if (!p || !parseInt(p, end, v, &p)) return false; tmp.mode = (uint8_t)v;
    p = findKey(obj, len, "tempC"); if (!p || !parseInt(p, end, v, &p)) return false; tmp.tempC = (uint8_t)v;
    p = findKey(obj, len, "fan"); if (!p || !parseInt(p, end, v, &p)) return false; tmp.fan = (uint8_t)v;
    p = findKey(obj, len, "swing"); if (!p || !parseBool(p, end, b, &p)) return false; tmp.swing = b;
    if (!IrAc::validState(tmp)) return false;
    st = tmp; return true;
}

static IrControl::Profile defaultProfile(uint8_t mode, int16_t target, int16_t hyst,
                                         uint32_t minOn, uint32_t minOff, uint8_t fan) {
    IrControl::Profile p;
    memset(&p, 0, sizeof(p));
    p.valid = true;
    p.mode = mode;
    p.targetDeci = target;
    p.hystDeci = hyst;
    p.minOnS = minOn;
    p.minOffS = minOff;
    p.fan = fan;
    p.swing = false;
    return p;
}

void setDefaults(IrConfig& cfg) {
    memset(&cfg, 0, sizeof(cfg));
    cfg.haierEnabled = true;
    cfg.bekkoEnabled = true;
    cfg.haier = {true, IrAc::kModeCool, 24, IrAc::kFanAuto, false};
    cfg.bekko = {true, IrAc::kModeCool, 24, IrAc::kFanAuto, false};
    IrLearning::init(cfg.learned);
    IrSchedule::setDefaults(cfg.schedule);
    cfg.controlEnabled = false;
    cfg.activeProfile = 0;
    cfg.adaptiveMaxMin = 0;
    cfg.profiles[0] = defaultProfile(IrControl::kModeCool, 240, 5, 180, 180, IrAc::kFanAuto);
    cfg.profiles[1] = defaultProfile(IrControl::kModeCool, 260, 5, 180, 300, IrAc::kFanAuto);
    cfg.profiles[2] = defaultProfile(IrControl::kModeCool, 250, 5, 180, 180, IrAc::kFanLow);
    cfg.profiles[3] = defaultProfile(IrControl::kModeCool, 280, 10, 180, 300, IrAc::kFanAuto);
    cfg.profiles[4] = defaultProfile(IrControl::kModeOff, 240, 5, 0, 0, IrAc::kFanAuto);
}

static void appendState(std::string& s, const char* key, const IrAc::State& st) {
    char buf[160];
    snprintf(buf, sizeof(buf),
             "\"%s\":{\"power\":%s,\"mode\":%u,\"tempC\":%u,\"fan\":%u,\"swing\":%s}",
             key, st.power ? "true" : "false", (unsigned)st.mode, (unsigned)st.tempC,
             (unsigned)st.fan, st.swing ? "true" : "false");
    s += buf;
}

static void appendTime(std::string& s, const char* key, const IrSchedule::TimeHM& t) {
    char buf[64];
    snprintf(buf, sizeof(buf), "\"%s\":{\"hour\":%u,\"minute\":%u}", key, (unsigned)t.hour, (unsigned)t.minute);
    s += buf;
}
static void appendDate(std::string& s, const char* key, const IrSchedule::Date& d) {
    char buf[80];
    snprintf(buf, sizeof(buf), "\"%s\":{\"year\":%d,\"month\":%u,\"day\":%u}", key, (int)d.year, (unsigned)d.month, (unsigned)d.day);
    s += buf;
}
static void appendDateTime(std::string& s, const char* key, const IrSchedule::DateTime& dt) {
    char buf[160];
    snprintf(buf, sizeof(buf), "\"%s\":{\"date\":{\"year\":%d,\"month\":%u,\"day\":%u},\"time\":{\"hour\":%u,\"minute\":%u}}",
             key, (int)dt.date.year, (unsigned)dt.date.month, (unsigned)dt.date.day, (unsigned)dt.time.hour, (unsigned)dt.time.minute);
    s += buf;
}
static void appendAction(std::string& s, const IrSchedule::Action& a) {
    char buf[220];
    snprintf(buf, sizeof(buf),
             "\"action\":{\"brand\":%u,\"state\":{\"power\":%s,\"mode\":%u,\"tempC\":%u,\"fan\":%u,\"swing\":%s}}",
             (unsigned)a.brand, a.state.power ? "true" : "false", (unsigned)a.state.mode, (unsigned)a.state.tempC,
             (unsigned)a.state.fan, a.state.swing ? "true" : "false");
    s += buf;
}
static void appendSchedule(std::string& s, const IrSchedule::ScheduleConfig& sc) {
    s += "\"schedule\":{";
    s += "\"enabled\":"; s += sc.enabled ? "true" : "false"; s += ",";
    s += "\"holidayAsSunday\":"; s += sc.holidayAsSunday ? "true" : "false"; s += ",";
    s += "\"municipalHolidays\":[";
    {
        size_t n = sc.municipalCount;
        if (n > IrSchedule::kMaxMunicipal) n = IrSchedule::kMaxMunicipal;
        for (size_t i = 0; i < n; i++) {
            if (i) s += ",";
            char mb[64];
            snprintf(mb, sizeof(mb), "{\"year\":%d,\"month\":%u,\"day\":%u}",
                     (int)sc.municipal[i].year, (unsigned)sc.municipal[i].month, (unsigned)sc.municipal[i].day);
            s += mb;
        }
    }
    s += "],\"weekly\":[";
    bool first = true;
    for (size_t i = 0; i < IrSchedule::kMaxWeekly; i++) {
        const IrSchedule::WeeklyRule& r = sc.weekly[i]; if (!r.used) continue;
        if (!first) s += ",";
        first = false;
        char buf[128]; snprintf(buf, sizeof(buf), "{\"enabled\":%s,\"daysMask\":%u,", r.enabled ? "true" : "false", (unsigned)r.daysMask);
        s += buf; appendTime(s, "start", r.start); s += ","; appendTime(s, "end", r.end); s += ","; appendAction(s, r.action); s += "}";
    }
    s += "],\"exceptions\":[";
    first = true;
    for (size_t i = 0; i < IrSchedule::kMaxExceptions; i++) {
        const IrSchedule::DateException& e = sc.exceptions[i]; if (!e.used) continue;
        if (!first) s += ",";
        first = false;
        char buf[96]; snprintf(buf, sizeof(buf), "{\"enabled\":%s,\"allDay\":%s,", e.enabled ? "true" : "false", e.allDay ? "true" : "false");
        s += buf; appendDate(s, "date", e.date); s += ","; appendTime(s, "start", e.start); s += ","; appendTime(s, "end", e.end); s += ","; appendAction(s, e.action); s += "}";
    }
    s += "],\"vacations\":[";
    first = true;
    for (size_t i = 0; i < IrSchedule::kMaxVacations; i++) {
        const IrSchedule::Vacation& v = sc.vacations[i]; if (!v.used) continue;
        if (!first) s += ",";
        first = false;
        char buf[64]; snprintf(buf, sizeof(buf), "{\"enabled\":%s,", v.enabled ? "true" : "false");
        s += buf; appendDate(s, "startDate", v.startDate); s += ","; appendDate(s, "endDate", v.endDate); s += ","; appendAction(s, v.action); s += "}";
    }
    s += "],\"temporary\":[";
    first = true;
    for (size_t i = 0; i < IrSchedule::kMaxTemporary; i++) {
        const IrSchedule::TemporaryProgram& t = sc.temporary[i]; if (!t.used) continue;
        if (!first) s += ",";
        first = false;
        char buf[64]; snprintf(buf, sizeof(buf), "{\"enabled\":%s,", t.enabled ? "true" : "false");
        s += buf; appendDateTime(s, "start", t.start); s += ","; appendDateTime(s, "end", t.end); s += ","; appendAction(s, t.action); s += "}";
    }
    s += "]}";
}

static void appendControl(std::string& s, const IrConfig& cfg) {
    char buf[128];
    snprintf(buf, sizeof(buf), "\"control\":{\"enabled\":%s,\"activeProfile\":%u,\"adaptiveMaxMin\":%u},\"profiles\":[",
             cfg.controlEnabled ? "true" : "false", (unsigned)cfg.activeProfile, (unsigned)cfg.adaptiveMaxMin);
    s += buf;
    for (uint8_t i = 0; i < kProfileCount; i++) {
        if (i) s += ",";
        const IrControl::Profile& p = cfg.profiles[i];
        snprintf(buf, sizeof(buf),
                 "{\"mode\":%u,\"targetDeci\":%d,\"hystDeci\":%d,\"minOnS\":%lu,\"minOffS\":%lu,\"fan\":%u,\"swing\":%s}",
                 (unsigned)p.mode, (int)p.targetDeci, (int)p.hystDeci,
                 (unsigned long)p.minOnS, (unsigned long)p.minOffS,
                 (unsigned)p.fan, p.swing ? "true" : "false");
        s += buf;
    }
    s += "]";
}

std::string toJson(const IrConfig& cfg) {
    std::string s;
    s.reserve(1024);
    s += "{";
    s += "\"haierEnabled\":"; s += cfg.haierEnabled ? "true" : "false"; s += ",";
    s += "\"bekkoEnabled\":"; s += cfg.bekkoEnabled ? "true" : "false"; s += ",";
    appendState(s, "haier", cfg.haier); s += ",";
    appendState(s, "bekko", cfg.bekko); s += ",";
    s += "\"learned\":[";
    bool first = true;
    for (size_t i = 0; i < IrLearning::kMaxCommands; i++) {
        const IrLearning::Command& cmd = cfg.learned.items[i];
        if (!cmd.used) continue;
        if (!first) s += ",";
        first = false;
        s += "{\"name\":\""; s += cmd.name; s += "\",\"button\":\""; s += cmd.button; s += "\",\"timings\":[";
        for (uint16_t t = 0; t < cmd.count; t++) {
            if (t) s += ",";
            char nb[16]; snprintf(nb, sizeof(nb), "%u", (unsigned)cmd.timings[t]); s += nb;
        }
        s += "]}";
    }
    s += "],";
    appendControl(s, cfg);
    s += ",";
    appendSchedule(s, cfg.schedule);
    s += "}";
    return s;
}

static bool parseLearned(const char* arr, size_t len, IrLearning::Catalog& cat) {
    IrLearning::init(cat);
    const char* p = arr;
    const char* end = arr + len;
    p = skipWs(p, end);
    if (p >= end || *p != '[') return false;
    p++;
    while (p < end) {
        p = skipWs(p, end);
        if (p >= end) return false;
        if (*p == ']') return true;
        if (*p == ',') { p++; continue; }
        const char* objS = nullptr; const char* objE = nullptr;
        if (!extractObjectRange(p, end, &objS, &objE)) return false;
        size_t olen = (size_t)(objE - objS);
        std::string name, button;
        const char* kp = findKey(objS, olen, "name");
        if (!kp || !parseString(kp, objE, name, &kp)) return false;
        kp = findKey(objS, olen, "button");
        if (!kp || !parseString(kp, objE, button, &kp)) return false;
        kp = findKey(objS, olen, "timings");
        if (!kp) return false;
        kp = skipWs(kp, objE);
        if (kp >= objE || *kp != '[') return false;
        kp++;
        uint16_t timings[IrLearning::kMaxTimings];
        size_t n = 0;
        bool ok = true;
        while (kp < objE) {
            kp = skipWs(kp, objE);
            if (kp >= objE) { ok = false; break; }
            if (*kp == ']') { kp++; break; }
            if (*kp == ',') { kp++; continue; }
            long v = 0; const char* np = nullptr;
            if (!parseInt(kp, objE, v, &np) || v < 0 || v > 65535 || n >= IrLearning::kMaxTimings) { ok = false; break; }
            timings[n++] = (uint16_t)v;
            kp = np;
        }
        if (!ok) return false;
        if (!IrLearning::add(cat, name.c_str(), button.c_str(), timings, n)) return false;
        p = objE;
    }
    return false;
}

static bool parseTimeObj(const char* obj, size_t len, IrSchedule::TimeHM& out) {
    const char* end = obj + len; const char* p; long v;
    p = findKey(obj, len, "hour"); if (!p || !parseInt(p, end, v, &p) || v < 0 || v > 23) return false; out.hour = (uint8_t)v;
    p = findKey(obj, len, "minute"); if (!p || !parseInt(p, end, v, &p) || v < 0 || v > 59) return false; out.minute = (uint8_t)v;
    return true;
}
static bool parseDateObj(const char* obj, size_t len, IrSchedule::Date& out) {
    const char* end = obj + len; const char* p; long v;
    p = findKey(obj, len, "year"); if (!p || !parseInt(p, end, v, &p) || v < 2000 || v > 2099) return false; out.year = (int16_t)v;
    p = findKey(obj, len, "month"); if (!p || !parseInt(p, end, v, &p) || v < 1 || v > 12) return false; out.month = (uint8_t)v;
    p = findKey(obj, len, "day"); if (!p || !parseInt(p, end, v, &p) || v < 1 || v > 31) return false; out.day = (uint8_t)v;
    return IrSchedule::isValidDate(out);
}
static bool parseDateTimeObj(const char* obj, size_t len, IrSchedule::DateTime& out) {
    const char* end = obj + len; const char* p; const char* os=nullptr; const char* oe=nullptr;
    p = findKey(obj, len, "date"); if (!p || !extractObjectRange(p, end, &os, &oe)) return false;
    if (!parseDateObj(os, (size_t)(oe-os), out.date)) return false;
    p = findKey(obj, len, "time"); if (!p || !extractObjectRange(p, end, &os, &oe)) return false;
    if (!parseTimeObj(os, (size_t)(oe-os), out.time)) return false;
    return true;
}
static bool parseActionObj(const char* obj, size_t len, IrSchedule::Action& out) {
    const char* end = obj + len; const char* p; long v; const char* os=nullptr; const char* oe=nullptr;
    p = findKey(obj, len, "brand"); if (!p || !parseInt(p, end, v, &p) || v < 0 || v >= (long)IrAc::kBrandCount) return false; out.brand = (uint8_t)v;
    p = findKey(obj, len, "state"); if (!p || !extractObjectRange(p, end, &os, &oe)) return false;
    if (!parseStateObj(os, (size_t)(oe-os), out.state)) return false;
    return true;
}
static bool parseSchedule(const char* obj, size_t len, IrSchedule::ScheduleConfig& out) {
    IrSchedule::setDefaults(out);
    const char* end = obj + len; const char* p; bool b;
    p = findKey(obj, len, "enabled"); if (p) { if (!parseBool(p, end, b, &p)) return false; out.enabled = b; }
    p = findKey(obj, len, "holidayAsSunday"); if (p) { if (!parseBool(p, end, b, &p)) return false; out.holidayAsSunday = b; }

    auto forEachObj = [&](const char* key, bool (*fn)(const char*, size_t, void*), void* ctx) -> bool {
        const char* ap = findKey(obj, len, key); if (!ap) return true; // absent ok
        ap = skipWs(ap, end); if (ap >= end || *ap != '[') return false; ap++;
        while (ap < end) {
            ap = skipWs(ap, end); if (ap >= end) return false; if (*ap == ']') return true; if (*ap == ',') { ap++; continue; }
            const char* is=nullptr; const char* ie=nullptr; if (!extractObjectRange(ap, end, &is, &ie)) return false;
            if (!fn(is, (size_t)(ie-is), ctx)) return false;
            ap = ie;
        }
        return false;
    };

    struct CtxM { IrSchedule::ScheduleConfig* c; size_t i; }; CtxM cm{&out,0};
    if (!forEachObj("municipalHolidays", [](const char* o, size_t ol, void* v)->bool{
        CtxM* x=(CtxM*)v; if (x->i >= IrSchedule::kMaxMunicipal) return true;
        IrSchedule::Date d; memset(&d,0,sizeof(d));
        if(!parseDateObj(o,ol,d)) return false;
        x->c->municipal[x->i++]=d;
        x->c->municipalCount=(uint8_t)x->i;
        return true;
    }, &cm)) return false;

    struct CtxW { IrSchedule::ScheduleConfig* c; size_t i; }; CtxW cw{&out,0};
    if (!forEachObj("weekly", [](const char* o, size_t ol, void* v)->bool{
        CtxW* x=(CtxW*)v; if (x->i >= IrSchedule::kMaxWeekly) return true;
        IrSchedule::WeeklyRule r; memset(&r,0,sizeof(r)); r.used=true;
        const char* e2=o+ol; const char* q; bool bb; long vv; const char* s1=nullptr; const char* s2=nullptr;
        q=findKey(o,ol,"enabled"); if(!q || !parseBool(q,e2,bb,&q)) return false; r.enabled=bb;
        q=findKey(o,ol,"daysMask"); if(!q || !parseInt(q,e2,vv,&q) || vv<0 || vv>127) return false; r.daysMask=(uint8_t)vv;
        q=findKey(o,ol,"start"); if(!q || !extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseTimeObj(s1,(size_t)(s2-s1),r.start)) return false;
        q=findKey(o,ol,"end"); if(!q || !extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseTimeObj(s1,(size_t)(s2-s1),r.end)) return false;
        q=findKey(o,ol,"action"); if(!q || !extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseActionObj(s1,(size_t)(s2-s1),r.action)) return false;
        x->c->weekly[x->i++]=r; return true;
    }, &cw)) return false;

    struct CtxE { IrSchedule::ScheduleConfig* c; size_t i; }; CtxE ce{&out,0};
    if (!forEachObj("exceptions", [](const char* o, size_t ol, void* v)->bool{
        CtxE* x=(CtxE*)v; if (x->i >= IrSchedule::kMaxExceptions) return true;
        IrSchedule::DateException r; memset(&r,0,sizeof(r)); r.used=true; r.allDay=true;
        const char* e2=o+ol; const char* q; bool bb; const char* s1=nullptr; const char* s2=nullptr;
        q=findKey(o,ol,"enabled"); if(!q || !parseBool(q,e2,bb,&q)) return false; r.enabled=bb;
        q=findKey(o,ol,"allDay"); if(q) { if(!parseBool(q,e2,bb,&q)) return false; r.allDay=bb; }
        q=findKey(o,ol,"date"); if(!q || !extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseDateObj(s1,(size_t)(s2-s1),r.date)) return false;
        q=findKey(o,ol,"start"); if(q){ if(!extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseTimeObj(s1,(size_t)(s2-s1),r.start)) return false; }
        q=findKey(o,ol,"end"); if(q){ if(!extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseTimeObj(s1,(size_t)(s2-s1),r.end)) return false; }
        q=findKey(o,ol,"action"); if(!q || !extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseActionObj(s1,(size_t)(s2-s1),r.action)) return false;
        if(!r.allDay && (!IrSchedule::isValidTime(r.start) || !IrSchedule::isValidTime(r.end))) return false;
        x->c->exceptions[x->i++]=r; return true;
    }, &ce)) return false;

    struct CtxV { IrSchedule::ScheduleConfig* c; size_t i; }; CtxV cv{&out,0};
    if (!forEachObj("vacations", [](const char* o, size_t ol, void* v)->bool{
        CtxV* x=(CtxV*)v; if (x->i >= IrSchedule::kMaxVacations) return true;
        IrSchedule::Vacation r; memset(&r,0,sizeof(r)); r.used=true;
        const char* e2=o+ol; const char* q; bool bb; const char* s1=nullptr; const char* s2=nullptr;
        q=findKey(o,ol,"enabled"); if(!q || !parseBool(q,e2,bb,&q)) return false; r.enabled=bb;
        q=findKey(o,ol,"startDate"); if(!q || !extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseDateObj(s1,(size_t)(s2-s1),r.startDate)) return false;
        q=findKey(o,ol,"endDate"); if(!q || !extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseDateObj(s1,(size_t)(s2-s1),r.endDate)) return false;
        q=findKey(o,ol,"action"); if(!q || !extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseActionObj(s1,(size_t)(s2-s1),r.action)) return false;
        if(IrSchedule::compareDate(r.startDate, r.endDate) > 0) return false;
        x->c->vacations[x->i++]=r; return true;
    }, &cv)) return false;

    struct CtxT { IrSchedule::ScheduleConfig* c; size_t i; }; CtxT ct{&out,0};
    if (!forEachObj("temporary", [](const char* o, size_t ol, void* v)->bool{
        CtxT* x=(CtxT*)v; if (x->i >= IrSchedule::kMaxTemporary) return true;
        IrSchedule::TemporaryProgram r; memset(&r,0,sizeof(r)); r.used=true;
        const char* e2=o+ol; const char* q; bool bb; const char* s1=nullptr; const char* s2=nullptr;
        q=findKey(o,ol,"enabled"); if(!q || !parseBool(q,e2,bb,&q)) return false; r.enabled=bb;
        q=findKey(o,ol,"start"); if(!q || !extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseDateTimeObj(s1,(size_t)(s2-s1),r.start)) return false;
        q=findKey(o,ol,"end"); if(!q || !extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseDateTimeObj(s1,(size_t)(s2-s1),r.end)) return false;
        q=findKey(o,ol,"action"); if(!q || !extractObjectRange(q,e2,&s1,&s2)) return false; if(!parseActionObj(s1,(size_t)(s2-s1),r.action)) return false;
        if(IrSchedule::localToUtcMin(r.start) >= IrSchedule::localToUtcMin(r.end)) return false;
        x->c->temporary[x->i++]=r; return true;
    }, &ct)) return false;

    return true;
}

bool parseScheduleJson(const char* json, size_t len, IrSchedule::ScheduleConfig& out) {
    if (!json || len == 0) return false;
    return parseSchedule(json, len, out);
}

bool parseControlJson(const char* json, size_t len, IrConfig& cfg) {
    if (!json || len == 0) return false;
    const char* end = json + len;
    const char* p;
    p = findKey(json, len, "control");
    if (p) {
        const char* s1 = nullptr; const char* s2 = nullptr;
        if (!extractObjectRange(p, end, &s1, &s2)) return false;
        size_t clen = (size_t)(s2 - s1);
        const char* e2 = s1 + clen;
        bool b;
        long v;
        const char* q = findKey(s1, clen, "enabled");
        if (!q || !parseBool(q, e2, b, &q)) return false;
        cfg.controlEnabled = b;
        q = findKey(s1, clen, "activeProfile");
        if (!q || !parseInt(q, e2, v, &q) || v < 0 || v >= (long)kProfileCount) return false;
        cfg.activeProfile = (uint8_t)v;
        q = findKey(s1, clen, "adaptiveMaxMin");
        if (q) {
            if (!parseInt(q, e2, v, &q) || v < 0 || v > 60) return false;
            cfg.adaptiveMaxMin = (uint8_t)v;
        }
    }
    p = findKey(json, len, "profiles");
    if (p) {
        p = skipWs(p, end);
        if (p >= end || *p != '[') return false;
        p++;
        uint8_t idx = 0;
        while (p < end) {
            p = skipWs(p, end);
            if (p >= end) return false;
            if (*p == ']') break;
            if (*p == ',') { p++; continue; }
            const char* os = nullptr; const char* oe = nullptr;
            if (!extractObjectRange(p, end, &os, &oe)) return false;
            if (idx >= kProfileCount) return false;
            size_t olen = (size_t)(oe - os);
            const char* e2 = oe;
            long v; bool b;
            IrControl::Profile pr;
            memset(&pr, 0, sizeof(pr));
            pr.valid = true;
            const char* q = findKey(os, olen, "mode"); if (!q || !parseInt(q, e2, v, &q) || v < 0 || v > 3) return false; pr.mode = (uint8_t)v;
            q = findKey(os, olen, "targetDeci"); if (!q || !parseInt(q, e2, v, &q) || v < -32768 || v > 32767) return false; pr.targetDeci = (int16_t)v;
            q = findKey(os, olen, "hystDeci"); if (!q || !parseInt(q, e2, v, &q) || v < -32768 || v > 32767) return false; pr.hystDeci = (int16_t)v;
            q = findKey(os, olen, "minOnS"); if (!q || !parseInt(q, e2, v, &q) || v < 0 || v > 86400) return false; pr.minOnS = (uint32_t)v;
            q = findKey(os, olen, "minOffS"); if (!q || !parseInt(q, e2, v, &q) || v < 0 || v > 86400) return false; pr.minOffS = (uint32_t)v;
            q = findKey(os, olen, "fan"); if (!q || !parseInt(q, e2, v, &q) || v < 0 || v > 255) return false; pr.fan = (uint8_t)v;
            q = findKey(os, olen, "swing"); if (!q || !parseBool(q, e2, b, &q)) return false; pr.swing = b;
            if (!IrControl::validProfile(pr)) return false;
            cfg.profiles[idx++] = pr;
            p = oe;
        }
        if (idx != kProfileCount) return false;
    }
    return true;
}

bool fromJson(const char* json, size_t len, IrConfig& out) {
    if (!json || len == 0) return false;
    // Parse directly into the caller's buffer: IrConfig is ~18 KB, far larger
    // than the AsyncTCP task stack (14 KB), so a local copy crashes web handlers.
    IrConfig& cfg = out;
    setDefaults(cfg);
    const char* end = json + len;
    const char* p; bool b;
    p = findKey(json, len, "haierEnabled"); if (!p || !parseBool(p, end, b, &p)) return false; cfg.haierEnabled = b;
    p = findKey(json, len, "bekkoEnabled"); if (!p || !parseBool(p, end, b, &p)) return false; cfg.bekkoEnabled = b;
    const char* os=nullptr; const char* oe=nullptr;
    p = findKey(json, len, "haier"); if (!p || !extractObjectRange(p, end, &os, &oe)) return false;
    if (!parseStateObj(os, (size_t)(oe-os), cfg.haier)) return false;
    p = findKey(json, len, "bekko"); if (!p || !extractObjectRange(p, end, &os, &oe)) return false;
    if (!parseStateObj(os, (size_t)(oe-os), cfg.bekko)) return false;
    p = findKey(json, len, "learned");
    if (p) {
        // find array range
        p = skipWs(p, end);
        if (p >= end || *p != '[') return false;
        int depth = 0; const char* as = p;
        while (p < end) {
            if (*p == '"') { p++; while (p < end) { if (*p=='\\') { p+=2; continue; } if (*p=='"') { p++; break; } p++; } continue; }
            if (*p == '[') depth++; else if (*p == ']') { depth--; if (depth==0) { p++; break; } }
            p++;
        }
        if (!parseLearned(as, (size_t)(p - as), cfg.learned)) return false;
    } else {
        IrLearning::init(cfg.learned);
    }
    if (findKey(json, len, "profiles") || findKey(json, len, "control")) {
        if (!parseControlJson(json, len, cfg)) return false;
    }
    p = findKey(json, len, "schedule");
    if (p) {
        const char* ss=nullptr; const char* se=nullptr;
        if (!extractObjectRange(p, end, &ss, &se)) return false;
        if (!parseSchedule(ss, (size_t)(se-ss), cfg.schedule)) return false;
    } else {
        IrSchedule::setDefaults(cfg.schedule);
    }
    return true;
}

bool load(const char* path, IrConfig& out, const FileBackend& fb) {
    if (!path || !fb.readFile) return false;
    std::string data;
    if (!fb.readFile(path, data, fb.ctx)) return false;
    return fromJson(data.c_str(), data.size(), out);
}

bool saveAtomic(const char* path, const IrConfig& cfg, const FileBackend& fb) {
    if (!path || !fb.writeFile || !fb.renameFile) return false;
    std::string json = toJson(cfg);
    std::string tmp = std::string(path) + ".tmp";
    if (!fb.writeFile(tmp.c_str(), json.data(), json.size(), fb.ctx)) return false;
    if (!fb.renameFile(tmp.c_str(), path, fb.ctx)) return false;
    return true;
}

} // namespace IrConfigStore
