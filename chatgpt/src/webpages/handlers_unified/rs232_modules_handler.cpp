// API for the RS232 device-module registry: /api/rs232-modules
// GET  -> {active, any, modules:[{id,label,profile,active,hidden}]}
// POST -> action=activate|deactivate|hide, module=tdk|structures|ipg|rambox,
//         hidden=0|1, optional next=<path> for a plain form (redirect after).
//
// Unified handler signature (HttpRequest&/HttpResponse&) so it registers through
// registerApiRoute() for WiFi AND Ethernet — the first cut used the legacy
// AsyncWebServerRequest* signature and every build failed on the cast (T48-15b).
#include "rs232_modules_handler.h"

#include "../../feature_flags.h"
#include "../../rs232_modules.h"

#if ENABLE_RS232 == 1

#include <Arduino.h>

// One field of an application/x-www-form-urlencoded body ("a=1&b=2").
static String formField(const String& body, const char* key) {
    const String k = String(key) + "=";
    int at = body.indexOf(k);
    if (at < 0) return String();
    at += k.length();
    int end = body.indexOf('&', at);
    String raw = (end < 0) ? body.substring(at) : body.substring(at, end);
    // decode %XX and '+' so paths with spaces survive
    String out;
    out.reserve(raw.length());
    for (unsigned int i = 0; i < raw.length(); i++) {
        char c = raw.charAt(i);
        if (c == '+') {
            out += ' ';
        } else if (c == '%' && i + 2 < raw.length()) {
            char hex[3] = { raw.charAt(i + 1), raw.charAt(i + 2), 0 };
            out += (char)strtol(hex, nullptr, 16);
            i += 2;
        } else {
            out += c;
        }
    }
    return out;
}

static void sendResult(HttpResponse& res, bool ok, const String& message) {
    String out = F("{\"success\":");
    out += ok ? F("true") : F("false");
    out += F(",\"message\":\"");
    out += message;
    out += F("\",\"active\":\"");
    const char* key = rs232ModuleKey(rs232ModulesActive());
    out += key ? key : "";
    out += F("\"}");
    res.send(200, "application/json", out);
}

void handleRs232ModulesGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    res.send(200, "application/json", rs232ModulesJson());
}

void handleRs232ModulesPost(HttpRequest& req, HttpResponse& res) {
    const String action = formField(req.body, "action");
    const String module = formField(req.body, "module");
    const String next = formField(req.body, "next");
    const Rs232ModuleId id = module.length() ? rs232ModuleFromKey(module) : RS232_MOD_NONE;

    bool ok = false;
    String message;
    if (action == "activate") {
        ok = (id != RS232_MOD_NONE) && rs232ModulesActivate(id);
        message = ok ? String("Module active: ") + rs232ModuleLabel(id)
                     : String("Module not available in this build");
    } else if (action == "deactivate") {
        rs232ModulesDeactivate();
        ok = true;
        message = "Module released";
    } else if (action == "hide") {
        const bool hidden = formField(req.body, "hidden") == "1";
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

    // A plain HTML form (the home-page buttons) asks to come back to a page.
    if (next.length()) {
        res.redirect(next);
        return;
    }
    sendResult(res, ok, message);
}

#else  // ENABLE_RS232 != 1

void handleRs232ModulesGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    res.send(404, "application/json", F("{\"error\":\"RS232 not enabled\"}"));
}
void handleRs232ModulesPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    res.send(404, "application/json", F("{\"error\":\"RS232 not enabled\"}"));
}

#endif // ENABLE_RS232 == 1
