#include "rs232_modules.h"
#include "feature_flags.h"

#if ENABLE_RS232 == 1

#include "ConfigManager.h"
#include "commands.h"          // setRS232BaudrateByIndex
#include "log.h"               // INFO / WARN

extern ConfigManager configManager;

#if ENABLE_UNIKON == 1
#include "unikon_protocol.h"
#endif
#if ENABLE_BRICON == 1
#include "bricon_protocol.h"
#endif

// Runtime RS232 globals owned by diagnostics_impl.h / web_shared_logic.h.
extern bool rs232_enabled;
extern int rs232_baudrate_index;
extern int rs232_baudrate;
extern bool rs232_invert_pins;
extern int rs232_data_bits;
extern String rs232_parity;
extern int rs232_stop_bits;
extern int rs232_read_timeout_ms;
extern void applyRS232Config();

static const Rs232ModuleId kOrder[] = {
    RS232_MOD_TDK, RS232_MOD_STRUCTURES, RS232_MOD_IPG, RS232_MOD_RAMBOX
};

bool rs232ModuleCompiled(Rs232ModuleId id) {
    switch (id) {
        case RS232_MOD_TDK:
#if ENABLE_TDK_LAMBDA == 1
            return true;
#else
            return false;
#endif
        case RS232_MOD_STRUCTURES:
#if ENABLE_STRUCTURES_PAGE == 1
            return true;
#else
            return false;
#endif
        case RS232_MOD_IPG:
#if ENABLE_IPG_LASER == 1
            return true;
#else
            return false;
#endif
        case RS232_MOD_RAMBOX:
#if ENABLE_UNIKON == 1 || ENABLE_BRICON == 1
            return true;
#else
            return false;
#endif
        default:
            return false;
    }
}

bool rs232ModulesAnyCompiled() {
    for (uint8_t i = 0; i < sizeof(kOrder) / sizeof(kOrder[0]); ++i) {
        if (rs232ModuleCompiled(kOrder[i])) return true;
    }
    return false;
}

const char* rs232ModuleKey(Rs232ModuleId id) {
    switch (id) {
        case RS232_MOD_TDK:        return "tdk";
        case RS232_MOD_STRUCTURES: return "structures";
        case RS232_MOD_IPG:        return "ipg";
        case RS232_MOD_RAMBOX:     return "rambox";
        default:                   return "";
    }
}

const char* rs232ModuleLabel(Rs232ModuleId id) {
    switch (id) {
        case RS232_MOD_TDK:        return "TDK-Lambda PSU";
        case RS232_MOD_STRUCTURES: return "Amada / Structures";
        case RS232_MOD_IPG:        return "IPG Laser";
        case RS232_MOD_RAMBOX:     return "RAMBOX";
        default:                   return "";
    }
}

// Defaults on activation. Documentation: TDK Genesys 9600 8N1; Amada ISQ20
// manual §4.2.5 lists 2400/9600/38400/115200 (no 57600) and the installed
// machine runs 115200; IPG Laser 57600 8N1.
const char* rs232ModuleProfile(Rs232ModuleId id) {
    switch (id) {
        case RS232_MOD_TDK:        return "9600 8N1 · 1.5 s";
        case RS232_MOD_STRUCTURES: return "115200 8N1";
        case RS232_MOD_IPG:        return "57600 8N1";
        case RS232_MOD_RAMBOX:     return "9600 8N1 / 8N2";
        default:                   return "";
    }
}

static Rs232ModuleId fromKey(const String& key) {
    if (key == "tdk") return RS232_MOD_TDK;
    if (key == "structures") return RS232_MOD_STRUCTURES;
    if (key == "ipg") return RS232_MOD_IPG;
    if (key == "rambox") return RS232_MOD_RAMBOX;
    return RS232_MOD_NONE;
}

Rs232ModuleId rs232ModuleFromKey(const String& key) { return fromKey(key); }

static bool ramboxEnabled() {
#if ENABLE_UNIKON == 1
    if (unikonIsEnabled()) return true;
#endif
#if ENABLE_BRICON == 1
    if (briconIsEnabled()) return true;
#endif
    return false;
}

Rs232ModuleId rs232ModulesActive() {
    // RAMBOX has its own enable switches on /rambox; derive the owner from them.
    if (ramboxEnabled()) return RS232_MOD_RAMBOX;
    Rs232ModuleId id = fromKey(configManager.getRs232ModuleActive());
    return rs232ModuleCompiled(id) ? id : RS232_MOD_NONE;
}

bool rs232ModuleIsActive(Rs232ModuleId id) {
    return id != RS232_MOD_NONE && rs232ModulesActive() == id;
}

// Literal keys: ArduinoJson keeps the const char* by reference, so this must
// never return a pointer into a temporary String.
static const char* rs232ModuleHiddenKey(Rs232ModuleId id) {
    switch (id) {
        case RS232_MOD_TDK:        return "hide_tdk";
        case RS232_MOD_STRUCTURES: return "hide_structures";
        case RS232_MOD_IPG:        return "hide_ipg";
        case RS232_MOD_RAMBOX:     return "hide_rambox";
        default:                   return "hide_unknown";
    }
}

bool rs232ModuleHidden(Rs232ModuleId id) {
    if (!rs232ModuleCompiled(id)) return false;
    return configManager.getRs232ModuleHidden(rs232ModuleHiddenKey(id));
}

// Hiding is a home-page preference, not an ownership change: the active
// module can hide its button too (the port stays owned; /rs232 keeps
// "Deactivate all" and the row is still listed here).
bool rs232ModuleCanHide(Rs232ModuleId id) {
    return rs232ModuleCompiled(id);
}

bool rs232ModulesSetHidden(Rs232ModuleId id, bool hidden) {
    if (!rs232ModuleCompiled(id)) return false;
    if (hidden && !rs232ModuleCanHide(id)) return false;
    configManager.setRs232ModuleHidden(rs232ModuleHiddenKey(id), hidden);
    configManager.saveSection("rs232");
    return true;
}

static void disableTdk() {
#if ENABLE_TDK_LAMBDA == 1
    if (configManager.getTdkLambdaEnabled()) configManager.setTdkLambdaEnabled(false);
#endif
}

static void disableRambox() {
#if ENABLE_UNIKON == 1
    if (unikonIsEnabled()) {
        UnikonConfig c = unikonGetConfig();
        c.enabled = false;
        unikonSetConfig(c);
    }
#endif
#if ENABLE_BRICON == 1
    if (briconIsEnabled()) {
        BriconConfig c = briconGetConfig();
        c.enabled = false;
        briconSetConfig(c);
    }
#endif
}

// Writes the device defaults into the RS232 section AND the live port. This is
// the only place that overwrites the port; afterwards /rs232 may override it.
static void applyProfile(Rs232ModuleId id) {
    int index = 3;              // 9600
    int dataBits = 8;
    const char* parity = "none";
    int stopBits = 1;
    int timeoutMs = 1000;

    if (id == RS232_MOD_TDK) {
        timeoutMs = 1500;
    } else if (id == RS232_MOD_IPG) {
        index = 6;              // 57600
    } else if (id == RS232_MOD_STRUCTURES) {
        index = 7;              // 115200 (installed Amada ISQ20 link)
    }

    configManager.setRs232Enabled(true);
    configManager.setRs232BaudrateIndex(index);
    configManager.setRs232DataBits(dataBits);
    configManager.setRs232Parity(parity);
    configManager.setRs232StopBits(stopBits);
    configManager.setRs232ReadTimeoutMs(timeoutMs);
    configManager.setRs232UseXonXoff(false);
    configManager.setRs232InvertPins(false);

    setRS232BaudrateByIndex(index);
    rs232_enabled = true;
    rs232_data_bits = dataBits;
    rs232_parity = parity;
    rs232_stop_bits = stopBits;
    rs232_read_timeout_ms = timeoutMs;
    rs232_invert_pins = false;
    applyRS232Config();
}

static void enableRambox(bool preferBricon) {
#if ENABLE_BRICON == 1
    if (preferBricon || ENABLE_UNIKON != 1) {
        BriconConfig c = briconGetConfig();
        c.enabled = true;
        briconSetConfig(c);       // applies its own 9600 8N2 profile
        return;
    }
#endif
#if ENABLE_UNIKON == 1
    UnikonConfig c = unikonGetConfig();
    c.enabled = true;
    unikonSetConfig(c);           // applies its own 9600 8N1 profile
#else
    (void)preferBricon;
#endif
}

bool rs232ModulesActivate(Rs232ModuleId id) {
    if (!rs232ModuleCompiled(id) || id == RS232_MOD_NONE) return false;

    const bool wasBricon =
#if ENABLE_BRICON == 1
        briconIsEnabled();
#else
        false;
#endif

    disableTdk();
    disableRambox();
    configManager.setRs232ModuleActive("");

    if (id == RS232_MOD_RAMBOX) {
        enableRambox(wasBricon);
    } else {
        applyProfile(id);
#if ENABLE_TDK_LAMBDA == 1
        if (id == RS232_MOD_TDK) configManager.setTdkLambdaEnabled(true);
#endif
        configManager.setRs232ModuleActive(rs232ModuleKey(id));
    }

    configManager.saveSection("rs232");
#if ENABLE_TDK_LAMBDA == 1
    configManager.saveSection("tdklambda");
#endif

    String msg = String("[RS232] Module active: ") + rs232ModuleLabel(id);
    sendVirtualMessage(msg, INFO, false, true);
    return true;
}

void rs232ModulesDeactivate() {
    Rs232ModuleId prev = rs232ModulesActive();
    disableTdk();
    disableRambox();
    configManager.setRs232ModuleActive("");
    configManager.saveSection("rs232");
#if ENABLE_TDK_LAMBDA == 1
    configManager.saveSection("tdklambda");
#endif
    if (prev != RS232_MOD_NONE) {
        String msg = String("[RS232] Module released: ") + rs232ModuleLabel(prev);
        sendVirtualMessage(msg, INFO, false, true);
    }
}

void rs232ModulesBegin() {
    // Restore the owner only; the RS232 settings stay exactly as saved, so a
    // manual override on /rs232 survives a reboot.
    Rs232ModuleId active = rs232ModulesActive();
#if ENABLE_TDK_LAMBDA == 1
    configManager.setTdkLambdaEnabled(active == RS232_MOD_TDK);
#endif
    if (active != RS232_MOD_RAMBOX) disableRambox();
}

String rs232ModulesJson() {
    Rs232ModuleId active = rs232ModulesActive();
    String j = F("{\"active\":\"");
    j += rs232ModuleKey(active);
    j += F("\",\"any\":");
    j += rs232ModulesAnyCompiled() ? F("true") : F("false");
    j += F(",\"modules\":[");
    bool first = true;
    for (uint8_t i = 0; i < sizeof(kOrder) / sizeof(kOrder[0]); ++i) {
        Rs232ModuleId id = kOrder[i];
        if (!rs232ModuleCompiled(id)) continue;
        if (!first) j += ',';
        first = false;
        j += F("{\"id\":\"");
        j += rs232ModuleKey(id);
        j += F("\",\"label\":\"");
        j += rs232ModuleLabel(id);
        j += F("\",\"profile\":\"");
        j += rs232ModuleProfile(id);
        j += F("\",\"active\":");
        j += (active == id) ? F("true") : F("false");
        j += F(",\"hidden\":");
        j += rs232ModuleHidden(id) ? F("true") : F("false");
        j += '}';
    }
    j += F("]}");
    return j;
}

#endif // ENABLE_RS232 == 1
