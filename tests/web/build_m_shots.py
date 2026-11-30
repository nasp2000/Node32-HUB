#!/usr/bin/env python3
"""Rebuild the phone screenshots in PAGES/mobile/ from the shipped assets.

The mobile PNGs had no harness: they were captured by hand, so a palette or
layout change left them stale with no way to reproduce them. This script
assembles each pack's page exactly as the renderer streams it (shell head,
`window.PACK_NAME`, the six PROGMEM parts), seeds the endpoints the screen
reads, and captures 390 x 844 (the size the images ship at).

Usage:
  python3 build_m_shots.py            # rebuild the six images below
  python3 build_m_shots.py --check    # render to shots/ and compare sizes only
"""
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[1]
ASSETS = REPO / "chatgpt" / "src" / "webpages" / "assets"
SHOTS = HERE / "shots"
MOBILE = REPO / "PAGES" / "mobile"
NODE = str(pathlib.Path.home() / ".local" / "bin" / "node")

HEAD = (
    "<!DOCTYPE html><html><head><meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1,viewport-fit=cover'>"
    "<meta name='mobile-web-app-capable' content='yes'><title>{title}</title>"
    "</head><body>"
)

PACKS = {
    "gcode": {
        "title": "Send G-code",
        "name": "GcodeSender-P4",
        "parts": [
            ("mobile_common_asset.cpp", "MCCSS"),
            ("page_gcode_mobile_asset.cpp", "GMOBILE"),
            ("mobile_system_asset.cpp", "MPSYS"),
            ("page_gcode_mobile_asset.cpp", "GMOBILETAIL"),
            ("mobile_common_asset.cpp", "MCJS"),
            ("mobile_system_asset.cpp", "MPSYSJS"),
        ],
    },
    "cam": {
        "title": "Camera",
        "name": "Cam-P4",
        "parts": [
            ("mobile_common_asset.cpp", "MCCSS"),
            ("page_cam_mobile_asset.cpp", "CAMMOBILE"),
            ("mobile_system_asset.cpp", "MPSYS"),
            ("page_cam_mobile_asset.cpp", "CAMTAIL"),
            ("mobile_common_asset.cpp", "MCJS"),
            ("mobile_system_asset.cpp", "MPSYSJS"),
        ],
    },
    "rambox": {
        "title": "Rambox32",
        "name": "Rambox32",
        "parts": [
            ("mobile_common_asset.cpp", "MCCSS"),
            ("page_rambox_mobile_asset.cpp", "RBMOBILE"),
            ("mobile_system_asset.cpp", "MPSYS"),
            ("page_rambox_mobile_asset.cpp", "RBTAIL"),
            ("mobile_common_asset.cpp", "MCJS"),
            ("mobile_system_asset.cpp", "MPSYSJS"),
        ],
    },
}

# Same data the shipped images show (realistic, no personal content).
SEED_COMMON = r"""
<script>
(function () {
  var M = {
    '/api/version': { version: 'v1.120' },
    '/api/health': { uptime_str: '0d 0h 24m 0s', heap: { free: 233472 } },
    '/api/status': { free_heap: 233472, psram_total: 33554432, psram_free: 32295936, wifi_rssi: -43 },
    '/api/sd-status': { total_kb: 31129600, free_kb: 30928896 },
    '/api/selftest': { result: 'PASS', results: [
      { name: 'PSRAM', status: 'PASS' }, { name: 'SD', status: 'PASS' },
      { name: 'CSI', status: 'SKIP' }, { name: 'USB', status: 'PASS' }, { name: 'PING', status: 'PASS' }] },
    '/api/serial-monitor': { current_seq: 6, messages: [
      { seq: 1, data: '[boot] Node32-HUB v1.120' },
      { seq: 2, data: '[wifi] connected 192.168.1.24' },
      { seq: 3, data: '[sd] mounted 29.5 GB free' },
      { seq: 4, data: '[web] server up on :80' },
      { seq: 5, data: '[grbl] status poll 800 ms' },
      { seq: 6, data: '[ota] ready' }] }
  };
  window.fetch = function (url, opts) {
    var u = String(url), body = {};
    for (var k in M) { if (u.indexOf(k) === 0) { body = M[k]; break; } }
    // the log is polled every 2 s: hand the lines out once, then nothing new
    if (u.indexOf('/api/serial-monitor') === 0) {
      if (window.__logSent) { body = { current_seq: 6, messages: [] }; }
      else { window.__logSent = true; }
    }
    if (opts && opts.method && opts.method !== 'GET') body = { success: true, message: 'ok' };
    return Promise.resolve({ ok: true, status: 200,
      json: function () { return Promise.resolve(body); },
      text: function () { return JSON.stringify(body); } });
  };
  window.customAlert = function () {};
  window.customConfirm = function (m, cb) { if (cb) cb(true); };
})();
</script>
"""

SEED_GCODE = r"""
<script>
(function () {
  var FILES = [
    { name: 'old', is_dir: true, path: '/GcodeSender-P4/gcode/old', size: 0 },
    { name: '1_-_novas_molduras_2.gc', is_dir: false, path: '/GcodeSender-P4/gcode/1_-_novas_molduras_2.gc', size: 7000000, mod_time: 1770000000 },
    { name: 'Cachola.gc', is_dir: false, path: '/GcodeSender-P4/gcode/Cachola.gc', size: 518000, mod_time: 1769000000 },
    { name: 'Norberto_Junho_2026_imans.gc', is_dir: false, path: '/GcodeSender-P4/gcode/Norberto_Junho_2026_imans.gc', size: 9750000, mod_time: 1768000000 },
    { name: 'Norberto_Maio_10W.gc', is_dir: false, path: '/GcodeSender-P4/gcode/Norberto_Maio_10W.gc', size: 8800000, mod_time: 1767500000 },
    { name: 'Telma_Marques.gc', is_dir: false, path: '/GcodeSender-P4/gcode/Telma_Marques.gc', size: 2500000, mod_time: 1767000000 }
  ];
  var prev = window.fetch;
  window.fetch = function (url, opts) {
    var u = String(url);
    if (u.indexOf('/api/grbl/list-gcode') === 0) {
      return Promise.resolve({ ok: true, status: 200, json: function () { return Promise.resolve(
        { success: true, root: '/GcodeSender-P4', dir: '/GcodeSender-P4/gcode', files: FILES }); } });
    }
    if (u.indexOf('/api/grbl/status') === 0) {
      return Promise.resolve({ ok: true, status: 200, json: function () { return Promise.resolve(
        { success: true, usb_running: true, machine_state: 'IDLE', workflow_state: 'idle', axis_count: 3 }); } });
    }
    if (u.indexOf('/api/grbl/control-token') === 0) {
      return Promise.resolve({ ok: true, status: 200, json: function () { return Promise.resolve(
        { success: true, token: 't', can_write: true }); } });
    }
    return prev(url, opts);
  };
})();
</script>
"""

SEED_CAM = r"""
<script>
(function () {
  var FILES = [
    { n: 'rec_0931.avi', s: 5242880 },
    { n: 'rec_0845.avi', s: 12582912 },
    { n: 'rec_1702.264', s: 1048576 }
  ];
  var prev = window.fetch;
  window.fetch = function (url, opts) {
    var u = String(url);
    if (u.indexOf('/api/camera/files') === 0) {
      return Promise.resolve({ ok: true, status: 200, json: function () { return Promise.resolve(
        { success: true, files: FILES }); } });
    }
    if (u.indexOf('/api/camera/status') === 0) {
      return Promise.resolve({ ok: true, status: 200, json: function () { return Promise.resolve(
        { success: true, streaming: true, fps: 12, resolution: 'UXGA 1600x1200', viewers: 1 }); } });
    }
    if (u.indexOf('/api/ftp-status') === 0) {
      return Promise.resolve({ ok: true, status: 200, json: function () { return Promise.resolve(
        { enabled: true, host: 'ftp.example.org', path: '/cam', sent: 12, failed: 0 }); } });
    }
    return prev(url, opts);
  };
})();
</script>
"""

SEED_RAMBOX = r"""
<script>
(function () {
  var prev = window.fetch;
  window.fetch = function (url, opts) {
    var u = String(url), body = null;
    if (u.indexOf('/api/bricon-status') === 0) body = { enabled: true, connected: true,
      fancierName: 'Nuno Silva', flightId: 'Prova 14/11 · 300 km', lastNewCount: 3, lastPollAgoSec: 12 };
    if (u.indexOf('/api/unikon-status') === 0) body = { enabled: false, connected: false };
    if (u.indexOf('/api/rs232-status') === 0) body = { enabled: true, baudrate: 9600 };
    if (body) return Promise.resolve({ ok: true, status: 200, json: function () { return Promise.resolve(body); } });
    return prev(url, opts);
  };
})();
</script>
"""

# (pack, hash, js to run after load, output image)
SHOTS_SPEC = [
    ("gcode", 1, None, "gcodesender_send.png"),
    ("gcode", 5, "document.getElementById('muTabSum').click();", "common_system_summary.png"),
    ("gcode", 5, "document.getElementById('muTabOta').click();", "common_system_firmware.png"),
    ("gcode", 5, "document.getElementById('muTabLog').click();", "common_system_log.png"),
    ("cam", 2, None, "cam_files.png"),
    ("rambox", 1, None, "rambox_status.png"),
]

SEEDS = {"gcode": SEED_GCODE, "cam": SEED_CAM, "rambox": SEED_RAMBOX}


def blob(name: str, delim: str) -> str:
    text = (ASSETS / name).read_text(encoding="utf-8")
    import re
    m = re.search(r'R"' + re.escape(delim) + r'\((.*?)\)' + re.escape(delim) + r'"', text, re.S)
    if not m:
        raise SystemExit(f"[m-shots] {name}: R\"{delim}(...) not found")
    return m.group(1)


def build(pack: str) -> pathlib.Path:
    spec = PACKS[pack]
    body = "".join(blob(n, d) for n, d in spec["parts"])
    page = (HEAD.replace("{title}", spec["title"])
            + f"<script>window.PACK_NAME = \"{spec['name']}\";"
              "document.documentElement.setAttribute('data-i18n-ready','1');</script>"
            + SEED_COMMON + SEEDS[pack] + body + "</body></html>")
    out = SHOTS / f"m_{pack}.html"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page, encoding="utf-8")
    return out


def main(argv):
    check = "--check" in argv
    for pack, step, js, image in SHOTS_SPEC:
        page = build(pack)
        dest = SHOTS / ("check_" + image) if check else (MOBILE / image)
        jsfile = SHOTS / f"m_step_{pack}_{step}.js"
        # the page reads its screen from the hash; the JS (if any) picks a sub-tab
        jsfile.write_text(js or "", encoding="utf-8")
        cmd = [NODE, str(HERE / "m_shot.js"), str(page), str(dest), str(jsfile), f"#{step}"]
        r = subprocess.run(cmd, capture_output=True, text=True, cwd=str(HERE))
        if r.returncode != 0:
            print(f"  FAIL {image}: {r.stderr.strip()[:200]}")
            return 1
        print(f"  {image}: {r.stdout.strip()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
