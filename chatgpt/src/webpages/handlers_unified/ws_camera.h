#pragma once
// ws_camera.h — P9: push the camera status instead of polling it.
//
// The /camera page (desktop and /m) used to poll /api/camera/status every 2-5 s
// for ready/fps/frames/rec/clients. That is 12-30 requests a minute on a single
// AsyncTCP task that also pumps the MJPEG stream, and every state change (Start,
// Stop, record begin/end, viewer attach) showed up up to 5 s late.
//
// This endpoint pushes the SAME JSON cameraBuildStatusJson() serves over HTTP —
// one builder, two transports — to /ws/cam clients:
//   * immediately on connect (the page renders without waiting for a change),
//   * on any change of the stable fields (ready / fps / recording / clients /
//     auto-fps), and
//   * at 1 Hz while `streamFrames` keeps moving, because the page's frozen-stream
//     watchdog needs that counter (duplicates are cheap: ~800 B/s per client).
//
// The page keeps a slow poll as a fallback, so a build without this flag (or a
// proxy that strips the Upgrade) still works.
//
// Cost: ESPAsyncWebServer's websocket handler keeps a small RX buffer per client;
// the page opens one socket and closes it on unload, and clients that stop
// answering are reaped by cleanupClients().

#include <Arduino.h>
#include <ESPAsyncWebServer.h>

#include "../../feature_flags.h"

#if ENABLE_ASYNC_WEBSOCKET == 1 && ENABLE_CAMERA == 1

#include "camera_handler.h"   // cameraBuildStatusJson() — one shape for both transports
#include "../../camera_manager.h"
#include "../../camera_record.h"

namespace camws {

static AsyncWebSocket s_ws("/ws/cam");
static uint32_t s_lastPushMs = 0;
static uint32_t s_lastFrames = 0xFFFFFFFFu;
static char     s_signature[48] = {0};   // ready|fps|rec|clients|auto

static void pushState(AsyncWebSocketClient* only) {
    const String json = cameraBuildStatusJson();
    if (only) only->text(json);
    else s_ws.textAll(json);
}

static void onWsEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
                      AwsEventType type, void* arg, uint8_t* data, size_t len) {
    (void)server; (void)arg; (void)data; (void)len;
    if (type == WS_EVT_CONNECT) {
        // Render immediately instead of waiting for the first change.
        pushState(client);
    }
    // WS_EVT_DISCONNECT / ERROR need no bookkeeping: count() is the source of truth.
}

}  // namespace camws

inline void initCameraWs(AsyncWebServer& server) {
    camws::s_ws.onEvent(camws::onWsEvent);
    server.addHandler(&camws::s_ws);
}

inline int cameraWsClients() {
    return (int)camws::s_ws.count();
}

// Called from cameraLoop() (loop task). Cheap when nobody is connected: one
// count() and the signature compare.
inline void cameraWsTick(uint32_t nowMs) {
    if (camws::s_ws.count() == 0) {
        camws::s_lastPushMs = nowMs;
        camws::s_lastFrames = cameraStreamFramesSentTotal();
        return;
    }
    camws::s_ws.cleanupClients();

    // The fields whose change must reach the page immediately. `streamFrames` is
    // deliberately NOT part of the signature: it moves with every frame, so it is
    // handled by the 1 Hz heartbeat instead of a per-frame push.
    char sig[sizeof(camws::s_signature)];
    const CameraConfig& cfg = cameraGetConfig();
    snprintf(sig, sizeof(sig), "%d|%u|%d|%d|%d",
             cameraIsReady() ? 1 : 0,
             (unsigned)cameraEffectiveFps(),
             cameraRecordActive() ? 1 : 0,
             cameraWsClients(),
             cfg.fps == 0 ? 1 : 0);

    const bool changed = strncmp(sig, camws::s_signature, sizeof(sig)) != 0;
    if (changed) memcpy(camws::s_signature, sig, sizeof(sig));

    const uint32_t frames = cameraStreamFramesSentTotal();
    const bool framesMoved = (frames != camws::s_lastFrames);
    const bool heartbeat = (uint32_t)(nowMs - camws::s_lastPushMs) >= 1000UL;

    if (changed || (heartbeat && framesMoved)) {
        camws::s_lastPushMs = nowMs;
        camws::s_lastFrames = frames;
        camws::pushState(nullptr);
    }
}

#else  // no websocket support in this build

inline void initCameraWs(AsyncWebServer&) {}
inline int cameraWsClients() { return 0; }
inline void cameraWsTick(uint32_t) {}

#endif
