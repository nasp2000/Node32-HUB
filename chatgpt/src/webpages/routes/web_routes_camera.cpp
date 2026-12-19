#include "web_routes_camera.h"
#include "route_registry_api.h"
#include "../assets/page_camera_asset.h"
#include "../assets/page_hub_asset.h"
#include "../http_abstraction.h"
#include "../handlers_unified/camera_handler.h"
#include "../handlers_unified/ws_camera.h"  // P9: /ws/cam push (no-op off the flag)
#include "../renderers/page_render_common.h"
#include "../renderers/cam_mobile_page_renderer.h"
#include "../../ua_classify.h"
#include "../../feature_flags.h"
#include "../../camera_manager.h"
#include "../../camera_stream_policy.h"  // CAM_MAX_MJPEG_CLIENTS + admission
#include "../../camera_stream_wire.h"    // contiguous header+JPEG+CRLF framing
#include "../../camera_rtsp_proto.h"     // SRT cue formatting (pure)
#include <time.h>
#include "../../camera_record.h"
#include "../../psram_helpers.h"
#include "../../direct_log.h"

// Local-processing heartbeat without pulling webpage_impl.h (which needs the
// full server context): refresh the viewer's multi-track slot so active
// local viewers (e.g. /camera polling /api/camera/status every 5 s) are
// never kicked by the stale-tracker. Declared in webpage_state.cpp.
extern void webLocalPageHeartbeat(AsyncWebServerRequest* request);
#if ENABLE_SDCARD==1
#include "../../sdcard.h"
#endif

#if ENABLE_CAMERA==1

// ── MJPEG streaming state machine ────────────────────────────────
// 0=wait/frame ready, 1=sending one contiguous header+JPEG+CRLF part
struct MjpegStreamState {
    int     phase    = 0;
    size_t  frameLen = 0;
    const uint8_t* frameBuf = nullptr;  // pinned pointer into a ring slot (zero copy)
    bool    pinned   = false;           // frameBuf held via cameraStreamFramePin()
    CamStreamPin pin;              // slot/gen this viewer pinned (CAM-76 ring)
    uint32_t lastGen = 0;          // newest generation this viewer already sent
    uint32_t lastSendMs = 0;       // last frame fully pushed (P5a duplicate pacing)
    bool    singleFillPart = false; // last part fitted in one fill: no ACK credit left
    CamMjpegWire wire;             // header/JPEG/CRLF part (no heap churn)

    ~MjpegStreamState() { if (pinned) cameraStreamFrameUnpin(pin.slot); }
};

static size_t fillMjpegBuffer(MjpegStreamState* s, uint8_t* buf, size_t maxLen) {
    const bool beganPart = (s->phase == 0);
    if (s->phase == 0) {
        // Bounded wait (not a spin): yields core 0 so other HTTP/TCP keeps
        // flowing, and — critically — every invocation below SENDS a frame.
        // A pure TRY_AGAIN spin deadlocks here: the chunked framework only
        // retries on TCP activity, so one empty poll with no unacked data
        // in flight freezes the stream forever. On timeout we re-pin and
        // resend the last frame to keep the ACK clock ticking; the fps dedup
        // in cameraStreamFrameSent() keeps the counter honest.
        //
        // Zero copy: pin the published frame instead of memcpy-ing a private
        // buffer. The PREVIOUS pin is kept until a new frame is actually
        // obtained: on S3 (P4 refcount) the viewer's mailbox is empty between
        // frames, so dropping the pin first would turn this pass into a bare
        // TRY_AGAIN — the CAM-36 deadlock. Keeping it lets the old frame be
        // re-sent, which is what keeps the ACK clock ticking.
        // P5a/P5a+: try to pin FIRST and only wait when there is nothing to
        // send. The old order (wait 30 ms, then pin) charged the wait to every
        // invocation: a 21 KB frame is pushed in ~2.8 KB chunked fills, so the
        // filler runs ~8 times per frame and the AsyncTCP task spent ~240 ms
        // per frame asleep — measured on the .9 as p50 257 / p95 364 ms on
        // /api/camera/status while a stream was open, against 16/39 ms idle.
        // With a held frame there is always something to send, so the wait buys
        // nothing; it only helps the FIRST frame of a session.
        CamStreamPin next{};
        const uint8_t* avail = cameraStreamFramePin(&next, s->lastGen);
        if (!avail) avail = cameraStreamFramePin(&next, 0);
        if (!avail && !s->pinned) {
            // Nothing held and nothing published yet: this is the one case where
            // waiting is right (the session just started). Bounded, so the task
            // still serves other connections.
            SemaphoreHandle_t sema = cameraStreamFrameSemaphore();
            if (sema) xSemaphoreTake(sema, pdMS_TO_TICKS(CAM_FILLER_WAIT_MS));
            avail = cameraStreamFramePin(&next, s->lastGen);
            if (!avail) avail = cameraStreamFramePin(&next, 0);
        }
        bool newFrame = false;
        if (avail && next.len > 0 && next.len <= (1024UL * 1024UL)) {
            if (s->pinned) cameraStreamFrameUnpin(s->pin.slot);  // release the old
            s->pin = next;
            s->frameBuf = avail;
            s->frameLen = next.len;
            s->pinned   = true;
            if (next.gen > s->lastGen) s->lastGen = next.gen;
            cameraStreamFrameSent();
            newFrame = true;
        }
        if (!s->frameBuf || s->frameLen == 0) return RESPONSE_TRY_AGAIN;
        if (!newFrame) {
            // P5a: re-send the held frame only when the producer is provably
            // stopped (>= 2 periods) or at most once per period as a keepalive.
            // CAM-110: when the last part fitted in ONE fill there are no bytes
            // in flight, so the chunked filler gets no ACK credit and would
            // never be called again after TRY_AGAIN. Wait for the next publish
            // (bounded by the pacing deadline) instead, then always put bytes
            // back on the wire.
            const uint32_t now = millis();
            // CAM-108: pace on the producer's REAL cadence (measured capture
            // interval), not the configured fps - otherwise a slow sensor turns
            // the duplicate path into a tight loop that owns the AsyncTCP task.
            const uint32_t period = camFillerPeriodMs(camPumpPeriodMs(cameraEffectiveFps()),
                                                      cameraPumpJitterMeanMs());
            if (!camFillerResend(now - cameraStreamLastPublishMs(),
                                 now - s->lastSendMs, period)) {
                if (!s->singleFillPart) return RESPONSE_TRY_AGAIN;  // chunks in flight
                const uint32_t waitMs = camFillerKeepaliveWaitMs(period, now - s->lastSendMs);
                SemaphoreHandle_t sema = cameraStreamFrameSemaphore();
                if (sema && waitMs) xSemaphoreTake(sema, pdMS_TO_TICKS(waitMs));
                CamStreamPin retry{};
                const uint8_t* again = cameraStreamFramePin(&retry, s->lastGen);
                if (!again) again = cameraStreamFramePin(&retry, 0);
                if (again && retry.len > 0 && retry.len <= (1024UL * 1024UL)) {
                    if (s->pinned) cameraStreamFrameUnpin(s->pin.slot);
                    s->pin = retry;
                    s->frameBuf = again;
                    s->frameLen = retry.len;
                    s->pinned = true;
                    if (retry.gen > s->lastGen) s->lastGen = retry.gen;
                    cameraStreamFrameSent();
                    newFrame = true;
                }
                // Still nothing published: a duplicate restores the ACK credit.
                if (!newFrame) cameraDiagResendInc();
            } else {
                cameraDiagResendInc();
            }
        }
        // One contiguous part: header + JPEG + CRLF. Previously header and
        // trailer were separate phases, forcing two extra tiny chunked writes
        // per frame through AsyncTCP (P2 Wi-Fi fps triage).
        camMjpegWireBegin(&s->wire, s->frameLen);
        s->phase = 1;
    }
    const size_t n = camMjpegWireFill(&s->wire, s->frameBuf, s->frameLen, buf, maxLen);
    if (n > 0) {
        cameraStreamViewerNoteByte();
        if (camMjpegWireDone(&s->wire, s->frameLen)) {
            s->phase = 0;
            s->lastSendMs = millis();   // P5a: one frame fully pushed
            s->singleFillPart = beganPart;  // one fill => no bytes left in flight
        }
        return n;
    }
    return RESPONSE_TRY_AGAIN;
}

// ACK timeout for long-lived MJPEG responses (CAM-67): AsyncClient aborts a
// connection whose sent data goes unacknowledged for
// CONFIG_ASYNC_TCP_MAX_ACK_TIME (5 s default). Any WiFi TX stall longer than
// that — interference bursts on 2.4 GHz are routine — silently kills an
// actively-transferring stream every few minutes (HW-proven: a Pi probe died
// at 168 s mid-transfer). 30 s survives real-world stalls; genuinely dead
// clients are still reaped by the 20 s zombie eviction, so slots cannot leak.

// MJPEG multipart pump shared by /cam/stream and /sustain?video=1.
static void streamMjpegResponse(AsyncWebServerRequest* req) {
    if (!cameraIsReady()) { req->send(503, "text/plain", "Camera not ready"); return; }
    if (!cameraStreamViewerAcquire()) { req->send(503, "text/plain", "Stream busy"); return; }

    // Latency/throughput: disable Nagle for this viewer so every chunked
    // fill leaves the socket immediately instead of waiting to coalesce.
    // This is the TCP-side equivalent of a larger output chunk and needs no
    // library change (AsyncClient::setNoDelay).
    // Survival: raise the ACK timeout (CAM-67, default 5 s aborts the
    // stream on any WiFi TX stall) alongside setNoDelay.
    if (req->client()) { req->client()->setNoDelay(true); req->client()->setAckTimeout(30000); }

    if (!cameraStreamIsActive()) {
        if (!req->client() || !req->client()->connected()) { cameraStreamViewerRelease(); return; }
        cameraStreamStart();
    }

    MjpegStreamState* state = new MjpegStreamState();
    AsyncWebServerResponse* resp = req->beginChunkedResponse(
        "multipart/x-mixed-replace; boundary=--frame",
        [state](uint8_t* buf, size_t maxLen, size_t /*index*/) -> size_t {
            return fillMjpegBuffer(state, buf, maxLen);
        });

    if (!resp) { cameraStreamViewerRelease(); delete state; req->send(500, "text/plain", "Internal Server Error"); return; }

    resp->addHeader("Cache-Control", "no-cache, no-store, must-revalidate");
    resp->addHeader("Pragma", "no-cache");
    resp->addHeader("Expires", "0");
    resp->addHeader("X-Accel-Buffering", "no");

    directLogPrintln("[CAM] Stream viewer connected");
    req->onDisconnect([state]() {
        delete state;
        cameraStreamViewerRelease();
        char msg[48];
        snprintf(msg, sizeof(msg), "[CAM] Stream viewer left (clients=%d)", cameraStreamClients());
        directLogPrintln(msg);
    });
    req->send(resp);
}

// /sustain?srt=1 — SubRip stream with a timestamp + camera telemetry line.
struct SrtStreamState {
    uint32_t index = 0;
    uint32_t startMs = 0;
};

static size_t fillSrtBuffer(SrtStreamState* s, uint8_t* buf, size_t maxLen) {
    const uint32_t rel = millis() - s->startMs;
    uint16_t w = 0, h = 0;
    cameraGetOutputDimensions(w, h);
    char text[96];
    time_t now = time(nullptr);
    struct tm tmv;
    localtime_r(&now, &tmv);
    const bool haveTime = (tmv.tm_year + 1900) >= 2020;
    camSrtBuildTelemetryLine(text, sizeof(text), haveTime,
                             tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday,
                             tmv.tm_hour, tmv.tm_min, tmv.tm_sec,
                             w, h, (uint8_t)cameraStreamFps(), cameraStreamFramesSentTotal());
    s->index++;
    char entry[256];
    size_t n = camSrtBuildEntry(entry, sizeof(entry), s->index, rel, rel + 1000UL, text);
    if (n > maxLen) n = maxLen;
    if (n > 0) memcpy(buf, entry, n);
    return n;
}

static void registerCameraApiRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    (void)server;
    (void)context;

    // Snapshot and stream remain manual (binary response, non-blocking MJPEG pump)
    registerPageGet("/cam/snapshot", [&context](AsyncWebServerRequest* req) {
        if (!context.ensureBasicAuth(req)) return;
        HttpRequest hreq;
        HttpResponse hresp;
        handleCameraSnapshotGet(hreq, hresp);
        if (hresp.isBinary && hresp.binaryData) {
            AsyncWebServerResponse* resp = req->beginResponse_P(hresp.code, hresp.contentType, hresp.binaryData, hresp.binaryLen);
            resp->addHeader("Cache-Control", "no-cache");
            if (hresp.freeFn) {
                const uint8_t* data = hresp.binaryData;
                auto freeFn = hresp.freeFn;
                req->onDisconnect([data, freeFn]() { freeFn(data); });
            }
            req->send(resp);
        } else {
            req->send(hresp.code, hresp.contentType, hresp.body);
        }
    });

    // Motion diff visualisation (same binary pattern as snapshot)
    registerPageGet("/cam/motion/diff", [&context](AsyncWebServerRequest* req) {
        if (!context.ensureBasicAuth(req)) return;
        HttpRequest hreq;
        HttpResponse hresp;
        handleCameraMotionDiffGet(hreq, hresp);
        if (hresp.isBinary && hresp.binaryData) {
            AsyncWebServerResponse* resp = req->beginResponse_P(hresp.code, hresp.contentType, hresp.binaryData, hresp.binaryLen);
            resp->addHeader("Cache-Control", "no-cache");
            if (hresp.freeFn) {
                const uint8_t* data = hresp.binaryData;
                auto freeFn = hresp.freeFn;
                req->onDisconnect([data, freeFn]() { freeFn(data); });
            }
            req->send(resp);
        } else {
            req->send(hresp.code, hresp.contentType, hresp.body);
        }
    });

#if ENABLE_SDCARD==1
    // ── AVI playback state machine ───────────────────────────────────
// Serves a recorded /CAM/*.avi as MJPEG by walking '00dc' chunks after the
// 224-byte header. Phases: 0=chunk header → 1=part header → 2=jpeg → 3=pad+CRLF.
// Paced to the recorded fps (TRY_AGAIN until the frame interval elapses).
// Returning 0 ends the chunked response (EOF or corrupt chunk).
struct AviPlayState {
    File     file;
    int      phase    = 0;
    size_t   offset   = 0;
    size_t   frameLen = 0;
    uint32_t frameMs  = 0;   // interval per frame at recorded fps
    uint32_t lastMs   = 0;
    uint8_t  hdrBuf[8];
    size_t   hdrGot   = 0;
    char     partHdr[96];
    size_t   partLen  = 0;

    ~AviPlayState() { if (file) file.close(); }
};

static auto fillAviPlayBuffer = [](AviPlayState* s, uint8_t* buf, size_t maxLen) -> size_t {
    if (s->phase == 0) {
        // No pacing waits here: a TRY_AGAIN with no unacked data in flight
        // stalls this chunked pump the same way it stalled the live stream.
        // Playback runs as fast as the SD allows; browsers pace rendering.
        // Accumulate the 8-byte chunk header across calls.
        while (s->hdrGot < 8) {
            int r = s->file.read(s->hdrBuf + s->hdrGot, 8 - s->hdrGot);
            if (r <= 0) return 0;  // EOF
            s->hdrGot += (size_t)r;
        }
        if (!(s->hdrBuf[0] == '0' && s->hdrBuf[1] == '0' &&
              s->hdrBuf[2] == 'd' && s->hdrBuf[3] == 'c')) {
            return 0;  // corrupt chunk: end playback cleanly
        }
        uint32_t jl = ((uint32_t)s->hdrBuf[4]) | ((uint32_t)s->hdrBuf[5] << 8) |
                      ((uint32_t)s->hdrBuf[6] << 16) | ((uint32_t)s->hdrBuf[7] << 24);
        if (jl == 0 || jl > (1024UL * 1024UL)) return 0;
        s->frameLen = jl;
        s->hdrGot = 0;
        s->partLen = snprintf(s->partHdr, sizeof(s->partHdr),
            "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
            (unsigned)jl);
        s->phase = 1; s->offset = 0;
    }
    if (s->phase == 1) {
        size_t rem = (s->partLen > s->offset) ? (s->partLen - s->offset) : 0;
        size_t n = (rem < maxLen) ? rem : maxLen;
        if (n > 0) memcpy(buf, s->partHdr + s->offset, n);
        s->offset += n;
        if (s->offset >= s->partLen) { s->phase = 2; s->offset = 0; }
        return n > 0 ? n : RESPONSE_TRY_AGAIN;
    }
    if (s->phase == 2) {
        size_t rem = s->frameLen - s->offset;
        size_t n = (rem < maxLen) ? rem : maxLen;
        int r = (n > 0) ? s->file.read(buf, n) : 0;
        if (r <= 0) return 0;  // truncated file
        s->offset += (size_t)r;
        if (s->offset >= s->frameLen) { s->phase = 3; s->offset = 0; }
        return (size_t)r;
    }
    if (s->phase == 3) {
        // Skip WORD pad byte for odd sizes, then emit trailing CRLF.
        if ((s->frameLen & 1) && s->offset == 0) {
            uint8_t pad = 0;
            if (s->file.read(&pad, 1) <= 0) return 0;
            s->offset = 1;
            return RESPONSE_TRY_AGAIN;
        }
        buf[0] = '\r'; buf[1] = '\n';
        s->phase = 0; s->offset = 0;
        return 2;
    }
    return RESPONSE_TRY_AGAIN;
};
#endif // ENABLE_SDCARD==1 (AVI playback pump)

    // ── MJPEG stream (multipart/x-mixed-replace) ────────────────
    registerPageGet("/cam/stream", [&context](AsyncWebServerRequest* req) {
        if (!context.ensureBasicAuth(req)) { req->send(401, "text/plain", "Unauthorized"); return; }
        streamMjpegResponse(req);
    });

    // ── /sustain — VLC/NVR/HA friendly streams (video, SRT, audio) ──
    registerPageGet("/sustain", [&context](AsyncWebServerRequest* req) {
        if (!context.ensureBasicAuth(req)) { req->send(401, "text/plain", "Unauthorized"); return; }
        const bool video = req->hasParam("video") && req->getParam("video")->value() == "1";
        const bool srt   = req->hasParam("srt")   && req->getParam("srt")->value() == "1";
        const bool audio = req->hasParam("audio") && req->getParam("audio")->value() == "1";
        if (video) { streamMjpegResponse(req); return; }
        if (srt) {
            if (!cameraIsReady()) { req->send(503, "text/plain", "Camera not ready"); return; }
            SrtStreamState* state = new SrtStreamState();
            state->startMs = millis();
            AsyncWebServerResponse* resp = req->beginChunkedResponse(
                "application/x-subrip; charset=utf-8",
                [state](uint8_t* buf, size_t maxLen, size_t /*index*/) -> size_t {
                    return fillSrtBuffer(state, buf, maxLen);
                });
            if (!resp) { delete state; req->send(500, "text/plain", "Internal Server Error"); return; }
            resp->addHeader("Cache-Control", "no-cache, no-store, must-revalidate");
            resp->addHeader("Pragma", "no-cache");
            resp->addHeader("Expires", "0");
            req->onDisconnect([state]() { delete state; });
            req->send(resp);
            return;
        }
        if (audio) {
            // Audio capture is a separate feature flag; never fake a WAV track.
            req->send(503, "text/plain", "Camera audio not available");
            return;
        }
        req->send(400, "text/plain", "Specify video=1, srt=1 or audio=1");
    });

    // ── Raw stream page: zero-chrome fullscreen MJPEG for a second PC ──
    // No auto.js, no polls, no shell: the only cost on the ESP32 is the same
    // shared-cache pump as /cam/stream. Counts toward MAX_MJPEG_CLIENTS.
    // Local-processing page by construction: no inactivity script exists here
    // (nothing to redirect), the route takes no session slot, and the tiny
    // inline retry below revives the img after a network hiccup — so the raw
    // view never closes while the "local pages never expire" choice is on
    // (or off — it simply has no expiry path at all).
    registerPageGet("/cam/raw", [&context](AsyncWebServerRequest* req) {
        if (!context.ensureBasicAuth(req)) return;
        static const char kRaw[] PROGMEM =
            "<!DOCTYPE html><html><head><meta charset='utf-8'>"
            "<meta name='viewport' content='width=device-width,initial-scale=1'>"
            "<title>Cam raw</title>"
            "<style>html,body{margin:0;height:100%;background:#000}"
            "img{width:100vw;height:100vh;object-fit:contain;display:block}</style>"
            "</head><body><img id='rawImg' src='/cam/stream'>"
            "<div id='rawMsg' style='position:fixed;top:8px;left:8px;color:#f87171;font:12px monospace;display:none'></div>"
            "<script>var r=document.getElementById('rawImg'),g=document.getElementById('rawMsg');"
            "r.onerror=function(){setTimeout(function(){r.src='/cam/stream?_='+Date.now()},2000)};"
            // Frozen-stream watchdog (CAM-63): like the /camera page, watch the
            // monotonic streamFrames counter and reconnect in-page when it
            // freezes — the view must never need a full refresh to come back.
            "var lastFr=-1,frozenStrikes=0;"
            "setInterval(function(){"
            "fetch('/api/camera/status',{cache:'no-store'}).then(function(x){return x.json()}).then(function(d){"
            "if(!d||!d.ready){lastFr=-1;frozenStrikes=0;if(g)g.style.display='none';return};"
            "var fr=(d.streamFrames===undefined)?-1:d.streamFrames;"
            "if(lastFr>=0&&fr>=0){"
            "if(fr===lastFr){frozenStrikes++;if(frozenStrikes>=3){frozenStrikes=0;if(g){g.textContent='reconnecting…';g.style.display='block'}r.src='/cam/stream?_='+Date.now()}}"
            "else{frozenStrikes=0;if(g)g.style.display='none'}}"
            "lastFr=fr}).catch(function(){})"
            "},10000);"
            "</script></body></html>";
        req->send(200, "text/html; charset=utf-8", FPSTR(kRaw));
    });

    // ── AVI playback (recorded file as MJPEG) ────────────────────
#if ENABLE_SDCARD==1
    registerPageGet("/cam/playback", [&context](AsyncWebServerRequest* req) {
        if (!context.ensureBasicAuth(req)) { req->send(401, "text/plain", "Unauthorized"); return; }
        String file = req->hasArg("file") ? req->arg("file") : String();
        file.replace("%2F", "/"); file.replace("%2f", "/");
        bool badPath = true;
        if (file.startsWith("/CAM/") && file.indexOf("..") < 0 &&
            (int)file.length() <= 128 && file.endsWith(".avi")) badPath = false;
        if (badPath) { req->send(400, "text/plain", "Bad file path"); return; }
        if (cameraRecordActive()) { req->send(503, "text/plain", "Recording in progress"); return; }
#if ENABLE_SDCARD==1
        if (!sdcardShouldUseSD()) { req->send(503, "text/plain", "SD not available"); return; }

        extern bool acquireSDAccess(const char* owner, uint32_t timeoutMs);
        extern void releaseSDAccess();
        if (!acquireSDAccess("camera-playback", 2000UL)) {
            req->send(503, "text/plain", "SD busy"); return;
        }
        File f = SD_MMC.open(file.c_str(), FILE_READ);
        if (!f) { releaseSDAccess(); req->send(404, "text/plain", "File not found"); return; }
        if (f.size() <= 224) { f.close(); releaseSDAccess(); req->send(400, "text/plain", "File too small"); return; }
        // Pace from filename: ..._<RES>_<FPS>.avi (also _<FPS>_<DUR>s_<TAG>).
        // Robust: find a known RES label token, fps is the next 1..30 token.
        uint8_t playFps = 10;
        {
            static const char* kRes[] = {"QVGA","HVGA","VGA","SVGA","XGA","HD",
                "SXGA","UXGA","FHD","QXGA","5MP","CIF","VID", nullptr};
            int start = 0;
            while (start < (int)file.length()) {
                int u = file.indexOf('_', start);
                String tok = (u < 0) ? file.substring(start)
                                     : file.substring(start, u);
                for (int k = 0; kRes[k]; k++) {
                    if (tok == kRes[k]) {
                        int n0 = (u < 0) ? -1 : u + 1;
                        int n1 = (n0 < 0) ? -1 : file.indexOf('_', n0);
                        String num = (n1 < 0) ? String() : file.substring(n0, n1);
                        int v = num.toInt();
                        if (v >= 1 && v <= 30) playFps = (uint8_t)v;
                        start = (int)file.length();
                        break;
                    }
                }
                if (u < 0) break;
                start = u + 1;
            }
        }
        f.seek(224);  // skip RIFF/hdrl/movi header
        releaseSDAccess();

        AviPlayState* state = new AviPlayState();        state->file = f;
        state->frameMs = 1000UL / playFps;

        AsyncWebServerResponse* resp = req->beginChunkedResponse(
            "multipart/x-mixed-replace; boundary=--frame",
            [state](uint8_t* buf, size_t maxLen, size_t /*index*/) -> size_t {
                return fillAviPlayBuffer(state, buf, maxLen);
            });

        if (!resp) { delete state; req->send(500, "text/plain", "Internal Server Error"); return; }
        resp->addHeader("Cache-Control", "no-cache, no-store, must-revalidate");
        resp->addHeader("Pragma", "no-cache");
        // Same long-lived-stream survival as /cam/stream (CAM-67): a WiFi TX
        // stall longer than the 5 s default ACK timeout aborts playback.
        if (req->client()) req->client()->setAckTimeout(30000);
        req->onDisconnect([state]() { delete state; });
        req->send(resp);
#else
        req->send(503, "text/plain", "SD not available");
#endif
    });
#endif // ENABLE_SDCARD==1 (AVI playback route)

    // Simple JSON API routes — auto-registered on both WiFi and Ethernet

    // Simple JSON API routes — auto-registered on both WiFi and Ethernet
    registerApiRoute("GET",    "/api/camera/status",         handleCameraStatusGet);
    registerApiRoute("GET",    "/api/camera/config",         handleCameraConfigGet);
    registerApiRoute("GET",    "/api/camera/recording",      handleCameraRecordingStatusGet);
    registerApiRoute("POST",   "/api/camera/start",           handleCameraStartPost);
    registerApiRoute("POST",   "/api/camera/stop",            handleCameraStopPost);
    registerApiRoute("POST",   "/api/camera/config",          handleCameraConfigPost);
    registerApiRoute("GET",    "/api/camera/last-photo",      handleCameraLastPhotoGet);
    registerApiRoute("POST",   "/api/camera/photo",           handleCameraPhotoPost);
    registerApiRoute("POST",   "/api/camera/recording/start", handleCameraRecordingStartPost);
    registerApiRoute("POST",   "/api/camera/recording/stop",  handleCameraRecordingStopPost);
    registerApiRoute("GET",    "/api/camera/files",          handleCameraFilesGet);
    registerApiRoute("POST",   "/api/camera/delete",         handleCameraDeletePost);
    registerApiRoute("POST",   "/api/camera/motion/reset",   handleCameraMotionResetPost);
    registerApiRoute("POST",   "/api/camera/vision/burst",   handleCameraVisionBurstPost);
    // Phone page: Live view + recordings + the shared System screen.
    registerPageGet("/m", [&context](AsyncWebServerRequest* req) {
        if (!context.ensureBasicAuth(req)) return;
        if (sendNotModifiedIfCached(req)) return;
        if (!context.allowHtmlClient(req)) return;
        AsyncResponseStream* response = req->beginResponseStream("text/html; charset=utf-8");
        if (!response) {
            context.decrementActiveHtmlSessions();
            req->send(500, "text/plain", "Internal Server Error");
            return;
        }
        response->addHeader("ETag", FIRMWARE_BUILD);
        response->addHeader("Cache-Control", "private, max-age=15, must-revalidate");
        const size_t bytes = streamCamMobilePageToPrint(*response);
        req->send(response);
#ifndef QUIET_HTTP_LOGS
        context.logServed(req, "/m", bytes, false);
#endif
    });
    registerApiRoute("POST",   "/api/camera/vision/reset",   handleCameraVisionResetPost);
}
#else
static void registerCameraApiRoutes(AsyncWebServer& server, const WebRouteContext& context) {
    (void)server; (void)context;
}
#endif

void registerCameraRoutes(AsyncWebServer& server, const WebRouteContext& context) {
#if ENABLE_CAMERA==1
    // P9: push endpoint (no-op unless ENABLE_ASYNC_WEBSOCKET). The page still
    // polls slowly as a fallback, so both builds work.
    initCameraWs(server);
    registerPageGet("/camera", [&context](AsyncWebServerRequest* req) {
        if (!context.ensureBasicAuth(req)) return;
        // Phones get the mobile page; `?desk=1` keeps the full page reachable.
        if (!req->hasParam("desk")) {
            const AsyncWebHeader* uaHdr = req->getHeader("User-Agent");
            if (uaWantsMobileWizard(uaHdr ? uaHdr->value().c_str() : nullptr)) {
                req->redirect("/m");
                return;
            }
        }
        if (sendNotModifiedIfCached(req)) return;
        if (!context.allowHtmlClient(req)) return;
        webLocalPageHeartbeat(req);

        static bool _init = false;
        static String _pre, _suf;
        static size_t _aLen = 0;
        if (!_init) {
            buildPageFrame(_pre, _suf, "\xF0\x9F\x93\xB7 C\xC3\xA2mara", true);
            // Camera is a local-processing page (live MJPEG runs in the
            // browser): never expire its session on inactivity timeout.
            _pre += F("<script>window._localPagesNeverExpire=true;</script>");
            _aLen = strlen_P(CAMERA_PAGE);
            _init = true;
        }
        const size_t pLen = _pre.length(), aLen = _aLen, sLen = _suf.length();
        const char* pPtr = _pre.c_str(), *sPtr = _suf.c_str();

        // Long page: a busy browser may ACK slowly (>1 s) and the
        // request timeout would cut the chunked stream (CAM-28).
        allowSlowClientAck(req);
        AsyncWebServerResponse* response = req->beginChunkedResponse(
            "text/html; charset=utf-8",
            [pLen, aLen, sLen, pPtr, sPtr](uint8_t* buf, size_t maxLen, size_t index) -> size_t {
                return serveThreeSegments(buf, maxLen, index, pPtr, pLen, CAMERA_PAGE, aLen, sPtr, sLen);
            });
        if (!response) { context.decrementActiveHtmlSessions(); req->send(500, "text/plain", "Internal Server Error"); return; }
        response->addHeader("ETag", FIRMWARE_BUILD);
        response->addHeader("Cache-Control", "private, max-age=15, must-revalidate");
        req->send(response);
    });

    registerCameraApiRoutes(server, context);

    // ── Camera Hub (other Node32-HUB cameras, browser-side only) ──
    registerPageGet("/hub", [&context](AsyncWebServerRequest* req) {
        if (!context.ensureBasicAuth(req)) return;
        if (sendNotModifiedIfCached(req)) return;
        if (!context.allowHtmlClient(req)) return;

        static bool _hinit = false;
        static String _hpre, _hsuf;
        static size_t _haLen = 0;
        if (!_hinit) {
            buildPageFrame(_hpre, _hsuf, "\xF0\x9F\x93\xB7 Hub", true);
            // Local-processing page: ALWAYS exempt from the inactivity
            // watchdog — flag goes in the prefix so it precedes auto.js.
            _hpre += F("<script>window._localPagesNeverExpire=true;</script>");
            _haLen = strlen_P(HUB_PAGE);
            _hinit = true;
        }
        const size_t pLen = _hpre.length(), aLen = _haLen, sLen = _hsuf.length();
        const char* pPtr = _hpre.c_str(), *sPtr = _hsuf.c_str();

        // Long page: a busy browser may ACK slowly (>1 s) and the
        // request timeout would cut the chunked stream (CAM-28).
        allowSlowClientAck(req);
        AsyncWebServerResponse* response = req->beginChunkedResponse(
            "text/html; charset=utf-8",
            [pLen, aLen, sLen, pPtr, sPtr](uint8_t* buf, size_t maxLen, size_t index) -> size_t {
                return serveThreeSegments(buf, maxLen, index, pPtr, pLen, HUB_PAGE, aLen, sPtr, sLen);
            });
        if (!response) { context.decrementActiveHtmlSessions(); req->send(500, "text/plain", "Internal Server Error"); return; }
        response->addHeader("ETag", FIRMWARE_BUILD);
        response->addHeader("Cache-Control", "private, max-age=15, must-revalidate");
        req->send(response);
    });
#else
    (void)server;
    (void)context;
#endif
}
