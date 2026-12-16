#include "../../feature_flags.h"
#if ENABLE_NET_SNIFFER==1
// net_sniffer_handler.cpp — read-only GET /api/net-sniffer/status snapshot.
// Never mutates configuration or runtime state.

#include "net_sniffer_handler.h"
#include "../../net_sniffer.h"
#include <stdio.h>

void handleNetSnifferStatusGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    NetSnifferStatus st;
    netSnifferSnapshot(&st);
    char buf[640];
    int n = snprintf(
        buf, sizeof(buf),
        "{\"ready\":%s,\"worker_running\":%s,\"promiscuous\":%s,"
        "\"parse_version\":%lu,\"queue_capacity\":%lu,"
        "\"capture\":{\"frames_seen\":%lu,\"frames_ipv4_tcp\":%lu,"
        "\"frames_unsupported\":%lu,\"frames_queued\":%lu,"
        "\"bytes_queued\":%lu,\"queue_drops\":%lu,\"queue_depth\":%lu},"
        "\"worker\":{\"frames_processed\":%lu,\"bytes_processed\":%lu},"
        "\"flows\":{\"active\":%lu,\"capacity\":%lu,\"created\":%lu,\"expired\":%lu}}",
        st.ready ? "true" : "false",
        st.workerRunning ? "true" : "false",
        st.promiscuous ? "true" : "false",
        (unsigned long)st.parseVersion,
        (unsigned long)st.queueCapacity,
        (unsigned long)st.capture.framesSeen,
        (unsigned long)st.capture.framesIpv4Tcp,
        (unsigned long)st.capture.framesUnsupported,
        (unsigned long)st.capture.framesQueued,
        (unsigned long)st.capture.bytesQueued,
        (unsigned long)st.capture.queueDrops,
        (unsigned long)st.capture.queueDepth,
        (unsigned long)st.worker.framesProcessed,
        (unsigned long)st.worker.bytesProcessed,
        (unsigned long)st.flows.active,
        (unsigned long)st.flows.capacity,
        (unsigned long)st.flows.created,
        (unsigned long)st.flows.expired);
    if (n < 0 || (size_t)n >= sizeof(buf)) {
        res.code = 500;
        res.contentType = F("application/json");
        res.body = F("{\"error\":\"status snapshot too large\"}");
        return;
    }
    res.sendJson(String(buf));
}
#endif // ENABLE_NET_SNIFFER==1
