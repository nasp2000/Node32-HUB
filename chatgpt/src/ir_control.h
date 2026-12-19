#pragma once
// IR temperature controller (MIT). Pure C++, no Arduino/ESP-IDF deps.
// Deterministic hysteresis + min-on/min-off + manual override.

#include <stdint.h>
#include "ir_ac_profiles.h"

namespace IrControl {

static const int16_t kTempMinDeci = 160; // 16.0 C
static const int16_t kTempMaxDeci = 300; // 30.0 C
static const int16_t kHystMinDeci  = 2;   // 0.2 C
static const int16_t kHystMaxDeci  = 30;  // 3.0 C

enum ControlMode : uint8_t {
    kModeOff  = 0,
    kModeCool = 1,
    kModeHeat = 2,
    kModeAuto = 3
};

enum Reason : uint8_t {
    kReasonOff = 0,
    kReasonProfileOff,
    kReasonNoProfile,
    kReasonSensorFault,
    kReasonInvalidProfile,
    kReasonManual,
    kReasonMinOn,
    kReasonMinOff,
    kReasonHeatOn,
    kReasonHeatOff,
    kReasonCoolOn,
    kReasonCoolOff,
    kReasonHold
};

struct Profile {
    bool valid;
    uint8_t mode;      // ControlMode
    int16_t targetDeci; // 160..300
    int16_t hystDeci;   // 2..30
    uint32_t minOnS;
    uint32_t minOffS;
    uint8_t fan;       // IrAc::Fan
    bool swing;
};

struct Override {
    bool active;
    uint8_t mode;      // ControlMode
    uint32_t expiresAtS; // 0 = no expiry (while active)
};

struct Input {
    uint32_t nowS;
    int16_t tempDeci;
    bool sensorOk;
    bool hasProfile;
    Profile profile;
    Override manual;
};

struct Memory {
    bool initialized;
    bool power;
    uint8_t lastMode; // ControlMode (cool/heat) for auto memory
    uint32_t lastOnS;
    uint32_t lastOffS;
    bool hasOnTime;
    bool hasOffTime;
};

struct Decision {
    bool power;
    uint8_t mode;      // ControlMode
    int16_t targetDeci;
    uint8_t fan;
    bool swing;
    uint8_t reason;
};

void initMemory(Memory& m);
bool validProfile(const Profile& p);
const char* reasonName(uint8_t r);
Decision decide(const Input& in, Memory& mem);

} // namespace IrControl
