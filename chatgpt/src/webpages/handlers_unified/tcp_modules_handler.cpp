// API for the Node32-TCP protocol module registry: /api/tcp-modules
// GET  -> {active, any, modules:[{id,label,profile,page,active}]}
// POST -> action=activate|deactivate, module=modbus_tcp|s7|omron
#include "tcp_modules_handler.h"
#include "../../feature_flags.h"
#include "../../tcp_modules.h"

#if TCP_MODULES_ACTIVE_BUILD
#include <Arduino.h>

static String formField(const String& body, const char* key) {
    const String k = String(key) + "=";
    int at = body.indexOf(k);
    if (at < 0) return String();
    at += k.length();
    int end = body.indexOf('&', at);
    String raw = (end < 0) ? body.substring(at) : body.substring(at, end);
    String out;
    out.reserve(raw.length());
    for (unsigned int i = 0; i < raw.length(); i++) {
        char c = raw.charAt(i);
        if (c == '+') out += ' ';
        else if (c == '%' && i + 2 < raw.length()) {
            char hex[3] = { raw.charAt(i + 1), raw.charAt(i + 2), 0 };
            out += (char)strtol(hex, nullptr, 16);
            i += 2;
        } else out += c;
    }
    return out;
}

static void sendResult(HttpResponse& res, bool ok, const String& message) {
    String out = F("{\"success\":");
    out += ok ? F("true") : F("false");
    out += F(",\"message\":\"");
    out += message;
    out += F("\",\"active\":\"");
    out += tcpModuleKey(tcpModulesActive());
    out += F("\"}");
    res.send(200, "application/json", out);
}

void handleTcpModulesGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    res.send(200, "application/json", tcpModulesJson());
}

void handleTcpModulesPost(HttpRequest& req, HttpResponse& res) {
    const String action = formField(req.body, "action");
    const String module = formField(req.body, "module");
    const TcpModuleId id = module.length() ? tcpModuleFromKey(module) : TCP_MOD_NONE;
    bool ok = false;
    String message;
    if (action == "activate") {
        ok = (id != TCP_MOD_NONE) && tcpModulesActivate(id);
        message = ok ? String("Module active: ") + tcpModuleLabel(id)
                     : String("Module not available in this build");
    } else if (action == "deactivate") {
        tcpModulesDeactivate();
        ok = true;
        message = "All protocol modules deactivated";
    } else {
        message = "Unknown action";
    }
    sendResult(res, ok, message);
}
#else
void handleTcpModulesGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    res.send(501, "application/json", "{\"success\":false,\"message\":\"not available\"}");
}
void handleTcpModulesPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    res.send(501, "application/json", "{\"success\":false,\"message\":\"not available\"}");
}
#endif
