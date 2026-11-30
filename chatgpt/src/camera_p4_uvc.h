#pragma once
// camera_p4_uvc.h — UVC (host side) policy: control-transfer sizes, mode
// selection and the isochronous-only rule. Pure header (no ESP deps) so the
// decisions are unit-tested on Linux; camera_p4_backend.cpp owns the I/O.
//
// Facts behind these rules (measured on the .18 + the reference bring-ups):
//
// 1) VS_PROBE_CONTROL / VS_COMMIT_CONTROL are revision-sized:
//      UVC 1.0  26 B   (no framing-info / version-range fields)
//      UVC 1.1  34 B   (+ bmFramingInfo, bPreferredVersion, bMinVersion,
//                        bMaxVersion)
//      UVC 1.5  48 B   (+ bUsage, bBitDepthLuma, bmSettings,
//                        bMaxNumberOfRefFramesPlus1, bmRateControlModes,
//                        bmLayoutPerStream)
//    Asking for the wrong length gives a short read, and committing with it can
//    be silently rejected -> the camera never streams ("zero frames", exactly
//    the symptom seen with a mismatched probe length). The three layouts share
//    the first 26 bytes, so parsing the common prefix is always safe.
//
// 2) Isochronous only. UVC over bulk needs a descriptor that says so, and
//    plenty of hosts/apps choke on it (macOS AVFoundation throws on a
//    BULK-only UVC device). Our pump consumes isoc frames, so a device without
//    an isochronous VideoStreaming endpoint is refused up front instead of
//    timing out.
//
// 3) Portrait modes are a host hazard: non-standard portrait resolutions make
//    players/capture stacks fail (and the pump's own UI is landscape). Keep
//    them out of the advertised list; landscape modes only.

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

// --- Control-transfer structure sizes --------------------------------------
#define CAM_UVC_PROBE_LEN_1_0 26u
#define CAM_UVC_PROBE_LEN_1_1 34u
#define CAM_UVC_PROBE_LEN_1_5 48u

// bcdUVC is the device's UVC revision (e.g. 0x0110, 0x0150).
static inline uint16_t cameraUvcProbeLen(uint16_t bcdUVC) {
    if (bcdUVC >= 0x0150) return CAM_UVC_PROBE_LEN_1_5;
    if (bcdUVC >= 0x0110) return CAM_UVC_PROBE_LEN_1_1;
    return CAM_UVC_PROBE_LEN_1_0;
}

// UVC 1.5 selectors are 0x02xx; older revisions use the 1-byte selectors.
static inline uint16_t cameraUvcProbeSelector(uint16_t bcdUVC) {
    return (bcdUVC >= 0x0150) ? 0x0200 : 0x0101;
}
static inline uint16_t cameraUvcCommitSelector(uint16_t bcdUVC) {
    return (bcdUVC >= 0x0150) ? 0x0201 : 0x0102;
}

// A short read (device sent fewer bytes than the revision's structure) is
// still usable: the first 26 bytes are common to every revision. Committing
// uses what the device actually returned, never more than its revision allows.
static inline uint16_t cameraUvcCommitLen(uint16_t bcdUVC, int gotBytes) {
    uint16_t want = cameraUvcProbeLen(bcdUVC);
    if (gotBytes <= 0) return 0;
    if ((uint16_t)gotBytes < want) return (uint16_t)gotBytes;
    return want;
}

// Only VC_HEADER carries bcdUVC at descriptor bytes [3..4]. VS_INPUT_HEADER
// has the same subtype (0x01) but puts wTotalLength there: on a UVC 1.5 camera
// that value (e.g. 0x0122) made us ask for 34 B (0x22) instead of 48 B (0x30),
// so the device rejected the probe/commit and delivered zero frames (Q1).
// The interface class/subclass/alt come from the preceding descriptor.
static inline bool cameraUvcIsVcHeader(uint8_t ifaceClass, uint8_t ifaceSub,
                                       uint8_t altSetting, uint8_t descSubtype) {
    return ifaceClass == 0x0E && ifaceSub == 0x01 &&
           altSetting == 0 && descSubtype == 0x01;
}

// --- USB mode selection -----------------------------------------------------
// Our pump runs landscape JPEG frames; the pipeline holds up to 2 MB frames.
#define CAM_USB_MODE_MAX_W 1920
#define CAM_USB_MODE_MAX_H 1080

// 1 when a UVC-advertised mode may be offered/used here.
static inline bool cameraUsbModeKeep(uint16_t w, uint16_t h) {
    if (w == 0 || h == 0) return false;
    if (w > CAM_USB_MODE_MAX_W || h > CAM_USB_MODE_MAX_H) return false;
    return w >= h;   // landscape/square only (portrait breaks hosts)
}

// Best mode = largest area that passes cameraUsbModeKeep(). Returns 1 and fills
// w/h, or 0 when nothing is usable (caller keeps its own default).
static inline int cameraUsbPickBest(const uint16_t (*modes)[2], int n,
                                    uint16_t* outW, uint16_t* outH) {
    if (!modes || n <= 0) return 0;
    uint32_t bestArea = 0;
    int best = -1;
    for (int i = 0; i < n; i++) {
        if (!cameraUsbModeKeep(modes[i][0], modes[i][1])) continue;
        uint32_t area = (uint32_t)modes[i][0] * (uint32_t)modes[i][1];
        if (area > bestArea) { bestArea = area; best = i; }
    }
    if (best < 0) return 0;
    if (outW) *outW = modes[best][0];
    if (outH) *outH = modes[best][1];
    return 1;
}

// --- Isochronous alternate settings (CAM-86) --------------------------------
// The widest alt of a 1080p webcam is 3 x 1024 B per microframe = 24 Mbit/s of
// periodic bandwidth. A host scheduler can refuse that outright (every URB
// comes back ESP_ERR_NOT_FOUND), which is exactly what the measured device
// does, while a narrower alt of the same interface would fit. So the probe
// walks the ladder from the NARROWEST payload upward and stops at the first
// alt that delivers data.
//
// `perUs[i]` is bytes per microframe of alt i. Returns how many indices were
// written (<= cap), ascending by payload; zero-payload entries are skipped.
static inline int cameraUsbAltAscending(const uint16_t* perUs, int n,
                                        int* outIdx, int cap) {
    if (!perUs || n <= 0 || !outIdx || cap <= 0) return 0;
    int count = 0;
    for (int i = 0; i < n; i++) {
        if (perUs[i] == 0) continue;
        int pos = count;
        while (pos > 0 && perUs[outIdx[pos - 1]] > perUs[i]) pos--;
        if (pos >= cap) continue;                 // wider than the kept set
        int last = (count < cap) ? count : cap - 1;
        for (int k = last; k > pos; k--) outIdx[k] = outIdx[k - 1];
        outIdx[pos] = i;
        if (count < cap) count++;
    }
    return count;
}

// `usbDiag` token for a refused stream open: "open:<err>". Before this the
// specific error was replaced by the generic "nodata" fallback, so the first
// USB diagnosis could not tell "no candidate delivered" from "the open itself
// was refused".
static inline const char* cameraUsbOpenDiag(char* out, size_t cap, const char* errName) {
    if (!out || cap == 0) return "open";
    snprintf(out, cap, "open:%s", (errName && *errName) ? errName : "?");
    return out;
}

// --- Descriptor dump / validation (CAM-112 / P8) ----------------------------
// The descriptor walk in camera_p4_backend.cpp already logs the endpoints to
// the serial/monitor path, but a web client only saw one short `usbDiag` token.
// This is the compact, pure summary of what the walk actually found and which
// control wLengths the raw probe used. It is served as `usbDump` next to
// `usbDiag` in /api/camera/status; no extra endpoint or page asset is needed.
#define CAM_UVC_DUMP_CAP 96

typedef struct {
    uint16_t bcdUVC;     // UVC revision from the VC interface header
    uint8_t  isocEp;     // best IN isochronous VS endpoint, 0 = none
    uint8_t  bulkEp;     // first IN bulk VS endpoint, 0 = none
    uint16_t perUs;      // best alt's bytes per microframe
    uint8_t  nAlts;      // isochronous alt ladder length kept by the scan
    uint16_t probeLen;   // wLength sent to VS_PROBE_CONTROL
    uint16_t commitLen;  // wLength sent to VS_COMMIT_CONTROL
} CamUvcDescSummary;

typedef enum {
    CAM_UVC_DESC_OK = 0,
    CAM_UVC_DESC_NO_ISOC,    // no isochronous VS endpoint: our pump cannot use it
    CAM_UVC_DESC_BAD_PROBE,  // wLength does not match the device's UVC revision
    CAM_UVC_DESC_BAD_COMMIT, // blank or larger than the probe structure
} CamUvcDescVerdict;

static inline CamUvcDescVerdict cameraUvcDescVerdict(const CamUvcDescSummary* d) {
    if (!d || d->isocEp == 0) return CAM_UVC_DESC_NO_ISOC;
    if (d->probeLen != cameraUvcProbeLen(d->bcdUVC)) return CAM_UVC_DESC_BAD_PROBE;
    if (d->commitLen == 0 || d->commitLen > d->probeLen) return CAM_UVC_DESC_BAD_COMMIT;
    return CAM_UVC_DESC_OK;
}

// One short `usbDiag` token for the descriptor check, <= CAM_USB_ISOC_DIAG_CAP
// so it fits the same status slot. "desc:isoc" means the descriptors are
// self-consistent; the raw probe's own verdict still owns the final token.
static inline const char* cameraUvcDescDiag(const CamUvcDescSummary* d,
                                            char* out, size_t cap) {
    static const char kBulk[] = "bulk-only";
    if (!out || cap == 0) return kBulk;
    switch (cameraUvcDescVerdict(d)) {
        case CAM_UVC_DESC_BAD_PROBE:
            snprintf(out, cap, "probe:%u", d ? (unsigned)d->probeLen : 0u);
            break;
        case CAM_UVC_DESC_BAD_COMMIT:
            snprintf(out, cap, "commit:%u", d ? (unsigned)d->commitLen : 0u);
            break;
        case CAM_UVC_DESC_OK:  snprintf(out, cap, "desc:isoc"); break;
        default:               snprintf(out, cap, "%s", kBulk); break;
    }
    return out;
}

// Compact dump for API clients: endpoint kind/address, alt payload, UVC
// revision and both control-transfer lengths. Never NULL; out is NUL-terminated.
static inline const char* cameraUvcDescDump(const CamUvcDescSummary* d,
                                            char* out, size_t cap) {
    static const char kNone[] = "";
    if (!out || cap == 0) return kNone;
    const bool isoc = d && d->isocEp != 0;
    const uint8_t ep = d ? (isoc ? d->isocEp : d->bulkEp) : 0;
    const char* kind = !d ? "NONE" : isoc ? "ISO" : (d->bulkEp ? "BULK" : "NONE");
    snprintf(out, cap, "bcd=0x%04x ep=0x%02x %s alts=%u %uB/us probe=%u commit=%u",
             d ? (unsigned)d->bcdUVC : 0u, (unsigned)ep, kind,
             d ? (unsigned)d->nAlts : 0u,
             d ? (unsigned)d->perUs : 0u,
             d ? (unsigned)d->probeLen : 0u,
             d ? (unsigned)d->commitLen : 0u);
    return out;
}

// Indices of the usable modes, largest area first (ties keep table order).
// Returns how many were written (<= outCap).
static inline int cameraUsbOrderModes(const uint16_t (*modes)[2], int n,
                                      int* outIdx, int outCap) {
    if (!modes || n <= 0 || !outIdx || outCap <= 0) return 0;
    int count = 0;
    for (int i = 0; i < n; i++) {
        if (!cameraUsbModeKeep(modes[i][0], modes[i][1])) continue;
        const uint32_t area = (uint32_t)modes[i][0] * (uint32_t)modes[i][1];
        // Where this one belongs among the kept ones (area, descending).
        int pos = count;
        while (pos > 0) {
            int prev = outIdx[pos - 1];
            uint32_t prevArea = (uint32_t)modes[prev][0] * (uint32_t)modes[prev][1];
            if (prevArea >= area) break;
            pos--;
        }
        if (pos >= outCap) continue;            // does not beat the kept set
        const int last = (count < outCap) ? count : outCap - 1;
        for (int k = last; k > pos; k--) outIdx[k] = outIdx[k - 1];
        outIdx[pos] = i;
        if (count < outCap) count++;
    }
    return count;
}
