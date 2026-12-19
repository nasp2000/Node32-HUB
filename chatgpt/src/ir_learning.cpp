#include "ir_learning.h"

#include <string.h>

namespace IrLearning {

static void copyStr(char* dst, size_t dstSize, const char* src) {
    if (!dst || dstSize == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t i = 0;
    for (; i + 1 < dstSize && src[i]; i++) dst[i] = src[i];
    dst[i] = '\0';
}

static bool eqStr(const char* a, const char* b) {
    if (!a || !b) return false;
    return strcmp(a, b) == 0;
}

static bool validName(const char* s, size_t maxLen) {
    if (!s || s[0] == '\0') return false;
    size_t n = strlen(s);
    if (n > maxLen) return false;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                  c == '_' || c == '-' || c == '+';
        if (!ok) return false;
    }
    return true;
}

// Free-text description of what the learned button does, generic for every IR
// device: printable ASCII, spaces allowed inside, no quotes/backslashes so the
// config JSON stays valid without escaping.
static bool validButton(const char* s, size_t maxLen) {
    if (!s || s[0] == '\0') return false;
    size_t n = strlen(s);
    if (n > maxLen) return false;
    if (s[0] == ' ' || s[n - 1] == ' ') return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 || c > 0x7e) return false;
        if (c == '"' || c == '\\') return false;
    }
    return true;
}

void init(Catalog& c) {
    memset(&c, 0, sizeof(c));
    c.count = 0;
}

bool validTimings(const uint16_t* timings, size_t count) {
    if (!timings || count < 2 || count > kMaxTimings) return false;
    for (size_t i = 0; i < count; i++) {
        if (timings[i] < 100 || timings[i] > 20000) return false;
    }
    return true;
}

int find(const Catalog& c, const char* name) {
    if (!name) return -1;
    for (size_t i = 0; i < kMaxCommands; i++) {
        if (c.items[i].used && eqStr(c.items[i].name, name)) return (int)i;
    }
    return -1;
}

bool add(Catalog& c, const char* name, const char* button, const uint16_t* timings, size_t count) {
    if (!validName(name, kMaxNameLen)) return false;
    if (!validButton(button, kMaxButtonLen)) return false;
    if (!validTimings(timings, count)) return false;
    int existing = find(c, name);
    int slot = existing;
    if (slot < 0) {
        for (size_t i = 0; i < kMaxCommands; i++) {
            if (!c.items[i].used) { slot = (int)i; break; }
        }
    }
    if (slot < 0) return false;
    Command& cmd = c.items[slot];
    memset(&cmd, 0, sizeof(cmd));
    copyStr(cmd.name, sizeof(cmd.name), name);
    copyStr(cmd.button, sizeof(cmd.button), button);
    cmd.count = (uint16_t)count;
    for (size_t i = 0; i < count; i++) cmd.timings[i] = timings[i];
    cmd.used = true;
    // recompute count
    size_t n = 0;
    for (size_t i = 0; i < kMaxCommands; i++) if (c.items[i].used) n++;
    c.count = n;
    return true;
}

bool remove(Catalog& c, const char* name) {
    int idx = find(c, name);
    if (idx < 0) return false;
    memset(&c.items[idx], 0, sizeof(c.items[idx]));
    size_t n = 0;
    for (size_t i = 0; i < kMaxCommands; i++) if (c.items[i].used) n++;
    c.count = n;
    return true;
}

const Command* get(const Catalog& c, const char* name) {
    int idx = find(c, name);
    if (idx < 0) return nullptr;
    return &c.items[idx];
}

} // namespace IrLearning
