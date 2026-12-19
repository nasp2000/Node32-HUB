#pragma once
// screen_fields.h — the values a status line can show, and the per-line source.
//
// The Display tab lets each of the three lines render one field instead of its
// automatic content (`auto`). The firmware computes the fields once per status
// render into fixed buffers; the page spells the same ids and shows the values
// in the preview. Pure C++ (no Arduino): host-testable, no per-cycle heap.

#include <stdint.h>
#include <stddef.h>
#include <string.h>

enum ScreenLineSource : uint8_t {
    SCREEN_SRC_AUTO = 0,
    SCREEN_SRC_CLOCK,
    SCREEN_SRC_DATE,
    SCREEN_SRC_IP,
    SCREEN_SRC_SSID,
    SCREEN_SRC_SIGNAL,
    SCREEN_SRC_UPTIME,
    SCREEN_SRC_HEAP,
    SCREEN_SRC_STORAGE,
    SCREEN_SRC_CARDS,
    // Pack fields: compiled in only where the module exists; the page hides an
    // option whose value is empty, so the list follows the pack automatically.
    SCREEN_SRC_TEMP,
    SCREEN_SRC_HUM,
    SCREEN_SRC_PRESS,
    SCREEN_SRC_GAS,
    SCREEN_SRC_TDK,
    SCREEN_SRC_COUNT
};

struct ScreenFieldValues {
    bool valid;
    char clock[8];      // "21:04"
    char date[11];      // "02/12/2026"
    char ip[24];        // "IP: 192.168.1.29"
    char ssid[40];      // "SSID: nasp2000"
    char signal[16];    // "Signal: |||"
    char uptime[24];    // "Uptime: 3d 04:12"
    char heap[16];      // "Heap: 210KB"
    char storage[40];   // "SD: 12GB free"
    char card[64];      // current line-3 card
    char temp[20];      // "Temp: 24.1C"   (AHT20/BMP280 packs)
    char hum[16];       // "Hum: 55%"
    char press[18];     // "P: 1013hPa"
    char gas[20];       // "Gas: 412ppm"   (MQ135 packs)
    char tdk[20];       // "TDK 24V 1.30A" (TDK-Lambda packs)
};

inline const char* screenLineSourceId(uint8_t src) {
    static const char* const ids[SCREEN_SRC_COUNT] = {
        "auto", "clock", "date", "ip", "ssid", "signal", "uptime", "heap", "storage", "cards",
        "temp", "hum", "press", "gas", "tdk"
    };
    return (src < SCREEN_SRC_COUNT) ? ids[src] : ids[SCREEN_SRC_AUTO];
}

inline uint8_t screenLineSourceFromId(const char* id) {
    if (!id) return SCREEN_SRC_AUTO;
    for (uint8_t i = 0; i < SCREEN_SRC_COUNT; i++) {
        if (strcmp(id, screenLineSourceId(i)) == 0) return i;
    }
    return SCREEN_SRC_AUTO;
}

// nullptr = keep the template's own line (auto).
inline const char* screenLineSourceValue(uint8_t src, const ScreenFieldValues& f) {
    switch (src) {
        case SCREEN_SRC_CLOCK:   return f.clock;
        case SCREEN_SRC_DATE:    return f.date;
        case SCREEN_SRC_IP:      return f.ip;
        case SCREEN_SRC_SSID:    return f.ssid;
        case SCREEN_SRC_SIGNAL:  return f.signal;
        case SCREEN_SRC_UPTIME:  return f.uptime;
        case SCREEN_SRC_HEAP:    return f.heap;
        case SCREEN_SRC_STORAGE: return f.storage;
        case SCREEN_SRC_CARDS:   return f.card;
        case SCREEN_SRC_TEMP:    return f.temp;
        case SCREEN_SRC_HUM:     return f.hum;
        case SCREEN_SRC_PRESS:   return f.press;
        case SCREEN_SRC_GAS:     return f.gas;
        case SCREEN_SRC_TDK:     return f.tdk;
        default:                 return nullptr;
    }
}

// Composes a legacy single id or a comma-separated list (max 4 fields) with
// " | " separators. Returns false when nothing is composed (keep template).
inline bool screenLineCompose(const char* expr, const ScreenFieldValues& f, char* out, size_t outSize) {
    if (!expr || !out || outSize == 0) return false;
    out[0] = 0;
    size_t used = 0;
    int count = 0;
    const char* p = expr;
    while (*p && count < 4) {
        while (*p == ' ' || *p == ',') p++;
        if (!*p) break;
        char id[16];
        size_t n = 0;
        while (*p && *p != ',' && n + 1 < sizeof(id)) id[n++] = *p++;
        id[n] = 0;
        while (n > 0 && id[n - 1] == ' ') id[--n] = 0;
        if (strcmp(id, "auto") == 0) { count++; continue; }
        uint8_t src = screenLineSourceFromId(id);
        const char* val = screenLineSourceValue(src, f);
        if (!val || !val[0]) { count++; continue; }
        size_t vl = strlen(val);
        const char* sep = (used > 0) ? " | " : "";
        size_t sl = strlen(sep);
        if (used + sl + vl + 1 > outSize) break;
        memcpy(out + used, sep, sl);
        used += sl;
        memcpy(out + used, val, vl);
        used += vl;
        out[used] = 0;
        count++;
    }
    return used > 0;
}
