// camera_rtsp.cpp — RTSP 1.0 / RTP-JPEG (payload type 26) server.
// Loop-driven (no task): TCP interleaved and UDP unicast transports, Basic
// auth when web auth is enabled. Large buffers live in PSRAM; the small
// control block stays internal so the networking stacks can use it safely.
#include "camera_rtsp.h"
#include "feature_flags.h"

#if ENABLE_CAMERA==1 && ENABLE_CAMERA_RTSP==1

#include <Arduino.h>
#include <WiFi.h>
#if ENABLE_ETHERNET==1 && !(defined(TARGET_BOARD_P4) && TARGET_BOARD_P4==1)
#include <Ethernet.h>
#define CAM_RTSP_ETH_W5500 1
#else
#define CAM_RTSP_ETH_W5500 0
#endif
#if ENABLE_HTTP_BASIC_AUTH==1
#include <base64.h>
#include "ConfigManager.h"
extern ConfigManager configManager;
#endif
#include "camera_manager.h"
#include "camera_stream_policy.h"
#include "runtime_environment.h"
#include "direct_log.h"
#include "psram_helpers.h"

#define CAM_RTSP_MAX_CLIENTS 2
#define CAM_RTSP_REQ_CAP     1024
#define CAM_RTSP_IDLE_MS     120000UL

struct CamRtspClient {
    bool used = false;
    bool isEth = false;
    WiFiClient wifi;
#if CAM_RTSP_ETH_W5500
    EthernetClient eth;
#endif
    IPAddress peerIp;
    uint32_t lastActivityMs = 0;
    char* reqBuf = nullptr;          // PSRAM
    size_t reqLen = 0;
    char session[16] = {0};
    bool playing = false;
    bool viewerHeld = false;
    bool closeAfterReply = false;
    bool tcpInterleaved = true;
    uint8_t ilRtp = 0;
    uint8_t ilRtcp = 1;
    uint16_t clientRtpPort = 0;
    uint16_t clientRtcpPort = 0;
    uint16_t serverRtpPort = 0;
    uint16_t serverRtcpPort = 0;
    bool udpBegun = false;
    WiFiUDP wifiUdp;
#if CAM_RTSP_ETH_W5500
    EthernetUDP ethUdp;
#endif
    CamStreamPin pin{};
    bool pinned = false;
    const uint8_t* framePtr = nullptr;
    size_t frameLen = 0;
    size_t frameOffset = 0;
    uint32_t lastGen = 0;
    uint16_t seq = 1;
    uint32_t ts = 0;
    uint32_t ssrc = 0;
    uint32_t lastFrameMs = 0;
    uint16_t width = 0;
    uint16_t height = 0;
    uint8_t* pktBuf = nullptr;       // PSRAM CAM_RTSP_RTP_MTU
};

static CamRtspClient s_clients[CAM_RTSP_MAX_CLIENTS];
static WiFiServer* s_wifiServer = nullptr;
#if CAM_RTSP_ETH_W5500
static EthernetServer* s_ethServer = nullptr;
#endif
static bool s_loggedStart = false;

static void* rtspAlloc(size_t n) {
    void* p = nullptr;
    if (psramFound()) p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
    if (!p) p = heap_caps_malloc(n, MALLOC_CAP_8BIT);
    return p;
}

static bool wifiTransportAvailable() {
#if ENABLE_WIFI!=1
    return false;
#else
    wifi_mode_t mode = WiFi.getMode();
    if ((mode == WIFI_STA || mode == WIFI_AP_STA) &&
        WiFi.status() == WL_CONNECTED &&
        WiFi.localIP() != IPAddress(0, 0, 0, 0)) return true;
    if ((mode == WIFI_AP || mode == WIFI_AP_STA) &&
        WiFi.softAPIP() != IPAddress(0, 0, 0, 0)) return true;
    return false;
#endif
}

static bool ethTransportAvailable() {
#if CAM_RTSP_ETH_W5500
    return ethernetHasIp();
#else
    return false;
#endif
}

static bool connConnected(CamRtspClient* c) {
    if (c->isEth) {
#if CAM_RTSP_ETH_W5500
        return c->eth && c->eth.connected();
#else
        return false;
#endif
    }
    return c->wifi && c->wifi.connected();
}

static int connAvailable(CamRtspClient* c) {
    if (c->isEth) {
#if CAM_RTSP_ETH_W5500
        return c->eth.available();
#else
        return 0;
#endif
    }
    return c->wifi.available();
}

static int connRead(CamRtspClient* c, uint8_t* buf, size_t len) {
    if (c->isEth) {
#if CAM_RTSP_ETH_W5500
        return c->eth.read(buf, len);
#else
        return -1;
#endif
    }
    return c->wifi.read(buf, len);
}

static size_t connWrite(CamRtspClient* c, const uint8_t* buf, size_t len) {
    if (c->isEth) {
#if CAM_RTSP_ETH_W5500
        return c->eth.write(buf, len);
#else
        return 0;
#endif
    }
    return c->wifi.write(buf, len);
}

static void connStop(CamRtspClient* c) {
    if (c->isEth) {
#if CAM_RTSP_ETH_W5500
        c->eth.stop();
#endif
    } else {
        c->wifi.stop();
    }
}

static void stopUdp(CamRtspClient* c) {
    if (!c->udpBegun) return;
    if (c->isEth) {
#if CAM_RTSP_ETH_W5500
        c->ethUdp.stop();
#endif
    } else {
        c->wifiUdp.stop();
    }
    c->udpBegun = false;
}

static void releaseClient(CamRtspClient* c, bool closeSocket) {
    if (c->pinned) {
        cameraStreamFrameUnpin(c->pin.slot);
        c->pinned = false;
        c->framePtr = nullptr;
    }
    if (c->viewerHeld) {
        c->viewerHeld = false;
        cameraStreamViewerRelease();
    }
    stopUdp(c);
    if (closeSocket) connStop(c);
    c->playing = false;
    c->used = false;
    c->reqLen = 0;
    c->closeAfterReply = false;
}

static bool sendAll(CamRtspClient* c, const uint8_t* buf, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        size_t n = connWrite(c, buf + sent, len - sent);
        if (n == 0) return false;
        sent += n;
    }
    return true;
}

static void sendRtspReply(CamRtspClient* c, const char* status, const char* cseq,
                          const char* extraHeaders, const char* body,
                          const char* contentType = nullptr) {
    char head[768];
    int n = snprintf(head, sizeof(head), "RTSP/1.0 %s\r\nCSeq: %s\r\n",
                     status, cseq && cseq[0] ? cseq : "0");
    if (n < 0 || (size_t)n >= sizeof(head)) return;
    if (extraHeaders && extraHeaders[0]) {
        int m = snprintf(head + n, sizeof(head) - (size_t)n, "%s", extraHeaders);
        if (m < 0 || (size_t)m >= sizeof(head) - (size_t)n) return;
        n += m;
    }
    if (contentType && body) {
        int m = snprintf(head + n, sizeof(head) - (size_t)n,
                         "Content-Type: %s\r\nContent-Length: %u\r\n",
                         contentType, (unsigned)strlen(body));
        if (m < 0 || (size_t)m >= sizeof(head) - (size_t)n) return;
        n += m;
    }
    int m = snprintf(head + n, sizeof(head) - (size_t)n, "\r\n");
    if (m < 0 || (size_t)m >= sizeof(head) - (size_t)n) return;
    n += m;
    if (!sendAll(c, (const uint8_t*)head, (size_t)n)) return;
    if (body && body[0] && !sendAll(c, (const uint8_t*)body, strlen(body))) return;
}

static bool rtspAuthorized(const char* req) {
#if ENABLE_HTTP_BASIC_AUTH==1
    if (!configManager.getWebAuthEnabled()) return true;
    char auth[192];
    if (!camRtspFindHeader(req, "Authorization", auth, sizeof(auth))) return false;
    String expected = String(F("Basic ")) + base64::encode(
        configManager.getWebUsername() + ":" + configManager.getWebPassword());
    return strcmp(auth, expected.c_str()) == 0;
#else
    (void)req;
    return true;
#endif
}

static bool beginUdp(CamRtspClient* c, int idx) {
    // Even/odd pair per client, above the usual ephemeral range.
    uint16_t port = (uint16_t)(6970 + idx * 2);
    bool ok = false;
    if (c->isEth) {
#if CAM_RTSP_ETH_W5500
        ok = c->ethUdp.begin(port) != 0;
#endif
    } else {
        ok = c->wifiUdp.begin(port) != 0;
    }
    if (!ok) return false;
    c->udpBegun = true;
    c->serverRtpPort = port;
    c->serverRtcpPort = (uint16_t)(port + 1);
    return true;
}

static bool sendRtpPacket(CamRtspClient* c, const uint8_t* pkt, size_t len) {
    if (c->tcpInterleaved) {
        uint8_t hdr[4] = { '$', c->ilRtp, (uint8_t)(len >> 8), (uint8_t)(len & 0xFF) };
        if (!sendAll(c, hdr, sizeof(hdr))) return false;
        return sendAll(c, pkt, len);
    }
    if (!c->udpBegun || c->clientRtpPort == 0) return false;
    if (c->isEth) {
#if CAM_RTSP_ETH_W5500
        c->ethUdp.beginPacket(c->peerIp, c->clientRtpPort);
        c->ethUdp.write(pkt, len);
        return c->ethUdp.endPacket() != 0;
#else
        return false;
#endif
    }
    c->wifiUdp.beginPacket(c->peerIp, c->clientRtpPort);
    c->wifiUdp.write(pkt, len);
    return c->wifiUdp.endPacket() != 0;
}

static bool sendFrameChunk(CamRtspClient* c, uint32_t now) {
    if (!c->pinned) {
        CamStreamPin p{};
        const uint8_t* f = cameraStreamFramePin(&p, c->lastGen);
        if (!f) f = cameraStreamFramePin(&p, 0);
        if (!f || p.len == 0) {
            if (f) cameraStreamFrameUnpin(p.slot);
            return true;
        }
        c->pinned = true;
        c->pin = p;
        c->framePtr = f;
        c->frameLen = p.len;
        c->frameOffset = 0;
        c->lastGen = p.gen;
        cameraGetOutputDimensions(c->width, c->height);
        const uint8_t fps = cameraEffectiveFps() ? cameraEffectiveFps() : 1;
        uint32_t dt = c->lastFrameMs ? (now - c->lastFrameMs) : (1000UL / fps);
        if (dt < 1) dt = 1;
        c->ts += dt * 90UL;   // 90 kHz RTP clock
        c->lastFrameMs = now;
    }
    if (!c->pinned || c->frameOffset >= c->frameLen) return true;

    for (int k = 0; k < 8 && c->frameOffset < c->frameLen; k++) {
        const size_t remain = c->frameLen - c->frameOffset;
        const size_t frag = remain > CAM_RTSP_MAX_PAYLOAD ? CAM_RTSP_MAX_PAYLOAD : remain;
        const bool last = (c->frameOffset + frag) >= c->frameLen;
        const size_t n = camRtspBuildRtpJpegPacket(
            c->pktBuf, CAM_RTSP_RTP_MTU, c->framePtr, c->frameLen,
            c->frameOffset, CAM_RTSP_MAX_PAYLOAD, c->width, c->height,
            c->seq, c->ts, c->ssrc, last);
        if (n == 0) return false;
        if (!sendRtpPacket(c, c->pktBuf, n)) return false;
        c->seq++;
        c->frameOffset += frag;
        if (last) {
            cameraStreamFrameUnpin(c->pin.slot);
            c->pinned = false;
            c->framePtr = nullptr;
            c->frameLen = 0;
            c->frameOffset = 0;
            cameraStreamFrameSent();
            cameraStreamViewerNoteByte();
            break;
        }
    }
    return true;
}

static bool requestComplete(const char* buf, size_t len, size_t* totalOut) {
    const char* end = strstr(buf, "\r\n\r\n");
    if (!end) return false;
    size_t total = (size_t)(end - buf) + 4;
    char cl[16];
    if (camRtspFindHeader(buf, "Content-Length", cl, sizeof(cl))) {
        long n = atol(cl);
        if (n > 0) total += (size_t)n;
    }
    if (total > CAM_RTSP_REQ_CAP) return false;
    *totalOut = total;
    return len >= total;
}

static void handleRequest(CamRtspClient* c, char* req, int idx) {
    char firstLine[192];
    const char* lineEnd = strstr(req, "\r\n");
    if (!lineEnd) return;
    size_t fl = (size_t)(lineEnd - req);
    if (fl >= sizeof(firstLine)) fl = sizeof(firstLine) - 1;
    memcpy(firstLine, req, fl);
    firstLine[fl] = '\0';

    char method[16], uri[128];
    if (!camRtspParseRequestLine(firstLine, method, sizeof(method), uri, sizeof(uri))) {
        sendRtspReply(c, "400 Bad Request", "0", nullptr, nullptr);
        return;
    }
    char cseq[16] = "0";
    camRtspFindHeader(req, "CSeq", cseq, sizeof(cseq));
    char sessionHdr[32] = {0};
    camRtspFindHeader(req, "Session", sessionHdr, sizeof(sessionHdr));
    if (strcmp(method, "OPTIONS") == 0) {
        sendRtspReply(c, "200 OK", cseq,
            "Public: OPTIONS, DESCRIBE, SETUP, PLAY, PAUSE, TEARDOWN, GET_PARAMETER, SET_PARAMETER\r\n",
            nullptr);
        return;
    }
    if (!rtspAuthorized(req)) {
        sendRtspReply(c, "401 Unauthorized", cseq,
            "WWW-Authenticate: Basic realm=\"ESP32 Web\"\r\n", nullptr);
        return;
    }
    if (!cameraIsReady()) {
        sendRtspReply(c, "503 Service Unavailable", cseq, nullptr, nullptr);
        return;
    }
    if (strcmp(method, "DESCRIBE") == 0) {
        uint16_t w = 0, h = 0;
        cameraGetOutputDimensions(w, h);
        char sdp[384];
        size_t slen = camRtspBuildSdp(sdp, sizeof(sdp), w, h, cameraEffectiveFps());
        if (slen == 0) {
            sendRtspReply(c, "500 Internal Server Error", cseq, nullptr, nullptr);
            return;
        }
        char base[192];
        size_t ulen = strlen(uri);
        bool slash = ulen > 0 && uri[ulen - 1] == '/';
        snprintf(base, sizeof(base), "Content-Base: %s%s\r\n", uri, slash ? "" : "/");
        sendRtspReply(c, "200 OK", cseq, base, sdp, "application/sdp");
        return;
    }
    if (strcmp(method, "SETUP") == 0) {
        char transport[160];
        if (!camRtspFindHeader(req, "Transport", transport, sizeof(transport))) {
            sendRtspReply(c, "400 Bad Request", cseq, nullptr, nullptr);
            return;
        }
        bool tcp = true;
        uint8_t ilRtp = 0, ilRtcp = 1;
        uint16_t crtp = 0, crtcp = 0;
        if (!camRtspParseTransport(transport, &tcp, &ilRtp, &ilRtcp, &crtp, &crtcp)) {
            sendRtspReply(c, "461 Unsupported Transport", cseq, nullptr, nullptr);
            return;
        }
        stopUdp(c);
        c->tcpInterleaved = tcp;
        c->ilRtp = ilRtp;
        c->ilRtcp = ilRtcp;
        c->clientRtpPort = crtp;
        c->clientRtcpPort = crtcp;
        if (!tcp && !beginUdp(c, idx)) {
            sendRtspReply(c, "500 Internal Server Error", cseq, nullptr, nullptr);
            return;
        }
        char extra[256];
        if (tcp) {
            snprintf(extra, sizeof(extra),
                     "Transport: RTP/AVP/TCP;unicast;interleaved=%u-%u;ssrc=%08lX\r\n"
                     "Session: %s;timeout=60\r\n",
                     (unsigned)c->ilRtp, (unsigned)c->ilRtcp,
                     (unsigned long)c->ssrc, c->session);
        } else {
            snprintf(extra, sizeof(extra),
                     "Transport: RTP/AVP;unicast;client_port=%u-%u;server_port=%u-%u;ssrc=%08lX\r\n"
                     "Session: %s;timeout=60\r\n",
                     (unsigned)c->clientRtpPort, (unsigned)c->clientRtcpPort,
                     (unsigned)c->serverRtpPort, (unsigned)c->serverRtcpPort,
                     (unsigned long)c->ssrc, c->session);
        }
        sendRtspReply(c, "200 OK", cseq, extra, nullptr);
        return;
    }
    if (strcmp(method, "PLAY") == 0) {
        if (!c->viewerHeld) {
            if (!cameraStreamViewerAcquire()) {
                sendRtspReply(c, "503 Service Unavailable", cseq, nullptr, nullptr);
                return;
            }
            c->viewerHeld = true;
        }
        if (!cameraStreamIsActive()) cameraStreamStart();
        c->playing = true;
        c->lastFrameMs = 0;
        char extra[256];
        snprintf(extra, sizeof(extra),
                 "Session: %s;timeout=60\r\nRange: npt=0.000-\r\n"
                 "RTP-Info: url=%s;seq=%u;rtptime=%lu\r\n",
                 c->session, uri, (unsigned)c->seq, (unsigned long)c->ts);
        sendRtspReply(c, "200 OK", cseq, extra, nullptr);
        return;
    }
    if (strcmp(method, "PAUSE") == 0) {
        c->playing = false;
        if (c->pinned) {
            cameraStreamFrameUnpin(c->pin.slot);
            c->pinned = false;
            c->framePtr = nullptr;
        }
        if (c->viewerHeld) {
            c->viewerHeld = false;
            cameraStreamViewerRelease();
        }
        char extra[64];
        snprintf(extra, sizeof(extra), "Session: %s;timeout=60\r\n", c->session);
        sendRtspReply(c, "200 OK", cseq, extra, nullptr);
        return;
    }
    if (strcmp(method, "TEARDOWN") == 0) {
        char extra[64];
        snprintf(extra, sizeof(extra), "Session: %s\r\n", c->session);
        sendRtspReply(c, "200 OK", cseq, extra, nullptr);
        c->closeAfterReply = true;
        return;
    }
    if (strcmp(method, "GET_PARAMETER") == 0 || strcmp(method, "SET_PARAMETER") == 0) {
        char extra[64];
        snprintf(extra, sizeof(extra), "Session: %s;timeout=60\r\n", c->session);
        sendRtspReply(c, "200 OK", cseq, extra, nullptr);
        return;
    }
    sendRtspReply(c, "405 Method Not Allowed", cseq,
        "Public: OPTIONS, DESCRIBE, SETUP, PLAY, PAUSE, TEARDOWN, GET_PARAMETER, SET_PARAMETER\r\n",
        nullptr);
}

static CamRtspClient* findFreeSlot() {
    for (int i = 0; i < CAM_RTSP_MAX_CLIENTS; i++) {
        if (!s_clients[i].used) return &s_clients[i];
    }
    return nullptr;
}

static void prepareSlot(CamRtspClient* c, int idx) {
    if (!c->reqBuf) c->reqBuf = (char*)rtspAlloc(CAM_RTSP_REQ_CAP);
    if (!c->pktBuf) c->pktBuf = (uint8_t*)rtspAlloc(CAM_RTSP_RTP_MTU);
    c->used = c->reqBuf && c->pktBuf;
    if (!c->used) {
        if (c->reqBuf) { heap_caps_free(c->reqBuf); c->reqBuf = nullptr; }
        if (c->pktBuf) { heap_caps_free(c->pktBuf); c->pktBuf = nullptr; }
        return;
    }
    c->reqLen = 0;
    c->playing = false;
    c->viewerHeld = false;
    c->closeAfterReply = false;
    c->pinned = false;
    c->framePtr = nullptr;
    c->frameLen = 0;
    c->frameOffset = 0;
    c->lastGen = 0;
    c->lastFrameMs = 0;
    c->lastActivityMs = millis();
    c->seq = (uint16_t)(1 + (millis() & 0x7FFF));
    c->ts = millis() * 90UL;
    c->ssrc = (uint32_t)millis() * 2654435761UL ^ (uint32_t)(0x4E333200UL + idx);
    snprintf(c->session, sizeof(c->session), "%08lX",
             (unsigned long)((millis() << 8) ^ c->ssrc));
}

static void acceptOne() {
    if (s_wifiServer) {
        WiFiClient client = s_wifiServer->available();
        if (client) {
            CamRtspClient* c = findFreeSlot();
            if (!c) { client.stop(); return; }
            int idx = (int)(c - s_clients);
            prepareSlot(c, idx);
            if (!c->used) { client.stop(); return; }
            c->isEth = false;
            c->wifi = client;
            c->peerIp = client.remoteIP();
            directLogPrintln("[CAM] RTSP client connected");
            return;
        }
    }
#if CAM_RTSP_ETH_W5500
    if (s_ethServer) {
        EthernetClient client = s_ethServer->available();
        if (client) {
            CamRtspClient* c = findFreeSlot();
            if (!c) { client.stop(); return; }
            int idx = (int)(c - s_clients);
            prepareSlot(c, idx);
            if (!c->used) { client.stop(); return; }
            c->isEth = true;
            c->eth = client;
            c->peerIp = client.remoteIP();
            directLogPrintln("[CAM] RTSP client connected (ETH)");
        }
    }
#endif
}

static void ensureServers() {
    if (!s_wifiServer && wifiTransportAvailable()) {
        s_wifiServer = new WiFiServer(CAM_RTSP_DEFAULT_PORT);
        if (s_wifiServer) {
            s_wifiServer->begin();
            s_wifiServer->setNoDelay(true);
            if (!s_loggedStart) {
                directLogPrintln("[CAM] RTSP server listening on port 554");
                s_loggedStart = true;
            }
        }
    }
#if CAM_RTSP_ETH_W5500
    if (!s_ethServer && ethTransportAvailable()) {
        s_ethServer = new EthernetServer(CAM_RTSP_DEFAULT_PORT);
        if (s_ethServer) s_ethServer->begin();
    }
#endif
}

void cameraRtspLoop() {
    ensureServers();
    acceptOne();

    const uint32_t now = millis();
    for (int i = 0; i < CAM_RTSP_MAX_CLIENTS; i++) {
        CamRtspClient* c = &s_clients[i];
        if (!c->used) continue;
        if (!connConnected(c)) { releaseClient(c, true); continue; }
        if (now - c->lastActivityMs > CAM_RTSP_IDLE_MS) {
            releaseClient(c, true);
            continue;
        }
        // Read at most a bounded amount per tick so streaming stays responsive.
        int budget = 512;
        while (budget-- > 0 && c->reqLen + 1 < CAM_RTSP_REQ_CAP && connAvailable(c) > 0) {
            int r = connRead(c, (uint8_t*)c->reqBuf + c->reqLen, 1);
            if (r <= 0) break;
            c->reqLen++;
            c->reqBuf[c->reqLen] = '\0';
            size_t total = 0;
            if (requestComplete(c->reqBuf, c->reqLen, &total)) {
                handleRequest(c, c->reqBuf, i);
                c->lastActivityMs = millis();
                if (c->closeAfterReply) { releaseClient(c, true); break; }
                if (total < c->reqLen) memmove(c->reqBuf, c->reqBuf + total, c->reqLen - total);
                c->reqLen = total < c->reqLen ? (c->reqLen - total) : 0;
                c->reqBuf[c->reqLen] = '\0';
                break;
            }
        }
        if (!c->used) continue;
        if (c->playing) {
            if (!cameraIsReady()) { releaseClient(c, true); continue; }
            if (!sendFrameChunk(c, now)) releaseClient(c, true);
        }
    }
}

void cameraRtspStopAll() {
    for (int i = 0; i < CAM_RTSP_MAX_CLIENTS; i++) {
        if (s_clients[i].used) releaseClient(&s_clients[i], true);
    }
}

bool cameraRtspIsRunning() {
    return s_wifiServer != nullptr
#if CAM_RTSP_ETH_W5500
        || s_ethServer != nullptr
#endif
        ;
}

#endif // ENABLE_CAMERA==1 && ENABLE_CAMERA_RTSP==1
