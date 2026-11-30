// API for the RS232 device-module registry: /api/rs232-modules
// GET  -> {active, any, modules:[{id,label,profile,active,hidden}]}
// POST -> action=activate|deactivate|hide, module=tdk|structures|ipg|rambox,
//         hidden=0|1, optional next=<path> for a plain form (redirect after).
#include "rs232_modules_handler.h"

#include "../../feature_flags.h"
#include "../../rs232_modules.h"

#if ENABLE_RS232 == 1

#include <Arduino.h>
#include <ESPAsyncWebServer.h>

bool ensureBasicAuth(AsyncWebServerRequest* request);

static bool wantsHtml(AsyncWebServerRequest* request) {
    return request->hasParam("next", true) || request->hasParam("_html", true);
}

void handleRs232ModulesGet(AsyncWebServerRequest* request) {
    if (!ensureBasicAuth(request)) return;
    AsyncResponseStream* response = request->beginResponseStream("application/json");
    if (!response) {
        request->send(500, "application/json", "{\"error\":\"no memory\"}");
        return;
    }
    response->addHeader("Cache-Control", "no-store");
    response->print(rs232ModulesJson());
    request->send(response);
}

void handleRs232ModulesPost(AsyncWebServerRequest* request) {
    if (!ensureBasicAuth(request)) return;

    const String action = request->hasParam("action", true) ? request->getParam("action", true)->value() : String();
    const Rs232ModuleId id = request->hasParam("module", true)
        ? rs232ModuleFromKey(request->getParam("module", true)->value())
        : RS232_MOD_NONE;
    const bool next = wantsHtml(request);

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
        const bool hidden = request->hasParam("hidden", true) &&
                            request->getParam("hidden", true)->value() == "1";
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

    if (next) {
        const String target = request->hasParam("next", true) ? request->getParam("next", true)->value() : String("/rs232");
        request->redirect(target);
        return;
    }

    AsyncResponseStream* response = request->beginResponseStream("application/json");
    if (!response) {
        request->send(500, "application/json", "{\"error\":\"no memory\"}");
        return;
    }
    response->addHeader("Cache-Control", "no-store");
    response->print(F("{\"success\":"));
    response->print(ok ? F("true") : F("false"));
    response->print(F(",\"message\":\""));
    response->print(message);
    response->print(F("\",\"active\":\""));
    response->print(rs232ModuleKey(rs232ModulesActive()));
    response->print(F("\"}"));
    request->send(response);
}

#endif // ENABLE_RS232 == 1
