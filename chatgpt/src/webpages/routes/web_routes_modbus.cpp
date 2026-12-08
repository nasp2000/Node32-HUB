#include "web_routes_modbus.h"
#include "route_registry_api.h"

#include "../../feature_flags.h"
#include "../../ConfigManager.h"
#include "../http_abstraction.h"
#include "../handlers_unified/modbus_handler.h"
#include "../renderers/modbus_renderer.h"
#include "../renderers/page_render_common.h"
#include "../assets/page_modbus_asset.h"

extern ConfigManager configManager;

#if ENABLE_MODBUS==1

// ---- Request-scoped JSON body ----
// ESPAsyncWebServer invokes the body callback once per TCP chunk and then the
// request handler. The body is accumulated in request->_tempObject, which is
// per request: a shared static String kept the previous request's tail and, when
// completion was decided from index/total, a split body (any config with more
// than ~4 registers) could never finish or arrive truncated.
namespace {

String* mbBodySlot(AsyncWebServerRequest* request) {
    return reinterpret_cast<String*>(request->_tempObject);
}

void mbBodyAppend(AsyncWebServerRequest* request, const uint8_t* data, size_t len) {
    if (!request || !len) return;
    if (request->_tempObject == nullptr) request->_tempObject = new String();
    String* body = mbBodySlot(request);
    if (!body) return;
    if (body->length() + len > 32768) return;   // trust boundary: the section is < 10 KB
    body->concat(reinterpret_cast<const char*>(data), len);
}

String mbBodyTake(AsyncWebServerRequest* request) {
    String out;
    String* body = mbBodySlot(request);
    if (body) {
        out = *body;
        delete body;
        request->_tempObject = nullptr;
    }
    return out;
}

} // namespace

#endif // ENABLE_MODBUS==1

void registerModbusApiRoutes(AsyncWebServer& server, const WebRouteContext& context) {
#if ENABLE_MODBUS==1

    registerApiRoute("GET",  "/api/modbus/config",      handleModbusConfigGet);
    registerApiRoute("GET",  "/api/modbus/live",        handleModbusLiveGet);
    registerApiRoute("GET",  "/api/modbus/scan-status", handleModbusScanStatusGet);
    registerApiRoute("POST", "/api/modbus/scan-stop",   handleModbusScanStopPost);
    registerApiRoute("POST", "/api/modbus/poll-interval", handleModbusPollIntervalPost);
    registerApiRoute("GET",  "/api/modbus/stats",       handleModbusStatsGet);
    registerApiRoute("POST", "/api/modbus/reset-stats", handleModbusResetStatsPost);

    // POST routes with a JSON body (request handler runs after the last chunk)
    server.on("/api/modbus/config", HTTP_POST,
        [&context](AsyncWebServerRequest* request) {
            if (!context.ensureBasicAuth(request)) return;
            HttpRequest hreq;
            hreq.body = mbBodyTake(request);
            hreq.contentType = F("application/json");
            HttpResponse hresp;
            handleModbusConfigPost(hreq, hresp);
            request->send(hresp.code, hresp.contentType, hresp.body);
        },
        nullptr,
        [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t, size_t) {
            mbBodyAppend(request, data, len);
        });

    server.on("/api/modbus/poll-now", HTTP_POST,
        [&context](AsyncWebServerRequest* request) {
            if (!context.ensureBasicAuth(request)) return;
            HttpRequest hreq;
            const String body = mbBodyTake(request);
            if (body.length()) { hreq.body = body; hreq.contentType = F("application/json"); }
            HttpResponse hresp;
            handleModbusPollNowPost(hreq, hresp);
            request->send(hresp.code, hresp.contentType, hresp.body);
        },
        nullptr,
        [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t, size_t) {
            mbBodyAppend(request, data, len);
        });

    server.on("/api/modbus/rtu-write", HTTP_POST,
        [&context](AsyncWebServerRequest* request) {
            if (!context.ensureBasicAuth(request)) return;
            HttpRequest hreq;
            hreq.body = mbBodyTake(request);
            hreq.contentType = F("application/json");
            HttpResponse hresp;
            handleModbusRtuWritePost(hreq, hresp);
            request->send(hresp.code, hresp.contentType, hresp.body);
        },
        nullptr,
        [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t, size_t) {
            mbBodyAppend(request, data, len);
        });

    server.on("/api/modbus/scan-rtu", HTTP_POST,
        [&context](AsyncWebServerRequest* request) {
            if (!context.ensureBasicAuth(request)) return;
            HttpRequest hreq;
            const String body = mbBodyTake(request);
            if (body.length()) { hreq.body = body; hreq.contentType = F("application/json"); }
            HttpResponse hresp;
            handleModbusScanRtuPost(hreq, hresp);
            request->send(hresp.code, hresp.contentType, hresp.body);
        },
        nullptr,
        [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t, size_t) {
            mbBodyAppend(request, data, len);
        });

    server.on("/api/modbus/scan-tcp", HTTP_POST,
        [&context](AsyncWebServerRequest* request) {
            if (!context.ensureBasicAuth(request)) return;
            HttpRequest hreq;
            const String body = mbBodyTake(request);
            if (body.length()) { hreq.body = body; hreq.contentType = F("application/json"); }
            HttpResponse hresp;
            handleModbusScanTcpPost(hreq, hresp);
            request->send(hresp.code, hresp.contentType, hresp.body);
        },
        nullptr,
        [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t, size_t) {
            mbBodyAppend(request, data, len);
        });

    server.on("/api/modbus/write", HTTP_POST,
        [&context](AsyncWebServerRequest* request) {
            if (!context.ensureBasicAuth(request)) return;
            HttpRequest hreq;
            hreq.body = mbBodyTake(request);
            hreq.contentType = F("application/json");
            HttpResponse hresp;
            handleModbusWritePost(hreq, hresp);
            request->send(hresp.code, hresp.contentType, hresp.body);
        },
        nullptr,
        [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t, size_t) {
            mbBodyAppend(request, data, len);
        });

#else
    (void)server;
    (void)context;
#endif // ENABLE_MODBUS==1
}

void registerModbusRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    // Register REST API routes (graceful stubs when ENABLE_MODBUS==0)
    registerModbusApiRoutes(server, context);

#if ENABLE_MODBUS_RTU==1
    // RTU config page: /modbus-rtu — chunked PROGMEM streaming (~55KB, no heap buffer)
    registerPageGet("/modbus-rtu", [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        if (sendNotModifiedIfCached(request)) return;
        if (!context.allowHtmlClient(request)) return;

        static bool     _init = false;
        static String   _pre, _suf;
        static size_t   _aLen = 0;
        if (!_init) {
            buildPageFrame(_pre, _suf, "Modbus RTU", true,
                "<script>if(document.readyState==='loading')"
                "{document.addEventListener('DOMContentLoaded',initModbusRtuPage);}"
                "else{initModbusRtuPage();}</script>");
            _aLen = strlen_P(PAGE_MODBUS_RTU);
            _init = true;
        }
        const size_t pLen = _pre.length(), aLen = _aLen, sLen = _suf.length();
        const char*  pPtr = _pre.c_str(),  *sPtr = _suf.c_str();

        // Long page: a busy browser may ACK slowly (>1 s) and the
        // request timeout would cut the chunked stream (CAM-28).
        allowSlowClientAck(request);
        AsyncWebServerResponse* response = request->beginChunkedResponse(
            "text/html; charset=utf-8",
            [pLen, aLen, sLen, pPtr, sPtr](uint8_t* buf, size_t maxLen, size_t index) -> size_t {
                return serveThreeSegments(buf, maxLen, index,
                    pPtr, pLen, PAGE_MODBUS_RTU, aLen, sPtr, sLen);
            });
        if (!response) { context.decrementActiveHtmlSessions(); request->send(500, "text/plain", "Internal Server Error"); return; }
        response->addHeader("ETag", FIRMWARE_BUILD);
        response->addHeader("Cache-Control", "private, max-age=15, must-revalidate");
#ifndef QUIET_HTTP_LOGS
        context.logServed(request, "/modbus-rtu", pLen + aLen + sLen, false);
#endif
        request->send(response);
    });
#endif

#if ENABLE_MODBUS_TCP==1
    // TCP config page: /modbus-tcp — chunked PROGMEM streaming (~18KB, no heap buffer)
    // PAGE_MODBUS_TCP already embeds auto.js and the init call, so includeAutoJs=false.
    registerPageGet("/modbus-tcp", [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        if (sendNotModifiedIfCached(request)) return;
        if (!context.allowHtmlClient(request)) return;

        static bool     _init = false;
        static String   _pre, _suf;
        static size_t   _aLen = 0;
        if (!_init) {
            buildPageFrame(_pre, _suf, "Modbus TCP", false, nullptr);
            _aLen = strlen_P(PAGE_MODBUS_TCP);
            _init = true;
        }
        const size_t pLen = _pre.length(), aLen = _aLen, sLen = _suf.length();
        const char*  pPtr = _pre.c_str(),  *sPtr = _suf.c_str();

        // Long page: a busy browser may ACK slowly (>1 s) and the
        // request timeout would cut the chunked stream (CAM-28).
        allowSlowClientAck(request);
        AsyncWebServerResponse* response = request->beginChunkedResponse(
            "text/html; charset=utf-8",
            [pLen, aLen, sLen, pPtr, sPtr](uint8_t* buf, size_t maxLen, size_t index) -> size_t {
                return serveThreeSegments(buf, maxLen, index,
                    pPtr, pLen, PAGE_MODBUS_TCP, aLen, sPtr, sLen);
            });
        if (!response) { context.decrementActiveHtmlSessions(); request->send(500, "text/plain", "Internal Server Error"); return; }
        response->addHeader("ETag", FIRMWARE_BUILD);
        response->addHeader("Cache-Control", "private, max-age=15, must-revalidate");
#ifndef QUIET_HTTP_LOGS
        context.logServed(request, "/modbus-tcp", pLen + aLen + sLen, false);
#endif
        request->send(response);
    });
#endif

#if ENABLE_MODBUS==1
    // Live data page: /modbus-live — chunked PROGMEM streaming (~25KB, no heap buffer)
    registerPageGet("/modbus-live", [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        // Hide page when Modbus is not active in config (e.g. enabled but no RTU/TCP configured).
        {
            JsonVariant _mbSec = configManager.getSection("modbus");
            bool _mbActive = _mbSec["enabled"].as<bool>() &&
                             (_mbSec["rtu_enabled"].as<bool>() || _mbSec["tcp_enabled"].as<bool>());
            if (!_mbActive) { request->redirect("/"); return; }
        }
        if (sendNotModifiedIfCached(request)) return;
        if (!context.allowHtmlClient(request)) return;

        static bool     _init = false;
        static String   _pre, _suf;
        static size_t   _aLen = 0;
        if (!_init) {
            buildPageFrame(_pre, _suf, "\xf0\x9f\x93\x88 Modbus Live", true,
                "<script>if(document.readyState==='loading')"
                "{document.addEventListener('DOMContentLoaded',initModbusLivePage);}"
                "else{initModbusLivePage();}</script>");
            _aLen = strlen_P(PAGE_MODBUS_LIVE);
            _init = true;
        }
        const size_t pLen = _pre.length(), aLen = _aLen, sLen = _suf.length();
        const char*  pPtr = _pre.c_str(),  *sPtr = _suf.c_str();

        // Long page: a busy browser may ACK slowly (>1 s) and the
        // request timeout would cut the chunked stream (CAM-28).
        allowSlowClientAck(request);
        AsyncWebServerResponse* response = request->beginChunkedResponse(
            "text/html; charset=utf-8",
            [pLen, aLen, sLen, pPtr, sPtr](uint8_t* buf, size_t maxLen, size_t index) -> size_t {
                return serveThreeSegments(buf, maxLen, index,
                    pPtr, pLen, PAGE_MODBUS_LIVE, aLen, sPtr, sLen);
            });
        if (!response) { context.decrementActiveHtmlSessions(); request->send(500, "text/plain", "Internal Server Error"); return; }
        response->addHeader("ETag", FIRMWARE_BUILD);
        response->addHeader("Cache-Control", "private, max-age=15, must-revalidate");
#ifndef QUIET_HTTP_LOGS
        context.logServed(request, "/modbus-live", pLen + aLen + sLen, false);
#endif
        request->send(response);
    });
#else
    (void)server;
    (void)context;
#endif // ENABLE_MODBUS==1
}
