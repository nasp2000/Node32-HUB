#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "ir_ac_profiles.h"
#include "ir_learning.h"
#include "ir_config.h"

#include <string.h>
#include <string>
#include <map>

static IrAc::State sampleState() {
    IrAc::State s;
    s.power = true;
    s.mode = IrAc::kModeCool;
    s.tempC = 24;
    s.fan = IrAc::kFanAuto;
    s.swing = false;
    return s;
}

TEST_CASE("IR AC state validation ranges") {
    IrAc::State s = sampleState();
    CHECK(IrAc::validState(s));
    s.tempC = 16; CHECK(IrAc::validState(s));
    s.tempC = 30; CHECK(IrAc::validState(s));
    s.tempC = 15; CHECK_FALSE(IrAc::validState(s));
    s.tempC = 31; CHECK_FALSE(IrAc::validState(s));
    s = sampleState(); s.mode = IrAc::kModeCount; CHECK_FALSE(IrAc::validState(s));
    s = sampleState(); s.fan = IrAc::kFanCount; CHECK_FALSE(IrAc::validState(s));
}

TEST_CASE("IR AC brand name parsing") {
    IrAc::Brand b;
    CHECK(IrAc::brandFromName("haier", b)); CHECK(b == IrAc::kBrandHaier);
    CHECK(IrAc::brandFromName("Haier", b)); CHECK(b == IrAc::kBrandHaier);
    CHECK(IrAc::brandFromName("bekko", b)); CHECK(b == IrAc::kBrandBeko);
    CHECK(IrAc::brandFromName("Beko", b)); CHECK(b == IrAc::kBrandBeko);
    CHECK_FALSE(IrAc::brandFromName("samsung", b));
    CHECK_FALSE(IrAc::brandFromName(nullptr, b));
}

TEST_CASE("IR AC encode/decode round-trip Haier") {
    IrAc::State s = sampleState();
    uint16_t t[IrAc::kAcTimingsCount];
    size_t n = IrAc::encodeState(IrAc::kBrandHaier, s, t, IrAc::kAcTimingsCount);
    CHECK(n == IrAc::kAcTimingsCount);
    IrAc::Brand b; IrAc::State out;
    CHECK(IrAc::decodeState(t, n, b, out));
    CHECK(b == IrAc::kBrandHaier);
    CHECK(out.power == s.power);
    CHECK(out.mode == s.mode);
    CHECK(out.tempC == s.tempC);
    CHECK(out.fan == s.fan);
    CHECK(out.swing == s.swing);
}

TEST_CASE("IR AC encode/decode round-trip Beko all modes") {
    IrAc::State s = sampleState();
    s.swing = true;
    for (uint8_t mode = 0; mode < IrAc::kModeCount; mode++) {
        for (uint8_t temp = 16; temp <= 30; temp++) {
            s.mode = mode;
            s.tempC = temp;
            s.fan = (uint8_t)(temp % IrAc::kFanCount);
            uint16_t t[IrAc::kAcTimingsCount];
            size_t n = IrAc::encodeState(IrAc::kBrandBeko, s, t, IrAc::kAcTimingsCount);
            REQUIRE(n == IrAc::kAcTimingsCount);
            IrAc::Brand b; IrAc::State out;
            REQUIRE(IrAc::decodeState(t, n, b, out));
            CHECK(b == IrAc::kBrandBeko);
            CHECK(out.mode == mode);
            CHECK(out.tempC == temp);
            CHECK(out.fan == s.fan);
            CHECK(out.swing == true);
        }
    }
}

TEST_CASE("IR AC invalid state rejected") {
    IrAc::State s = sampleState();
    uint16_t t[IrAc::kAcTimingsCount];
    s.tempC = 40;
    CHECK(IrAc::encodeState(IrAc::kBrandHaier, s, t, IrAc::kAcTimingsCount) == 0);
    s = sampleState(); s.mode = 99;
    CHECK(IrAc::encodeState(IrAc::kBrandBeko, s, t, IrAc::kAcTimingsCount) == 0);
    CHECK(IrAc::encodeState((IrAc::Brand)9, sampleState(), t, IrAc::kAcTimingsCount) == 0);
    CHECK(IrAc::encodeState(IrAc::kBrandHaier, sampleState(), t, 10) == 0);
}

TEST_CASE("IR AC decode rejects corrupted timings") {
    IrAc::State s = sampleState();
    uint16_t t[IrAc::kAcTimingsCount];
    size_t n = IrAc::encodeState(IrAc::kBrandHaier, s, t, IrAc::kAcTimingsCount);
    REQUIRE(n == IrAc::kAcTimingsCount);
    // bad header
    uint16_t bad[IrAc::kAcTimingsCount]; memcpy(bad, t, sizeof(t)); bad[0] = 100;
    IrAc::Brand b; IrAc::State out;
    CHECK_FALSE(IrAc::decodeState(bad, n, b, out));
    // bad bit space
    memcpy(bad, t, sizeof(t)); bad[5] = 900; // invalid space
    CHECK_FALSE(IrAc::decodeState(bad, n, b, out));
    // wrong length
    CHECK_FALSE(IrAc::decodeState(t, n - 1, b, out));
}

TEST_CASE("IR AC decode rejects checksum corruption") {
    IrAc::State s = sampleState();
    uint16_t t[IrAc::kAcTimingsCount];
    size_t n = IrAc::encodeState(IrAc::kBrandHaier, s, t, IrAc::kAcTimingsCount);
    REQUIRE(n == IrAc::kAcTimingsCount);
    // flip a data bit (bit 0 of byte 0 = brand, toggles Haier/Beko but also checksum)
    uint16_t bad[IrAc::kAcTimingsCount]; memcpy(bad, t, sizeof(t));
    // change first data bit space from 0->1 or 1->0
    bad[3] = (bad[3] > 1000) ? 500 : 1500;
    IrAc::Brand b; IrAc::State out;
    CHECK_FALSE(IrAc::decodeState(bad, n, b, out));
}

// ---- Learning catalog ----

static void fillTimings(uint16_t* t, size_t n, uint16_t base) {
    for (size_t i = 0; i < n; i++) t[i] = (uint16_t)(base + (i % 10) * 10);
}

TEST_CASE("IR learning add/get/remove and limits") {
    IrLearning::Catalog cat;
    IrLearning::init(cat);
    CHECK(cat.count == 0);

    uint16_t t[20]; fillTimings(t, 20, 500);
    CHECK(IrLearning::add(cat, "power_on", "ON", t, 20));
    CHECK(cat.count == 1);
    const IrLearning::Command* c = IrLearning::get(cat, "power_on");
    REQUIRE(c != nullptr);
    CHECK(strcmp(c->button, "ON") == 0);
    CHECK(c->count == 20);
    CHECK(c->timings[0] == 500);

    CHECK_FALSE(IrLearning::add(cat, "bad name", "ON", t, 20)); // space invalid
    CHECK_FALSE(IrLearning::add(cat, "ok", "ON", t, 1)); // too short

    // fill to max
    for (size_t i = 1; i < IrLearning::kMaxCommands; i++) {
        char name[16]; snprintf(name, sizeof(name), "cmd_%u", (unsigned)i);
        CHECK(IrLearning::add(cat, name, "BTN", t, 20));
    }
    CHECK(cat.count == IrLearning::kMaxCommands);
    CHECK_FALSE(IrLearning::add(cat, "overflow", "BTN", t, 20));

    CHECK(IrLearning::remove(cat, "power_on"));
    CHECK(cat.count == IrLearning::kMaxCommands - 1);
    CHECK(IrLearning::get(cat, "power_on") == nullptr);
    CHECK_FALSE(IrLearning::remove(cat, "power_on"));
}

TEST_CASE("IR learning rejects invalid timings and duplicate update") {
    IrLearning::Catalog cat; IrLearning::init(cat);
    uint16_t t[10]; fillTimings(t, 10, 500);
    CHECK_FALSE(IrLearning::validTimings(nullptr, 10));
    t[3] = 0; CHECK_FALSE(IrLearning::add(cat, "x", "ON", t, 10));
    t[3] = 50000; CHECK_FALSE(IrLearning::add(cat, "x", "ON", t, 10));
    t[3] = 500; CHECK(IrLearning::add(cat, "x", "ON", t, 10));
    // update same name
    uint16_t t2[10]; fillTimings(t2, 10, 700);
    CHECK(IrLearning::add(cat, "x", "OFF", t2, 10));
    const IrLearning::Command* c = IrLearning::get(cat, "x");
    REQUIRE(c != nullptr);
    CHECK(strcmp(c->button, "OFF") == 0);
    CHECK(c->timings[0] == 700);
    CHECK(cat.count == 1);
}

// ---- Config JSON / atomic save ----

struct MemFs {
    std::map<std::string, std::string> files;
    bool failWrite;
    bool failRename;
    MemFs() : failWrite(false), failRename(false) {}
};

static bool memRead(const char* path, std::string& out, void* ctx) {
    MemFs* fs = (MemFs*)ctx;
    std::map<std::string, std::string>::iterator it = fs->files.find(path);
    if (it == fs->files.end()) return false;
    out = it->second; return true;
}
static bool memWrite(const char* path, const char* data, size_t len, void* ctx) {
    MemFs* fs = (MemFs*)ctx;
    if (fs->failWrite) return false;
    fs->files[path] = std::string(data, len); return true;
}
static bool memRename(const char* from, const char* to, void* ctx) {
    MemFs* fs = (MemFs*)ctx;
    if (fs->failRename) return false;
    std::map<std::string, std::string>::iterator it = fs->files.find(from);
    if (it == fs->files.end()) return false;
    fs->files[to] = it->second; fs->files.erase(it); return true;
}

static IrConfigStore::FileBackend memBackend(MemFs& fs) {
    IrConfigStore::FileBackend fb; fb.readFile = memRead; fb.writeFile = memWrite; fb.renameFile = memRename; fb.ctx = &fs; return fb;
}

TEST_CASE("IR config JSON round-trip") {
    IrConfigStore::IrConfig cfg;
    IrConfigStore::setDefaults(cfg);
    cfg.haierEnabled = true;
    cfg.bekkoEnabled = false;
    cfg.haier.power = false; cfg.haier.mode = IrAc::kModeHeat; cfg.haier.tempC = 28; cfg.haier.fan = IrAc::kFanHigh; cfg.haier.swing = true;
    uint16_t t[10]; fillTimings(t, 10, 600);
    CHECK(IrLearning::add(cfg.learned, "power_on", "ON", t, 10));

    std::string json = IrConfigStore::toJson(cfg);
    IrConfigStore::IrConfig out;
    CHECK(IrConfigStore::fromJson(json.c_str(), json.size(), out));
    CHECK(out.haierEnabled == true);
    CHECK(out.bekkoEnabled == false);
    CHECK(out.haier.power == false);
    CHECK(out.haier.mode == IrAc::kModeHeat);
    CHECK(out.haier.tempC == 28);
    CHECK(out.haier.fan == IrAc::kFanHigh);
    CHECK(out.haier.swing == true);
    CHECK(out.learned.count == 1);
    const IrLearning::Command* c = IrLearning::get(out.learned, "power_on");
    REQUIRE(c != nullptr);
    CHECK(c->timings[2] == 620);
}

TEST_CASE("IR config rejects invalid JSON/state") {
    IrConfigStore::IrConfig out;
    CHECK_FALSE(IrConfigStore::fromJson("{bad", 4, out));
    // temp out of range
    const char* bad = "{\"haierEnabled\":true,\"bekkoEnabled\":true,"
      "\"haier\":{\"power\":true,\"mode\":0,\"tempC\":99,\"fan\":0,\"swing\":false},"
      "\"bekko\":{\"power\":true,\"mode\":0,\"tempC\":24,\"fan\":0,\"swing\":false},\"learned\":[]}";
    CHECK_FALSE(IrConfigStore::fromJson(bad, strlen(bad), out));
}

TEST_CASE("IR config atomic save/load with mem backend") {
    MemFs fs;
    IrConfigStore::FileBackend fb = memBackend(fs);
    IrConfigStore::IrConfig cfg; IrConfigStore::setDefaults(cfg);
    cfg.bekko.tempC = 21;
    uint16_t t[8]; fillTimings(t, 8, 400);
    CHECK(IrLearning::add(cfg.learned, "temp_up", "TEMP_UP", t, 8));
    CHECK(IrConfigStore::saveAtomic("/config/ir.json", cfg, fb));
    // tmp must not remain
    CHECK(fs.files.find("/config/ir.json.tmp") == fs.files.end());
    CHECK(fs.files.find("/config/ir.json") != fs.files.end());

    IrConfigStore::IrConfig loaded;
    CHECK(IrConfigStore::load("/config/ir.json", loaded, fb));
    CHECK(loaded.bekko.tempC == 21);
    CHECK(loaded.learned.count == 1);
}

TEST_CASE("IR config atomic save failure does not commit target") {
    MemFs fs;
    IrConfigStore::FileBackend fb = memBackend(fs);
    IrConfigStore::IrConfig cfg; IrConfigStore::setDefaults(cfg);
    CHECK(IrConfigStore::saveAtomic("/config/ir.json", cfg, fb));
    std::string original = fs.files["/config/ir.json"];

    cfg.haier.tempC = 17;
    fs.failRename = true;
    CHECK_FALSE(IrConfigStore::saveAtomic("/config/ir.json", cfg, fb));
    // original remains untouched
    CHECK(fs.files["/config/ir.json"] == original);
    // tmp was written (rename failed) - acceptable; target preserved is the guarantee
}

TEST_CASE("IR learning stores a generic description of what the button does") {
    IrLearning::Catalog cat;
    IrLearning::init(cat);
    uint16_t t[20]; fillTimings(t, 20, 500);
    CHECK(IrLearning::add(cat, "tv_vol_up", "Volume up", t, 20));
    const IrLearning::Command* c = IrLearning::get(cat, "tv_vol_up");
    REQUIRE(c != nullptr);
    CHECK(strcmp(c->button, "Volume up") == 0);
    CHECK_FALSE(IrLearning::add(cat, "bad_desc", "Quote \"x", t, 20));
    CHECK_FALSE(IrLearning::add(cat, "bad_desc2", " leading", t, 20));
    CHECK_FALSE(IrLearning::add(cat, "bad_desc3", "123456789012345678901234567890123", t, 20));
    CHECK_FALSE(IrLearning::add(cat, "no_desc", "", t, 20));
}
