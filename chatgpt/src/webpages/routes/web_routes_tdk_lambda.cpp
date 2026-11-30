#include "web_routes_tdk_lambda.h"

#include "../../feature_flags.h"
#include "../../rs232_modules.h"
#include "../assets/page_tdk_lambda_asset.h"
#include "../handlers_unified/tdk_lambda_handler.h"
#include "../renderers/page_render_common.h"
#include "route_registry_api.h"

// Defined in smtp_core_impl.h (main TU); declared here so this .cpp does not
// depend on which route headers happen to pull ethernet_bootstrap_response.h.
extern const char* FIRMWARE_BUILD;

void registerTdkLambdaRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    (void)server;
    // Registered once: served by WiFi and by Ethernet (findApiRouteHandler).
    registerApiRoute("GET",  "/api/tdk-lambda-available",  handleTdkLambdaAvailableGet);
    registerApiRoute("GET",  "/api/tdk-lambda-status",     handleTdkLambdaStatusGet);
    registerApiRoute("GET",  "/api/tdk-lambda-commands",   handleTdkLambdaCommandsGet);
    registerApiRoute("GET",  "/api/tdk-lambda-log",        handleTdkLambdaLogGet);
    registerApiRoute("GET",  "/api/tdk-lambda-config",     handleTdkLambdaConfigGet);
    registerApiRoute("GET",  "/api/tdk-lambda-samples",    handleTdkLambdaSamplesGet);
    registerApiRoute("GET",  "/api/tdk-lambda-csv",        handleTdkLambdaCsvGet);
    registerApiRoute("POST", "/api/tdk-lambda-send",       handleTdkLambdaSendPost);
    registerApiRoute("POST", "/api/tdk-lambda-clear",      handleTdkLambdaClearPost);
    registerApiRoute("POST", "/api/tdk-lambda-config",     handleTdkLambdaConfigPost);
    registerApiRoute("POST", "/api/tdk-lambda-csv-flush",  handleTdkLambdaCsvFlushPost);
    registerApiRoute("POST", "/api/tdk-lambda-selftest",   handleTdkLambdaSelfTestPost);
    registerApiRoute("POST", "/api/tdk-lambda-rs232-defaults", handleTdkLambdaRs232DefaultsPost);
    registerApiRoute("GET",  "/api/tdk-program",           handleTdkProgramGet);
    registerApiRoute("POST", "/api/tdk-program",           handleTdkProgramPost);
    registerApiRoute("POST", "/api/tdk-program-start",     handleTdkProgramStartPost);
    registerApiRoute("POST", "/api/tdk-program-stop",      handleTdkProgramStopPost);

#if ENABLE_TDK_LAMBDA == 1
    registerPageGet("/tdk-lambda", [&context](AsyncWebServerRequest* request) {
        if (!context.ensureBasicAuth(request)) return;
        // A blocked module page changes state the moment Activate runs: never
        // serve it from the 15 s cache (or answer 304) — the redirect after
        // activation must reach the working page (T48-17).
        const bool moduleBlocked = ENABLE_RS232 == 1 && !rs232ModuleIsActive(RS232_MOD_TDK);
        if (!moduleBlocked && sendNotModifiedIfCached(request)) return;
        if (!context.allowHtmlClient(request)) return;

        static bool   _init = false;
        static String _pre, _suf;
        static size_t _aLen = 0;
        if (!_init) {
            buildPageFrame(_pre, _suf, "\xE2\x9A\xA1 TDK-Lambda / Genesys", true, nullptr);
            _aLen = strlen_P(PAGE_TDK_LAMBDA);
            _init = true;
        }
        const size_t pLen = _pre.length(), aLen = _aLen, sLen = _suf.length();
        const char*  pPtr = _pre.c_str(),  *sPtr = _suf.c_str();

        // Long page: a busy browser may ACK slowly (>1 s) and the
        // request timeout would cut the chunked stream.
        allowSlowClientAck(request);
        AsyncWebServerResponse* response = request->beginChunkedResponse(
            "text/html; charset=utf-8",
            [pLen, aLen, sLen, pPtr, sPtr](uint8_t* buf, size_t maxLen, size_t index) -> size_t {
                return serveThreeSegments(buf, maxLen, index,
                    pPtr, pLen, PAGE_TDK_LAMBDA, aLen, sPtr, sLen);
            });
        if (!response) { context.decrementActiveHtmlSessions(); request->send(500, "text/plain", "Internal Server Error"); return; }
        response->addHeader("ETag", FIRMWARE_BUILD);
        response->addHeader("Cache-Control", moduleBlocked ? "no-store"
                                                        : "private, max-age=15, must-revalidate");
        request->send(response);
    });
#endif
}
