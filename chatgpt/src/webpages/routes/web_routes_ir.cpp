#include "../../feature_flags.h"
#include "web_routes_ir.h"
#if ENABLE_IR_CLIMATE==1
// web_routes_ir.cpp — /ir page + /api/ir/* routes.

#include "route_registry_api.h"
#include "../handlers_unified/ir_handler.h"
#include "../renderers/ir_page_renderer.h"
#include "../renderers/ir_config_page_renderer.h"

void registerIrRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    (void)server;
    registerApiRoute("GET",  "/api/ir/status",        handleIrStatusGet);
    registerApiRoute("GET",  "/api/ir/config",        handleIrConfigGet);
    registerApiRoute("POST", "/api/ir/config",        handleIrConfigPost);
    registerApiRoute("POST", "/api/ir/ac/send",       handleIrAcSendPost);
    registerApiRoute("POST", "/api/ir/override",      handleIrOverridePost);
    registerApiRoute("POST", "/api/ir/learn/start",   handleIrLearnStartPost);
    registerApiRoute("POST", "/api/ir/learn/stop",    handleIrLearnStopPost);
    registerApiRoute("POST", "/api/ir/learn/save",    handleIrLearnSavePost);
    registerApiRoute("POST", "/api/ir/learn/delete",  handleIrLearnDeletePost);
    registerApiRoute("POST", "/api/ir/learn/send",    handleIrLearnSendPost);
    registerApiRoute("GET",  "/api/ir/schedule/next", handleIrScheduleNextGet);
    registerApiRoute("GET",  "/api/ir/holidays",       handleIrHolidaysGet);
    registerApiRoute("GET",  "/api/ir/remotes",        handleIrRemotesGet);
    registerApiRoute("POST", "/api/ir/remotes",        handleIrRemotesPost);
    registerApiRoute("GET",  "/api/ir/smartir",        handleIrSmartIrGet);
    registerApiRoute("POST", "/api/ir/smartir/import", handleIrSmartIrImportPost);
    registerApiRoute("POST", "/api/ir/smartir/delete", handleIrSmartIrDeletePost);
    registerApiRoute("POST", "/api/ir/smartir/send",   handleIrSmartIrSendPost);
    registerApiRoute("GET",  "/api/ir/smartir/catalog", handleIrSmartIrCatalogGet);

    registerPageGet("/ir", [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        if (sendNotModifiedIfCached(request)) return;
        if (!context.allowHtmlClient(request)) return;
        AsyncResponseStream* response = request->beginResponseStream("text/html; charset=utf-8");
        if (!response) {
            context.decrementActiveHtmlSessions();
            request->send(500, "text/plain", "Internal Server Error");
            return;
        }
        response->addHeader("ETag", FIRMWARE_BUILD);
        response->addHeader("Cache-Control", "private, max-age=15, must-revalidate");
        const size_t bytes = streamIrPageToPrint(*response);
        request->send(response);
#ifndef QUIET_HTTP_LOGS
        context.logServed(request, "/ir", bytes, true);
#else
        (void)bytes;
#endif
    });
    registerPageGet("/ir-config", [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        if (sendNotModifiedIfCached(request)) return;
        if (!context.allowHtmlClient(request)) return;
        AsyncResponseStream* response = request->beginResponseStream("text/html; charset=utf-8");
        if (!response) {
            context.decrementActiveHtmlSessions();
            request->send(500, "text/plain", "Internal Server Error");
            return;
        }
        response->addHeader("ETag", FIRMWARE_BUILD);
        response->addHeader("Cache-Control", "private, max-age=15, must-revalidate");
        const size_t bytes = streamIrConfigPageToPrint(*response);
        request->send(response);
#ifndef QUIET_HTTP_LOGS
        context.logServed(request, "/ir-config", bytes, true);
#else
        (void)bytes;
#endif
    });
}
#endif
