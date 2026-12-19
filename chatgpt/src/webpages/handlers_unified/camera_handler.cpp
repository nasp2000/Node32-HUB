#include "camera_handler.h"
#include "feature_flags.h"
// Daily storage stats (defined in sd_tasks_impl.h)
void storNoteSdWrite(uint64_t bytes);
#if ENABLE_CAMERA==1
#include <ArduinoJson.h>
#include <time.h>
#include "../../camera_manager.h"
#include "../../camera_rtsp.h"
#include "../../camera_rtsp_proto.h"
#include "../../runtime_environment.h"
#include "../../camera_config.h"
#include "../../camera_record_naming.h"  // P6: photo name with ms (pure helper)
#include "../../camera_resolution.h"
#include "../../camera_record.h"
#include "../../camera_motion.h"
#include "../../camera_stream_policy.h"  // P10: camPumpPeriodMs (frame budget)
#include "../../camera_stream_profile.h"  // P2 item4: explicit high-fps profile preset
#include "../../camera_p4_h264.h"  // Fase 1: codec/bitrate clamps (pure header)
#include "../../camera_p4_h264_enc.h"  // Fase 1: HW availability (stub off-P4)
#include "../../camera_p4_vision.h"  // Fase 5: vision clamps (pure header)
#include "../../camera_p4_vision_rt.h"  // Fase 5: burst/counters/model (stub off-P4)
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
#include "../../camera_p4_backend.h"  // resList/fpsMax adaptive caps
#endif
#include "../../psram_helpers.h"
#include "../../sdcard.h"
#include "feature_flags.h"

// Helpers
// Photo filename (P6/CAM-80): compact date/time base + uptime ms + a
// same-millisecond counter, so a burst or a double-tap never collides. The
// format and the counter rule now live in camera_record_naming.h (pure,
// native-tested); recordings keep their own dashed base there.
static String camPhotoTimestamp() {
    static uint32_t lastMs = 0;
    static uint16_t seq = 0;
    const uint32_t ms = millis();
    char buf[40];
    cameraPhotoBaseName(time(nullptr), ms, cameraPhotoSeq(ms, &lastMs, &seq), buf);
    return String(buf);
}

// ── Status (extended with recording + SD info) ─────────────────────
// P9: one builder for both transports — the HTTP poll and the /ws/cam push must
// carry exactly the same keys, otherwise the page has two shapes to defend.
String cameraBuildStatusJson() {
    // Fase 5: 1536 B PSRAM (was 1024) — the P4 vision block adds ~11 keys.
    // CAM-83: 2048 — the USB `resList` now carries every advertised mode
    // (e.g. "1920x1080,1280x960,1280x720,1024x768,800x600,640x480,...").
    // P10: 2560 — the instrumentation block (fbNullCount/capIntervalP95Ms/
    // memcpyUs/sdWriteMs + the wTime/fTime/dTime/oTime/cTime parity fields) sits
    // on top of the P4 vision block.
    SpiRamJsonDocument doc(2560);
    doc["ready"] = cameraIsReady();
    doc["initInProgress"] = cameraInitInProgress();
    doc["model"] = cameraGetDetectedModel();
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    // P4 has two capture sources (MIPI/CSI native vs USB-UVC): the page shows
    // the Source selector whenever this flag is present, even before any
    // camera has started (model "Not detected"). Other boards omit it, so the
    // selector stays hidden there where the option does not apply.
    doc["p4src"] = true;
    // Adaptive capabilities: the page rebuilds Resolution/FPS from these
    // instead of offering one camera's typical values. MIPI OV5647 runs a
    // single compiled-in sensor mode; USB publishes the negotiated geometry
    // (empty until the first successful start this boot).
    // Attached-camera presence for the Source selector: refreshed here (while
    // idle only, throttled inside) so the page lists MIPI/USB cameras BEFORE
    // any Start — the model field alone only exists after a successful begin.
    cameraP4DetectSources();
    doc["detMipi"] = cameraP4MipiPresent();
    doc["detUsb"] = cameraP4UsbPresent();
    if (cameraP4UsbPresent()) {
        char usbId[12];
        cameraFormatUsbId(cameraP4UsbVid(), cameraP4UsbPid(), usbId, sizeof(usbId));
        doc["usbId"] = usbId;
    } else {
        doc["usbId"] = "";
    }
    if (cameraP4IsUsb()) {
        // CAM-83: the modes the camera itself announced (largest first), so
        // the page offers 1080p instead of only the current size.
        String usbList = cameraP4UsbResList();
        if (usbList.length()) {
            doc["resList"] = usbList;
        } else {
            uint16_t aw = 0, ah = 0;
            cameraP4ActualDims(aw, ah);
            doc["resList"] = (aw > 0 && ah > 0) ? String(aw) + "x" + String(ah) : String("");
        }
    } else {
        String list = cameraP4CsiResList();
        doc["resList"] = list.length() ? list : F("800x800");
    }
    uint16_t aw = 0, ah = 0;
    cameraP4ActualDims(aw, ah);
    doc["width"] = aw;
    doc["height"] = ah;
    doc["fpsMax"] = cameraP4FpsMax();
    // Fase 4 (Tarefa 5): per-path ceiling — the page caps the fps slider at
    // fpsMaxH264 when the H.264 codec is selected, fpsMax (MJPEG) otherwise.
    doc["fpsMaxH264"] = cameraP4FpsMaxH264();
    // Fase 1 (Tarefa 5): Codec block visibility (HW encoder present).
    doc["h264Avail"] = p4H264HwAvailable() ? true : false;
    // Last H.264 step (Tarefa 5 follow-up + CAM-77): lets a device tell
    // "res rejected" from "hw_new/alloc/open failed" from "every frame failed
    // to encode" (diag becomes "enc:<code>") without a serial console.
    doc["h264Diag"] = p4H264BeginDiag();
    doc["h264EncFails"] = p4H264EncodeFails();
    doc["h264EncErr"] = p4H264LastEncodeErr();
    // CAM-108 (P4): NAL blobs actually encoded. Both this and h264EncFails
    // stay 0 when the pump never reaches the encoder — the .18 bench case.
    doc["h264Nals"] = p4H264NalCount();
    // CAM-81: why the USB source is not streaming (empty = never tried).
    doc["usbDiag"] = cameraP4UsbDiag();
    // CAM-112/P8: endpoint kind + probe/commit wLengths from the descriptor
    // walk. Same status object the page already polls; no visual change.
    doc["usbDump"] = cameraP4UsbDump();
    // CAM-84: ISP colour pipeline + the sensor format the DRIVER reports
    // (the reference for comparing our hand-built mode descriptors).
    doc["ispDiag"] = cameraP4IspDiag();
    const char* sfmt = cameraP4SensorFmt();
    if (sfmt && *sfmt) doc["sensorFmt"] = sfmt;
    // Capture-pipeline stall flag (CAM-62): 1 while no frame arrived for
    // P4_CAP_STALL_MS. Lets a snapshot 503 be diagnosed remotely instead of
    // guessing whether the sensor, the encoder or the HTTP path failed.
    doc["capStall"] = cameraP4CaptureStalledNow() ? 1 : 0;
    // CAM-90: idle park state. `camPark`=1 means the capture session is
    // stopped because nothing consumed a frame; `camIdleMs` is how long ago
    // the last frame was consumed (0 = never). Lets a remote run tell
    // "parking never engaged" from "parked / resumed" without a console.
    {
        uint32_t idleAge = 0;
        doc["camPark"] = cameraP4CaptureParkedNow(&idleAge) ? 1 : 0;
        doc["camIdleMs"] = idleAge;
    }
#endif
    doc["maxFrameSize"] = cameraDetectedMaxFrameSize();
    // P1 (sensor XCLK): `xclk` is the saved preference, `xclkActive` what the
    // driver is really clocking — they differ only between a POST and the next
    // camera start (the DVP timing is built inside esp_camera_init). On P4 both
    // are meaningless (MIPI/UVC carry their own clock) and `xclkAvail=false`
    // lets the page hide the control instead of showing a dead one.
    // P7: `fps` is the rate in use; `fpsAuto` says the stored preference is
    // "auto" (0) so the page can render "Auto (N)" instead of a number.
    doc["fps"] = (int)cameraEffectiveFps();
    doc["fpsAuto"] = (cameraGetConfig().fps == 0);
    doc["xclk"] = (int)cameraGetConfig().xclk_mhz;
    doc["xclkActive"] = (int)cameraXclkActiveMhz();
    // P2 (DMA frame buffers): how many buffers the driver owns and how many
    // fb_get() calls came back empty. Together with streamFps they are the
    // before/after proof for the 4-buffer change; psramFree shows the budget
    // the XGA+ rule (3 only above 5 MB) is applied to.
    doc["fbCount"] = (int)cameraFbCountActive();
    doc["fbNull"] = cameraFbNullCount();
    doc["psramFree"] = (uint32_t)ESP.getFreePsram();
    // P4 (refcount): driver buffers held right now. 0 idle, 1-3 while streaming
    // (latest + viewer); a rising number means a leaked reference.
    doc["fbHeld"] = (int)cameraFbHeldNow();
    // P0 diag (T5): delivery counters to localise "freeze after seconds" (no logic change).
    {
        uint32_t pubOk=0, pubDrop=0, pinOk=0, pinEmpty=0, resend=0;
        cameraDiagStats(&pubOk, &pubDrop, &pinOk, &pinEmpty, &resend);
        doc["pubOk"] = pubOk;
        doc["pubDrop"] = pubDrop;
        doc["pinOk"] = pinOk;
        doc["pinEmpty"] = pinEmpty;
        doc["resend"] = resend;
    }
    // P10: instrumentation with the same names the reference build publishes.
    // `fbNull` (P2) stays for compatibility; `fbNullCount` is the canonical name.
    doc["fbNullCount"] = cameraFbNullCount();
    doc["capIntervalP95Ms"] = cameraPumpJitterP95();
    doc["memcpyUs"] = cameraRecordCopyUs();
    doc["sdWriteMs"] = cameraRecordSdWriteMs();
    // Reference-build parity: oTime/cTime (open / header-rewrite+close), dTime
    // (motion sample), real recording fps and the busy share of the frame budget.
    doc["recOpenMs"] = cameraRecordOpenMs();
    doc["recCloseMs"] = cameraRecordCloseMs();
    doc["motionUs"] = cameraMotionSampleUs();
    {
        const uint32_t recFrames = cameraRecordFrameCount();
        const uint32_t recSecs = cameraRecordElapsedSecs();
        doc["recFpsReal"] = (cameraRecordActive() && recSecs) ? (recFrames / recSecs) : 0;
        // Busy%: the per-frame budget we can attribute (copy + motion + SD write)
        // over the frame period, capped at 100. SD writes are asynchronous, so a
        // value near 100 means the card is the limit, not that the capture stalled.
        const uint32_t intervalMs = camPumpPeriodMs(cameraEffectiveFps());
        const uint32_t perFrameUs = cameraRecordCopyUs() + cameraMotionSampleUs() +
                                    (cameraRecordSdWriteMs() * 1000UL);
        doc["busyPct"] = intervalMs ? (int)((perFrameUs / (intervalMs * 10UL)) > 100UL
                                            ? 100 : (perFrameUs / (intervalMs * 10UL)))
                                    : 0;
    }
    // P3 (dedicated capture task): cadence of the captured frames (ms). The
    // sample is taken at capture time, so network jitter is not included — it
    // is the number that shows whether the pump still inherits loop()'s jitter.
    {
        uint32_t capMean = 0, capSd = 0;
        uint8_t capN = 0;
        cameraPumpJitterStats(&capMean, &capSd, &capN);
        doc["capIntervalMs"] = capMean;
        doc["capJitterMs"] = capSd;
        doc["capIntervalN"] = (int)capN;
    }
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    doc["xclkAvail"] = false;
#else
    doc["xclkAvail"] = true;
#endif
    doc["streamFps"] = cameraStreamFps();
    doc["streamFrames"] = cameraStreamFramesSentTotal();
#if ENABLE_SDCARD==1
    doc["photoPend"] = cameraPhotoPending();
    {
        uint8_t const* lp = nullptr;
        size_t ll = 0;
        doc["photoRam"] = cameraPhotoLastJson(&lp, &ll) ? true : false;
    }
#endif
#if ENABLE_SDCARD==1
    // PSRAM shock-absorber health: bytes currently ringed + lifetime drops.
    // A growing `psramBuf` with `psramDrop` > 0 means the card cannot keep up
    // (or is dead) — capture keeps its own pace regardless.
    {
        uint32_t ringUsed = 0, ringDrop = 0;
        cameraRecordRingStats(&ringUsed, &ringDrop);
        doc["psramBuf"] = ringUsed;
        doc["psramDrop"] = ringDrop;
    }
#endif
    doc["streamClients"] = cameraStreamClients();
    doc["freeHeap"] = (uint32_t)ESP.getFreeHeap();
    doc["minHeap"] = (uint32_t)ESP.getMinFreeHeap();
    doc["maxAlloc"] = (uint32_t)ESP.getMaxAllocHeap();
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4 != 1
    doc["boardTemp"] = temperatureRead();
#endif
    doc["recording"] = cameraRecordActive();
    if (cameraRecordActive()) {
        doc["recElapsed"] = cameraRecordElapsedSecs();
        doc["recFrames"] = cameraRecordFrameCount();
        doc["recPath"] = cameraRecordPath();
        doc["recCodec"] = cameraRecordIsH264() ? 1 : 0;  // Fase 1: .264 vs AVI
        // Fase 2: H.264 container (0=raw `.264`, 1=H.264-in-AVI).
        doc["recContainer"] = cameraRecordContainer();
    }
#if ENABLE_SDCARD==1
    if (sdcardShouldUseSD()) {
        uint64_t total = sdcardTotalBytes();
        uint64_t used = sdcardUsedBytes();
        if (total > 0) {
            doc["sdTotal"] = (uint32_t)(total >> 20);
            doc["sdUsed"] = (uint32_t)(used >> 20);
            doc["sdFree"] = (uint32_t)((total - used) >> 20);
        }
    }
#endif
    doc["streamCache"] = cameraStreamIsActive();
    doc["sustainVideo"] = "/sustain?video=1";
    doc["sustainSrt"] = "/sustain?srt=1";
#if ENABLE_CAMERA_RTSP==1
    doc["rtspPort"] = CAM_RTSP_DEFAULT_PORT;
    doc["rtspUrl"] = String(F("rtsp://")) + getCurrentNetworkIPString() + ":" + String(CAM_RTSP_DEFAULT_PORT) + "/stream";
#endif
    doc["motion"] = cameraMotionActive();
    doc["motionScore"] = cameraMotionScore();
    doc["motionEvents"] = cameraMotionEventCount();
    doc["timelapseActive"] = cameraTimelapseActive();
    if (cameraTimelapseActive()) {
        doc["timelapseNextInSecs"] = cameraTimelapseNextInSecs();
        doc["timelapseLast"] = cameraTimelapseLastPath();
    }
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    // Fase 5 (Tarefa 5): vision foundation block (P4-only; flat keys keep the
    // doc small — nested `motion{}` precedent not repeated here).
    {
        CameraConfig vcfg = cameraGetConfig();
        doc["visMode"] = vcfg.vision_mode;
        doc["visThresh"] = vcfg.vision_thresh;
        doc["visModel"] = p4VisionModelPresent() ? true : false;
        if (p4VisionModelPresent()) doc["visModelSize"] = p4VisionModelSize();
        doc["visOk"] = p4VisionOk();
        doc["visNok"] = p4VisionNok();
        doc["visLast"] = p4VisionLast();
        doc["visFpsX10"] = p4VisionInferFpsX10();
        doc["visPpa"] = p4VisionPpaReady() ? true : false;
        doc["visBurstLeft"] = p4VisionBurstLeft();
    }
#endif
    // NOTE: a zero-heap slot here (stack buffer referenced past handler
    // return) is a use-after-free: beginResponse(ptr) builds AsyncProgmem-
    // Response which never copies. So serialize into a normal String — the
    // Async layer copies it into its own response object (safe).
    String body;
    body.reserve((size_t)doc.memoryUsage() * 2 + 64);  // avoid realloc churn on the poll
    serializeJson(doc, body);
    return body;
}

void handleCameraStatusGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    res.sendJson(cameraBuildStatusJson());
}

// ── Start camera ─────────────────────────────────────────────────
void handleCameraStartPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    if (cameraIsReady()) { cameraStart(); res.sendJson(F("{\"success\":true,\"message\":\"Camera active\"}")); return; }
    if (cameraInitInProgress()) { res.sendJson(F("{\"success\":true,\"message\":\"Camera startup in progress\"}")); return; }
    if (!cameraBeginAsync(0)) { res.sendJson(F("{\"success\":false,\"message\":\"Failed to schedule camera startup\"}")); return; }
    res.sendJson(F("{\"success\":true,\"message\":\"Camera startup requested\"}"));
}

// ── Stop camera ──────────────────────────────────────────────────
void handleCameraStopPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    cameraStop();
    cameraStreamResetClients();
    cameraRtspStopAll();
    res.sendJson(F("{\"success\":true,\"message\":\"Camera stopped\"}"));
}

// ── Snapshot JPEG from stream cache (PSRAM, zero heap) ────────────
void handleCameraSnapshotGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    if (!cameraIsReady()) { res.send(503, F("text/plain"), F("Camera not ready")); return; }
    // A direct capture inside a motion grayscale window would return a 96x96
    // grayscale thumbnail instead of JPEG. Wait briefly for sensor restore
    // (no-op when streaming: motion sampling is paused there).
    for (uint8_t w = 0; w < 20 && cameraMotionSamplingActive(); w++) delay(20);

    // Single pump: serve from the loop pre-capture when live, one direct
    // capture when idle, refuse inside motion grayscale windows.
    // Never auto-starts the stream (that leaked s_streamActive forever).
    uint8_t* img = nullptr;
    size_t len = 0;
    if (!cameraGrabFileFrame(&img, &len, 600)) {
        if (cameraMotionSamplingActive()) { res.send(503, F("text/plain"), F("Sampling, retry")); return; }
        res.send(503, F("text/plain"), F("Capture failed")); return;
    }
    res.code = 200; res.contentType = F("image/jpeg"); res.isBinary = true;
    res.binaryData = img; res.binaryLen = len;
    res.freeFn = [](const uint8_t* p) { free(const_cast<uint8_t*>(p)); };
}

// ── Get full camera config as JSON ────────────────────────────────
void handleCameraConfigGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    CameraConfig cfg = cameraGetConfig();
    // Fase 5: 1664 B PSRAM (was 1536) — streamProfile keys + motion headroom.
    SpiRamJsonDocument doc(1664);
    doc["framesize"]   = (int)cfg.framesize;
    doc["quality"]     = cfg.quality;
    doc["fps"]         = cfg.fps;              // stored preference: 0 = auto (P7)
    doc["fpsAuto"]     = (cfg.fps == 0);
    doc["fpsEffective"] = (int)cameraEffectiveFps();
    doc["brightness"]  = cfg.brightness;
    doc["contrast"]    = cfg.contrast;
    doc["saturation"]  = cfg.saturation;
    doc["hmirror"]     = cfg.hmirror;
    doc["vflip"]       = cfg.vflip;
    doc["gainceiling"] = cfg.gainceiling;
    doc["awb"]         = cfg.awb;
    doc["aec"]         = cfg.aec;
    doc["agc"]         = cfg.agc;
    doc["lenc"]        = cfg.lenc;
    doc["special_effect"] = cfg.special_effect;
    doc["wb_mode"]        = cfg.wb_mode;
    doc["aec_value"]      = cfg.aec_value;
    doc["aec2"]           = cfg.aec2;
    doc["agc_gain"]       = cfg.agc_gain;
    doc["ae_level"]       = cfg.ae_level;
    doc["dashcam_mins"]   = cfg.dashcam_mins;
    doc["timelapse_secs"] = cfg.timelapse_secs;
    doc["auto_mode"]      = cfg.auto_mode;
    doc["lamp"]           = cfg.lamp;
    doc["lampAvail"]      = cameraLampAvailable();
    // P1: sensor clock preference + where it applies (P4: nowhere).
    doc["xclk"]           = cfg.xclk_mhz;
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    doc["xclkAvail"]      = false;
#else
    doc["xclkAvail"]      = true;
    doc["xclkActive"]     = cameraXclkActiveMhz();
#endif
    // P2 item4: explicit stream profile selector + its bundle name.
    doc["streamProfile"]     = cfg.stream_profile;
    doc["streamProfileName"] = cameraStreamProfileName(cfg.stream_profile);
    doc["source"]         = cfg.source;
    // Fase 1 (Tarefa 5, P4_CAM only): codec select + bitrate; h264Avail tells
    // the Rec tab whether the Codec block applies (P4 MIPI + HW encoder).
    // Fase 2: container select (raw `.264` vs H.264-in-AVI).
    doc["rec_codec"]      = cfg.rec_codec;
    doc["h264_bitrate"]   = cfg.h264_bitrate;
    doc["h264_container"] = cfg.h264_container;
    // Fase 5 (Tarefa 5, P4_CAM only): vision foundation.
    doc["vision_mode"]    = cfg.vision_mode;
    doc["vision_thresh"]  = cfg.vision_thresh;
    doc["vision_burst_n"] = cfg.vision_burst_n;
    doc["vision_burst_label"] = cfg.vision_burst_label;
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    doc["h264Avail"] = p4H264HwAvailable() ? true : false;
#else
    doc["h264Avail"] = false;
#endif
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    doc["p4_res_w"] = cfg.p4_res_w;
    doc["p4_res_h"] = cfg.p4_res_h;
    if (cfg.source == CAM_P4_SRC_MIPI) {
        uint16_t enumW = 0, enumH = 0, rw = 0, rh = 0;
        cameraSensorFrameSizeDims((uint8_t)cfg.framesize, enumW, enumH);
        // Match the backend's safe fallback instead of presenting an enum
        // size (e.g. 1280x720) that is not an OV5647 sensor mode.
        cameraResolveP4OutputDims(cfg.p4_res_w, cfg.p4_res_h, enumW, enumH, &rw, &rh);
        doc["p4_resolution"] = String(rw) + "x" + String(rh);
    }
#endif
    // Feature-availability flag (mirrors the lampAvail pattern): the page
    // hides the "Email alert" motion action when SMTP is compiled out.
    doc["motionEmailAvail"] = (ENABLE_SMTP==1);
    JsonObject m = doc.createNestedObject("motion");
    m["enabled"]          = cfg.motion.enabled;
    m["sensitivity"]      = cfg.motion.sensitivity;
    m["confirm_frames"]   = cfg.motion.confirm_frames;
    m["stop_frames"]      = cfg.motion.stop_frames;
    m["post_record_secs"] = cfg.motion.post_record_secs;
    m["action"]           = cfg.motion.action;
    m["cooldown_secs"]    = cfg.motion.cooldown_secs;
    m["lamp_auto"]        = cfg.motion.lamp_auto;
    m["total_events"]     = cfg.motion.total_events;
    m["roi_x"] = cfg.motion.roi_x; m["roi_y"] = cfg.motion.roi_y;
    m["roi_w"] = cfg.motion.roi_w; m["roi_h"] = cfg.motion.roi_h;
    // NOTE: a zero-heap slot here (stack buffer referenced past handler
    // return) is a use-after-free: beginResponse(ptr) builds AsyncProgmem-
    // Response which never copies. So serialize into a normal String — the
    // Async layer copies it into its own response object (safe).
    String body; serializeJson(doc, body);
    res.sendJson(body);
}

// ── Update camera config from form-encoded or JSON body ───────────
void handleCameraConfigPost(HttpRequest& req, HttpResponse& res) {
    const bool isJson = req.contentType.indexOf("json") >= 0 || req.body.startsWith("{");
    StaticJsonDocument<768> jdoc;
    if (isJson) {
        if (deserializeJson(jdoc, req.body) != DeserializationError::Ok) {
            res.sendJson(F("{\"success\":false,\"message\":\"Invalid JSON body\"}"));
            return;
        }
    }
    auto jsonScalar = [&](JsonVariant v) -> String {
        if (v.isNull()) return String();
        if (v.is<bool>()) return v.as<bool>() ? String("1") : String("0");
        if (v.is<signed char>()) return String((int)v.as<signed char>());
        if (v.is<unsigned char>()) return String((int)v.as<unsigned char>());
        if (v.is<int>()) return String(v.as<int>());
        if (v.is<unsigned int>()) return String((long)v.as<unsigned int>());
        if (v.is<long>()) return String((long)v.as<long>());
        if (v.is<unsigned long>()) return String((long)v.as<unsigned long>());
        if (v.is<float>()) return String(v.as<float>());
        if (v.is<double>()) return String((float)v.as<double>());
        const char* s = v.as<const char*>();
        return s ? String(s) : String();
    };
    auto jsonVal = [&](const char* k) -> String {
        String fk(k);
        JsonVariant v;
        if (fk.startsWith("motion_")) {
            JsonObject mo = jdoc["motion"].as<JsonObject>();
            if (mo.isNull()) return String();
            v = mo[fk.c_str() + 7];
        } else {
            v = jdoc[k];
        }
        return jsonScalar(v);
    };
    auto val = [&](const char* k) -> String {
        if (isJson) return jsonVal(k);
        String p = String(k) + "=";
        int s = 0, e = req.body.indexOf('&', s);
        while (e >= 0 || s < (int)req.body.length()) {
            String pair = (e >= 0) ? req.body.substring(s, e) : req.body.substring(s);
            if (pair.startsWith(p)) {
                String v = pair.substring(p.length());
                v.replace('+', ' ');  // form-encoded space
                return v;
            }
            if (e < 0) break;
            s = e + 1; e = req.body.indexOf('&', s);
        }
        return String();
    };
    auto truthy = [&](const char* k) -> bool { String v = val(k); v.toLowerCase(); return v == "1" || v == "true" || v == "on"; };
    auto intval = [&](const char* k, int def) -> int { String v = val(k); return v.length() ? v.toInt() : def; };
    // Direct-API hardening: the page constrains ranges, but raw POSTs can send
    // anything (e.g. quality=200 → uint8 wrap → sensor garbage). Clamp centrally.
    auto clampI = [&](int v, int lo, int hi) -> int { return v < lo ? lo : (v > hi ? hi : v); };

    CameraConfig cfg = cameraGetConfig();
    bool changed = false;

    // P2 item4: high-fps streaming profile (S3/Cam-M). Selecting it applies the
    // shared preset bundle (QQVGA/q14/15fps/XCLK16) atomically; explicit
    // framesize/quality/fps/xclk fields later in the same body override it and
    // return the profile to standard so the stored label never lies.
#if !defined(TARGET_BOARD_P4) || TARGET_BOARD_P4 != 1
    if (val("stream_profile").length()) {
        const int sp = intval("stream_profile", (int)cfg.stream_profile);
        if (cameraStreamProfileValid(sp)) {
            cfg.stream_profile = (uint8_t)sp;
            if (cfg.stream_profile == CAM_STREAM_PROFILE_HIGH_FPS) {
                const CamStreamProfilePreset pr = cameraStreamProfilePreset(cfg.stream_profile);
                cfg.framesize = (framesize_t)pr.framesize;
                cfg.quality   = pr.quality;
                cfg.fps       = pr.fps;
                cfg.xclk_mhz  = pr.xclk_mhz;
            }
            changed = true;
        }
    }
#endif

    if (val("framesize").length())  { int fs = intval("framesize", cfg.framesize); if (fs >= 0 && fs <= (int)FRAMESIZE_5MP) { cfg.framesize = (framesize_t)fs; changed = true; } }
    if (val("quality").length())    { cfg.quality = (uint8_t)clampI(intval("quality", cfg.quality), 0, 63); changed = true; }
    // P7: fps 0 = auto (follow the mode). 1-30 stays an explicit choice.
    if (val("fps").length())        { cfg.fps = (uint8_t)clampI(intval("fps", cfg.fps), 0, 30); changed = true; }
    if (val("brightness").length()) { cfg.brightness = (int8_t)clampI(intval("brightness", cfg.brightness), -2, 2); changed = true; }
    if (val("contrast").length())   { cfg.contrast = (int8_t)clampI(intval("contrast", cfg.contrast), -2, 2); changed = true; }
    if (val("saturation").length()) { cfg.saturation = (int8_t)clampI(intval("saturation", cfg.saturation), -2, 2); changed = true; }
    if (val("dashcam_mins").length())   { cfg.dashcam_mins = (uint8_t)clampI(intval("dashcam_mins", cfg.dashcam_mins), 0, 120); changed = true; }
    if (val("timelapse_secs").length()) { cfg.timelapse_secs = (uint16_t)clampI(intval("timelapse_secs", cfg.timelapse_secs), 0, 3600); changed = true; }
    if (val("auto_mode").length())      { cfg.auto_mode = (uint8_t)clampI(intval("auto_mode", cfg.auto_mode), 0, 4); changed = true; }
    if (val("lamp").length())           { cfg.lamp = (uint8_t)clampI(intval("lamp", cfg.lamp), 0, 15); changed = true; }
    // P1: sensor XCLK — only the proven steps (10/16/20) are accepted; every
    // other value resolves to the safe default instead of clocking the sensor
    // at an unknown rate. Applies on the next camera start (see
    // cameraApplyConfig) and is a persisted no-op on P4.
    if (val("xclk").length())           { cfg.xclk_mhz = cameraXclkClampMhz(intval("xclk", cfg.xclk_mhz)); changed = true; }
    // A manual tweak of a profile-owned field turns the selection into standard
    // (custom values), unless the body only selected a profile.
    if ((val("framesize").length() || val("quality").length() || val("fps").length() || val("xclk").length()) &&
        cfg.stream_profile != CAM_STREAM_PROFILE_STANDARD) {
        cfg.stream_profile = CAM_STREAM_PROFILE_STANDARD;
        changed = true;
    }
    if (val("source").length())         { cfg.source = (uint8_t)clampI(intval("source", cfg.source), 0, 1); changed = true; }
    // Fase 1 (Tarefa 5): codec select (MJPEG default; H.264 opt-in, P4-only)
    // + bitrate 1000–8000 kbps. Off-P4 any H.264 ask folds to MJPEG.
    if (val("rec_codec").length()) {
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
        cfg.rec_codec = cameraH264CodecClamp(intval("rec_codec", cfg.rec_codec));
#else
        cfg.rec_codec = CAM_REC_CODEC_MJPEG;
#endif
        changed = true;
    }
    if (val("h264_bitrate").length()) {
        cfg.h264_bitrate = (uint16_t)cameraH264BitrateClampKbps(intval("h264_bitrate", cfg.h264_bitrate));
        changed = true;
    }
    // Fase 2: container (raw `.264` default; AVI opt-in, P4-only).
    if (val("h264_container").length()) {
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
        cfg.h264_container = cameraH264ContainerClamp(intval("h264_container", cfg.h264_container));
#else
        cfg.h264_container = CAM_H264_CONT_RAW;
#endif
        changed = true;
    }
    // Fase 5 (Tarefa 5): vision foundation (mode P4-only, rest clamped all boards).
    if (val("vision_mode").length()) {
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
        cfg.vision_mode = cameraVisionModeClamp(intval("vision_mode", cfg.vision_mode));
#else
        cfg.vision_mode = CAM_VISION_OFF;
#endif
        changed = true;
    }
    if (val("vision_thresh").length()) {
        cfg.vision_thresh = cameraVisionThreshClamp(intval("vision_thresh", cfg.vision_thresh));
        changed = true;
    }
    if (val("vision_burst_n").length()) {
        cfg.vision_burst_n = cameraVisionBurstClamp(intval("vision_burst_n", cfg.vision_burst_n));
        changed = true;
    }
    if (val("vision_burst_label").length()) {
        String bl = val("vision_burst_label");
        if (bl.length() > CAM_VISION_LABEL_MAX) bl = bl.substring(0, CAM_VISION_LABEL_MAX);
        snprintf(cfg.vision_burst_label, sizeof(cfg.vision_burst_label), "%s", bl.c_str());
        changed = true;
    }
    if (val("resolution").length()) {
        // P4 MIPI "WxH" selector: validate against the sensor mode table
        // before persisting (ACK enforcement happens at apply/boot time).
        String rv = val("resolution");
        uint16_t rw = 0, rh = 0;
        bool ok = cameraParseResolution(rv.c_str(), &rw, &rh) == 1;
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
        // CAM-83: the USB source picks from ITS OWN advertised modes (the CSI
        // table does not apply); the size takes effect on the next Start.
        const bool usbSrc = (cfg.source == CAM_P4_SRC_USB);
        if (ok && usbSrc && cameraP4UsbModeUsable(rw, rh)) {
            cfg.p4_res_w = rw; cfg.p4_res_h = rh; changed = true;
        } else if (ok && !usbSrc && cameraP4ValidCsiMode(rw, rh)) {
            cfg.p4_res_w = rw; cfg.p4_res_h = rh; changed = true;
        } else if (ok && !usbSrc && cameraValidResolution(rw, rh)) {
            // CAM-78: a real sensor mode the pipeline cannot run (720p stalls,
            // 1080p fails init). Say so instead of silently "No changes".
            char buf[176];
            snprintf(buf, sizeof(buf),
                     "{\"success\":false,\"message\":\"%ux%u is not usable on this sensor "
                     "(pipeline stalls) - pick another mode\"}", (unsigned)rw, (unsigned)rh);
            res.sendJson(String(buf));
            return;
        }
#else
        (void)ok;
#endif
    }
    if (val("hmirror").length())    { cfg.hmirror = truthy("hmirror"); changed = true; }
    if (val("vflip").length())      { cfg.vflip = truthy("vflip"); changed = true; }
    if (val("awb").length())        { cfg.awb = truthy("awb"); changed = true; }
    if (val("aec").length())        { cfg.aec = truthy("aec"); changed = true; }
    if (val("agc").length())        { cfg.agc = truthy("agc"); changed = true; }
    if (val("lenc").length())       { cfg.lenc = truthy("lenc"); changed = true; }
    if (val("gainceiling").length()) { cfg.gainceiling = (uint8_t)clampI(intval("gainceiling", cfg.gainceiling), 0, 6); changed = true; }
    if (val("special_effect").length()) { cfg.special_effect = (int8_t)clampI(intval("special_effect", cfg.special_effect), 0, 6); changed = true; }
    if (val("wb_mode").length())        { cfg.wb_mode = (uint8_t)clampI(intval("wb_mode", cfg.wb_mode), 0, 4); changed = true; }
    if (val("aec_value").length())      { cfg.aec_value = (uint16_t)clampI(intval("aec_value", cfg.aec_value), 0, 1200); changed = true; }
    if (val("aec2").length())           { cfg.aec2 = truthy("aec2"); changed = true; }
    if (val("agc_gain").length())       { cfg.agc_gain = (uint8_t)clampI(intval("agc_gain", cfg.agc_gain), 0, 30); changed = true; }
    if (val("ae_level").length())       { cfg.ae_level = (int8_t)clampI(intval("ae_level", cfg.ae_level), -2, 2); changed = true; }

    // Motion sub-fields
    auto& mc = cfg.motion;
    if (val("motion_enabled").length())  { mc.enabled = truthy("motion_enabled"); changed = true; }
    if (val("motion_sensitivity").length()) { mc.sensitivity = (uint8_t)clampI(intval("motion_sensitivity", mc.sensitivity), 1, 100); changed = true; }
    if (val("motion_confirm_frames").length()) { mc.confirm_frames = (uint8_t)clampI(intval("motion_confirm_frames", mc.confirm_frames), 1, 20); changed = true; }
    if (val("motion_stop_frames").length())    { mc.stop_frames = (uint8_t)clampI(intval("motion_stop_frames", mc.stop_frames), 2, 30); changed = true; }
    if (val("motion_post_record_secs").length()) { mc.post_record_secs = (uint8_t)clampI(intval("motion_post_record_secs", mc.post_record_secs), 0, 30); changed = true; }
#if ENABLE_SMTP==1
    if (val("motion_action").length())          { mc.action = (uint8_t)clampI(intval("motion_action", mc.action), 0, 2); changed = true; }
#else
    // No email in this build: "Email alert" (2) is not offered by the UI.
    // Clamp a legacy stored 2 down to Snap photo (1) so old configs stay valid.
    if (val("motion_action").length())          { mc.action = (uint8_t)clampI(intval("motion_action", mc.action), 0, 1); changed = true; }
#endif
    if (val("motion_cooldown_secs").length())   { mc.cooldown_secs = (uint16_t)clampI(intval("motion_cooldown_secs", mc.cooldown_secs), 0, 600); changed = true; }
    if (val("motion_lamp_auto").length())       { mc.lamp_auto = truthy("motion_lamp_auto"); changed = true; }
    if (val("motion_roi_x").length()) { mc.roi_x = (uint8_t)clampI(intval("motion_roi_x", mc.roi_x), 0, 39); changed = true; }
    if (val("motion_roi_y").length()) { mc.roi_y = (uint8_t)clampI(intval("motion_roi_y", mc.roi_y), 0, 29); changed = true; }
    if (val("motion_roi_w").length()) { mc.roi_w = (uint8_t)clampI(intval("motion_roi_w", mc.roi_w), 0, 40); changed = true; }
    if (val("motion_roi_h").length()) { mc.roi_h = (uint8_t)clampI(intval("motion_roi_h", mc.roi_h), 0, 30); changed = true; }

    // Explicit engine-off wins over auto_mode: cameraArmAutoMode() would
    // otherwise resurrect the engine on EVERY apply (e.g. unchecking motion
    // with Boot mode=Motion silently re-enables it). Demoting auto_mode keeps
    // UI and boot behavior consistent: what you see is what boots.
    // Precedence: an explicitly (re)selected non-zero auto_mode in the SAME
    // request wins over an engine-off (mode choice is the stronger signal).
    bool autoTouched = val("auto_mode").length() > 0;
    if ((!autoTouched || cfg.auto_mode == 0)) {
        if (val("motion_enabled").length() && !mc.enabled && cfg.auto_mode == 3) cfg.auto_mode = 0;
        if (val("dashcam_mins").length() && cfg.dashcam_mins == 0 && cfg.auto_mode == 2) cfg.auto_mode = 0;
        if (val("timelapse_secs").length() && cfg.timelapse_secs == 0 && cfg.auto_mode == 4) cfg.auto_mode = 0;
    }

    if (!changed) { res.sendJson(F("{\"success\":true,\"message\":\"No changes\"}")); return; }

    bool ok = cameraApplyConfig(cfg);
    if (!ok) {
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
        // Say why when it is the known case: 2592x1944 is offered as
        // stills-only and the sensor has no register profile for it yet, so
        // the mode switch is refused by design. Anything else keeps the
        // generic message.
        if (cfg.source == 0 && cfg.p4_res_w == 2592 && cfg.p4_res_h == 1944) {
            res.sendJson(F("{\"success\":false,\"message\":\"5MP stills need a sensor profile - not available yet\"}"));
            return;
        }
#endif
        res.sendJson(F("{\"success\":false,\"message\":\"Config apply failed\"}"));
        return;
    }

    // cameraApplyConfig() already persisted the (framesize/fps-clamped) config
    // and propagated motion config; no second save here (re-saving `cfg` would
    // overwrite the clamped framesize/fps with the raw requested values).

    res.sendJson(F("{\"success\":true}"));
}

// ── Last photo from RAM ────────────────────────────────────────────
// Serves the most recent capture straight from PSRAM: viewable even while
// its SD save is still queued, or when the card is dead. 404 when empty.
void handleCameraLastPhotoGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    uint8_t const* data = nullptr;
    size_t len = 0;
    if (!cameraPhotoLastJson(&data, &len) || !data || !len) {
        res.send(404, F("text/plain"), F("No photo in RAM"));
        return;
    }
    // Serve a copy: the RAM original may be replaced (freed) by the next
    // photo while a slow client is still downloading. The response frees it.
    uint8_t* copy = (uint8_t*)(psramFound() ? ps_malloc(len) : malloc(len));
    if (!copy) { res.send(503, F("text/plain"), F("Out of memory")); return; }
    memcpy(copy, data, len);
    res.code = 200; res.contentType = F("image/jpeg"); res.isBinary = true;
    res.binaryData = copy; res.binaryLen = len;
    res.freeFn = [](const uint8_t* p) { free(const_cast<uint8_t*>(p)); };
}

// ── Capture photo to SD ──────────────────────────────────────────
void handleCameraPhotoPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    if (!cameraIsReady()) { res.sendJson(F("{\"success\":false,\"message\":\"Camera not ready\"}")); return; }
    // Same grayscale-window hazard as snapshot (see above): wait for restore.
    for (uint8_t w = 0; w < 20 && cameraMotionSamplingActive(); w++) delay(20);
    // Single pump (see snapshot): cache when live, direct when idle.
    uint8_t* img = nullptr;
    size_t imgLen = 0;
    if (!cameraGrabFileFrame(&img, &imgLen, 600)) {
        res.sendJson(cameraMotionSamplingActive()
            ? F("{\"success\":false,\"message\":\"Sampling, retry\"}")
            : F("{\"success\":false,\"message\":\"Capture failed\"}"));
        return;
    }

#if ENABLE_SDCARD==1
    String ts = camPhotoTimestamp();  // CAM-80: sub-second unique name
    String folder = String(CAM_REC_ROOT) + "/PHOTOS";
    String path = folder + "/" + ts + ".jpg";
    // Fast path: the grab already returned an owned copy, so answer now and
    // let the tick saver do the SD write (the old code blocked the HTTP task
    // on the SD lock + write). Falls back to synchronous below when busy.
    cameraPhotoRemember(img, imgLen);
    if (cameraPhotoSubmit(img, imgLen, path)) {
        char buf[300]; snprintf(buf, sizeof(buf), "{\"success\":true,\"filename\":\"%s\"}", path.c_str());
        res.sendJson(String(buf));
        return;
    }
    // Slots busy: synchronous legacy write (slow but never loses the photo).
    // Serialise SD access with the loop-task scan and other SD consumers.
    extern bool acquireSDAccess(const char* owner, uint32_t timeoutMs);
    extern void releaseSDAccess();
    // Short SD lock: never stall the HTTP task for 8s when the SD is busy
    // with rotation/scans — fail fast so the web UI stays responsive.
    bool sdLocked = acquireSDAccess("camera-photo", 2000UL);
    if (!sdLocked) {
        free(img);
        res.sendJson(F("{\"success\":false,\"message\":\"SD busy\"}"));
        return;
    }
    if (!SD_MMC.exists(CAM_REC_ROOT))  SD_MMC.mkdir(CAM_REC_ROOT);
    if (!SD_MMC.exists(folder.c_str())) SD_MMC.mkdir(folder.c_str());
    File f = SD_MMC.open(path.c_str(), FILE_WRITE);
    if (!f) {
        releaseSDAccess();
        free(img);
        res.sendJson(F("{\"success\":false,\"message\":\"SD write failed\"}"));
        return;
    }
    f.write(img, imgLen);
    f.close();
    storNoteSdWrite(imgLen);
    releaseSDAccess();
    free(img);
    char buf[300]; snprintf(buf, sizeof(buf), "{\"success\":true,\"filename\":\"%s\"}", path.c_str());
    res.sendJson(String(buf));
#else
    free(img);
    res.sendJson(F("{\"success\":false,\"message\":\"SD card not available\"}"));
#endif
}

// ── Recording status ─────────────────────────────────────────────
void handleCameraRecordingStatusGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    SpiRamJsonDocument doc(256);
    doc["active"] = cameraRecordActive();
    if (cameraRecordActive()) {
        doc["elapsed"] = cameraRecordElapsedSecs();
        doc["frames"]  = cameraRecordFrameCount();
        doc["path"]    = cameraRecordPath();
    }
    // NOTE: a zero-heap slot here (stack buffer referenced past handler
    // return) is a use-after-free: beginResponse(ptr) builds AsyncProgmem-
    // Response which never copies. So serialize into a normal String — the
    // Async layer copies it into its own response object (safe).
    String body; serializeJson(doc, body);
    res.sendJson(body);
}

// ── Start recording ──────────────────────────────────────────────
void handleCameraRecordingStartPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    if (!cameraIsReady()) { res.sendJson(F("{\"success\":false,\"message\":\"Camera not ready\"}")); return; }
    if (cameraRecordActive()) { res.sendJson(F("{\"success\":false,\"message\":\"Already recording\"}")); return; }
    CameraConfig cfg = cameraGetConfig();
    // Clamp fps to the stable budget for this resolution so the AVI header
    // duration matches what the sensor can actually deliver.
    uint8_t recFps = cameraClampFps(cfg.framesize, cameraEffectiveFps());
    uint16_t w, h;
    cameraGetOutputDimensions(w, h);
    CameraRecordStartResult cause = CAM_REC_OK;
    // Fase 4 (Tarefa 5): H.264 runs its own ceiling (sensor rate, up to 30 —
    // POST already clamped cfg.fps to 1–30), not the MJPEG stable budget.
    // cameraClampFps() stays for the MJPEG/AVI path below.
    if (cfg.rec_codec == CAM_REC_CODEC_H264) {
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
        if (cfg.source != CAM_P4_SRC_MIPI) {
            res.sendJson(F("{\"success\":false,\"message\":\"H.264 needs the P4 MIPI source\"}"));
            return;
        }
        uint8_t h264Fps = cameraH264FpsClamp(cameraEffectiveFps());
        if (!cameraRecordStartH264(h264Fps, cfg.framesize, w, h, cfg.h264_bitrate,
                                   cfg.h264_container, "M", &cause)) {
            String body = F("{\"success\":false,\"message\":\"");
            body += cameraRecordStartCauseMessage(cause);
            body += F("\"}");
            res.sendJson(body);
            return;
        }
        res.sendJson(F("{\"success\":true,\"message\":\"H.264 recording started\"}"));
        return;
#else
        res.sendJson(F("{\"success\":false,\"message\":\"H.264 needs the P4 MIPI source\"}"));
        return;
#endif
    }
    if (!cameraRecordStartEx(recFps, cfg.framesize, w, h, "M", &cause)) {
        String body = F("{\"success\":false,\"message\":\"");
        body += cameraRecordStartCauseMessage(cause);
        body += F("\"}");
        res.sendJson(body);
        return;
    }
    res.sendJson(F("{\"success\":true,\"message\":\"Recording started\"}"));
}

// ── Stop recording ───────────────────────────────────────────────
void handleCameraRecordingStopPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    if (!cameraRecordActive()) { res.sendJson(F("{\"success\":false,\"message\":\"Not recording\"}")); return; }
    uint32_t frames = cameraRecordFrameCount();
    uint32_t elapsed = cameraRecordElapsedSecs();
    bool ok = cameraRecordFinish();
    if (!ok) { res.sendJson(F("{\"success\":false,\"message\":\"Stop failed\"}")); return; }
    // Path AFTER finish: finish renames to ..._<DUR>s_<TAG>.avi.
    String path = cameraRecordPath();
    char buf[300]; snprintf(buf, sizeof(buf), "{\"success\":true,\"frames\":%u,\"elapsed\":%u,\"path\":\"%s\"}", frames, elapsed, path.c_str());
    res.sendJson(String(buf));
}

// ── Recording file list (newest first, capped for <4KB responses) ──
void handleCameraFilesGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
#if ENABLE_SDCARD==1
    extern bool acquireSDAccess(const char* owner, uint32_t timeoutMs);
    extern void releaseSDAccess();
    if (!sdcardShouldUseSD()) { res.sendJson(F("{\"files\":[]}")); return; }
    if (!acquireSDAccess("camera-files", 2000UL)) {
        res.sendJson(F("{\"success\":false,\"message\":\"SD busy\"}")); return;
    }
    // Collect day folders, walk each for video files (cap total).
    String out = F("{\"files\":[");
    bool first = true;
    int count = 0;
    const int kMaxFiles = 40;
    File root = SD_MMC.open(CAM_REC_ROOT);
    if (root && root.isDirectory()) {
        // Two passes: gather day dir names, then files. Day dirs sort
        // lexicographically = chronological (YYYYMMDD).
        File day = root.openNextFile();
        while (day && count < kMaxFiles) {
            String dayName = String(day.name());
            bool isDir = day.isDirectory();
            day.close();
            if (isDir) {
                String dayPath = String(CAM_REC_ROOT) + "/" + dayName;
                // Strip any leading dir prefix the FS layer may include.
                if (dayPath.startsWith("//")) dayPath = dayPath.substring(1);
                File df = SD_MMC.open(dayPath.c_str());
                if (df && df.isDirectory()) {
                    File f = df.openNextFile();
                    while (f && count < kMaxFiles) {
                        String fn = String(f.name());
                        size_t fsz = f.size();
                        bool isF = !f.isDirectory();
                        f.close();
                        // Both containers: MJPEG .avi and raw H.264 .264.
                        if (isF && (fn.endsWith(".avi") || fn.endsWith(".264"))) {
                            String full = dayPath + "/" + fn;
                            // f.name() may already carry the path; normalise.
                            if (fn.startsWith("/")) full = fn;
                            if (!first) out += ',';
                            first = false;
                            out += F("{\"n\":\"");
                            out += full;
                            out += F("\",\"s\":");
                            out += String((unsigned long)fsz);
                            out += '}';
                            count++;
                        }
                        if (count < kMaxFiles) f = df.openNextFile();
                    }
                    df.close();
                }
            }
            if (count < kMaxFiles) day = root.openNextFile();
        }
        root.close();
    }
    releaseSDAccess();
    out += F("]}");
    res.sendJson(out);
#else
    res.sendJson(F("{\"files\":[]}"));
#endif
}

// ── Delete one recording file ────────────────────────────────────
static bool camPathGuard(const String& p) {
    if (!p.startsWith(String(CAM_REC_ROOT) + "/")) return false;
    if (p.indexOf("..") >= 0) return false;
    if (p.length() > 128) return false;
    return true;
}

void handleCameraDeletePost(HttpRequest& req, HttpResponse& res) {
#if ENABLE_SDCARD==1
    extern bool acquireSDAccess(const char* owner, uint32_t timeoutMs);
    extern void releaseSDAccess();
    String file;
    {
        String p = String("file=");
        int s = req.body.indexOf(p);
        if (s >= 0) {
            int e = req.body.indexOf('&', s);
            file = (e >= 0) ? req.body.substring(s + p.length(), e)
                            : req.body.substring(s + p.length());
        }
    }
    // Minimal URL-decoding for %2F (query strings arrive encoded via JS).
    file.replace("%2F", "/"); file.replace("%2f", "/");
    if (!camPathGuard(file)) { res.sendJson(F("{\"success\":false,\"message\":\"Bad path\"}")); return; }
    if (cameraRecordActive() && file == cameraRecordPath()) {
        res.sendJson(F("{\"success\":false,\"message\":\"Recording in progress\"}")); return;
    }
    if (!acquireSDAccess("camera-delete", 2000UL)) {
        res.sendJson(F("{\"success\":false,\"message\":\"SD busy\"}")); return;
    }
    bool ok = SD_MMC.exists(file.c_str()) && SD_MMC.remove(file.c_str());
    releaseSDAccess();
    res.sendJson(ok ? F("{\"success\":true}") : F("{\"success\":false,\"message\":\"Delete failed\"}"));
#else
    (void)req;
    res.sendJson(F("{\"success\":false,\"message\":\"SD card not available\"}"));
#endif
}

// ── Reset motion event counter ───────────────────────────────
void handleCameraMotionResetPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    cameraMotionResetCount();
    res.sendJson(F("{\"success\":true}"));
}

// ── Fase 5 (Tarefa 5): Vision dataset burst ──────────────────────────────
// Starts a one-shot collection (form: n=N&label=TAG, or JSON {n,label}).
// Needs the camera ready; the vision task captures at ~1/s into
// /CAM/VISION/<label>/. P4-only (stubs refuse elsewhere).
void handleCameraVisionBurstPost(HttpRequest& req, HttpResponse& res) {
#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1
    if (!cameraIsReady()) { res.sendJson(F("{\"success\":false,\"message\":\"Camera not ready\"}")); return; }
    // Reuse the config-POST body readers (form or JSON, same contract).
    const bool isJson = req.contentType.indexOf("json") >= 0 || req.body.startsWith("{");
    int n = 0;
    String label;
    if (isJson) {
        StaticJsonDocument<192> jdoc;
        if (deserializeJson(jdoc, req.body) != DeserializationError::Ok) {
            res.sendJson(F("{\"success\":false,\"message\":\"Invalid JSON body\"}"));
            return;
        }
        n = jdoc["n"] | 0;
        const char* l = jdoc["label"] | "";
        label = l ? String(l) : String();
    } else {
        String p = String("n=");
        int s = req.body.indexOf(p);
        if (s >= 0) {
            int e = req.body.indexOf('&', s);
            n = ((e >= 0) ? req.body.substring(s + p.length(), e)
                          : req.body.substring(s + p.length())).toInt();
        }
        p = String("label=");
        s = req.body.indexOf(p);
        if (s >= 0) {
            int e = req.body.indexOf('&', s);
            label = (e >= 0) ? req.body.substring(s + p.length(), e)
                             : req.body.substring(s + p.length());
            label.replace('+', ' ');
        }
    }
    n = cameraVisionBurstClamp(n);
    if (n == 0 || label.length() == 0) {
        res.sendJson(F("{\"success\":false,\"message\":\"Need n=1..50 and label\"}"));
        return;
    }
    char tmp[CAM_VISION_LABEL_MAX + 1];
    snprintf(tmp, sizeof(tmp), "%s", label.c_str());
    if (!p4VisionBurstStart((uint8_t)n, tmp)) {
        res.sendJson(F("{\"success\":false,\"message\":\"Burst busy or invalid\"}"));
        return;
    }
    char buf[96];
    snprintf(buf, sizeof(buf), "{\"success\":true,\"n\":%d,\"label\":\"%s\"}", n, tmp);
    res.sendJson(String(buf));
#else
    (void)req;
    res.sendJson(F("{\"success\":false,\"message\":\"Vision needs the P4\"}"));
#endif
}

// ── Fase 5: reset vision OK/NOK counters ───────────────────────────────────
void handleCameraVisionResetPost(HttpRequest& req, HttpResponse& res) {
    (void)req;
    p4VisionResetCounters();
    res.sendJson(F("{\"success\":true}"));
}

// ── Motion diff visualisation (40x30 JPEG, red = changed pixels) ───
// Calibration aid for sensitivity/ROI. Works even with motion disabled
// (flat gray = no diff yet). Torn-frame races with the loop task are
// harmless for a visualisation.
void handleCameraMotionDiffGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    if (!cameraIsReady()) { res.send(503, F("text/plain"), F("Camera not ready")); return; }
    const size_t kDiffBuf = 8192;
    uint8_t* img = (uint8_t*)ps_malloc(kDiffBuf);
    if (!img) { res.send(500, F("text/plain"), F("OOM")); return; }
    size_t n = cameraMotionBuildDiffJpeg(img, kDiffBuf);
    if (n == 0) { free(img); res.send(500, F("text/plain"), F("Diff failed")); return; }
    res.code = 200; res.contentType = F("image/jpeg"); res.isBinary = true;
    res.binaryData = img; res.binaryLen = n;
    res.freeFn = [](const uint8_t* p) { free(const_cast<uint8_t*>(p)); };
}

#endif
