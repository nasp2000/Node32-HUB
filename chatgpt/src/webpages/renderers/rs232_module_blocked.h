#pragma once

// Blocked page for an RS232 device module that is not the current owner of the
// shared UART2. One click activates it (POST /api/rs232-modules + next=…) and
// the page reloads as the working version.
#include <Arduino.h>
#include "page_render_common.h"
#include "../../rs232_modules.h"

inline size_t streamRs232ModuleBlocked(Print& out, Rs232ModuleId id,
                                       const char* title, const char* path) {
    size_t n = 0;
    n += streamPageShellStart(out, title);
    n += streamNeverExpireFlag(out);

    out.print(F("<main class='page'><div class='wrap'>"
                "<div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome'>"
                "&#127968; Home</a></div><h1>"));
    out.print(title);
    out.print(F("</h1><div style='border:2px solid #3b82f6;border-radius:8px;padding:18px;"
                "background:#0f172a;max-width:640px;margin:0 auto'>"
                "<h2 style='margin:0 0 10px 0;font-size:20px;color:#60a5fa' "
                "data-i18n='rs232ModuleInactive'>Module inactive</h2>"
                "<p style='margin:0 0 14px 0;font-size:14px;line-height:1.6;color:#cbd5e1' "
                "data-i18n='rs232ModuleInactiveDesc'>This page is blocked while another device "
                "owns the RS232 port. Activate this module to apply its default link and release "
                "the other one.</p>"
                "<div style='font-size:13px;color:#94a3b8;margin-bottom:14px'>"));
    out.print(rs232ModuleLabel(id));
    out.print(F(" &middot; "));
    out.print(rs232ModuleProfile(id));
    out.print(F("</div><form method='post' action='/api/rs232-modules' "
                "style='display:flex;gap:10px;flex-wrap:wrap;align-items:center'>"
                "<input type='hidden' name='action' value='activate'>"
                "<input type='hidden' name='module' value='"));
    out.print(rs232ModuleKey(id));
    out.print(F("'><input type='hidden' name='next' value='"));
    out.print(path);
    out.print(F("'><button type='submit' class='btn' data-i18n='homeModuleActivate'>Activate</button>"
                "<a href='/rs232' class='btn' data-i18n='rs232ModulesTitle'>&#129513; RS232 Modules</a>"
                "</form></div></div></main>"));

    n += streamAutoJsFooter(out);
    n += streamPageShellEnd(out);
    return n;
}
