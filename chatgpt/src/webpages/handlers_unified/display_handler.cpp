#include "display_handler.h"
#include "feature_flags.h"

#if ENABLE_LCD_SCREEN==1

#include "../../config_manager_runtime.h"
#include "../../languages/lang_active.h"
#include "../../screen.h"
#include "../../screen/display_profiles.h"
#include "../../screen/screen_capabilities.h"
#include "../../screen/screen_preview.h"
#include <ArduinoJson.h>

void handleDisplayConfigGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    const ScreenDisplayProfile prof = activeDisplayProfile();

    ScreenPreviewInfo info;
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
    info.canRotate    = screenCanRotate();
    info.canLines     = screenHasLineToggles();
    info.canContent   = screenViewConsumesCards();
    info.preview      = &screenManager.preview();

    // Built in a stack buffer by screenPreviewJson(); the only allocation is the
    // response String every JSON endpoint already makes. No framebuffer, no
    // bitmap, nothing kept on the device.
    char buf[768];
    screenPreviewJson(buf, sizeof(buf), info);
    res.sendJson(String(buf));
}

void handleDisplayConfigPost(HttpRequest& req, HttpResponse& res) {
    StaticJsonDocument<256> doc;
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

    configManager.saveSection("system");
    screenManager.applyDisplaySettings();   // panel follows without a reboot

    res.sendJson(String(F("{\"success\":true,\"message\":\"")) + L(activeLang->apiCfgSaved) + F("\"}"));
}

#endif // ENABLE_LCD_SCREEN
