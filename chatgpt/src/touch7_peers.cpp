#include "touch7_peers.h"

#if defined(SELECTED_PACK) && (SELECTED_PACK == PACK_S3_TOUCH7)

#include <HTTPClient.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <JPEGDecoder.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/portmacro.h>
#include "psram_helpers.h"
#include "touch7_blit.h"
#include "touch7_config.h"
#include "touch7_display.h"
#include "touch7_peers_logic.h"

// 256 KB shared PSRAM snapshot slot (largest QXGA/5MP JPEGs fit; bigger ones
// are skipped with a status note instead of growing RAM). One owner at a time:
// the t7peer worker downloads into it, the loop decodes it, then the next job
// starts.
#define TOUCH7_SNAP_SLOT (256UL * 1024UL)

#define TOUCH7_PEER_JOB_TILE 0
#define TOUCH7_PEER_JOB_FULL 1

static uint8_t* s_snapBuf = 0;
static unsigned long s_lastPollMs = 0;
static uint8_t s_roundRobin = 0;
static int s_fails[TOUCH7_PEERS_MAX] = {0, 0, 0, 0};
static unsigned long s_nextAt[TOUCH7_PEERS_MAX] = {0, 0, 0, 0};

// Job handoff between the loop (scheduling + JPEG decode + blit) and the
// t7peer worker (HTTP only). Nothing that touches LVGL runs on the worker, and
// the peer settings travel in the job so the worker never reads the live
// config while a POST may be rewriting it.
struct T7PeerJob {
    uint8_t kind;
    uint8_t idx;
    Touch7Peer peer;
};
static portMUX_TYPE s_peerMux = portMUX_INITIALIZER_UNLOCKED;
static T7PeerJob s_job = {};
static bool s_jobActive = false;      // worker running
static uint8_t s_queuedFull = 0xFF;   // fullscreen request waiting for the slot
static bool s_snapReady = false;      // finished job waiting for the loop
static bool s_snapStatusOk = false;   // /api/camera/status answered
static bool s_snapHasImage = false;   // snapshot bytes in the slot
static uint8_t s_snapKind = TOUCH7_PEER_JOB_TILE;
static uint8_t s_snapIdx = 0;
static size_t s_snapLen = 0;
static char s_snapStatus[96] = "";

static String peerBase(const Touch7Peer& p) {
    String h = String(p.host);
    h.trim();
    if (h.startsWith("http://") || h.startsWith("https://")) return h;
    return String("http://") + h;
}

// Runs on the t7peer worker: network only, no LVGL, no display calls.
static bool fetchStatus(const Touch7Peer& p, String& model, int& fps, long& frames,
                        bool& recording, int& motion, String& note) {
    HTTPClient http;
    http.setTimeout(2500); // dead peer: the worker pays this, not the loop
    http.setReuse(false);
    if (p.user[0]) http.setAuthorization(p.user, p.pass);
    http.begin(peerBase(p) + "/api/camera/status");
    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        note = "status " + String(code);
        http.end();
        return false;
    }
    String payload = http.getString();
    http.end();
    SpiRamJsonDocument doc(2048);
    if (deserializeJson(doc, payload)) {
        note = "json invalido";
        return false;
    }
    model = doc["model"] | "?";
    fps = (int)(doc["streamFps"] | 0);
    frames = (long)(doc["streamFrames"] | 0L);
    recording = (bool)(doc["recording"] | false);
    motion = (int)(doc["motionScore"] | 0);
    return true;
}

// Worker side: snapshot bytes into the shared PSRAM slot. Returns the length,
// 0 on failure. Decoding is left to the loop (see decodeSnapshot): JPEG decode
// streams through PSRAM that the RGB DMA is scanning, so it stays serialized
// with the render pump.
static size_t downloadSnapshot(const Touch7Peer& p) {
    HTTPClient http;
    http.setTimeout(4000); // paced polling + backoff covers dead peers
    http.setReuse(false);
    if (p.user[0]) http.setAuthorization(p.user, p.pass);
    http.begin(peerBase(p) + "/cam/snapshot");
    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        http.end();
        return 0;
    }
    int len = http.getSize();
    if (len <= 0 || (uint32_t)len > TOUCH7_SNAP_SLOT) {
        http.end();
        return 0;
    }
    WiFiClient* s = http.getStreamPtr();
    uint32_t got = 0;
    unsigned long t0 = millis();
    while (http.connected() && got < (uint32_t)len && millis() - t0 < 4000) {
        size_t avail = s->available();
        if (!avail) {
            delay(2);
            continue;
        }
        size_t chunk = avail;
        if (got + chunk > (uint32_t)len) chunk = len - got;
        int r = s->readBytes(s_snapBuf + got, chunk);
        if (r <= 0) break;
        got += (uint32_t)r;
    }
    http.end();
    if (got < 1024) return 0;
    return got;
}

// Loop side: decode the downloaded JPEG into JpegDec state (blit follows).
static bool decodeSnapshot(size_t len) {
    if (!JpegDec.decodeArray(s_snapBuf, (uint32_t)len)) return false;
    if (JpegDec.width == 0 || JpegDec.height == 0) {
        JpegDec.abort();
        return false;
    }
    return true;
}

// Blit the decoded JPEG (streamed in JpegDec state) into a buffer with the
// tile's own picture size. The fit is planned in touch7_blit.h (pure, unit
// tested): the frame fills the width and is cropped from the top — the same
// picture the old integer decimation + lv_image_set_scale(224) produced — but
// lands 1:1, so LVGL no longer resamples it on every redraw. Nearest
// neighbour, done with a 16.16 cursor (no division per pixel).
static void blitTile(uint16_t* tile, uint16_t tw, uint16_t th) {
    if (!tile) {
        JpegDec.abort();
        return;
    }
    const Touch7BlitPlan plan =
        touch7BlitPlan((uint16_t)JpegDec.width, (uint16_t)JpegDec.height, tw, th);
    if (!plan.dw || !plan.dh) {
        JpegDec.abort();
        return;
    }
    // Clear target first (letterbox + a short frame never leaves old pixels).
    for (uint32_t i = 0; i < (uint32_t)tw * th; i++) tile[i] = 0x0000;
    while (JpegDec.read()) {
        const uint32_t mx = JpegDec.MCUx;
        const uint32_t my = JpegDec.MCUy;
        const uint32_t mw = JpegDec.MCUWidth;
        const uint32_t mh = JpegDec.MCUHeight;
        const uint16_t* img = JpegDec.pImage;
        if (!img) continue;
        for (uint32_t y = 0; y < mh; y++) {
            const uint32_t sy = my + y;
            if (sy >= plan.src_h) break;  // below the crop: the rest is dropped
            const uint32_t dy = touch7BlitAt(sy, plan.src_h, plan.dh) + plan.oy;
            const uint16_t* row = img + (size_t)y * mw;
            Touch7BlitRun xr = touch7BlitRun(mx, plan.src_w, plan.dw);
            for (uint32_t x = 0; x < mw; x++) {
                const uint32_t dx = touch7BlitNext(xr);
                if (dx >= plan.dw) break;
                tile[(size_t)dy * tw + plan.ox + dx] = row[x];
            }
        }
    }
    JpegDec.abort();
}

// One job per task, like touch7_weather: a dead peer costs a task, never a
// render frame. Publishes the download under the lock and exits.
static void peerWorkerTask(void* arg) {
    (void)arg;
    T7PeerJob job;
    portENTER_CRITICAL(&s_peerMux);
    job = s_job;
    portEXIT_CRITICAL(&s_peerMux);

    char st[sizeof(s_snapStatus)] = "";
    bool statusOk = true;   // fullscreen only needs the picture
    size_t len = 0;
    if (job.kind == TOUCH7_PEER_JOB_FULL) {
        len = downloadSnapshot(job.peer);
    } else {
        String model, note;
        int fps = 0, motion = 0;
        long frames = 0;
        bool recording = false;
        statusOk = fetchStatus(job.peer, model, fps, frames, recording, motion, note);
        if (statusOk) {
            len = downloadSnapshot(job.peer);
            snprintf(st, sizeof(st), "%s %dfps%s mot%d%%", model.c_str(), fps,
                     recording ? " REC" : "", motion);
        } else {
            snprintf(st, sizeof(st), "%s", note.length() ? note.c_str() : "sem resposta");
        }
    }

    portENTER_CRITICAL(&s_peerMux);
    s_snapKind = job.kind;
    s_snapIdx = job.idx;
    s_snapStatusOk = statusOk;
    s_snapHasImage = len > 0;
    s_snapLen = len;
    strncpy(s_snapStatus, st, sizeof(s_snapStatus) - 1);
    s_snapStatus[sizeof(s_snapStatus) - 1] = '\0';
    s_snapReady = true;
    s_jobActive = false;
    portEXIT_CRITICAL(&s_peerMux);
    vTaskDelete(nullptr);
}

// Cadence for one peer after a job: the poll interval scaled by the peers this
// arrangement shows, never faster than the owner's read interval.
static unsigned long nextTileAt(uint8_t idx, bool statusOk, const Touch7Config& cfg) {
    if (!statusOk) {
        s_fails[idx]++;
        return millis() + (unsigned long)touch7PeerBackoffSec(s_fails[idx], idx) * 1000UL;
    }
    s_fails[idx] = 0;
    const int cadence = touch7PeerCadenceSec(touch7ConfigManager.enabledPeerCount(),
                                             touch7Display.peerTileCount(),
                                             cfg.read_interval_sec);
    return millis() + (unsigned long)cadence * 1000UL;
}

// Loop side: apply the finished job (decode, blit, status) and free the slot
// for the next one. Runs on the loop task, outside lv_timer_handler().
static void drainSnapshot() {
    portENTER_CRITICAL(&s_peerMux);
    if (!s_snapReady) {
        portEXIT_CRITICAL(&s_peerMux);
        return;
    }
    const bool statusOk = s_snapStatusOk;
    const bool hasImage = s_snapHasImage;
    const uint8_t kind = s_snapKind;
    const uint8_t idx = s_snapIdx;
    const size_t len = s_snapLen;
    char st[sizeof(s_snapStatus)];
    strncpy(st, s_snapStatus, sizeof(st) - 1);
    st[sizeof(st) - 1] = '\0';
    s_snapReady = false;
    portEXIT_CRITICAL(&s_peerMux);

    if (idx >= TOUCH7_PEERS_MAX) return;
    const Touch7Config& cfg = touch7ConfigManager.getConfig();

    if (kind == TOUCH7_PEER_JOB_FULL) {
        // The box may have been closed while the frame was downloading: with
        // no buffer the frame is dropped (nothing was allocated for it).
        uint16_t* buf = touch7Display.fullscreenBuffer();
        if (hasImage && buf && decodeSnapshot(len)) {
            blitTile(buf, 640, 480);
            touch7Display.fullscreenReady();
        } else if (buf) {
            touch7Display.fullscreenFailed();  // box open, no picture: say so
        }
        if (hasImage) s_fails[idx] = 0;
        else s_fails[idx]++;
        // A successful request keeps its place in the tile cadence; a failed
        // one waits like any other failure instead of retrying every tick.
        if (!hasImage) s_nextAt[idx] = millis() + 30000UL;
        return;
    }

    bool tileOk = false;
    if (hasImage) {
        uint16_t* tile = touch7Display.peerTileBuffer(idx);
        uint16_t pw = TOUCH7_TILE_W, ph = TOUCH7_TILE_H;
        touch7PeerPictureSize(&pw, &ph);   // the layout's own picture (C is smaller)
        if (tile && decodeSnapshot(len)) {
            blitTile(tile, pw, ph);
            touch7Display.invalidatePeerTile(idx);
            tileOk = true;
        }
    }

    s_nextAt[idx] = nextTileAt(idx, statusOk, cfg);

    const String name(cfg.peers[idx].name);
    if (statusOk) {
        String s = String(st);
        if (!tileOk) s += " (tile anterior)";
        touch7Display.setPeerStatus(idx, name, s, true);
    } else {
        touch7Display.setPeerStatus(idx, name, String(st), false);
    }
}

void touch7PeersBegin() {
    if (!psramFound()) return;
    if (!s_snapBuf) {
        s_snapBuf = (uint8_t*)ps_malloc(TOUCH7_SNAP_SLOT);
    }
    s_queuedFull = 0xFF;
}

void touch7PeerRefreshNow(uint8_t idx) {
    if (idx < TOUCH7_PEERS_MAX) s_nextAt[idx] = 0;
}

// Fullscreen fetch request: the worker downloads, the loop blits into the
// display's own buffer when it lands (never inside the click event).
bool touch7PeerFetchFull(uint8_t idx) {
    if (idx >= TOUCH7_PEERS_MAX || !s_snapBuf) return false;
    const Touch7Peer& p = touch7ConfigManager.getConfig().peers[idx];
    if (!p.enabled || !p.host[0]) return false;
    s_queuedFull = idx;
    return true;
}

void touch7PeersTick() {
    if (!touch7ConfigManager.isInitialized() || !touch7ConfigManager.isEnabled()) return;
    if (touch7FlashHeld()) return; // flash op in flight: no PSRAM decode now
    if (!s_snapBuf) return;        // no PSRAM slot: nothing to download into
    drainSnapshot();
    const uint8_t visible = touch7Display.peerTileCount();
    const Touch7Config& cfg = touch7ConfigManager.getConfig();
    // Slots this arrangement shows get the setup hint once (not a stale "---").
    static bool emptyShown[TOUCH7_PEERS_MAX] = {false, false, false, false};
    for (uint8_t i = 0; i < visible; i++) {
        if ((!cfg.peers[i].enabled || !cfg.peers[i].host[0]) && !emptyShown[i]) {
            emptyShown[i] = true;
            touch7Display.setPeerStatus(i, String(cfg.peers[i].name), "sem config", false);
        } else if (cfg.peers[i].enabled && cfg.peers[i].host[0]) {
            emptyShown[i] = false;
        }
    }
    if (WiFi.status() != WL_CONNECTED) return;
    if (s_jobActive || s_snapReady) return; // one download in the slot at a time
    unsigned long now = millis();

    uint8_t idx = 0xFF;
    uint8_t kind = TOUCH7_PEER_JOB_TILE;
    if (s_queuedFull != 0xFF) {
        // The box can be closed between the tap and this tick: no buffer means
        // nobody is waiting for the picture, so the download is cancelled.
        if (!touch7Display.fullscreenBuffer()) {
            s_queuedFull = 0xFF;
        } else {
            idx = s_queuedFull;
            s_queuedFull = 0xFF;
            kind = TOUCH7_PEER_JOB_FULL;
        }
    }
    if (idx == 0xFF) {
        // Round-robin: one peer per window, so a slow node never delays others.
        if (s_lastPollMs != 0 && now - s_lastPollMs < 1500) return; // pace polls
        for (int k = 0; k < visible; k++) {
            s_roundRobin = (uint8_t)((s_roundRobin + 1) % visible);
            const Touch7Peer& p = cfg.peers[s_roundRobin];
            if (!p.enabled || !p.host[0]) continue;
            if (now < s_nextAt[s_roundRobin]) continue;
            idx = s_roundRobin;
            break;
        }
        if (idx == 0xFF) return;
        s_lastPollMs = now;
    }

    portENTER_CRITICAL(&s_peerMux);
    s_job.kind = kind;
    s_job.idx = idx;
    s_job.peer = cfg.peers[idx];
    s_jobActive = true;
    portEXIT_CRITICAL(&s_peerMux);
    if (xTaskCreatePinnedToCore(peerWorkerTask, "t7peer", 12288, nullptr, 1, nullptr, 0) !=
        pdPASS) {
        portENTER_CRITICAL(&s_peerMux);
        s_jobActive = false;
        portEXIT_CRITICAL(&s_peerMux);
        s_nextAt[idx] = now + 30000UL; // no task: retry later, never spin
    }
}

#endif // SELECTED_PACK == PACK_S3_TOUCH7
