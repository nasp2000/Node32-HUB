// API for the RS232 device-module registry: /api/rs232-modules
// GET  -> {active, any, modules:[{id,label,profile,active,hidden}]}
// POST -> action=activate|deactivate|hide, module=tdk|structures|ipg|rambox,
//         hidden=0|1, optional next=<path> for a plain form (redirect after).
#include "rs232_modules_handler.h"

#include "../../feature_flags.h"
#include "../../rs232_modules.h"

#if ENABLE_RS232 == 1

#include <Arduino.h>

// Minimal application/x-www-form-urlencoded value reader (the dispatcher hands
// the body as-is; the fields here are ids, 0/1 and a path).
static String formValue(const String& body, const char* key) {
    String needle = String(key) + '=';
    int i = body.indexOf(needle);
    if (i < 0) return String();
    int start = i + needle.length();
    int end = body.indexOf('&', start);
    String v = body.substring(start, end < 0 ? body.length() : end);
    v.replace("+", " ");
    String out;
    out.reserve(v.length());
    for (size_t k = 0; k < v.length(); ++k) {
        if (v[k] == '%' && k + 2 < v.length()) {
            char hex[3] = { v[k + 1], v[k + 2], 0 };
            out += (char)strtol(hex, nullptr, 16);
            k += 2;
        } else {
            out += v[k];
        }
    }
    return out;
}

void handleRs232ModulesGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    res.send(200, "application/json", rs232ModulesJson());
}

void handleRs232ModulesPost(HttpRequest& req, HttpResponse& res) {
    const String action = formValue(req.body, "action");
    const Rs232ModuleId id = rs232ModuleFromKey(formValue(req.body, "module"));
    const String next = formValue(req.body, "next");

    bool ok = false;
    String message;
    if (action == "activate") {
        ok = (id != RS232_MOD_NONE) && rs232ModulesActivate(id);
        message = ok ? String("Module active: ") + rs232ModuleLabel(id) : String("Module not available in this build");
    } else if (action == "deactivate") {
        rs232ModulesDeactivate();
        ok = true;
        message = "Module released";
    } else if (action == "hide") {
        const bool hidden = formValue(req.body, "hidden") == "1";
        if (id == RS232_MOD_NONE) {
            message = "Unknown module";
        } else if (hidden && !rs232ModuleCanHide(id)) {
            message = "Deactivate the module before hiding it";
        } else {
            ok = rs232ModulesSetHidden(id, hidden);
            message = ok ? (hidden ? "Module hidden" : "Module shown") : "Module not available";
        }
    } else {
        message = "Unknown action";
    }

    if (next.length()) {
        res.redirect(next);
        return;
    }

    String json = F("{\"success\":");
    json += ok ? F("true") : F("false");
    json += F(",\"message\":\"");
    json += message;
    json += F("\",\"active\":\"");
    json += rs232ModuleKey(rs232ModulesActive());
    json += F("\"}");
    res.send(ok ? 200 : 409, "application/json", json);
}

#endif // ENABLE_RS232 == 1
