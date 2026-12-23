#include "../../feature_flags.h"
#include "web_routes_sniffer.h"
#if ENABLE_NET_SNIFFER==1
// web_routes_sniffer.cpp — passive network sniffer API + read-only page routes.

#include "route_registry_api.h"
#include "../handlers_unified/net_sniffer_handler.h"
#include "../renderers/net_sniffer_page_renderer.h"

void registerNetSnifferRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    (void)server;
    registerApiRoute("GET", "/api/net-sniffer/status", handleNetSnifferStatusGet);
    registerApiRoute("GET", "/api/net-sniffer/values", handleNetSnifferValuesGet);
    registerApiRoute("POST", "/api/net-sniffer/enable", handleNetSnifferEnablePost);
    registerApiRoute("GET", "/api/net-sniffer/config", handleNetSnifferConfigGet);
    registerApiRoute("POST", "/api/net-sniffer/config", handleNetSnifferConfigPost);
    registerApiRoute("GET", "/api/net-sniffer/hits", handleNetSnifferHitsGet);
    registerApiRoute("GET", "/api/net-sniffer/flows", handleNetSnifferFlowsGet);
    registerApiRoute("GET", "/api/net-sniffer/learn", handleNetSnifferLearnGet);
    registerApiRoute("POST", "/api/net-sniffer/reset", handleNetSnifferResetPost);

    registerPageGet("/net-sniffer", [&context](AsyncWebServerRequest* request) {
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
        const size_t bytes = streamNetSnifferPageToPrint(*response);
        request->send(response);
#ifndef QUIET_HTTP_LOGS
        context.logServed(request, "/net-sniffer", bytes, false);
#endif
    });
}
#endif // ENABLE_NET_SNIFFER==1
