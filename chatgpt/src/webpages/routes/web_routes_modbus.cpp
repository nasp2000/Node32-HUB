#include "web_routes_modbus.h"
#include "../../languages/lang_active.h"   // L()/activeLang para as tabs
#include "route_registry_api.h"

#include "../../feature_flags.h"
#include "../../ConfigManager.h"
#include "../http_abstraction.h"
#include "../handlers_unified/modbus_handler.h"
#include "../../modbus_poll.h"        // s7PollWriteValue / omronPollWriteValue
#include "../../s7_client.h"
#include "../../omron_client.h"
#include "../renderers/modbus_renderer.h"
#include "../renderers/page_render_common.h"
#include "../assets/page_modbus_asset.h"
#if ENABLE_S7_CLIENT == 1
#include "../assets/page_s7_asset.h"
#include "../assets/page_omron_asset.h"
#endif

extern ConfigManager configManager;

#if ENABLE_MODBUS==1

// ---- Body accumulators for POST handlers ----
namespace {
struct MbBodyAccum {
    static void config(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
        static String body;
        if (index == 0) body.clear();
        body.reserve(body.length() + len);
        for (size_t i = 0; i < len; i++) body += (char)data[i];
        if (index + len != total) return;
        HttpRequest hreq;
        hreq.body = body;
        hreq.contentType = F("application/json");
        HttpResponse hresp;
        handleModbusConfigPost(hreq, hresp);
        request->send(hresp.code, hresp.contentType, hresp.body);
    }
    static void pollInterval(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
        static String body;
        if (index == 0) body.clear();
        body.reserve(body.length() + len);
        for (size_t i = 0; i < len; i++) body += (char)data[i];
        if (index + len != total) return;
        HttpRequest hreq;
        hreq.body = body;
        hreq.contentType = F("application/json");
        HttpResponse hresp;
        handleModbusPollIntervalPost(hreq, hresp);
        request->send(hresp.code, hresp.contentType, hresp.body);
    }
    static void pollNow(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
        static String body;
        if (index == 0) body.clear();
        body.reserve(body.length() + len);
        for (size_t i = 0; i < len; i++) body += (char)data[i];
        if (index + len != total) return;
        HttpRequest hreq;
        if (body.length()) { hreq.body = body; hreq.contentType = F("application/json"); }
        HttpResponse hresp;
        handleModbusPollNowPost(hreq, hresp);
        request->send(hresp.code, hresp.contentType, hresp.body);
    }
    static void rtuWrite(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
        static String body;
        if (index == 0) body.clear();
        body.reserve(body.length() + len);
        for (size_t i = 0; i < len; i++) body += (char)data[i];
        if (index + len != total) return;
        HttpRequest hreq;
        hreq.body = body;
        hreq.contentType = F("application/json");
        HttpResponse hresp;
        handleModbusRtuWritePost(hreq, hresp);
        request->send(hresp.code, hresp.contentType, hresp.body);
    }
    static void scanRtu(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
        static String body;
        if (index == 0) body.clear();
        body.reserve(body.length() + len);
        for (size_t i = 0; i < len; i++) body += (char)data[i];
        if (index + len != total) return;
        HttpRequest hreq;
        if (body.length()) { hreq.body = body; hreq.contentType = F("application/json"); }
        HttpResponse hresp;
        handleModbusScanRtuPost(hreq, hresp);
        request->send(hresp.code, hresp.contentType, hresp.body);
    }
    static void scanTcp(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
        static String body;
        if (index == 0) body.clear();
        body.reserve(body.length() + len);
        for (size_t i = 0; i < len; i++) body += (char)data[i];
        if (index + len != total) return;
        HttpRequest hreq;
        if (body.length()) { hreq.body = body; hreq.contentType = F("application/json"); }
        HttpResponse hresp;
        handleModbusScanTcpPost(hreq, hresp);
        request->send(hresp.code, hresp.contentType, hresp.body);
    }
    static void write(AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
        static String body;
        if (index == 0) body.clear();
        body.reserve(body.length() + len);
        for (size_t i = 0; i < len; i++) body += (char)data[i];
        if (index + len != total) return;
        HttpRequest hreq;
        hreq.body = body;
        hreq.contentType = F("application/json");
        HttpResponse hresp;
        handleModbusWritePost(hreq, hresp);
        request->send(hresp.code, hresp.contentType, hresp.body);
    }
};
} // namespace

#endif // ENABLE_MODBUS==1

void registerModbusApiRoutes(AsyncWebServer& server, const WebRouteContext& context) {
#if ENABLE_MODBUS==1

    registerApiRoute("GET",  "/api/modbus/config",      handleModbusConfigGet);
    registerApiRoute("GET",  "/api/modbus/live",        handleModbusLiveGet);
    registerApiRoute("GET",  "/api/modbus/scan-status", handleModbusScanStatusGet);
    registerApiRoute("POST", "/api/modbus/scan-stop",   handleModbusScanStopPost);
    registerApiRoute("GET",  "/api/modbus/stats",       handleModbusStatsGet);
    registerApiRoute("POST", "/api/modbus/reset-stats", handleModbusResetStatsPost);

    // Body-accum POST routes
    registerRoutePresence("POST", "/api/modbus/config");
    server.on("/api/modbus/config", HTTP_POST,
        [](AsyncWebServerRequest* request) { (void)request; },
        nullptr,
        [&context](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
            if (!context.ensureBasicAuth(request)) return;
            MbBodyAccum::config(request, data, len, index, total);
        });

    registerRoutePresence("POST", "/api/modbus/poll-now");
    server.on("/api/modbus/poll-now", HTTP_POST,
        [](AsyncWebServerRequest* request) { (void)request; },
        nullptr,
        [&context](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
            if (!context.ensureBasicAuth(request)) return;
            MbBodyAccum::pollNow(request, data, len, index, total);
        });

    server.on("/api/modbus/poll-interval", HTTP_POST,
        [](AsyncWebServerRequest* request) { (void)request; },
        nullptr,
        [&context](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
            if (!context.ensureBasicAuth(request)) return;
            MbBodyAccum::pollInterval(request, data, len, index, total);
        });

    registerRoutePresence("POST", "/api/modbus/rtu-write");
    server.on("/api/modbus/rtu-write", HTTP_POST,
        [](AsyncWebServerRequest* request) { (void)request; },
        nullptr,
        [&context](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
            if (!context.ensureBasicAuth(request)) return;
            MbBodyAccum::rtuWrite(request, data, len, index, total);
        });

    registerRoutePresence("POST", "/api/modbus/scan-rtu");
    server.on("/api/modbus/scan-rtu", HTTP_POST,
        [](AsyncWebServerRequest* request) { (void)request; },
        nullptr,
        [&context](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
            if (!context.ensureBasicAuth(request)) return;
            MbBodyAccum::scanRtu(request, data, len, index, total);
        });

    registerRoutePresence("POST", "/api/modbus/scan-tcp");
    server.on("/api/modbus/scan-tcp", HTTP_POST,
        [](AsyncWebServerRequest* request) { (void)request; },
        nullptr,
        [&context](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
            if (!context.ensureBasicAuth(request)) return;
            MbBodyAccum::scanTcp(request, data, len, index, total);
        });

    registerRoutePresence("POST", "/api/modbus/write");
    server.on("/api/modbus/write", HTTP_POST,
        [](AsyncWebServerRequest* request) { (void)request; },
        nullptr,
        [&context](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
            if (!context.ensureBasicAuth(request)) return;
            MbBodyAccum::write(request, data, len, index, total);
        });

    // Escrita S7 (Write Var) por query: /api/s7/write?dev=0&word=3&value=1234
    server.on("/api/s7/write", HTTP_POST, [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
#if ENABLE_S7_CLIENT==1
        if (!request->hasParam("dev") || !request->hasParam("word") || !request->hasParam("value")) {
            request->send(400, "application/json", "{\"success\":false,\"error\":\"dev, word and value required\"}");
            return;
        }
        const uint8_t  dev = (uint8_t)request->getParam("dev")->value().toInt();
        const uint16_t word = (uint16_t)request->getParam("word")->value().toInt();
        const uint16_t val = (uint16_t)request->getParam("value")->value().toInt();
        uint8_t itemError = 0xFF;
        const bool ok = s7PollWriteValue(dev, word, val, &itemError);
        char js[96];
        snprintf(js, sizeof(js), "{\"success\":%s,\"code\":%u}", ok ? "true" : "false", (unsigned)itemError);
        request->send(200, "application/json", js);
#else
        request->send(501, "application/json", "{\"success\":false,\"error\":\"S7 not compiled\"}");
#endif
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
            { static String _ex;
              _ex = String("<script>if(document.readyState==='loading')"
                           "{document.addEventListener('DOMContentLoaded',initModbusRtuPage);}"
                           "else{initModbusRtuPage();}</script>") + FPSTR(MODBUS_RTU_TABS_JS);
              _ex.replace("__LBL_CFG__", String(L(activeLang->tabLabelConfig)));
              _ex.replace("__LBL_DEV__", String(L(activeLang->tabLabelDevices)));
              _ex.replace("__LBL_SCAN__", String(L(activeLang->tabLabelScan)));
              buildPageFrame(_pre, _suf, "Modbus RTU", true, _ex.c_str()); }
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

#if ENABLE_S7_CLIENT == 1
    // S7comm page: edits the protocol=1 devices of the shared Modbus config, so
    // the Modbus page/config is untouched and the data files stay separate.
    // Barra de separadores da /s7: 1) PLCs  2) Live values
    static const char S7_TABS_JS[] PROGMEM = R"S7TABS(<style>
.s7-tab-bar{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:10px;margin:18px 0 0 0}
.s7-tab-btn{border:2px solid #3b82f6;border-radius:999px;background:#0f172a;color:#bfdbfe;padding:10px 16px;font-size:13px;cursor:pointer;min-height:44px;width:100%;display:flex;align-items:center;justify-content:center;line-height:1.25;text-align:center}
.s7-tab-btn.active{background:#1d4ed8;color:#fff;box-shadow:0 0 0 1px rgba(96,165,250,.35) inset}
.s7-tab-panel{display:none}
.s7-tab-panel.active{display:block}
@media(max-width:480px){.s7-tab-bar{grid-template-columns:repeat(2,minmax(0,1fr))}.s7-tab-btn{font-size:12px;padding:10px 12px}}
</style><script>(function(){var wrap=document.querySelector('.wrap');if(!wrap)return;
var boxes=Array.prototype.slice.call(wrap.querySelectorAll('.section-box'));if(boxes.length<2)return;
var bar=document.createElement('div');bar.className='s7-tab-bar';
function show(i){boxes.forEach(function(b,j){b.className='section-box s7-tab-panel'+(j===i?' active':'');});
  Array.prototype.forEach.call(bar.children,function(x,j){x.className='s7-tab-btn'+(j===i?' active':'');});}
boxes.forEach(function(box,i){var h=box.querySelector('h2');var t=h?h.textContent.trim():('Tab '+(i+1));
  var b=document.createElement('button');b.type='button';b.className='s7-tab-btn';b.textContent=t;
  b.onclick=function(){show(i);};bar.appendChild(b);});
wrap.insertBefore(bar,boxes[0]);show(0);})();</script>)S7TABS";

    registerPageGet("/s7", [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        if (!context.allowHtmlClient(request)) return;
        static String _pre7, _suf7;
        if (_pre7.isEmpty()) buildPageFrame(_pre7, _suf7, "S7 / Siemens", true, S7_TABS_JS);
        AsyncResponseStream* response = request->beginResponseStream("text/html; charset=utf-8");
        if (!response) { context.decrementActiveHtmlSessions(); request->send(500, "text/plain", "Internal Server Error"); return; }
        response->addHeader("Cache-Control", "no-store");
        response->print(_pre7);
        response->print(FPSTR(PAGE_S7_HTML));
        response->print(_suf7);
        request->send(response);
        context.decrementActiveHtmlSessions();
        context.logServed(request, "/s7", 0, false);
    });

    // Teste de ligação S7 com os campos do formulário (não precisa de estar gravado):
    // /api/s7/test?host=..&port=102&rack=0&slot=1
    server.on("/api/s7/test", HTTP_POST, [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
#if ENABLE_S7_CLIENT==1
        if (!request->hasParam("host") || request->getParam("host")->value().length() == 0) {
            request->send(400, "application/json", "{\"success\":false,\"error\":\"host required\"}");
            return;
        }
        const String host = request->getParam("host")->value();
        const uint16_t port = request->hasParam("port") ? (uint16_t)request->getParam("port")->value().toInt() : 102;
        const uint8_t rack = request->hasParam("rack") ? (uint8_t)request->getParam("rack")->value().toInt() : 0;
        const uint8_t slot = request->hasParam("slot") ? (uint8_t)request->getParam("slot")->value().toInt() : 1;
        S7Client c;
        char js[128];
        if (s7Connect(c, host.c_str(), port ? port : 102, rack, slot, 3000)) {
            snprintf(js, sizeof(js), "{\"success\":true,\"pdu\":%u}", (unsigned)c.pduLength);
            s7Close(c);
        } else {
            snprintf(js, sizeof(js), "{\"success\":false,\"error\":\"no S7 answer (IP, port, rack or slot)\"}");
        }
        request->send(200, "application/json", js);
#else
        request->send(404, "application/json", "{\"success\":false,\"error\":\"S7 not compiled\"}");
#endif
    });
#endif // ENABLE_S7_CLIENT

#if ENABLE_OMRON_CLIENT==1
    server.on("/api/omron/write", HTTP_POST, [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        if (!request->hasParam("dev") || !request->hasParam("word") || !request->hasParam("value")) {
            request->send(400, "application/json", "{\"success\":false,\"error\":\"dev, word and value required\"}");
            return;
        }
        const uint8_t  dev  = (uint8_t)request->getParam("dev")->value().toInt();
        const uint16_t word = (uint16_t)request->getParam("word")->value().toInt();
        const uint16_t val  = (uint16_t)request->getParam("value")->value().toInt();
        uint16_t code = 0xFFFF;
        const bool ok = omronPollWriteValue(dev, word, val, &code);
        char js[96];
        snprintf(js, sizeof(js), "{\"success\":%s,\"code\":%u}", ok ? "true" : "false", (unsigned)code);
        request->send(200, "application/json", js);
    });

    // Teste de ligação FINS com os campos do formulário (não precisa de estar gravado):
    // /api/omron/test?host=..&port=9600&node=0&udp=0|1 -> handshake + leitura de DM0
    server.on("/api/omron/test", HTTP_POST, [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
#if ENABLE_OMRON_CLIENT==1
        if (!request->hasParam("host") || request->getParam("host")->value().length() == 0) {
            request->send(400, "application/json", "{\"success\":false,\"error\":\"host required\"}");
            return;
        }
        const String host = request->getParam("host")->value();
        const uint16_t port = request->hasParam("port") ? (uint16_t)request->getParam("port")->value().toInt() : 9600;
        const uint8_t node = request->hasParam("node") ? (uint8_t)request->getParam("node")->value().toInt() : 0;
        const bool udp = request->hasParam("udp") && request->getParam("udp")->value() == "1";
        OmronClient c;
        char js[160];
        if (omronConnect(c, host.c_str(), port ? port : 9600, node, 3000, udp)) {
            uint16_t w = 0, code = 0;
            const bool rd = omronReadWords(c, OMRON_AREA_DM, 0, 1, &w, &code);
            snprintf(js, sizeof(js), "{\"success\":true,\"node\":%u,\"read\":%s,\"code\":%u}",
                     (unsigned)c.plcNode, rd ? "true" : "false", (unsigned)code);
            omronClose(c);
        } else {
            snprintf(js, sizeof(js), "{\"success\":false,\"error\":\"no FINS answer (IP, port or node)\"}");
        }
        request->send(200, "application/json", js);
#else
        request->send(404, "application/json", "{\"success\":false,\"error\":\"Omron not compiled\"}");
#endif
    });

    // Omron FINS/TCP page: /omron (fragmento + buildPageFrame, stream como o /s7)
    registerPageGet("/omron", [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        if (!context.allowHtmlClient(request)) return;
        static String _preO, _sufO;
        if (_preO.isEmpty()) buildPageFrame(_preO, _sufO, "Omron PLCs", true);
        AsyncResponseStream* response = request->beginResponseStream("text/html; charset=utf-8");
        if (!response) { context.decrementActiveHtmlSessions(); request->send(500, "text/plain", "Internal Server Error"); return; }
        response->addHeader("Cache-Control", "no-store");
        response->print(_preO);
        response->print(FPSTR(PAGE_OMRON_HTML));
        response->print(_sufO);
        request->send(response);
        context.decrementActiveHtmlSessions();
        context.logServed(request, "/omron", 0, false);
    });

#endif // ENABLE_OMRON_CLIENT

#if ENABLE_MODBUS_TCP==1

    registerPageGet("/modbus-tcp", [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        if (sendNotModifiedIfCached(request)) return;
        if (!context.allowHtmlClient(request)) return;

        static bool     _init = false;
        static String   _pre, _suf;
        static size_t   _aLen = 0;
        if (!_init) {
#if ENABLE_MODBUS_RTU==0
            { static String _ex; _ex = String(MODBUS_NO_RTU_CSS) + FPSTR(MODBUS_TCP_TABS_JS);
              _ex.replace("__LBL_CFG__", String(L(activeLang->tabLabelConfig)));
              _ex.replace("__LBL_DEV__", String(L(activeLang->tabLabelDevices)));
              _ex.replace("__LBL_SCAN__", String(L(activeLang->tabLabelScan)));
              buildPageFrame(_pre, _suf, "Modbus TCP", false, _ex.c_str()); }
#else
            { static String _ex2; _ex2 = FPSTR(MODBUS_TCP_TABS_JS);
              _ex2.replace("__LBL_CFG__", String(L(activeLang->tabLabelConfig)));
              _ex2.replace("__LBL_DEV__", String(L(activeLang->tabLabelDevices)));
              _ex2.replace("__LBL_SCAN__", String(L(activeLang->tabLabelScan)));
              buildPageFrame(_pre, _suf, "Modbus TCP", false, _ex2.c_str()); }
#endif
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
            static String _extra;
            _extra = "";
#if ENABLE_MODBUS_RTU==0
            _extra += MODBUS_NO_RTU_CSS;
#endif
            _extra += "<script>if(document.readyState==='loading')"
                      "{document.addEventListener('DOMContentLoaded',initModbusLivePage);}"
                      "else{initModbusLivePage();}</script>";
            buildPageFrame(_pre, _suf, "\xf0\x9f\x93\x88 Modbus Live", true, _extra.c_str());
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
