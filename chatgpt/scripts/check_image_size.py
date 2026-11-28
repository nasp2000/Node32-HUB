#!/usr/bin/env python3
"""check_image_size.py — per-env firmware image budget gate (P3).

Reads the built `firmware.bin` and compares it with the app partition from
`chatgpt/partitions.csv`:

  * > 4.5 MiB  -> warning (the OTA slots are 5 MiB)
  * > 4.7 MiB  -> build failure (or above the app slot, if it is smaller)

Runs automatically after every `pio run` (registered as a `post:` extra script
in platformio.ini) and standalone for CI/ops:

    python chatgpt/scripts/check_image_size.py --bin chatgpt/.pio/build/esp32p4cam/firmware.bin --env esp32p4cam
    python chatgpt/scripts/check_image_size.py --size 3630528 --env esp32p4cam
    python chatgpt/scripts/check_image_size.py --self-test

Why: the app partition is 5 MiB and nothing used to fail a build that grew into
it — the failure only appeared at OTA time (docs/esp32-p4-repos-analise.md, P3).
"""

import argparse
import csv
import os
import sys

MIB = 1024 * 1024
SIZE_WARN_BYTES = 45 * MIB // 10   # 4,718,592 = 4.5 MiB
SIZE_FAIL_BYTES = 47 * MIB // 10   # 4,928,307 = 4.7 MiB

try:
    _HERE = os.path.dirname(os.path.abspath(__file__))
    PROJECT_ROOT = os.path.abspath(os.path.join(_HERE, "..", ".."))
except NameError:
    # SCons exec() has no __file__; extra scripts run with CWD = chatgpt/.
    PROJECT_ROOT = os.path.abspath(os.path.join(os.getcwd(), ".."))

PARTITIONS_CSV = os.path.join(PROJECT_ROOT, "chatgpt", "partitions.csv")


def parse_app_slot(partitions_path):
    """Smallest app partition size in bytes, or None when it cannot be read.

    Every `app` row (factory / ota_0 / ota_1) is a slot a firmware.bin can be
    written to, so the smallest one is the real ceiling.
    """
    try:
        with open(partitions_path, "r", encoding="utf-8", errors="ignore") as f:
            sizes = []
            for row in csv.reader(f):
                if len(row) < 5:
                    continue
                name = row[0].strip()
                if not name or name.startswith("#"):
                    continue
                if row[1].strip() != "app":
                    continue
                try:
                    sizes.append(int(row[4].strip(), 0))
                except ValueError:
                    continue
            return min(sizes) if sizes else None
    except OSError:
        return None


def evaluate(size_bytes, slot_bytes=None,
             warn_bytes=SIZE_WARN_BYTES, fail_bytes=SIZE_FAIL_BYTES):
    """Pure policy: return {level, size, slot, limit, warn_at, percent}.

    `limit` is the smaller of the fixed fail budget and the app slot; the warn
    budget is clamped to it so a small slot cannot warn above its own ceiling.
    """
    limit = fail_bytes if slot_bytes is None else min(fail_bytes, slot_bytes)
    warn_at = min(warn_bytes, limit)
    if size_bytes > limit:
        level = "fail"
    elif size_bytes > warn_at:
        level = "warn"
    else:
        level = "ok"
    base = slot_bytes if slot_bytes else limit
    percent = (100.0 * size_bytes / base) if base else 0.0
    return {
        "level": level,
        "size": int(size_bytes),
        "slot": int(slot_bytes) if slot_bytes else None,
        "limit": int(limit),
        "warn_at": int(warn_at),
        "percent": percent,
    }


def format_report(env_name, result):
    """One line per env, stable enough to grep in CI logs."""
    size_mib = result["size"] / MIB
    limit_mib = result["limit"] / MIB
    warn_mib = result["warn_at"] / MIB
    slot = result["slot"]
    slot_txt = f" slot {slot / MIB:.2f} MiB" if slot else ""
    return (f"[image] {result['level'].upper()} {env_name}: "
            f"{size_mib:.2f} MiB / {limit_mib:.2f} MiB limit"
            f" ({result['percent']:.1f}%{slot_txt})"
            f" | warn > {warn_mib:.2f} | fail > {limit_mib:.2f}")


def _self_test():
    cases = [
        # (size, slot, expected level)
        (3_630_528, 5 * MIB, "ok"),                 # today's CAM_P4 image
        (SIZE_WARN_BYTES, 5 * MIB, "ok"),           # boundary is exclusive
        (SIZE_WARN_BYTES + 1, 5 * MIB, "warn"),
        (SIZE_FAIL_BYTES, 5 * MIB, "warn"),         # exactly at fail is still a warning
        (SIZE_FAIL_BYTES + 1, 5 * MIB, "fail"),
        (4 * MIB + 1, 4 * MIB, "fail"),             # slot smaller than the fixed budget
        (4 * MIB - 1, 4 * MIB, "ok"),               # slot below the warn budget: no warn band
        (45 * MIB // 10 + 1, 46 * MIB // 10, "warn"),  # slot 4.6 MiB: warn between 4.5 and 4.6
        (46 * MIB // 10 + 1, 46 * MIB // 10, "fail"),
        (SIZE_FAIL_BYTES + 1, None, "fail"),        # no partition table: fixed budget
    ]
    failed = 0
    for size, slot, expected in cases:
        got = evaluate(size, slot)["level"]
        ok = got == expected
        failed += 0 if ok else 1
        print(f"  [{'OK ' if ok else 'FAIL'}] size={size} slot={slot} -> {got} (expected {expected})")
    print(f"  {len(cases) - failed}/{len(cases)} passed")
    return 1 if failed else 0


def main(argv=None):
    ap = argparse.ArgumentParser(description="firmware image budget gate")
    ap.add_argument("--bin", default="", help="path to firmware.bin")
    ap.add_argument("--size", type=int, default=-1, help="size in bytes (overrides --bin)")
    ap.add_argument("--env", default="", help="environment name for the report")
    ap.add_argument("--slot", type=int, default=-1, help="app slot size in bytes (default: partitions.csv)")
    ap.add_argument("--self-test", action="store_true", help="check the policy itself and exit")
    args = ap.parse_args(argv)

    if args.self_test:
        return _self_test()

    if args.size >= 0:
        size = args.size
    elif args.bin:
        try:
            size = os.path.getsize(args.bin)
        except OSError as exc:
            print(f"[image] cannot read {args.bin}: {exc}")
            return 2
    else:
        ap.error("give --bin or --size")

    slot = args.slot if args.slot > 0 else parse_app_slot(PARTITIONS_CSV)
    env_name = args.env or (os.path.basename(os.path.dirname(os.path.abspath(args.bin))) if args.bin else "unknown")
    result = evaluate(size, slot)
    print(format_report(env_name, result))
    if result["level"] == "fail":
        print("[image] FAIL: shrink the image or enlarge the app partition before OTA.")
        return 1
    return 0


# ---------------------------------------------------------------------------
# PlatformIO post-build hook: gate every `pio run`, not only CI.
# ---------------------------------------------------------------------------
try:
    Import("env")  # noqa: F821 — SCons builtin, only defined under `pio run`
    _IN_SCONS = True
except NameError:
    _IN_SCONS = False


if _IN_SCONS:
    def _check_action(source, target, env):  # noqa: ARG001
        bin_path = str(target[0]) if target else os.path.join(
            env.subst("$BUILD_DIR"), "firmware.bin")
        env_name = env.subst("$PIOENV") or "unknown"
        slot = parse_app_slot(os.path.join(env.subst("$PROJECT_DIR"), "partitions.csv")) \
            or parse_app_slot(PARTITIONS_CSV)
        try:
            size = os.path.getsize(bin_path)
        except OSError:
            print(f"[image] WARN {env_name}: {bin_path} not found, gate skipped")
            return
        result = evaluate(size, slot)
        print(format_report(env_name, result))
        if result["level"] == "fail":
            raise RuntimeError(format_report(env_name, result))

    env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", _check_action)
elif __name__ == "__main__":
    sys.exit(main())
