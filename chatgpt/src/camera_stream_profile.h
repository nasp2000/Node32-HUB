#pragma once
// camera_stream_profile.h — explicit streaming profiles for the CAM firmware.
//
// Standard (0, default) leaves the stored camera fields untouched: existing
// boards keep SVGA/q10/fps10/xclk10 and factory defaults keep QVGA/q20/auto/10.
// High FPS (1) is an opt-in preset that attacks the two measured Wi-Fi limits
// from the P2 triage:
//   * capture ceiling: QQVGA can run up to 25 fps and XCLK 16 raises the DVP
//     clock from the 10 MHz default (20->16->10 fallback still protects init);
//   * bytes per frame / TCP writes: 160x120 is 1/4 of QVGA pixels and q14 cuts
//     JPEG size, so a frame fits one AsyncWebServer 2.8 KB send chunk (one
//     write per frame instead of ~7 for SVGA/q10).
// Pure header so native tests and the API handler share one source of truth.

#include <stdint.h>

#define CAM_STREAM_PROFILE_STANDARD 0
#define CAM_STREAM_PROFILE_HIGH_FPS 1

struct CamStreamProfilePreset {
    uint8_t  framesize;  // framework framesize_t enum value (S3; FRAMESIZE_QQVGA = 1)
    uint8_t  quality;    // JPEG quality 0-63 (higher = smaller file)
    uint8_t  fps;        // capture fps preference (0 = auto)
    uint8_t  xclk_mhz;   // sensor XCLK (10/16/20; applies on next camera start)
    uint16_t width;      // expected geometry, kept here for docs/tests
    uint16_t height;
};

static inline int cameraStreamProfileValid(int p) {
    return p == CAM_STREAM_PROFILE_STANDARD || p == CAM_STREAM_PROFILE_HIGH_FPS;
}

static inline const char* cameraStreamProfileName(uint8_t p) {
    return p == CAM_STREAM_PROFILE_HIGH_FPS ? "high_fps" : "standard";
}

static inline CamStreamProfilePreset cameraStreamProfilePreset(uint8_t p) {
    if (p == CAM_STREAM_PROFILE_HIGH_FPS) {
        // QQVGA 160x120, q14, 15 fps, XCLK 16 MHz. At ~1.2-2.5 KB/frame the
        // stream stays well under the measured 53-64 KB/s Wi-Fi flow rate and
        // fits a single 2.8 KB AsyncWebServer chunk (P2 triage/report).
        return {1, 14, 15, 16, 160, 120};
    }
    // Standard is not a parameter bundle: keep whatever the stored fields say.
    return {0, 0, 0, 0, 0, 0};
}
