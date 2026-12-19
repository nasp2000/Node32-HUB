// Native tests for the Display tab data path (screen/screen_preview.h) and the
// line-3 content switch (ScreenCardList::keepFirst).
//
// The preview is TEXT: ScreenManager copies the last status render into fixed
// buffers and /api/display assembles its JSON in a stack buffer. Nothing here
// allocates, so the status loop and the endpoint stay heap-neutral.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "../../chatgpt/src/screen/screen_preview.h"
#include "../../chatgpt/src/screen/screen_cards.h"
#include "../../chatgpt/src/screen/screen_capabilities.h"

#include <ArduinoJson.h>

#include <cstdio>
#include <cstring>
#include <string>

#ifndef SRC_DIR_PATH
#define SRC_DIR_PATH "../../chatgpt/src"
#endif

namespace {

ScreenPreviewInfo baseInfo() {
    static ScreenPreviewText pv{};
    pv.valid = true;
    pv.cardCount = 3;
    screenPreviewSet(pv.line1, sizeof(pv.line1), "IP: 192.168.1.29");
    screenPreviewSet(pv.line2, sizeof(pv.line2), "Uptime: 3d 04:12 | Heap: 210KB");
    screenPreviewSet(pv.line3, sizeof(pv.line3), "TDK 600V 1.30A CV");
    screenPreviewSet(pv.auto1, sizeof(pv.auto1), "IP: 192.168.1.29");
    screenPreviewSet(pv.auto2, sizeof(pv.auto2), "Uptime: 3d 04:12 | Heap: 210KB");
    screenPreviewSet(pv.auto3, sizeof(pv.auto3), "TDK 600V 1.30A CV");

    ScreenPreviewInfo in{};
    in.profile = "SSD1306 0.96in";
    in.width = 128;
    in.height = 64;
    in.textSize = 2;
    in.brightness = 80;
    in.rotation = 2;
    in.line1 = true;
    in.line2 = false;
    in.line3 = true;
    in.primaryCards = true;
    in.cardSeconds = 10;
    in.scroll = true;
    in.nightEnabled = true;
    in.nightStart = 20;
    in.nightEnd = 8;
    in.nightBrightness = 30;
    in.theme = 3;
    in.clock = 4;
    in.canRotate = true;
    in.canLines = true;
    in.canContent = true;
    in.canNight = true;
    in.canScroll = true;
    in.canTheme = false;
    screenPreviewSet(in.src1, sizeof(in.src1), "clock");
    screenPreviewSet(in.src2, sizeof(in.src2), "storage");
    screenPreviewSet(in.src3, sizeof(in.src3), "auto");
    in.clock24h = true;
    static ScreenFieldValues fields{};
    fields.valid = true;
    screenPreviewSet(fields.clock, sizeof(fields.clock), "21:04");
    screenPreviewSet(fields.date, sizeof(fields.date), "02/12/2026");
    screenPreviewSet(fields.ip, sizeof(fields.ip), "IP: 192.168.1.29");
    screenPreviewSet(fields.ssid, sizeof(fields.ssid), "SSID: nasp2000");
    screenPreviewSet(fields.signal, sizeof(fields.signal), "Signal: |||");
    screenPreviewSet(fields.uptime, sizeof(fields.uptime), "Uptime: 3d 04:12");
    screenPreviewSet(fields.heap, sizeof(fields.heap), "Heap: 210KB");
    screenPreviewSet(fields.storage, sizeof(fields.storage), "SD: 12GB free");
    screenPreviewSet(fields.card, sizeof(fields.card), "TDK 600V 1.30A CV");
    screenPreviewSet(fields.temp, sizeof(fields.temp), "Temp: 24.1C");
    screenPreviewSet(fields.hum, sizeof(fields.hum), "Hum: 55%");
    screenPreviewSet(fields.press, sizeof(fields.press), "P: 1013hPa");
    screenPreviewSet(fields.gas, sizeof(fields.gas), "Gas: 412ppm");
    // tdk left empty: this build has no TDK module, so the page hides the option.
    in.fields = &fields;
    in.preview = &pv;
    return in;
}

} // namespace

TEST_CASE("the payload carries options, caps and the last render") {
    char buf[1536];
    const size_t n = screenPreviewJson(buf, sizeof(buf), baseInfo());
    CHECK(n > 0);
    CHECK(std::strlen(buf) == n);

    JsonDocument doc;
    REQUIRE(deserializeJson(doc, std::string(buf)) == DeserializationError::Ok);
    CHECK(doc["ok"].as<bool>());
    CHECK(std::string(doc["profile"].as<const char*>()) == "SSD1306 0.96in");
    CHECK(doc["w"].as<int>() == 128);
    CHECK(doc["h"].as<int>() == 64);
    CHECK(doc["textSize"].as<int>() == 2);
    CHECK(doc["brightness"].as<int>() == 80);
    CHECK(doc["rotation"].as<int>() == 2);
    CHECK(doc["lines"]["l1"].as<bool>());
    CHECK_FALSE(doc["lines"]["l2"].as<bool>());
    CHECK(doc["lines"]["l3"].as<bool>());
    CHECK(std::string(doc["content"].as<const char*>()) == "primary");
    CHECK(doc["cardsSeconds"].as<int>() == 10);
    CHECK(doc["scroll"].as<bool>());
    CHECK(doc["night"]["on"].as<bool>());
    CHECK(doc["night"]["start"].as<int>() == 20);
    CHECK(doc["night"]["end"].as<int>() == 8);
    CHECK(doc["night"]["brightness"].as<int>() == 30);
    CHECK(doc["theme"].as<int>() == 3);
    CHECK(doc["clock"].as<int>() == 4);
    CHECK(std::string(doc["sources"]["l1"].as<const char*>()) == "clock");
    CHECK(std::string(doc["sources"]["l2"].as<const char*>()) == "storage");
    CHECK(std::string(doc["sources"]["l3"].as<const char*>()) == "auto");
    CHECK(doc["clock24h"].as<bool>());
    CHECK(std::string(doc["fields"]["clock"].as<const char*>()) == "21:04");
    CHECK(std::string(doc["fields"]["date"].as<const char*>()) == "02/12/2026");
    CHECK(std::string(doc["fields"]["storage"].as<const char*>()) == "SD: 12GB free");
    CHECK(std::string(doc["fields"]["card"].as<const char*>()) == "TDK 600V 1.30A CV");
    CHECK(std::string(doc["fields"]["temp"].as<const char*>()) == "Temp: 24.1C");
    CHECK(std::string(doc["fields"]["press"].as<const char*>()) == "P: 1013hPa");
    CHECK(std::string(doc["fields"]["tdk"].as<const char*>()) == "");   // not compiled here
    CHECK(doc["caps"]["rotation"].as<bool>());
    CHECK(doc["caps"]["lines"].as<bool>());
    CHECK(doc["caps"]["content"].as<bool>());
    CHECK(doc["caps"]["night"].as<bool>());
    CHECK(doc["caps"]["scroll"].as<bool>());
    CHECK_FALSE(doc["caps"]["theme"].as<bool>());
    CHECK(doc["preview"]["valid"].as<bool>());
    CHECK(doc["preview"]["cards"].as<int>() == 3);
    CHECK(std::string(doc["preview"]["l1"].as<const char*>()) == "IP: 192.168.1.29");
    CHECK(std::string(doc["preview"]["l3"].as<const char*>()) == "TDK 600V 1.30A CV");
    CHECK(std::string(doc["preview"]["a1"].as<const char*>()) == "IP: 192.168.1.29");
    CHECK(std::string(doc["preview"]["a2"].as<const char*>()) == "Uptime: 3d 04:12 | Heap: 210KB");
}

TEST_CASE("a no-screen build advertises no capabilities and no preview") {
    ScreenPreviewInfo in = baseInfo();
    in.canRotate = false;
    in.canLines = false;
    in.canContent = false;
    in.preview = nullptr;

    char buf[1536];
    screenPreviewJson(buf, sizeof(buf), in);
    JsonDocument doc;
    REQUIRE(deserializeJson(doc, std::string(buf)) == DeserializationError::Ok);
    CHECK_FALSE(doc["caps"]["rotation"].as<bool>());
    CHECK_FALSE(doc["caps"]["lines"].as<bool>());
    CHECK_FALSE(doc["caps"]["content"].as<bool>());
    CHECK_FALSE(doc["preview"]["valid"].as<bool>());
    CHECK(doc["preview"]["cards"].as<int>() == 0);
}

TEST_CASE("quotes, backslashes and control bytes cannot break the JSON") {
    ScreenPreviewText pv{};
    pv.valid = true;
    screenPreviewSet(pv.line1, sizeof(pv.line1), "SSID \"x\\y\"\tz");
    ScreenPreviewInfo in = baseInfo();
    in.preview = &pv;

    char buf[1536];
    screenPreviewJson(buf, sizeof(buf), in);
    JsonDocument doc;
    REQUIRE(deserializeJson(doc, std::string(buf)) == DeserializationError::Ok);
    CHECK(std::string(doc["preview"]["l1"].as<const char*>()) == "SSID \"x\\y\" z");
}

TEST_CASE("buffers truncate without losing the terminator or overrunning") {
    char small[8];
    screenPreviewSet(small, sizeof(small), "0123456789");
    CHECK(std::strlen(small) == 7);
    CHECK(std::strcmp(small, "0123456") == 0);

    char empty[4] = {'X', 'X', 'X', 'X'};
    screenPreviewSet(empty, sizeof(empty), nullptr);
    CHECK(empty[0] == '\0');

    // A payload that does not fit: bounded, NUL-terminated, canary intact.
    char buf[96];
    std::memset(buf, 'Z', sizeof(buf));
    buf[sizeof(buf) - 1] = 'Q';
    ScreenPreviewInfo in = baseInfo();
    const size_t n = screenPreviewJson(buf, sizeof(buf) - 1, in);
    CHECK(n <= sizeof(buf) - 2);
    CHECK(buf[n] == '\0');
    CHECK(buf[sizeof(buf) - 1] == 'Q');
}

TEST_CASE("truncation never splits a UTF-8 sequence") {
    // 2-byte char (é = C3 A9) cut after its lead byte.
    char b1[3];
    screenPreviewSet(b1, sizeof(b1), "a\xC3\xA9x");
    CHECK(std::strcmp(b1, "a") == 0);

    // Complete 2-byte char at the end is kept.
    char b2[4];
    screenPreviewSet(b2, sizeof(b2), "a\xC3\xA9");
    CHECK(std::strcmp(b2, "a\xC3\xA9") == 0);

    // 3-byte char (€ = E2 82 AC) cut after two bytes.
    char b3[3];
    screenPreviewSet(b3, sizeof(b3), "a\xE2\x82\xACx");
    CHECK(std::strcmp(b3, "a") == 0);

    // 4-byte char (emoji) cut after two bytes.
    char b4[3];
    screenPreviewSet(b4, sizeof(b4), "a\xF0\x9F\x98\x80x");
    CHECK(std::strcmp(b4, "a") == 0);
}

TEST_CASE("content=primary keeps the highest-priority card only") {
    ScreenCardList cards;
    cards.add("! OFFLINE");
    cards.add("TDK 600V 1.30A CV");
    cards.add("AHT20 24.1C 55%");
    CHECK(cards.count() == 3);
    cards.keepFirst();
    CHECK(cards.count() == 1);
    REQUIRE(cards.at(0) != nullptr);
    CHECK(std::strcmp(cards.at(0)->text, "! OFFLINE") == 0);
    CHECK(cards.at(1) == nullptr);

    cards.keepFirst();                 // already one: no-op, no crash
    CHECK(cards.count() == 1);

    ScreenCardList emptyList;
    emptyList.keepFirst();
    CHECK(emptyList.count() == 0);
}

#if ENABLE_LCD_SCREEN==1
TEST_CASE("line sources round-trip and resolve to their field") {
    for (uint8_t i = 0; i < SCREEN_SRC_COUNT; i++) {
        CHECK(screenLineSourceFromId(screenLineSourceId(i)) == i);
    }
    CHECK(screenLineSourceFromId("nonsense") == SCREEN_SRC_AUTO);
    CHECK(screenLineSourceFromId(nullptr) == SCREEN_SRC_AUTO);
    CHECK(std::string(screenLineSourceId(SCREEN_SRC_CLOCK)) == "clock");
    CHECK(std::string(screenLineSourceId(SCREEN_SRC_CARDS)) == "cards");

    ScreenFieldValues f{};
    screenPreviewSet(f.clock, sizeof(f.clock), "21:04");
    screenPreviewSet(f.card, sizeof(f.card), "TDK");
    CHECK(std::string(screenLineSourceValue(SCREEN_SRC_CLOCK, f)) == "21:04");
    CHECK(std::string(screenLineSourceValue(SCREEN_SRC_CARDS, f)) == "TDK");
    screenPreviewSet(f.temp, sizeof(f.temp), "Temp: 24.1C");
    CHECK(std::string(screenLineSourceValue(SCREEN_SRC_TEMP, f)) == "Temp: 24.1C");
    CHECK(std::string(screenLineSourceId(SCREEN_SRC_TEMP)) == "temp");
    CHECK(std::string(screenLineSourceId(SCREEN_SRC_TDK)) == "tdk");
    CHECK(screenLineSourceValue(SCREEN_SRC_AUTO, f) == nullptr);   // keep the template line
}

TEST_CASE("a line composes multiple selected fields in order") {
    ScreenFieldValues f{};
    screenPreviewSet(f.clock, sizeof(f.clock), "21:04");
    screenPreviewSet(f.temp, sizeof(f.temp), "Temp: 24.1C");
    screenPreviewSet(f.hum, sizeof(f.hum), "Hum: 55%");
    char out[96];
    CHECK(screenLineCompose("clock,temp,hum", f, out, sizeof(out)));
    CHECK(std::string(out) == "21:04 | Temp: 24.1C | Hum: 55%");
    CHECK(screenLineCompose("auto,clock", f, out, sizeof(out)));
    CHECK(std::string(out) == "21:04");
    CHECK_FALSE(screenLineCompose("auto", f, out, sizeof(out)));
    CHECK_FALSE(screenLineCompose("", f, out, sizeof(out)));
}

TEST_CASE("night window wraps midnight and end is exclusive") {
    CHECK(screenNightActive(20, 20, 8));
    CHECK(screenNightActive(23, 20, 8));
    CHECK(screenNightActive(0, 20, 8));
    CHECK(screenNightActive(7, 20, 8));
    CHECK_FALSE(screenNightActive(8, 20, 8));
    CHECK_FALSE(screenNightActive(12, 20, 8));
    CHECK_FALSE(screenNightActive(19, 20, 8));
    // Same-day window (e.g. siesta 13 -> 15) still works.
    CHECK(screenNightActive(13, 13, 15));
    CHECK_FALSE(screenNightActive(15, 13, 15));
}

TEST_CASE("brightness percent maps onto the contrast register") {
    CHECK(screenBrightnessToContrast(10) == 25);
    CHECK(screenBrightnessToContrast(45) == 114);
    CHECK(screenBrightnessToContrast(100) == 255);
    CHECK(screenBrightnessToContrast(0) == 25);     // clamped low
    CHECK(screenBrightnessToContrast(200) == 255);  // clamped high
}

TEST_CASE("scheduled brightness uses the night level inside the window") {
    CHECK(screenScheduledBrightness(100, false, 30) == 100);
    CHECK(screenScheduledBrightness(100, true, 30) == 30);
    CHECK(screenScheduledBrightness(20, true, 30) == 30);  // night level is exact
}

TEST_CASE("OLED brightness never undoes itself through dim()") {
    // Adafruit_SSD1306::dim() rewrites SETCONTRAST to 0 or its internal 143, so
    // pairing it with our contrast value made every brightness >=32 a no-op
    // (the reported bug). The register write must stay the only one.
    FILE* f = fopen(std::string(std::string(SRC_DIR_PATH) + "/screen.cpp").c_str(), "rb");
    REQUIRE(f != nullptr);
    std::string src;
    char buf[4096];
    size_t got;
    while ((got = fread(buf, 1, sizeof(buf), f)) > 0) src.append(buf, got);
    fclose(f);
    CHECK(src.find("oled.dim(brightness") == std::string::npos);
}

TEST_CASE("the save document is sized for the whole payload") {
    // T61 grew the POST body to ~21 members (night/theme/clock); the old 256
    // returned NoMemory, the handler answered "Invalid JSON" and nothing saved
    // (which is also why the brightness slider looked dead on the device).
    FILE* f = fopen(std::string(std::string(SRC_DIR_PATH) + "/webpages/handlers_unified/display_handler.cpp").c_str(), "rb");
    REQUIRE(f != nullptr);
    std::string src;
    char buf[4096];
    size_t got;
    while ((got = fread(buf, 1, sizeof(buf), f)) > 0) src.append(buf, got);
    fclose(f);
    CHECK(src.find("StaticJsonDocument<768>") != std::string::npos);
    CHECK(src.find("StaticJsonDocument<256>") == std::string::npos);
}

TEST_CASE("capabilities follow the compiled screen") {
    CHECK(screenCanRotate() == (SCREEN_TYPE != 3));
    CHECK(screenHasLineToggles() == (SCREEN_TYPE == 1 || SCREEN_TYPE == 3));
#if SCREEN_TYPE == 2 && defined(SELECTED_PACK) && \
    ((SELECTED_PACK == PACK_RAMBOX) || (SELECTED_PACK == PACK_ENVIRONMENT))
    CHECK_FALSE(screenViewConsumesCards());
#else
    CHECK(screenViewConsumesCards());
#endif
}
#endif
