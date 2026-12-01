#!/usr/bin/env python3
"""storage_ab_report.py — A/B footprint report for the SD storage backend.

Compares two firmware ELFs that differ only in `ENABLE_SDCARD` (same board,
same pack) and prints the compiled footprint per memory region as Markdown.
CI runs it for the `n16r8` / `PACK_ENVIRONMENT` profile: the N16R8 devkit has
no TF socket, so the shipped image builds with `ENABLE_SDCARD=0`; the `=1`
variant is the same pack on a carrier with a socket (or the A/B reference).

What this measures: static RAM/flash the toolchain emits for each build
(ELF section sizes). It is not the runtime heap: SD_MMC/FatFS/VFS allocate
their buffers at mount time, which only a board can trace. The internal-RAM
reserve kept out of the PSRAM allocator is a build constant
(`CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL` in platformio.ini) and is shown so a
reader can compare it with the static DRAM the backend adds.

Reference measurement (2026-12-01, `n16r8` + `PACK_ENVIRONMENT`, run
46718291907): SD compiled adds **+10,208 B DRAM**, **+196,608 B PSRAM bss**
and **+186,560 B `.bin`**; the 65,536 B reserve is identical in both builds.
Both runs produced the same numbers.

Usage:
  python3 scripts/storage_ab_report.py --with-sd on.elf --without-sd off.elf \
      --reserve 65536 [--summary "$GITHUB_STEP_SUMMARY"]
"""

import argparse
import struct
import sys

REGIONS = (
    # (label, section-name prefixes, required)
    ("IRAM (static)", (".iram0.",), True),
    ("DRAM (static)", (".dram0.",), True),
    ("PSRAM (.ext_ram.bss)", (".ext_ram.",), False),
    ("Flash image (sections)", (".flash.",), True),
)

SHF_ALLOC = 0x2


def elf_section_sizes(path):
    with open(path, "rb") as fh:
        blob = fh.read()
    if blob[:4] != b"\x7fELF":
        raise ValueError("%s: not an ELF file" % path)
    if blob[4] != 1 or blob[5] != 1:
        raise ValueError("%s: expected ELF32 little-endian (ESP32 target)" % path)

    (e_shoff,) = struct.unpack_from("<I", blob, 32)
    (e_shentsize,) = struct.unpack_from("<H", blob, 46)
    (e_shnum,) = struct.unpack_from("<H", blob, 48)
    (e_shstrndx,) = struct.unpack_from("<H", blob, 50)
    if e_shoff == 0 or e_shnum == 0 or e_shstrndx >= e_shnum:
        raise ValueError("%s: no section header table" % path)

    def header(index):
        # sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, ...
        return struct.unpack_from("<IIIIII", blob, e_shoff + index * e_shentsize)

    str_off = header(e_shstrndx)[4]
    sizes = {}
    for index in range(e_shnum):
        sh_name, _sh_type, sh_flags, _sh_addr, _sh_offset, sh_size = header(index)
        end = blob.index(b"\x00", str_off + sh_name)
        name = blob[str_off + sh_name:end].decode("ascii", "replace")
        if name and (sh_flags & SHF_ALLOC):
            sizes[name] = sh_size
    return sizes


def region_bytes(sizes, prefixes):
    return sum(size for name, size in sizes.items() if name.startswith(prefixes))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--with-sd", required=True, metavar="ELF",
                        help="firmware.elf built with ENABLE_SDCARD=1")
    parser.add_argument("--without-sd", required=True, metavar="ELF",
                        help="firmware.elf built with ENABLE_SDCARD=0")
    parser.add_argument("--reserve", type=int, default=65536, metavar="BYTES",
                        help="CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL of the env")
    parser.add_argument("--summary", metavar="FILE",
                        help="also append the Markdown to this file (CI step summary)")
    args = parser.parse_args()

    try:
        on_sizes = elf_section_sizes(args.with_sd)
        off_sizes = elf_section_sizes(args.without_sd)
    except (OSError, ValueError, struct.error) as exc:
        print("FAIL: %s" % exc, file=sys.stderr)
        return 2

    rows = []
    missing = []
    for label, prefixes, required in REGIONS:
        on = region_bytes(on_sizes, prefixes)
        off = region_bytes(off_sizes, prefixes)
        if required and (on == 0 or off == 0):
            missing.append(label)
        rows.append((label, on, off, on - off))
    if missing:
        print("FAIL: empty region(s) %s — ELF section layout changed; update "
              "this script before trusting the numbers." % ", ".join(missing),
              file=sys.stderr)
        return 1

    lines = [
        "### Storage A/B — ENABLE_SDCARD=1 vs 0 (same board + pack)",
        "",
        "| Region | SD compiled | SD not compiled | Δ (SD − no SD) |",
        "|---|---:|---:|---:|",
    ]
    for label, on, off, delta in rows:
        lines.append("| %s | %d B | %d B | %+d B |" % (label, on, off, delta))
    lines.append(
        "| Internal-DRAM reserve (`CONFIG_SPIRAM_MALLOC_RESERVE_INTERNAL`) "
        "| %d B | %d B | 0 B |" % (args.reserve, args.reserve))
    lines += [
        "",
        "Static footprint only (ELF). SD_MMC/FatFS/VFS heap growth at mount is "
        "not visible without a board; the reserve above is the internal RAM the "
        "PSRAM allocator may never take.",
        "",
        "Artifacts: `%s`, `%s`." % (args.with_sd, args.without_sd),
    ]
    report = "\n".join(lines)
    print(report)
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as fh:
            fh.write(report + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
