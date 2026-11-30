#!/usr/bin/env python3
"""Build a /m page EXACTLY as the firmware streams it, for visual checks.

Why this exists
---------------
`build_m_gcode.py` assembles the six PROGMEM parts the renderer prints, but it
stops there: no shell head, no `window.PACK_NAME`, no core.css, no auto.js. The
board serves `streamMobileShellStart()` first, which links `/core.css` — the
GLOBAL desktop sheet — before the page's own `<style>`. Any rule core.css marks
`!important` therefore beats the phone sheet, and the jsdom fixture + the
screenshots never saw it.

This builder reproduces the served document (head -> PACK_NAME -> assets), so a
screenshot shows what the phone really gets. The shell no longer links
core.css (T48); `--with-core-css` puts it back where the old shell had it, which
is how the "every button is a pill" bug was reproduced and verified.

Usage:
  python3 build_m_served.py [--with-core-css] [out.html]

Default output: tests/web/shots/m_served_gcode.html (git-ignored, like the other shots).
"""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
ASSETS = REPO / "chatgpt" / "src" / "webpages" / "assets"
OUT = HERE / "shots" / "m_served_gcode.html"

PARTS = [
    ("mobile_common_asset.cpp", "MCCSS"),
    ("page_gcode_mobile_asset.cpp", "GMOBILE"),
    ("mobile_system_asset.cpp", "MPSYS"),
    ("page_gcode_mobile_asset.cpp", "GMOBILETAIL"),
    ("mobile_common_asset.cpp", "MCJS"),
    ("mobile_system_asset.cpp", "MPSYSJS"),
]

# The firmware shell (page_render_common.h, streamMobileShellStart).
HEAD = (
    "<!DOCTYPE html><html><head><meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1,viewport-fit=cover'>"
    "<meta name='mobile-web-app-capable' content='yes'>"
    "<meta name='apple-mobile-web-app-capable' content='yes'>"
    "<meta name='apple-mobile-web-app-status-bar-style' content='black-translucent'>"
    "<meta name='theme-color' content='#0b1220'><title>Send G-code</title>"
    "</head><body>"
)

# auto.js is left out (the live board's runtime). It flips the i18n flag and
# would fetch /api/lang; the page's own English fallbacks are used instead.
SEED = r"""
<script>
window.PACK_NAME = "GcodeSender-P4";
document.documentElement.setAttribute('data-i18n-ready', '1');
(function () {
  var FILES = [
    { name: 'old', is_dir: true, path: '/GcodeSender-P4/gcode/old', size: 0 },
    { name: '1_-_novas_molduras_2.gc', is_dir: false, path: '/GcodeSender-P4/gcode/1_-_novas_molduras_2.gc', size: 7000000, mod_time: 1770000000 },
    { name: 'Cachola.gc', is_dir: false, path: '/GcodeSender-P4/gcode/Cachola.gc', size: 518000, mod_time: 1769000000 },
    { name: 'Norberto_Junho_2026_imans.gc', is_dir: false, path: '/GcodeSender-P4/gcode/Norberto_Junho_2026_imans.gc', size: 9750000, mod_time: 1768000000 },
    { name: 'Telma_Marques.gc', is_dir: false, path: '/GcodeSender-P4/gcode/Telma_Marques.gc', size: 2500000, mod_time: 1767000000 }
  ];
  var M = {
    '/api/grbl/control-token': { success: true, token: 'tok', can_write: true },
    '/api/grbl/list-gcode': { success: true, root: '/GcodeSender-P4', dir: '/GcodeSender-P4/gcode', files: FILES },
    '/api/grbl/psram-file': { success: true, has_file: true, name: 'job.nc', size: 1024 },
    '/api/grbl/status': { usb_running: true, machine_state: 'Idle', workflow_state: 'idle',
      axis_count: 3, mpos_valid: true, mpos_x: 112.5, mpos_y: -3.25, mpos_z: 0.5,
      spindle_max_rpm: 1000, lines_total: 4200, lines_sent: 1302, eta_sec: 480 },
    '/api/version': { version: 'v1.120' },
    '/api/health': { uptime_str: '3d 04h', heap: { free: 184000 } },
    '/api/status': { free_heap: 184000 },
    '/api/sd-status': { total_kb: 30474, free_kb: 28652 },
    '/api/serial-monitor': { lines: ['[boot] ok'] }
  };
  window.fetch = function (url, opts) {
    var u = String(url);
    var body = {};
    for (var k in M) { if (u.indexOf(k) === 0) { body = M[k]; break; } }
    if (opts && opts.method && opts.method !== 'GET') body = { success: true, message: 'ok' };
    return Promise.resolve({ ok: true, status: 200,
      json: function () { return Promise.resolve(body); },
      text: function () { return Promise.resolve(JSON.stringify(body)); } });
  };
  window.customAlert = function () {};
  window.customConfirm = function (m, cb) { if (cb) cb(true); };
})();
</script>
"""


def blob(path: Path, delim: str) -> str:
    text = path.read_text(encoding="utf-8")
    m = re.search(r'R"' + re.escape(delim) + r'\((.*?)\)' + re.escape(delim) + r'"', text, re.S)
    if not m:
        raise SystemExit(f"[served] {path.name}: R\"{delim}(...) not found")
    return m.group(1)


def core_css() -> str:
    txt = (REPO / "chatgpt" / "src" / "webpages" / "core_css.h").read_text(encoding="utf-8")
    m = re.search(r'R"CSS\((.*)\)CSS"', txt, re.S)
    if not m:
        raise SystemExit("[served] core_css.h: R\"CSS(...) not found")
    return m.group(1)


def main(argv: list[str]) -> int:
    with_css = "--with-core-css" in argv
    args = [a for a in argv[1:] if not a.startswith("--")]
    out = Path(args[0]) if args else OUT

    head = HEAD
    if with_css:
        # The OLD shell: core.css linked in the head, before the page's own sheet.
        head = head.replace("</head>", "<style>\n" + core_css() + "\n</style></head>", 1)

    body = "".join(blob(ASSETS / name, delim) for name, delim in PARTS)
    page = head + SEED + body + "</body></html>"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page, encoding="utf-8")
    print(f"  Built: {out.name} ({len(page)} B) core.css={'in' if with_css else 'out'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
