#pragma once

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <new>
#include "../assets/page_api_reference_asset.h"
#include "api_reference_data.h"
#include "../routes/route_registry_api.h"
#include "page_render_common.h"

static inline bool apiRowRegistered(char method, const char* path) {
    const char* m = (method == 'G') ? "GET" : (method == 'D') ? "DELETE" : "POST";
    return isRouteRegistered(String(m), String(path));
}

struct ApiRefPrintBuf : Print {
    char* buf;
    size_t cap;
    size_t len;
    bool inPsram;
    ApiRefPrintBuf() : buf(nullptr), cap(0), len(0), inPsram(false) {
        cap = 24576;
        buf = static_cast<char*>(heap_caps_malloc(cap, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (buf) { inPsram = true; }
        else { cap = 8192; buf = static_cast<char*>(malloc(cap)); }
        if (buf) buf[0] = '\0';
    }
    ~ApiRefPrintBuf() { if (buf) free(buf); }
    bool reserve(size_t need) {
        if (len + need + 1 <= cap) return true;
        size_t ncap = cap + (need > cap ? need + 1024 : cap);
        char* nb = static_cast<char*>(heap_caps_realloc(buf, ncap, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!nb) nb = static_cast<char*>(realloc(buf, ncap));
        if (!nb) return false;
        buf = nb; cap = ncap; return true;
    }
    size_t write(uint8_t c) override {
        if (!buf || !reserve(1)) return 0;
        buf[len++] = static_cast<char>(c);
        buf[len] = '\0';
        return 1;
    }
    size_t write(const uint8_t* data, size_t size) override {
        if (!buf || size == 0 || !reserve(size)) return 0;
        memcpy(buf + len, data, size);
        len += size;
        buf[len] = '\0';
        return size;
    }
};

// Streams the API reference page. The endpoint list is filtered at compile time
// by the pack's ENABLE_* flags, so a pack only sees its own APIs.
// The _AR JSON is built in a PSRAM-backed buffer (heap fallback) and written in
// one chunk to avoid many tiny chunked writes on constrained heap.
inline size_t streamApiReferencePage(Print& out) {
    size_t n = 0;
    n += streamPageShellStart(out, "\xF0\x9F\x94\x8C API Reference");

    ApiRefPrintBuf* js = new (std::nothrow) ApiRefPrintBuf();
    Print* target = js && js->buf ? static_cast<Print*>(js) : static_cast<Print*>(&out);
    target->print(F("<script>var _AR=["));
    n += 18;
    bool firstSec = true;
    for (uint8_t si = 0; si < API_SEC_COUNT; si++) {
        ApiSec sec;
        memcpy_P(&sec, &API_SECS[si], sizeof(sec));
        if (!apiFeatOn(sec.feat)) continue;
        uint8_t vis = 0;
        for (uint8_t ri = 0; ri < sec.count; ri++) {
            ApiRow row;
            memcpy_P(&row, &sec.rows[ri], sizeof(row));
            if (apiFeatOn(row.feat) && apiRowRegistered(row.method, row.route)) vis++;
        }
        if (vis == 0) continue;
        if (!firstSec) { target->print(','); n++; }
        firstSec = false;
        target->print(F("{\"k\":\"")); target->print(sec.i18n);
        target->print(F("\",\"t\":\"")); target->print(sec.title);
        target->print(F("\",\"rows\":["));
        bool firstRow = true;
        for (uint8_t ri = 0; ri < sec.count; ri++) {
            ApiRow row;
            memcpy_P(&row, &sec.rows[ri], sizeof(row));
            if (!apiFeatOn(row.feat) || !apiRowRegistered(row.method, row.route)) continue;
            if (!firstRow) { target->print(','); n++; }
            firstRow = false;
            target->print(F("{\"m\":\"")); target->print(row.method);
            target->print(F("\",\"p\":\"")); target->print(row.route);
            target->print(F("\",\"k\":\"")); target->print(row.key);
            target->print(F("\",\"n\":\"")); target->print(row.name);
            target->print(F("\"}"));
            n += 30;
        }
        target->print(F("]}"));
        n += 20;
    }
    target->print(F("];</script>"));
    n += 11;
    if (js && js->buf) {
        out.write(reinterpret_cast<const uint8_t*>(js->buf), js->len);
    }
    delete js;

    out.print(FPSTR(API_REFERENCE_PAGE));
    n += strlen_P(API_REFERENCE_PAGE);
    n += streamAutoJsFooter(out);
    n += streamPageShellEnd(out);
    return n;
}
