"""Firmware image budget gate (P3) — pure policy tests.

`chatgpt/scripts/check_image_size.py` is imported directly (it has no side
effects outside `pio run`), so the thresholds and the slot clamping are checked
without building firmware.
"""

import importlib.util
import os
import pytest

PROJECT_ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), ".."))
SCRIPT = os.path.join(PROJECT_ROOT, "chatgpt", "scripts", "check_image_size.py")

spec = importlib.util.spec_from_file_location("check_image_size", SCRIPT)
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)

MIB = gate.MIB


def test_current_p4_image_is_ok():
    res = gate.evaluate(3_630_528, 5 * MIB)
    assert res["level"] == "ok"
    assert res["limit"] == gate.SIZE_FAIL_BYTES
    assert res["percent"] == pytest.approx(69.2, abs=0.2)


def test_warn_is_strictly_above_4_5_mib():
    assert gate.evaluate(gate.SIZE_WARN_BYTES, 5 * MIB)["level"] == "ok"
    assert gate.evaluate(gate.SIZE_WARN_BYTES + 1, 5 * MIB)["level"] == "warn"


def test_fail_is_strictly_above_4_7_mib():
    # Exactly at the budget still fits (warn), one byte over fails.
    assert gate.evaluate(gate.SIZE_FAIL_BYTES, 5 * MIB)["level"] == "warn"
    assert gate.evaluate(gate.SIZE_FAIL_BYTES + 1, 5 * MIB)["level"] == "fail"


def test_slot_smaller_than_budget_wins():
    four_mib = 4 * MIB
    assert gate.evaluate(four_mib, four_mib)["level"] == "ok"
    assert gate.evaluate(four_mib + 1, four_mib)["level"] == "fail"
    # No warning band when the slot sits below the warn budget.
    assert gate.evaluate(four_mib - 1, four_mib)["warn_at"] == four_mib


def test_slot_between_warn_and_fail_keeps_a_band():
    slot = 46 * MIB // 10  # 4.6 MiB
    assert gate.evaluate(45 * MIB // 10 + 1, slot)["level"] == "warn"
    assert gate.evaluate(slot + 1, slot)["level"] == "fail"


def test_no_partition_table_uses_fixed_budget():
    res = gate.evaluate(gate.SIZE_FAIL_BYTES + 1, None)
    assert res["level"] == "fail"
    assert res["slot"] is None
    assert res["limit"] == gate.SIZE_FAIL_BYTES


def test_partitions_csv_app_slot_is_5_mib():
    slot = gate.parse_app_slot(os.path.join(PROJECT_ROOT, "chatgpt", "partitions.csv"))
    assert slot == 0x500000


def test_report_names_the_env():
    line = gate.format_report("esp32p4cam", gate.evaluate(3_630_528, 5 * MIB))
    assert line.startswith("[image] OK esp32p4cam:")
    assert "3.46 MiB" in line
    assert "5.00 MiB" in line
