#pragma once
// screen_preview.h — text snapshot of the last status render, for the Display tab.
//
// The preview is TEXT on purpose: the device keeps no framebuffer for it and the
// page draws the panel with CSS. Fixed buffers only, so the status loop copies
// into preallocated memory and /api/display builds its JSON in a stack buffer —
// no String, no bitmap, no per-cycle heap.
//
// Pure C++ (no Arduino, no display driver): host-testable, used by ScreenManager
// (writer) and the display handler (reader).

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "screen_fields.h"

#define SCREEN_PREVIEW_LINE1_MAX 64
#define SCREEN_PREVIEW_LINE2_MAX 96
#define SCREEN_PREVIEW_LINE3_MAX 64

struct ScreenPreviewText {
    bool    valid;       // a status render has happened
    uint8_t cardCount;   // cards in the line-3 rotation
    char    line1[SCREEN_PREVIEW_LINE1_MAX];
    char    line2[SCREEN_PREVIEW_LINE2_MAX];
    char    line3[SCREEN_PREVIEW_LINE3_MAX];
    // The template's own lines, before the per-line source overrides: the page
    // needs them to preview "auto" while another source is selected.
    char    auto1[SCREEN_PREVIEW_LINE1_MAX];
    char    auto2[SCREEN_PREVIEW_LINE2_MAX];
    char    auto3[SCREEN_PREVIEW_LINE3_MAX];
};

// Copy into a fixed buffer, always NUL-terminated (truncates silently).
// A cut never leaves half a UTF-8 sequence behind (the page would show a
// replacement glyph).
inline void screenPreviewSet(char* dst, size_t size, const char* src) {
    if (!dst || size == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t i = 0;
    while (src[i] && (i + 1) < size) { dst[i] = src[i]; ++i; }
    if (src[i]) {
        // Truncated: is the last sequence complete? Walk back to its lead byte.
        size_t j = i;
        while (j > 0 && ((unsigned char)dst[j - 1] & 0xC0) == 0x80) --j;
        if (j > 0) {
            const unsigned char lead = (unsigned char)dst[j - 1];
            const size_t need = (lead >= 0xF0) ? 4u : (lead >= 0xE0) ? 3u : (lead >= 0xC0) ? 2u : 1u;
            if ((i - (j - 1)) < need) i = j - 1;   // incomplete: cut before the lead
        }
    }
    dst[i] = '\0';
}

// Everything /api/display answers, assembled by the handler.
struct ScreenPreviewInfo {
    const char* profile;      // activeDisplayProfile().label
    uint16_t    width;
    uint16_t    height;
    uint8_t     textSize;     // size the status rows really draw at
    uint8_t     brightness;   // 10..100
    uint8_t     rotation;     // 0 or 2 (0deg / 180deg)
    bool        line1;
    bool        line2;
    bool        line3;
    bool        primaryCards; // line 3: all cards rotate / first card only
    uint8_t     cardSeconds;  // 5 / 10 / 20
    bool        scroll;       // marquee on long lines
    bool        nightEnabled; // scheduled dim window (OLED)
    uint8_t     nightStart;   // 0..23
    uint8_t     nightEnd;     // 0..23
    uint8_t     nightBrightness;
    uint8_t     theme;        // Touch7 only (0..5)
    uint8_t     clock;        // Touch7 only (0..4)
    uint8_t     src1, src2, src3;   // per-line source ids (ScreenLineSource)
    bool        clock24h;
    const ScreenFieldValues* fields;
    bool        canRotate;
    bool        canLines;
    bool        canContent;
    bool        canNight;     // OLED brightness is ours; Touch7 owns it (BH1750/auto)
    bool        canScroll;    // marquee exists on the line-based templates only
    bool        canTheme;     // SCREEN_TYPE 3
    const ScreenPreviewText* preview;
};

// Bounded append (never overruns; keeps NUL). Returns the new length.
inline size_t screenPreviewAppend(char* out, size_t outSize, size_t len, const char* fmt, ...) {
    if (!out || outSize == 0 || len >= outSize) return len;
    va_list ap;
    va_start(ap, fmt);
    const int wrote = vsnprintf(out + len, outSize - len, fmt, ap);
    va_end(ap);
    if (wrote < 0) return len;
    const size_t added = (size_t)wrote;
    len += added;
    if (len >= outSize) len = outSize - 1;   // truncated; keep NUL
    return len;
}

// JSON string literal (quotes included), escaping " and \ and flattening controls.
inline size_t screenPreviewAppendJsonString(char* out, size_t outSize, size_t len, const char* s) {
    len = screenPreviewAppend(out, outSize, len, "\"");
    if (s) {
        for (size_t i = 0; s[i] && len + 2 < outSize; ++i) {
            const char c = s[i];
            if (c == '"' || c == '\\') {
                out[len++] = '\\';
                out[len++] = c;
            } else if ((unsigned char)c < 0x20) {
                out[len++] = ' ';
            } else {
                out[len++] = c;
            }
        }
        out[len] = '\0';
    }
    len = screenPreviewAppend(out, outSize, len, "\"");
    return len;
}

// Builds the whole /api/display payload in `out`. Returns the JSON length.
inline size_t screenPreviewJson(char* out, size_t outSize, const ScreenPreviewInfo& in) {
    if (!out || outSize == 0) return 0;
    out[0] = '\0';
    size_t len = 0;
    len = screenPreviewAppend(out, outSize, len, "{\"ok\":true,\"profile\":");
    len = screenPreviewAppendJsonString(out, outSize, len, in.profile);
    len = screenPreviewAppend(out, outSize, len,
        ",\"w\":%u,\"h\":%u,\"textSize\":%u,\"brightness\":%u,\"rotation\":%u"
        ",\"lines\":{\"l1\":%s,\"l2\":%s,\"l3\":%s}"
        ",\"content\":\"%s\""
        ",\"cardsSeconds\":%u,\"scroll\":%s"
        ",\"night\":{\"on\":%s,\"start\":%u,\"end\":%u,\"brightness\":%u}"
        ",\"theme\":%u,\"clock\":%u"
        ",\"sources\":{\"l1\":\"%s\",\"l2\":\"%s\",\"l3\":\"%s\"}"
        ",\"clock24h\":%s"
        ",\"fields\":{"
            "\"clock\":",
        (unsigned)in.width, (unsigned)in.height, (unsigned)in.textSize,
        (unsigned)in.brightness, (unsigned)in.rotation,
        in.line1 ? "true" : "false", in.line2 ? "true" : "false", in.line3 ? "true" : "false",
        in.primaryCards ? "primary" : "all",
        (unsigned)in.cardSeconds, in.scroll ? "true" : "false",
        in.nightEnabled ? "true" : "false", (unsigned)in.nightStart, (unsigned)in.nightEnd,
        (unsigned)in.nightBrightness, (unsigned)in.theme, (unsigned)in.clock,
        screenLineSourceId(in.src1), screenLineSourceId(in.src2), screenLineSourceId(in.src3),
        in.clock24h ? "true" : "false");

    const ScreenFieldValues* f = in.fields;
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->clock : "");
    len = screenPreviewAppend(out, outSize, len, ",\"date\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->date : "");
    len = screenPreviewAppend(out, outSize, len, ",\"ip\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->ip : "");
    len = screenPreviewAppend(out, outSize, len, ",\"ssid\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->ssid : "");
    len = screenPreviewAppend(out, outSize, len, ",\"signal\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->signal : "");
    len = screenPreviewAppend(out, outSize, len, ",\"uptime\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->uptime : "");
    len = screenPreviewAppend(out, outSize, len, ",\"heap\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->heap : "");
    len = screenPreviewAppend(out, outSize, len, ",\"storage\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->storage : "");
    len = screenPreviewAppend(out, outSize, len, ",\"card\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->card : "");
    len = screenPreviewAppend(out, outSize, len, ",\"temp\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->temp : "");
    len = screenPreviewAppend(out, outSize, len, ",\"hum\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->hum : "");
    len = screenPreviewAppend(out, outSize, len, ",\"press\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->press : "");
    len = screenPreviewAppend(out, outSize, len, ",\"gas\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->gas : "");
    len = screenPreviewAppend(out, outSize, len, ",\"tdk\":");
    len = screenPreviewAppendJsonString(out, outSize, len, f ? f->tdk : "");
    len = screenPreviewAppend(out, outSize, len,
        "},\"caps\":{\"rotation\":%s,\"lines\":%s,\"content\":%s,\"night\":%s,"
        "\"theme\":%s,\"scroll\":%s}",
        in.canRotate ? "true" : "false", in.canLines ? "true" : "false",
        in.canContent ? "true" : "false", in.canNight ? "true" : "false",
        in.canTheme ? "true" : "false", in.canScroll ? "true" : "false");

    const ScreenPreviewText* p = in.preview;
    const bool valid = (p && p->valid);
    len = screenPreviewAppend(out, outSize, len,
        ",\"preview\":{\"valid\":%s,\"cards\":%u,\"l1\":",
        valid ? "true" : "false", (unsigned)(p ? p->cardCount : 0));
    len = screenPreviewAppendJsonString(out, outSize, len, p ? p->line1 : "");
    len = screenPreviewAppend(out, outSize, len, ",\"l2\":");
    len = screenPreviewAppendJsonString(out, outSize, len, p ? p->line2 : "");
    len = screenPreviewAppend(out, outSize, len, ",\"l3\":");
    len = screenPreviewAppendJsonString(out, outSize, len, p ? p->line3 : "");
    len = screenPreviewAppend(out, outSize, len, ",\"a1\":");
    len = screenPreviewAppendJsonString(out, outSize, len, p ? p->auto1 : "");
    len = screenPreviewAppend(out, outSize, len, ",\"a2\":");
    len = screenPreviewAppendJsonString(out, outSize, len, p ? p->auto2 : "");
    len = screenPreviewAppend(out, outSize, len, ",\"a3\":");
    len = screenPreviewAppendJsonString(out, outSize, len, p ? p->auto3 : "");
    len = screenPreviewAppend(out, outSize, len, "}}");
    return len;
}

