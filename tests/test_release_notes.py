"""Release-notes rules: a pack's notes never carry another pack's commit."""
import importlib.util
import json
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
RN_PATH = os.path.join(ROOT, "chatgpt", "scripts", "release_notes.py")
MANIFEST = os.path.join(ROOT, ".github", "release_targets.json")

spec = importlib.util.spec_from_file_location("release_notes", RN_PATH)
rn = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rn)


def _variants():
    return json.load(open(MANIFEST, encoding="utf-8"))["variants"]


def _other_scopes(key):
    variants = _variants()
    others = set()
    for k, v in variants.items():
        if k != key:
            others |= {s.lower() for s in v.get("scopes", [])}
    return frozenset(others - {s.lower() for s in variants[key].get("scopes", [])})


def test_clean_item_strips_bookkeeping_markers():
    assert rn.clean_item("fix the pump (no bump)") == "fix the pump"
    assert rn.clean_item("fix the pump (no fw bump)") == "fix the pump"
    assert rn.clean_item("add the page (v1.124)") == "add the page"
    assert rn.clean_item("add the page (v1.121, no bump)") == "add the page"
    assert rn.clean_item("first clause; second clause") == "first clause"


def test_clean_item_truncates_long_lines():
    out = rn.clean_item("x" * 120)
    assert len(out) <= 88 and out.endswith("…")


def test_own_scope_kept_other_pack_scope_dropped():
    v = _variants()
    rambox = v["RAMBOX"]
    others = _other_scopes("RAMBOX")
    assert "grbl" in others  # P4_CNC / S3_CNC own it
    # own scope -> kept even without any file match
    assert rn.belongs("fix(rs232): cable order", [], rambox, others) is True
    # another pack's scope -> dropped even when a shared file was touched
    assert rn.belongs("fix(grbl): link hiccup", ["chatgpt/src/modbus_slave.cpp"], rambox, others) is False
    # shared scope with a matching shared file -> kept (common change, no pack name)
    assert rn.belongs("feat(email): csv attachment", ["chatgpt/src/modbus_slave.cpp"], rambox, others) is True


def test_other_pack_keeps_its_own_scope():
    v = _variants()
    p4 = v["P4_CNC"]
    others = _other_scopes("P4_CNC")
    assert rn.belongs("fix(grbl): link hiccup", ["chatgpt/src/grbl_sender.cpp"], p4, others) is True
    assert rn.belongs("fix(rs232): cable order", ["chatgpt/src/rs232_charts.cpp"], p4, others) is False
    assert rn.belongs("feat(tdk): endurance csv", ["chatgpt/src/tdk_lambda.cpp"], p4, others) is False


def test_version_bump_only_commit_is_bookkeeping():
    rambox = _variants()["RAMBOX"]
    bump_files = ["chatgpt/src/smtp_core_impl.h", "chatgpt/src/modbus_slave.cpp"]
    assert rn.belongs("chore: release (v1.122)", bump_files, rambox) is False
    # a real modbus change touching only modbus_slave.cpp still belongs
    assert rn.belongs("fix(modbus): coil write", ["chatgpt/src/modbus_slave.cpp"], rambox) is True


def test_names_never_cross_packs():
    for text, own, must_drop in [
        ("weekly CSV rollups and TDK endurance CSV", "P4_CNC", True),
        ("weekly CSV rollups and TDK endurance CSV", "RAMBOX", False),
        ("GRBL job runs after reconnect", "RAMBOX", True),
        ("GRBL job runs after reconnect", "S3_CNC", False),
        ("USB pen day-file sink", "RAMBOX", False),   # common word, no pack named
        ("camera motion capture", "RAMBOX", True),
        ("camera motion capture", "CAM_S3", False),
        ("proximity debounce", "P4_CNC", True),
        ("proximity debounce", "OEE", False),
    ]:
        assert rn.mentions_other_pack(text, own) is must_drop, (text, own)


def test_loose_scope_style_kept_for_its_pack():
    v = _variants()
    assert rn.loose_scope("cam: RTSP/RTP-JPEG server") == "cam"
    assert rn.loose_scope("fix: real conventional") is None
    assert rn.parse("cam: RTSP/RTP-JPEG server") == ("feat", "RTSP/RTP-JPEG server")
    assert rn.belongs("cam: RTSP/RTP-JPEG server", [], v["CAM_S3"], _other_scopes("CAM_S3")) is True
    assert rn.belongs("cam: RTSP/RTP-JPEG server", [], v["RAMBOX"], _other_scopes("RAMBOX")) is False
    assert rn.belongs("sniffer: match rules editor", ["chatgpt/src/modbus_csv.cpp"], v["RAMBOX"], _other_scopes("RAMBOX")) is False


def test_common_paths_reach_every_pack():
    v = _variants()
    common = rn.load_common_paths()
    for key in ("RAMBOX", "RADIO", "OEE", "NODE32_TCP", "IR"):
        assert rn.belongs("feat(storage): USB pen write counters",
                          ["chatgpt/src/ConfigManager.h"], v[key], _other_scopes(key), common) is True


def test_new_pack_words_never_cross():
    assert rn.mentions_other_pack("charts read S7/Omron series", "RAMBOX") is True
    assert rn.mentions_other_pack("charts read S7/Omron series", "NODE32_TCP") is False
    assert rn.mentions_other_pack("preserve GcodeSender controls", "RADIO") is True
    assert rn.mentions_other_pack("weather background", "RADIO") is True
    assert rn.mentions_other_pack("weather background", "IR") is False
