#include "display_handler.h"
#include "feature_flags.h"

#if ENABLE_LCD_SCREEN==1

#include "../../config_manager_runtime.h"
#include "../../languages/lang_active.h"
#include "../../screen.h"
#include "../../screen/display_profiles.h"
#include "../../screen/screen_capabilities.h"
#include "../../screen/screen_preview.h"
#if SCREEN_TYPE == 3
#include "../../touch7_config.h"
#include "../../touch7_display.h"
#include "../../touch7_peers_logic.h"
#endif
#include <ArduinoJson.h>

void handleDisplayConfigGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    const ScreenDisplayProfile prof = activeDisplayProfile();

    ScreenPreviewInfo info{};   // zero-init: theme/clock only exist on Touch7
    info.profile      = prof.label;
    info.width        = prof.widthPx;
    info.height       = prof.heightPx;
    info.textSize     = prof.textSize;
    info.brightness   = configManager.getDisplayBrightness();
    info.rotation     = configManager.getDisplayRotation();
    info.line1        = configManager.getDisplayLineEnabled(1);
    info.line2        = configManager.getDisplayLineEnabled(2);
    info.line3        = configManager.getDisplayLineEnabled(3);
    info.primaryCards = configManager.getDisplayPrimaryCardsOnly();
    info.cardSeconds  = configManager.getDisplayCardSeconds();
    info.scroll       = configManager.getDisplayScrollEnabled();
    info.nightEnabled = configManager.getDisplayNightEnabled();
    info.nightStart   = configManager.getDisplayNightStart();
    info.nightEnd     = configManager.getDisplayNightEnd();
    info.nightBrightness = configManager.getDisplayNightBrightness();
#if SCREEN_TYPE == 3
    info.theme = touch7ConfigManager.isInitialized() ? touch7ConfigManager.getConfig().theme : 1;
    info.clock = touch7ConfigManager.isInitialized() ? touch7ConfigManager.getConfig().clock_style : 0;
#endif
    info.canRotate    = screenCanRotate();
    info.canLines     = screenHasLineToggles();
    info.canContent   = screenViewConsumesCards();
    info.canNight     = screenHasNightBrightness();
    info.canScroll    = (SCREEN_TYPE != 3);
    info.canTheme     = (SCREEN_TYPE == 3);
    { String e1 = configManager.getDisplayLineExpr(1); strncpy(info.src1, e1.c_str(), sizeof(info.src1)-1); info.src1[sizeof(info.src1)-1]=0; }
    { String e2 = configManager.getDisplayLineExpr(2); strncpy(info.src2, e2.c_str(), sizeof(info.src2)-1); info.src2[sizeof(info.src2)-1]=0; }
    { String e3 = configManager.getDisplayLineExpr(3); strncpy(info.src3, e3.c_str(), sizeof(info.src3)-1); info.src3[sizeof(info.src3)-1]=0; }
    info.clock24h     = configManager.getDisplayClock24h();
    info.preview      = &screenManager.preview();
    info.fields       = &screenManager.fields();

    // Built in a stack buffer by screenPreviewJson(); the only allocation is the
    // response String every JSON endpoint already makes. No framebuffer, no
    // bitmap, nothing kept on the device.
    char buf[1536];   // preview + auto lines + the field set (T63)
    screenPreviewJson(buf, sizeof(buf), info);
    res.sendJson(String(buf));
}

void handleDisplayConfigPost(HttpRequest& req, HttpResponse& res) {
    // 21 members + the nested night object (~370 bytes of slots): 256 returned
    // NoMemory for the T61 body, which the page showed as "Invalid JSON".
    StaticJsonDocument<768> doc;
    if (deserializeJson(doc, req.body) != DeserializationError::Ok) {
        res.send(400, F("application/json"), String(F("{\"ok\":false,\"msg\":\"")) + L(activeLang->apiJsonInvalid) + F("\"}"));
        return;
    }

    if (doc.containsKey("brightness")) {
        if (!doc["brightness"].is<int>()) {
            res.send(400, F("application/json"), F("{\"ok\":false,\"msg\":\"brightness\"}"));
            return;
        }
        configManager.setDisplayBrightness((uint8_t)doc["brightness"].as<int>());
    }
    if (doc.containsKey("rotation")) {
        if (!doc["rotation"].is<int>()) {
            res.send(400, F("application/json"), F("{\"ok\":false,\"msg\":\"rotation\"}"));
            return;
        }
        configManager.setDisplayRotation((uint8_t)doc["rotation"].as<int>());
    }
    if (doc.containsKey("l1")) configManager.setDisplayLineEnabled(1, doc["l1"].as<bool>());
    if (doc.containsKey("l2")) configManager.setDisplayLineEnabled(2, doc["l2"].as<bool>());
    if (doc.containsKey("l3")) configManager.setDisplayLineEnabled(3, doc["l3"].as<bool>());
    if (doc.containsKey("content")) {
        const char* v = doc["content"].as<const char*>();
        configManager.setDisplayPrimaryCardsOnly(v && strcmp(v, "primary") == 0);
    }
    if (doc.containsKey("cardsSeconds")) {
        configManager.setDisplayCardSeconds((uint8_t)doc["cardsSeconds"].as<int>());
    }
    if (doc.containsKey("scroll")) configManager.setDisplayScrollEnabled(doc["scroll"].as<bool>());
    if (doc["sources"].is<JsonObject>()) {
        JsonObject sources = doc["sources"].as<JsonObject>();
        if (sources.containsKey("l1")) configManager.setDisplayLineExpr(1, sources["l1"].as<const char*>());
        if (sources.containsKey("l2")) configManager.setDisplayLineExpr(2, sources["l2"].as<const char*>());
        if (sources.containsKey("l3")) configManager.setDisplayLineExpr(3, sources["l3"].as<const char*>());
    }
    if (doc.containsKey("clock24h")) configManager.setDisplayClock24h(doc["clock24h"].as<bool>());
    if (doc["night"].is<JsonObject>()) {
        JsonObject night = doc["night"].as<JsonObject>();
        if (night.containsKey("on")) configManager.setDisplayNightEnabled(night["on"].as<bool>());
        if (night.containsKey("start")) configManager.setDisplayNightStart((uint8_t)night["start"].as<int>());
        if (night.containsKey("end")) configManager.setDisplayNightEnd((uint8_t)night["end"].as<int>());
        if (night.containsKey("brightness")) configManager.setDisplayNightBrightness((uint8_t)night["brightness"].as<int>());
    }
#if SCREEN_TYPE == 3
    if (doc.containsKey("theme")) {
        const int t = doc["theme"].as<int>();
        if (touch7ThemeValid(t)) {
            char js[32];
            snprintf(js, sizeof(js), "{\"theme\":%d}", t);
            if (touch7ConfigManager.updateFromJsonDeferred(String(js))) {
                touch7Display.applyTheme((uint8_t)t);
            }
        }
    }
    if (doc.containsKey("clock")) {
        const int c = doc["clock"].as<int>();
        if (touch7ClockValid(c)) {
            char js[40];
            snprintf(js, sizeof(js), "{\"clock_style\":%d}", c);
            if (touch7ConfigManager.updateFromJsonDeferred(String(js))) {
                touch7Display.applyClockStyle((uint8_t)c);
            }
        }
    }
#endif

    configManager.saveSection("system");
    screenManager.applyDisplaySettings();   // panel follows without a reboot

    res.sendJson(String(F("{\"success\":true,\"message\":\"")) + L(activeLang->apiCfgSaved) + F("\"}"));
}

#endif // ENABLE_LCD_SCREEN
