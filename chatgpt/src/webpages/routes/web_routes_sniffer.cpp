#include "../../feature_flags.h"
#include "web_routes_sniffer.h"
#if ENABLE_NET_SNIFFER==1
// web_routes_sniffer.cpp — passive network sniffer API routes.

#include "route_registry_api.h"
#include "../handlers_unified/net_sniffer_handler.h"

void registerNetSnifferRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    (void)server;
    (void)context;
    registerApiRoute("GET", "/api/net-sniffer/status", handleNetSnifferStatusGet);
}
#endif // ENABLE_NET_SNIFFER==1
