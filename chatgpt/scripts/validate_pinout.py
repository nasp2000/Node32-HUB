#!/usr/bin/env python3
"""PINOUT.html guard — cheap, no build: the hardware sheet must match the packs.

Run from the repo root:  python3 chatgpt/scripts/validate_pinout.py

Checks
  1. Structure: every showPack('tab','pack') has a pck-<tab>-<pack> div and every
     pck-* div has a button; every showTab('tab') has a tab-<tab> div; no duplicate id.
  2. Flags: each pack section's "Enables: … Disables: …" sentence agrees with
     chatgpt/packs/pack_<name>.h on top of chatgpt/src/config_defaults.h, for every
     flag either side names (aliases: OLED/LCD -> LCD_SCREEN, AHT20/BMP280 -> ..., etc.).
  3. Name: the section heading names the PACK_* constant the mapping claims.

Exit 1 on any error; prints "[pinout] OK (N sections, M flags checked)" otherwise.
"""
import glob
import html
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
PINOUT = os.path.join(ROOT, "PINOUT.html")
DEFAULTS = os.path.join(ROOT, "chatgpt", "src", "config_defaults.h")
USER_CFG = os.path.join(ROOT, "chatgpt", "user_config.h")
PACKS = os.path.join(ROOT, "chatgpt", "packs")

# section tab prefix -> board defaults block in user_config.h (BOARD HARDWARE DEFAULTS)
BOARD_OF_TAB = {"n16r8": "s3", "p4": "p4", "ws8di8do": "8di8do"}

# section id suffix -> (PACK_* constant in the heading, pack header stem)
SECTIONS = {
    "n16r8-rambox": ("PACK_RAMBOX", "rambox"),
    "n16r8-cam": ("PACK_CAM", "cam"),
    "n16r8-rs232": ("PACK_RS232", "rs232"),
    "n16r8-env": ("PACK_ENVIRONMENT", "environment"),
    "n16r8-ir": ("PACK_IR", "ir"),
    "n16r8-radio": ("PACK_RADIO", "radio"),
    "n16r8-s3cnc": ("PACK_S3_CNC", "s3_cnc_usb"),
    "p4-cnc": ("PACK_P4_CNC", "p4_cnc"),
    "p4-usb": ("PACK_P4_USB_SERVER", "p4_usb_server"),
    "p4-node32tcp": ("PACK_NODE32_TCP", "node32_tcp"),
    "p4-cam": ("PACK_P4_CAM", "p4_cam"),
    "ws8di8do-waveshare": ("PACK_WAVESHARE", "waveshare"),
}

ALIASES = {
    "OLED": "LCD_SCREEN",
    "LCD": "LCD_SCREEN",
    "AHT20/BMP280": "AHT20_BMP280",
    "USB HOST": "USB_HOST",
    "MODBUS_RTU/RS485": "MODBUS_RTU",
}
SENSOR_GROUP = {"ALL SENSORS", "SENSORS"}
SENSOR_FLAGS = {"AHT20_BMP280", "MQ135", "HX711", "INA226", "MAX31865", "SOUND_SENSOR", "PROXIMITY"}


def defined_flags(path):
    """Last `#define ENABLE_X N` / `#define ENABLE_X true|false` per flag."""
    out = {}
    for line in open(path, encoding="utf-8", errors="ignore"):
        m = re.match(r"\s*#define\s+ENABLE_([A-Z0-9_]+)\s+(\d+)\b", line)
        if m:
            out[m.group(1)] = int(m.group(2))
    return out


def pack_flags(stem):
    path = os.path.join(PACKS, f"pack_{stem}.h")
    return defined_flags(path) if os.path.isfile(path) else {}


def board_flags():
    """Board hardware defaults from the BOARD HARDWARE DEFAULTS block (per board)."""
    out = {"p4": {}, "8di8do": {}, "s3": {}}
    try:
        lines = open(USER_CFG, encoding="utf-8", errors="ignore").read().splitlines()
    except OSError:
        return out
    start = next((i for i, l in enumerate(lines) if "BOARD HARDWARE DEFAULTS" in l), None)
    if start is None:
        return out
    board = None
    for line in lines[start:]:
        if line.startswith("#if defined(TARGET_BOARD_P4)"):
            board = "p4"
        elif line.startswith("#elif defined(TARGET_BOARD_8DI8DO_POE)"):
            board = "8di8do"
        elif line.startswith("#else"):              # top-level: board A
            board = "s3"
        elif line.startswith("#endif") and board == "s3":   # end of the chain
            break
        elif board:
            m = re.match(r"\s*#define\s+ENABLE_([A-Z0-9_]+)\s+(\d+)\b", line)
            if m:
                out[board][m.group(1)] = int(m.group(2))
    return out


def sections(src):
    out = {}
    for m in re.finditer(r'<div id="(pck-[a-z0-9-]+)"[^>]*>(.*?)(?=<div id="(?:pck|tab)-|\Z)',
                         src, re.S):
        out[m.group(1)[4:]] = m.group(2)
    return out


def token_list(chunk):
    chunk = re.sub(r"\([^)]*\)", "", chunk)       # drop "(Haier/Beko AC …)" notes
    chunk = re.split(r"\.\s+[A-Z]", chunk)[0]     # first sentence only
    toks = []
    for raw in re.split(r",|;|\band\b", chunk):
        t = raw.strip(" .").upper().replace("  ", " ")
        if t:
            toks.append(t)
    return toks


def main():
    src = open(PINOUT, encoding="utf-8").read()
    errors = []
    warnings = []

    # 1. structure ---------------------------------------------------------
    ids = re.findall(r'id="([^"]+)"', src)
    dups = sorted({i for i in ids if ids.count(i) > 1})
    if dups:
        errors.append(f"duplicate id(s): {', '.join(dups)}")

    packs = set(re.findall(r'id="(pck-[a-z0-9-]+)"', src))
    pack_nav = {f"pck-{t}-{p}" for t, p in re.findall(r"showPack\('([a-z0-9]+)','([a-z0-9]+)'", src)}
    for missing in sorted(pack_nav - packs):
        errors.append(f"showPack button has no section #{missing}")
    for orphan in sorted(packs - pack_nav):
        errors.append(f"section #{orphan} has no showPack button")

    tabs = set(re.findall(r'id="(tab-[a-z0-9]+)"', src))
    tab_nav = {f"tab-{t}" for t in re.findall(r"showTab\('([a-z0-9]+)'", src)}
    for missing in sorted(tab_nav - tabs):
        errors.append(f"showTab button has no tab #{missing}")
    for orphan in sorted(tabs - tab_nav):
        errors.append(f"tab #{orphan} has no showTab button")

    # 2/3. flags and pack name ---------------------------------------------
    defaults = defined_flags(DEFAULTS)
    boards = board_flags()
    secs = sections(src)
    mapped = {sid for sid in secs if sid in SECTIONS}
    checked = 0
    for sid, body in sorted(secs.items()):
        h2 = re.search(r"<h2[^>]*>(.*?)</h2>", body, re.S)
        title = html.unescape(re.sub(r"<[^>]+>", "", h2.group(1))) if h2 else ""
        para = re.search(r"<p[^>]*>(Enables:.*?)</p>", body, re.S)
        if not para:
            continue
        if sid not in SECTIONS:
            errors.append(f"section #{sid} has an Enables/Disables line but no SECTIONS mapping")
            continue
        const, stem = SECTIONS[sid]
        if const not in title:
            errors.append(f"#{sid}: heading names {const!r}? heading is {title[:60]!r}")
        text = " ".join(html.unescape(re.sub(r"<[^>]+>", " ", para.group(1))).split())
        m = re.match(r"Enables:\s*(.*?)\s*Disables:\s*(.*)$", text, re.S)
        if not m:
            errors.append(f"#{sid}: Enables/Disables sentence not parsable: {text[:80]!r}")
            continue
        tab = sid.split("-", 1)[0]
        pv = dict(defaults)
        pv.update(boards.get(BOARD_OF_TAB.get(tab, ""), {}))   # user_config board block
        pv.update(pack_flags(stem))                            # pack header wins
        for side, chunk in (("Enables", m.group(1)), ("Disables", m.group(2))):
            for tok in token_list(chunk):
                if tok in SENSOR_GROUP:
                    flags = [f for f in SENSOR_FLAGS if f in pv]
                elif tok in ALIASES:
                    flags = [ALIASES[tok]]
                elif tok in pv:
                    flags = [tok]
                else:
                    continue  # page names, docs phrases: not flags
                want = 1 if side == "Enables" else 0
                for f in flags:
                    if f not in pv:
                        continue
                    checked += 1
                    if pv[f] != want:
                        errors.append(
                            f"#{sid}: {side} {tok} -> ENABLE_{f} is {pv[f]} in pack_{stem}.h")

    if not mapped:
        errors.append("no mapped pack section found in PINOUT.html")

    for e in errors:
        print(f"[pinout] ERROR {e}")
    if errors:
        print(f"[pinout] FAIL: {len(errors)} error(s)")
        return 1
    print(f"[pinout] OK ({len(secs)} sections, {checked} flag checks, no duplicate ids)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
