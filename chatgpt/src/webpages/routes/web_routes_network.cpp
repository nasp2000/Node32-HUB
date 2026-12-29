#include "web_routes_network.h"
#include "route_registry_api.h"

#include <WiFi.h>

#include "../../direct_log.h"
#include "../../feature_flags.h"
#include "../../network_mdns.h"
#include "../../network_status_payload.h"
#include "../handlers/heavy_api_request_guard.h"
#include "../handlers_unified/network_handler.h"
#include "../http_abstraction.h"

#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4!=1
#include <esp_wifi.h>
#endif
#include "../renderers/ethernet_page_renderer.h"
#include "../renderers/google_script_page_renderer.h"
#include "../renderers/usb_server_page_renderer.h"
#include "../renderers/wifi_ap_minimal.h"
#include "../../runtime_environment.h"
#include "../renderers/wifi_page_renderer.h"


static void registerNetworkApiRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    registerApiRoute("GET",  "/api/wifi-runtime-status",    handleWifiRuntimeStatusGet);
    registerApiRoute("POST", "/api/wifi-enable",            handleWifiEnablePost);
    registerApiRoute("POST", "/api/wifi-force-ap",          handleWifiForceApPost);
    registerApiRoute("POST", "/api/wifi-disable-ap",        handleWifiDisableApPost);
    registerApiRoute("GET",  "/api/wifi-intelligent-status", handleWifiIntelligentStatusGet);
    registerApiRoute("GET",  "/api/telnet-status",          handleTelnetStatusGet);
    registerApiRoute("POST", "/api/telnet-toggle",          handleTelnetTogglePost);
    registerApiRoute("GET",  "/api/eth-status",             handleEthStatusGet);
    registerApiRoute("POST", "/api/eth-config",             handleEthConfigPost);
    registerApiRoute("GET",  "/api/config/saved_networks",  handleSavedNetworksGet);
    registerApiRoute("GET",  "/api/config/access-point",    handleAccessPointConfigGet);
    registerApiRoute("POST", "/api/wifi-reconnect",         handleWifiReconnectPost);
    registerApiRoute("POST", "/api/wifi-switch-network",    handleWifiSwitchNetworkPost);
    registerApiRoute("POST", "/api/wifi-disable",           handleWifiDisablePost);
    registerApiRoute("POST", "/api/config/saved_networks",  handleSavedNetworksPost);
    registerApiRoute("DELETE", "/api/config/saved_networks", handleSavedNetworksDelete);
    registerApiRoute("POST", "/api/config/access-point",    handleAccessPointConfigPost);
#if ENABLE_USBIP_SERVER==1
    registerApiRoute("GET",  "/api/usb-server-status",   handleUsbServerStatusGet);
    registerApiRoute("GET",  "/api/usb-server-config",   handleUsbServerConfigGet);
    registerApiRoute("GET",  "/api/usb-server-devices",  handleUsbServerDevicesGet);
    registerApiRoute("POST", "/api/usb-server-config",   handleUsbServerConfigPost);
    registerApiRoute("POST", "/api/usb-server-disconnect", handleUsbServerDisconnectPost);
    registerApiRoute("POST", "/api/usb-pen-eject", handleUsbPenEjectPost);
    registerApiRoute("POST", "/api/usb-server-restart-host", handleUsbServerRestartHostPost);
    registerApiRoute("POST", "/api/usb-server-reset-slot", handleUsbServerResetSlotPost);
#endif

    // --- GET: WiFi Scan (HeavyApiRequestGuard) ---
    registerPageGet("/api/wifi-scan", [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        HeavyApiRequestGuard heavyGuard(request, "/api/wifi-scan");
        if (!heavyGuard.allowed()) return;
        HttpRequest hreq;
        HttpResponse hresp;
        handleWifiScanGet(hreq, hresp);
        request->send(hresp.code, hresp.contentType, hresp.body);
    });

    // --- GET: WiFi Status (separate shared function, not unified) ---
    registerPageGet("/api/wifi-status", [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        StaticJsonDocument<1024> doc;
        fillNetworkWifiStatusJson(doc);
        String response;
        serializeJsonPretty(doc, response);
        request->send(200, "application/json", response);
    });

}

void registerNetworkRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    registerNetworkApiRoutes(server, context);

    registerPageGet("/wifi", [&context](AsyncWebServerRequest* request) {
        // AP-only + no Ethernet: serve minimal self-contained page (no external assets)
        if (WiFi.getMode() == WIFI_AP && !ethernetHasIp()) {
            AsyncWebServerResponse* r = request->beginResponse(200, "text/html; charset=utf-8", FPSTR(PAGE_WIFI_AP_MINIMAL));
            r->addHeader("Cache-Control", "no-cache");
            request->send(r);
            return;
        }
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
        const size_t bytes = streamWifiPageToPrint(*response);
        request->send(response);
#ifndef QUIET_HTTP_LOGS
        context.logServed(request, "/wifi", bytes, false);
#endif
    });

#if ENABLE_ETHERNET==1
    registerPageGet("/ethernet", [&context](AsyncWebServerRequest* request) {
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
        const size_t bytes = streamEthernetPageToPrint(*response);
        request->send(response);
#ifndef QUIET_HTTP_LOGS
        context.logServed(request, "/ethernet", bytes, false);
#endif
    });
#else
    (void)context;
#endif

#if ENABLE_PAGE_GOOGLE_SCRIPT==1
    registerPageGet("/google-script", [&context](AsyncWebServerRequest* request) {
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
        const size_t bytes = streamGoogleScriptPageToPrint(*response);
        request->send(response);
#ifndef QUIET_HTTP_LOGS
        context.logServed(request, "/google-script", bytes, false);
#endif
    });
#endif

#if ENABLE_USBIP_SERVER==1
    registerPageGet("/usb-server", [&context](AsyncWebServerRequest* request) {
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
        const size_t bytes = streamUsbServerPageToPrint(*response);
        request->send(response);
#ifndef QUIET_HTTP_LOGS
        context.logServed(request, "/usb-server", bytes, false);
#endif
    });
#endif
}