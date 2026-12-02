#pragma once

// RS232 device modules — the shared UART2 has exactly one owner at a time.
//
// Pack-aware: a module only exists when its compile flag is on AND ENABLE_RS232
// is on. /rs232 -> Modules lists only the modules this build carries.
// Activation writes that device's default profile into the RS232 section (the
// /rs232 page can still override it afterwards) and deactivates the others.

#include <Arduino.h>
#include "feature_flags.h"

enum Rs232ModuleId : uint8_t {
    RS232_MOD_NONE = 0,
    RS232_MOD_TDK,
    RS232_MOD_STRUCTURES,
    RS232_MOD_IPG,
    RS232_MOD_RAMBOX
};

bool rs232ModulesAnyCompiled();
bool rs232ModuleCompiled(Rs232ModuleId id);
// Stable key ("tdk", "structures", "ipg", "rambox"); nullptr for NONE.
const char* rs232ModuleKey(Rs232ModuleId id);
// Short uppercase token for the day CSV name: TDK_/AMADA_/IPG_/RAMBOX_<date>.csv.
// Empty for NONE. Pure (header-only) so the naming is native-testable.
static inline const char* rs232ModuleFileTag(Rs232ModuleId id) {
    switch (id) {
        case RS232_MOD_TDK:        return "TDK";
        case RS232_MOD_STRUCTURES: return "AMADA";
        case RS232_MOD_IPG:        return "IPG";
        case RS232_MOD_RAMBOX:     return "RAMBOX";
        default:                   return "";
    }
}
// Reverse of rs232ModuleKey(); NONE for an unknown key.
Rs232ModuleId rs232ModuleFromKey(const String& key);
const char* rs232ModuleLabel(Rs232ModuleId id);
// Human profile line for the Modules tab ("9600 8N1 · 1.5 s").
const char* rs232ModuleProfile(Rs232ModuleId id);

Rs232ModuleId rs232ModulesActive();
bool rs232ModuleIsActive(Rs232ModuleId id);
bool rs232ModuleHidden(Rs232ModuleId id);

// Persists the choice and applies the profile. False when the module is not
// compiled in this build.
bool rs232ModulesActivate(Rs232ModuleId id);
void rs232ModulesDeactivate();
bool rs232ModulesSetHidden(Rs232ModuleId id, bool hidden);
bool rs232ModuleCanHide(Rs232ModuleId id);

// Boot: restore the active module without rewriting the RS232 profile (a user
// override on /rs232 must survive a reboot).
void rs232ModulesBegin();

// JSON for GET /api/rs232-modules.
String rs232ModulesJson();
