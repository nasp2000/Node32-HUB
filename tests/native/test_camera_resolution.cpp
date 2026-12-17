#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <cstdint>
#include <cstdio>
#include <string>

// Compiles the PRODUCTION units directly (no Arduino dependency):
// camera_resolution.h is pure C/C++ (header table + parser decl).
#include "../../chatgpt/src/camera_resolution.h"
#include "../../chatgpt/src/camera_stream_profile.h"
#include "../../chatgpt/src/camera_resolution.cpp"

TEST_CASE("parse: valid WxH strings") {
    uint16_t w = 0, h = 0;
    CHECK(cameraParseResolution("1920x1080", &w, &h) == 1);
    CHECK(w == 1920); CHECK(h == 1080);
    CHECK(cameraParseResolution("800x800", &w, &h) == 1);
    CHECK(w == 800); CHECK(h == 800);
    CHECK(cameraParseResolution("800x1280", &w, &h) == 1);
    CHECK(w == 800); CHECK(h == 1280);
}

TEST_CASE("parse: rejects malformed input") {
    uint16_t w = 0, h = 0;
    CHECK(cameraParseResolution("", &w, &h) == 0);
    CHECK(cameraParseResolution(nullptr, &w, &h) == 0);
    CHECK(cameraParseResolution("1920", &w, &h) == 0);
    CHECK(cameraParseResolution("x1080", &w, &h) == 0);
    CHECK(cameraParseResolution("1920x", &w, &h) == 0);
    CHECK(cameraParseResolution("0x1080", &w, &h) == 0);
    CHECK(cameraParseResolution("1920x0", &w, &h) == 0);
    CHECK(cameraParseResolution("1920X1080", &w, &h) == 0);  // lowercase x only
    CHECK(cameraParseResolution("1920x1080 ", &w, &h) == 0); // no trailing junk
    CHECK(cameraParseResolution(" 1920x1080", &w, &h) == 0); // no leading junk
    CHECK(cameraParseResolution("19x20x1080", &w, &h) == 0);
    CHECK(cameraParseResolution("99999x1080", &w, &h) == 0); // >4 digits / range
    CHECK(cameraParseResolution("abc", &w, &h) == 0);
}

TEST_CASE("mode table: all seven OV5647 sensor modes valid, neighbours not") {
    uint16_t w = 0, h = 0;
    CHECK(cameraValidResolution(2592, 1944) == 1);  // Fase 3: 5MP stills-only
    CHECK(cameraValidResolution(1920, 1080) == 1);
    CHECK(cameraValidResolution(1280, 960) == 1);
    CHECK(cameraValidResolution(1280, 720) == 1);
    CHECK(cameraValidResolution(800, 1280) == 1);
    CHECK(cameraValidResolution(800, 800) == 1);
    CHECK(cameraValidResolution(800, 640) == 1);
    CHECK(cameraValidResolution(640, 480) == 0);   // VGA: not a sensor mode
    CHECK(cameraParseResolution("640x480", &w, &h) == 1); // parses, but invalid mode
    CHECK(cameraValidResolution(1280, 721) == 0);
    CHECK(cameraValidResolution(1920, 1081) == 0); // off-by-one rejected
    CHECK(cameraValidResolution(2592, 1945) == 0); // 5MP off-by-one rejected
    CHECK(CAM_RES_MODE_COUNT == 7);
}

TEST_CASE("Fase 3 stills-only: 5MP class is photo-only, video sizes are not") {
    CHECK(cameraP4StillsOnly(2592, 1944) == 1);  // wider than 1920: stills only
    CHECK(cameraP4StillsOnly(1921, 1080) == 1);  // just over the HW ceiling
    CHECK(cameraP4StillsOnly(1920, 1080) == 0);  // video ceiling: not stills-only
    CHECK(cameraP4StillsOnly(1280, 720) == 0);
    CHECK(cameraP4StillsOnly(800, 800) == 0);
    CHECK(cameraP4StillsOnly(0, 0) == 0);
}

TEST_CASE("effective P4 output dims: explicit supported sensor mode wins") {
    uint16_t w = 0, h = 0;
    // CAM-92: a stored 1920x1080 is honoured now (the boot path opens it on the
    // first attempt); 1280x720 still stalls, so it falls back to the enum.
    CHECK(cameraResolveP4OutputDims(1920, 1080, 800, 800, &w, &h) == 1);
    CHECK(w == 1920); CHECK(h == 1080);
    CHECK(cameraResolveP4OutputDims(1280, 720, 800, 800, &w, &h) == 1);
    CHECK(w == 800); CHECK(h == 800);
    // A working override still wins over the legacy enum.
    CHECK(cameraResolveP4OutputDims(1280, 960, 800, 640, &w, &h) == 1);
    CHECK(w == 1280); CHECK(h == 960);
    CHECK(cameraResolveP4OutputDims(800, 640, 1280, 720, &w, &h) == 1);
    CHECK(w == 800); CHECK(h == 640);
}

TEST_CASE("effective P4 output dims: unsupported legacy sizes use safe mode") {
    uint16_t w = 0, h = 0;
    CHECK(cameraResolveP4OutputDims(0, 0, 1280, 1024, &w, &h) == 0);
    CHECK(w == 800); CHECK(h == 800);
    CHECK(cameraResolveP4OutputDims(1280, 1024, 640, 480, &w, &h) == 0);
    CHECK(w == 800); CHECK(h == 800);
}

// CAM-68 contract: the P4 page presets (page_camera_asset.cpp
// P4_OV5647_PRESETS) must target known sensor modes so the backend accepts
// them (cameraP4ValidCsiMode / cameraValidResolution). Safe/Eco/VGA/Fast/
// Night/HD below mirror the JS table; every target must resolve exactly.
TEST_CASE("P4 preset targets are known sensor modes") {
    CHECK(cameraValidResolution(1920, 1080) == 1); // hd
    CHECK(cameraValidResolution(800, 640) == 1);   // vga/fast/eco
    CHECK(cameraValidResolution(800, 800) == 1);   // night/safe (verified)
    CHECK(cameraValidResolution(640, 480) == 0);   // legacy VGA enum: NOT a mode
    CHECK(cameraValidResolution(1280, 720) == 1);  // valid mode, but presets avoid it (CAM-62 stall)
}

TEST_CASE("CAM-78/CAM-92: only 720p is broken now") {
    // 1280x720 stalls the pipeline (CAM-62). 1920x1080 was in this list until
    // CAM-88/90 made it run (7.3-8.0 fps, parked-stable); CAM-92 promoted it.
    CHECK(cameraP4ModeBroken(1280, 720) == 1);    // capture stalls (CAM-62)
    CHECK(cameraP4ModeBroken(1920, 1080) == 0);   // runs since CAM-88/90
    CHECK(cameraP4ModeBroken(1280, 960) == 0);
    CHECK(cameraP4ModeBroken(800, 640) == 0);

    CHECK(cameraP4ModeUsable(800, 640) == 1);
    CHECK(cameraP4ModeUsable(800, 800) == 1);
    // CAM-83: portrait 800x1280 is a host hazard (players/capture stacks) and
    // is no longer offered, even though the sensor mode exists.
    CHECK(cameraP4ModeUsable(800, 1280) == 0);
    CHECK(cameraP4ModePortrait(800, 1280) == 1);
    CHECK(cameraP4ModePortrait(1280, 800) == 0);
    CHECK(cameraP4ModeUsable(1280, 960) == 1);
    // CAM-91: only MEASURED modes are advertised. 2592x1944 is a real sensor
    // mode but has no register profile, so it used to be listed and could
    // never start ("offered but inert" is the same dishonesty CAM-78 fixed).
    CHECK(cameraP4ModeUsable(2592, 1944) == 0);
    CHECK(cameraP4ModeSelectable(2592, 1944) == 0);
    CHECK(cameraP4ModeUsable(1280, 720) == 0);    // hidden + refused
    CHECK(cameraP4ModeUsable(1920, 1080) == 1);   // CAM-92: measured, one viewer
    CHECK(cameraP4ModeUsable(640, 480) == 0);     // not a sensor mode
    CHECK(cameraP4ModeUsable(9999, 9999) == 0);
}

TEST_CASE("CAM-91: the advertised set is exactly the measured video modes") {
    // What a viewer may pick: HD, safe/night and Eco/Fast. Nothing else.
    CHECK(cameraP4ModeMeasured(1280, 960) == 1);
    CHECK(cameraP4ModeMeasured(800, 800) == 1);
    CHECK(cameraP4ModeMeasured(800, 640) == 1);
    CHECK(cameraP4ModeMeasured(2592, 1944) == 0);   // no register profile
    CHECK(cameraP4ModeMeasured(1280, 720) == 0);    // CAM-62 stall
    CHECK(cameraP4ModeMeasured(800, 1280) == 0);    // portrait
    CHECK(cameraP4ModeMeasured(1920, 1080) == 1);   // CAM-92: advertised (fps 8)
    for (int i = 0; i < CAM_RES_MODE_COUNT; i++) {
        const int expected = cameraValidResolution(kCamResModes[i][0], kCamResModes[i][1]) &&
                             (cameraP4ModeMeasured(kCamResModes[i][0], kCamResModes[i][1]) ||
                              cameraP4ModeExperimental(kCamResModes[i][0], kCamResModes[i][1]));
        CHECK(cameraP4ModeUsable(kCamResModes[i][0], kCamResModes[i][1]) ==
              cameraP4ModeMeasured(kCamResModes[i][0], kCamResModes[i][1]));
        (void)expected;
    }
    // The legacy enum path must not smuggle the portrait size back in.
    uint16_t w = 0, h = 0;
    CHECK(cameraResolveP4OutputDims(0, 0, 800, 1280, &w, &h) == 0);
    CHECK(w == 800); CHECK(h == 800);   // safe fallback, never 800x1280
    CHECK(cameraResolveP4OutputDims(0, 0, 2592, 1944, &w, &h) == 0);
    CHECK(w == 800); CHECK(h == 800);
}

TEST_CASE("P7/CAM-111: only <=0.65 MP modes get the 25 fps ceiling") {
    // CAM-91 measured ~11 fps at 800x640/800x800 with a 12 ceiling, so the cap
    // could have been the limit. P7 removes it exactly at 0.65 MP: larger modes
    // keep their measured ceilings and an unknown geometry stays conservative.
    CHECK(cameraP4MjpegFpsCap(320u * 240u) == 25);    // equivalent small geometry
    CHECK(cameraP4MjpegFpsCap(640u * 480u) == 25);
    CHECK(cameraP4MjpegFpsCap(800u * 640u) == 25);    // P4 small mode
    CHECK(cameraP4MjpegFpsCap(800u * 800u) == 25);    // 0.64 MP boundary inside
    CHECK(cameraP4MjpegFpsCap(650000u) == 25);        // exact threshold
    CHECK(cameraP4MjpegFpsCap(650001u) == 12);        // just above: untouched
    CHECK(cameraP4MjpegFpsCap(1024u * 768u) == 12);   // XGA class: untouched
    CHECK(cameraP4MjpegFpsCap(1280u * 960u) == 12);
    CHECK(cameraP4MjpegFpsCap(1500000u) == 12);       // below the 1080p class
    CHECK(cameraP4MjpegFpsCap(1920u * 1080u) == 8);   // 1080p: 8.01 measured
    CHECK(cameraP4MjpegFpsCap(2592u * 1944u) == 8);
    CHECK(cameraP4MjpegFpsCap(0) == 12);              // unknown geometry: safe
    CHECK(CAM_P4_FPS_CAP_SMALL == 25);
    CHECK(CAM_P4_FPS_CAP_LARGE == 12);
    CHECK(CAM_P4_FPS_CAP_1080P == 8);
}

TEST_CASE("CAM-86: 1080p timing comes from the register table (30.0 fps)") {
    // The row used to carry a 2416x1104 pair fitted to 30 fps that matched no
    // register value; the sensor is actually programmed with HTS 2271 / VTS
    // 1199. Assert the constants reproduce 30.0 fps and that the two working
    // modes keep theirs (so the convention is pinned by numbers, not comments).
    CHECK(cameraP4ModeFps(CAM_P4_1080P_PCLK, CAM_P4_1080P_HTS, CAM_P4_1080P_VTS) == 30);
    CHECK(cameraP4ModeFps(88333333u, 1796, 1093) == 45);   // 1280x960 RAW10
    CHECK(cameraP4ModeFps(88333333u, 1796, 1640) == 30);   // 1280x720 RAW10 table
    CHECK(cameraP4ModeFps(0, 100, 100) == 0);
    CHECK(cameraP4ModeFps(1000, 0, 100) == 0);
    // Sanity on the values themselves: HTS must cover the width, VTS the height.
    CHECK(CAM_P4_1080P_HTS >= 1920);
    CHECK(CAM_P4_1080P_VTS >= 1080);
    CHECK(CAM_P4_1080P_VTS < CAM_P4_1080P_HTS);   // blanking stays modest
}

TEST_CASE("CAM-92: 1080p is a normal advertised mode with a 8 fps ceiling") {
    CHECK(cameraP4ModeExperimental(1920, 1080) == 1);  // legacy marker kept
    CHECK(cameraP4ModeUsable(1920, 1080) == 1);        // now in resList
    CHECK(cameraP4ModeSelectable(1920, 1080) == 1);
    CHECK(cameraP4ModeSelectable(800, 640) == 1);
    CHECK(cameraP4ModeSelectable(1280, 720) == 0);   // still refused (stall)
    CHECK(cameraP4ModeSelectable(800, 1280) == 0);   // still refused (portrait)
    CHECK(cameraP4ModeSelectable(640, 480) == 0);    // not a sensor mode
    // Its ceiling is the measured rate, which is what keeps it "one viewer".
    CHECK(cameraP4MjpegFpsCap(1920u * 1080u) == 8);
}

TEST_CASE("P4 preset targets resolve to exact output dims") {
    uint16_t w = 0, h = 0;
    // CAM-92: a stored 1920x1080 IS replayed now — the boot path opens the
    // stored size on the first attempt instead of opening 800x800 and
    // switching (that switch is what used to fail and clear the override).
    CHECK(cameraResolveP4OutputDims(1920, 1080, 800, 800, &w, &h) == 1);
    CHECK(w == 1920); CHECK(h == 1080);
    CHECK(cameraP4ModeSelectable(1920, 1080) == 1);
    // CAM-78 auto-revert still holds for sizes that cannot run at all.
    CHECK(cameraResolveP4OutputDims(1280, 720, 800, 800, &w, &h) == 1);
    CHECK(w == 800); CHECK(h == 800);
    CHECK(cameraResolveP4OutputDims(1280, 960, 800, 640, &w, &h) == 1);
    CHECK(w == 1280); CHECK(h == 960);    // hd (largest working mode)
    CHECK(cameraResolveP4OutputDims(800, 800, 800, 640, &w, &h) == 1);
    CHECK(w == 800); CHECK(h == 800);     // safe/night
    CHECK(cameraResolveP4OutputDims(800, 640, 800, 800, &w, &h) == 1);
    CHECK(w == 800); CHECK(h == 640);     // vga/fast/eco
}

// --- P1: sensor XCLK policy (camera_resolution.h) ----------------------
TEST_CASE("xclk: documented steps pass, every other value falls back to 10") {
    // The three proven steps go through unchanged.
    CHECK(cameraXclkClampMhz(10) == 10);
    CHECK(cameraXclkClampMhz(16) == 16);
    CHECK(cameraXclkClampMhz(20) == 20);
    // 0 is the "auto"/unset value the API may see; anything outside the set
    // (a stale build, a crafted POST, a wrapped byte) resolves to the default
    // instead of clocking the sensor at an unknown rate.
    CHECK(cameraXclkClampMhz(0) == CAM_XCLK_DEFAULT_MHZ);
    CHECK(cameraXclkClampMhz(8) == CAM_XCLK_DEFAULT_MHZ);
    CHECK(cameraXclkClampMhz(21) == CAM_XCLK_DEFAULT_MHZ);
    CHECK(cameraXclkClampMhz(255) == CAM_XCLK_DEFAULT_MHZ);
    CHECK(cameraXclkClampMhz(-1) == CAM_XCLK_DEFAULT_MHZ);
    // The default itself must be the safe (10 MHz) end, never the risky one.
    CHECK(CAM_XCLK_DEFAULT_MHZ == 10);
    CHECK(CAM_XCLK_MIN_MHZ <= CAM_XCLK_DEFAULT_MHZ);
    CHECK(CAM_XCLK_DEFAULT_MHZ <= CAM_XCLK_MAX_MHZ);
}

TEST_CASE("stream profile: standard is inert/default, high_fps pads both P2 limits") {
    CHECK(CAM_STREAM_PROFILE_STANDARD == 0);
    CHECK(CAM_STREAM_PROFILE_HIGH_FPS == 1);
    CHECK(cameraStreamProfileValid(0) == 1);
    CHECK(cameraStreamProfileValid(1) == 1);
    CHECK(cameraStreamProfileValid(2) == 0);
    CHECK(cameraStreamProfileValid(-1) == 0);
    CHECK(std::string(cameraStreamProfileName(0)) == "standard");
    CHECK(std::string(cameraStreamProfileName(1)) == "high_fps");
    CHECK(std::string(cameraStreamProfileName(9)) == "standard");

    // Standard returns neutral zeros: callers must not overwrite stored fields.
    CamStreamProfilePreset stdp = cameraStreamProfilePreset(CAM_STREAM_PROFILE_STANDARD);
    CHECK(stdp.framesize == 0); CHECK(stdp.quality == 0);
    CHECK(stdp.fps == 0); CHECK(stdp.xclk_mhz == 0);

    // High FPS: QQVGA 160x120 (host framesize enum 1), q14, 15 fps, XCLK16.
    CamStreamProfilePreset hp = cameraStreamProfilePreset(CAM_STREAM_PROFILE_HIGH_FPS);
    CHECK(hp.framesize == 1);
    CHECK(hp.quality == 14);
    CHECK(hp.fps == 15);
    CHECK(hp.xclk_mhz == 16);
    CHECK(hp.width == 160); CHECK(hp.height == 120);
    CHECK(cameraStreamProfilePreset(9).framesize == 0);  // invalid -> standard
    // XCLK16 is an accepted documented step; fps is under the low-res ceiling.
    CHECK(cameraXclkClampMhz(hp.xclk_mhz) == 16);
}

TEST_CASE("xclk: init fallback walks 20 -> 16 -> 10 and stops at the floor") {
    CHECK(cameraXclkFallback(20) == 16);
    CHECK(cameraXclkFallback(16) == 10);
    CHECK(cameraXclkFallback(10) == 0);
    // Invalid values clamp to the safe default first, so they never step up.
    CHECK(cameraXclkFallback(0) == 0);
    CHECK(cameraXclkFallback(255) == 0);
    // Documented chain stays inside the accepted set and ends at 10 MHz.
    uint8_t cur = 20;
    int steps = 0;
    while (cur) {
        CHECK((cur == 20 || cur == 16 || cur == 10));
        cur = cameraXclkFallback(cur);
        steps++;
    }
    CHECK(steps == 3);
    CHECK(cameraXclkFallback(10) == 0);
    // The default preference is untouched by the fallback helper.
    CHECK(CAM_XCLK_DEFAULT_MHZ == 10);
}

TEST_CASE("xclk: Hz conversion is exact MHz and never zero") {
    CHECK(cameraXclkHz(10) == 10000000UL);
    CHECK(cameraXclkHz(16) == 16000000UL);
    CHECK(cameraXclkHz(20) == 20000000UL);
    // Same fallback as the clamp — an invalid preference must not reach the
    // driver as 0 Hz (esp_camera would refuse the init).
    CHECK(cameraXclkHz(0) == 10000000UL);
    CHECK(cameraXclkHz(33) == 10000000UL);
    CHECK(cameraXclkHz(255) == 10000000UL);
}

// --- P2: DMA frame-buffer count (camera_resolution.h) -------------------
TEST_CASE("fb count: 4 at or below SVGA, whatever PSRAM says") {
    const uint32_t MB = 1024UL * 1024UL;
    // The small class always gets the reference build's 4 buffers: the JPEGs
    // are tiny, so even a 2 MB PSRAM board can afford them.
    CHECK(cameraFbCount(640u * 480u, 1, 7u * MB) == 4);
    CHECK(cameraFbCount(800u * 600u, 1, 3u * MB) == 4);   // SVGA = the boundary
    CHECK(cameraFbCount(320u * 240u, 1, 6u * MB) == 4);
    CHECK(cameraFbCount(96u * 96u, 1, 2u * MB) == 4);
    // One pixel over the boundary is the large class, not the small one.
    CHECK(cameraFbCount(CAM_FB_SMALL_MAX_PIXELS + 1u, 1, 7u * MB) == 3);
}

TEST_CASE("fb count: XGA+ gets 3 only above 5 MB free, else 2") {
    const uint32_t MB = 1024UL * 1024UL;
    CHECK(CAM_FB_PSRAM_MIN_LARGE == 5u * MB);
    CHECK(cameraFbCount(1024u * 768u, 1, 5u * MB + 1u) == 3);   // just above
    CHECK(cameraFbCount(1024u * 768u, 1, 5u * MB) == 2);        // exactly 5 MB = not enough
    CHECK(cameraFbCount(1024u * 768u, 1, 4u * MB) == 2);
    CHECK(cameraFbCount(1600u * 1200u, 1, 2u * MB) == 2);       // tight board
    CHECK(cameraFbCount(1600u * 1200u, 1, 7u * MB) == 3);
    CHECK(cameraFbCount(2592u * 1944u, 1, 7u * MB) == 3);       // 5MP with room
    CHECK(cameraFbCount(2592u * 1944u, 1, 4u * MB) == 2);       // 5MP, no room
}

TEST_CASE("fb count: without PSRAM it is always 1 (DRAM buffer)") {
    const uint32_t MB = 1024UL * 1024UL;
    CHECK(cameraFbCount(640u * 480u, 0, 0) == 1);
    CHECK(cameraFbCount(640u * 480u, 0, 8u * MB) == 1);   // freePsram ignored
    CHECK(cameraFbCount(2592u * 1944u, 0, 8u * MB) == 1);
    CHECK(CAM_FB_COUNT_DRAM == 1);
}

// --- P7: fps "auto" per mode (camera_resolution.h) ----------------------
TEST_CASE("auto fps: QVGA 25, VGA 20, SVGA 15, XGA 10, UXGA+ 8") {
    CHECK(cameraAutoFpsForPixels(320u * 240u) == 25);    // QVGA
    CHECK(cameraAutoFpsForPixels(640u * 480u) == 20);    // VGA
    CHECK(cameraAutoFpsForPixels(800u * 600u) == 15);    // SVGA
    CHECK(cameraAutoFpsForPixels(1024u * 768u) == 10);   // XGA
    CHECK(cameraAutoFpsForPixels(1600u * 1200u) == 8);   // UXGA
    CHECK(cameraAutoFpsForPixels(2592u * 1944u) == 8);   // 5MP: never faster
    // The small end is capped by the table, not by a larger sensor: a 96x96
    // frame must not claim 30 fps with the same rules as QVGA.
    CHECK(cameraAutoFpsForPixels(96u * 96u) == 25);
    // Unknown geometry falls back to the middle of the road.
    CHECK(cameraAutoFpsForPixels(0) == 15);
}

TEST_CASE("auto fps: the board clamp can only lower the table value") {
    // Auto is resolved through the same clamp as an explicit choice, so the
    // per-mode rate can never exceed what the mode is measured to sustain.
    struct { uint32_t px; uint8_t cap; } cases[] = {
        {320u * 240u, 25},  {640u * 480u, 20},  {800u * 600u, 15},
        {1024u * 768u, 10}, {1600u * 1200u, 10},
    };
    for (auto& c : cases) {
        uint8_t autoFps = cameraAutoFpsForPixels(c.px);
        CHECK(autoFps <= c.cap);          // table never beats the clamp
        CHECK(autoFps >= 8);              // and never collapses to nothing
    }
    // A requested rate above the ceiling still gets clamped down; 0 is not a
    // request for 1 fps (the caller resolves it to the table first).
    CHECK(cameraP4MjpegFpsCap(1920u * 1080u) == 8);
    CHECK(cameraAutoFpsForPixels(1920u * 1080u) == 8);   // both agree at 1080p
}

// --- P5 auto-revert (CAM-109) -------------------------------------------
TEST_CASE("CAM-109: only a stored, selectable, non-safe MIPI mode reverts") {
    // A failed boot at 1080p is the measured CAM-86 case: retry at 800x800.
    CHECK(cameraP4StoredModeRevertable(1920, 1080) == 1);
    CHECK(cameraP4StoredModeRevertable(1280, 960) == 1);
    CHECK(cameraP4StoredModeRevertable(800, 640) == 1);
    // Already at the safe mode: a second attempt would be pointless.
    CHECK(cameraP4StoredModeRevertable(800, 800) == 0);
    // Not selectable (720p stall, portrait, 5MP without regs, legacy/enum):
    // no stored mode could have been accepted for these, so never replay them.
    CHECK(cameraP4StoredModeRevertable(1280, 720) == 0);
    CHECK(cameraP4StoredModeRevertable(800, 1280) == 0);
    CHECK(cameraP4StoredModeRevertable(2592, 1944) == 0);
    CHECK(cameraP4StoredModeRevertable(640, 480) == 0);
    CHECK(cameraP4StoredModeRevertable(0, 0) == 0);
    CHECK(cameraP4StoredModeRevertable(9999, 9999) == 0);
}

TEST_CASE("CAM-109: safe geometry is the verified 800x800, null-safe") {
    uint16_t w = 0, h = 0;
    cameraP4SafeDims(&w, &h);
    CHECK(w == 800);
    CHECK(h == 800);
    CHECK(cameraP4ModeMeasured(w, h) == 1);   // retry target is always advertised
    cameraP4SafeDims(nullptr, &h);
    CHECK(h == 800);
    cameraP4SafeDims(&w, nullptr);
    CHECK(w == 800);
    cameraP4SafeDims(nullptr, nullptr);       // no crash
}

namespace {
std::string readSrc(const char* rel) {
    FILE* f = fopen(rel, "rb");
    REQUIRE_MESSAGE(f != nullptr, "cannot read " << rel);
    std::string out;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}
}  // namespace

TEST_CASE("CAM-109: boot auto-revert is wired before the source fallback") {
    const std::string src = readSrc("../../chatgpt/src/camera_manager.cpp");
    CHECK(src.find("cameraP4StoredModeRevertable(s_config.p4_res_w, s_config.p4_res_h)") != std::string::npos);
    CHECK(src.find("cameraP4SafeDims(&w, &h)") != std::string::npos);
    CHECK(src.find("s_config.p4_res_w = 0; s_config.p4_res_h = 0;") != std::string::npos);
    CHECK(src.find("cameraConfigSave(s_config);") != std::string::npos);
    const size_t revert = src.find("if (!begun && storedRevertable)");
    const size_t otherSource = src.find("if (!begun) {\n        uint8_t other");
    CHECK(revert != std::string::npos);
    CHECK(otherSource != std::string::npos);
    CHECK(revert < otherSource);   // revert must run BEFORE the other-source attempt
}

TEST_CASE("Q3: resList advertises only measured landscape modes") {
    // The sensor table still describes the non-standard portrait mode for
    // stills/diagnostics, but resList must never offer it: a host can crash on
    // 800x1280. Walk the PRODUCTION table with the PRODUCTION predicate.
    int advertised = 0;
    for (int i = 0; i < CAM_RES_MODE_COUNT; i++) {
        const uint16_t w = kCamResModes[i][0], h = kCamResModes[i][1];
        if (!cameraP4ModeUsable(w, h)) continue;
        advertised++;
        CHECK(w >= h);                              // landscape/square only
        CHECK(cameraP4ModeMeasured(w, h) == 1);
        CHECK_FALSE(cameraP4ModePortrait(w, h));
    }
    CHECK(advertised == 4);   // 1920x1080, 1280x960, 800x800, 800x640

    CHECK(cameraValidResolution(800, 1280) == 1);   // real sensor mode, still in the table
    CHECK(cameraP4ModePortrait(800, 1280) == 1);
    CHECK(cameraP4ModeUsable(800, 1280) == 0);      // never advertised or replayed
    CHECK(cameraP4ModeSelectable(800, 1280) == 0);  // nor selectable via the API
    CHECK(cameraP4ModeUsable(1280, 720) == 0);      // CAM-62 stall
    CHECK(cameraP4ModeUsable(2592, 1944) == 0);     // no register profile

    // Both resList builders filter through those predicates.
    const std::string src = readSrc("../../chatgpt/src/camera_p4_backend.cpp");
    CHECK(src.find("if (!cameraP4ModeUsable(w, h)) continue;") != std::string::npos);
    CHECK(src.find("cameraUsbOrderModes(s_usbModes, s_usbModeCount, order, P4_USB_MAX_MODES)") != std::string::npos);
    const std::string uvc = readSrc("../../chatgpt/src/camera_p4_uvc.h");
    CHECK(uvc.find("return w >= h;   // landscape/square only") != std::string::npos);
}

// --- CAM-109: init mode (the driver sizes its DMA buffers at init) --------
TEST_CASE("init mode: open at the sensor max only when PSRAM can hold it") {
    const uint32_t MB = 1024UL * 1024UL;
    // Normal boards (S3 with 4-8 MB PSRAM): open at the largest mode, switch
    // down afterwards - the only way a later upscale can produce frames.
    CHECK(cameraInitMode(1, 8u * MB) == CAM_INIT_SENSOR_MAX);
    CHECK(cameraInitMode(1, 6u * MB) == CAM_INIT_SENSOR_MAX);
    // Tight PSRAM (2 MB): VGA is the ceiling, per the low-PSRAM safe mode.
    CHECK(cameraInitMode(1, 2u * MB) == CAM_INIT_CAP_VGA);
    CHECK(cameraInitMode(1, 3u * MB) == CAM_INIT_SENSOR_MAX);
    CHECK(cameraInitMode(1, 3u * MB - 1) == CAM_INIT_CAP_VGA);
    // No PSRAM: one DRAM buffer at the requested size, no room to grow.
    CHECK(cameraInitMode(0, 0) == CAM_INIT_KEEP_REQUESTED);
    CHECK(cameraInitMode(0, 8u * MB) == CAM_INIT_KEEP_REQUESTED);
}
