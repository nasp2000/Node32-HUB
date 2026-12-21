#pragma once

#include <Arduino.h>
#include "../assets/page_api_reference_asset.h"
#include "api_reference_data.h"
#include "page_render_common.h"

// Streams the API reference page. The endpoint list is filtered at compile time
// by the pack's ENABLE_* flags, so a pack only sees its own APIs.
inline size_t streamApiReferencePage(Print& out) {
    size_t n = 0;
    n += streamPageShellStart(out, "\xF0\x9F\x94\x8C API Reference");

    out.print(F("<script>var _AR=["));
    n += 18;
    bool firstSec = true;
    for (uint8_t si = 0; si < API_SEC_COUNT; si++) {
        ApiSec sec;
        memcpy_P(&sec, &API_SECS[si], sizeof(sec));
        if (!apiFeatOn(sec.feat)) continue;
        // count visible rows
        uint8_t vis = 0;
        for (uint8_t ri = 0; ri < sec.count; ri++) {
            ApiRow row;
            memcpy_P(&row, &sec.rows[ri], sizeof(row));
            if (apiFeatOn(row.feat)) vis++;
        }
        if (vis == 0) continue;
        if (!firstSec) { out.print(','); n++; }
        firstSec = false;
        out.print(F("{\"k\":\"")); out.print(sec.i18n);
        out.print(F("\",\"t\":\"")); out.print(sec.title);
        out.print(F("\",\"rows\":["));
        bool firstRow = true;
        for (uint8_t ri = 0; ri < sec.count; ri++) {
            ApiRow row;
            memcpy_P(&row, &sec.rows[ri], sizeof(row));
            if (!apiFeatOn(row.feat)) continue;
            if (!firstRow) { out.print(','); n++; }
            firstRow = false;
            out.print(F("{\"m\":\"")); out.print(row.method);
            out.print(F("\",\"p\":\"")); out.print(row.route);
            out.print(F("\",\"k\":\"")); out.print(row.key);
            out.print(F("\",\"n\":\"")); out.print(row.name);
            out.print(F("\"}"));
            n += 30;
        }
        out.print(F("]}"));
        n += 20;
    }
    out.print(F("];</script>"));
    n += 11;

    out.print(FPSTR(API_REFERENCE_PAGE));
    n += strlen_P(API_REFERENCE_PAGE);
    n += streamAutoJsFooter(out);
    n += streamPageShellEnd(out);
    return n;
}
