#!/usr/bin/env python3
"""Build the Node32-HUB full-screen firmware slideshow GIF.

40 firmware pages from PAGES/desktop, each shown for 3 s at 12 fps (120 s
total). Images are aspect-fit without cropping; no cursor, no inset window.
"""
import argparse
import os
import shutil
import subprocess

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAGES = os.path.join(ROOT, "PAGES", "desktop")
OUT_GIF = os.path.join(ROOT, "site", "assets", "img", "node32hub-demo.gif")

W, H = 960, 540
FPS = 12
SECONDS_PER_PAGE = 3.0
DURATION = 120.0
BG = (16, 21, 20)  # #101514 from DESIGN.md
INK3 = (147, 160, 154)  # #93a09a

# 40 English-only firmware pages. Images are aspect-fit (never cropped).
PAGES_ORDER = [
    "home", "hub", "status", "serial_monitor", "rs232", "modbus_rtu",
    "lpt_db25", "s7", "omron", "can", "commands", "alerts", "sound",
    "buzzer", "sensor_config", "sensor_charts", "mq135_config", "hx711",
    "ina226", "proximity", "proximity_dashboard", "wifi", "ethernet",
    "net_sniffer", "radio_ui", "printer", "dualfile", "ftp", "email",
    "recipients", "structures", "data_reception", "access", "do",
    "usb_server", "ota", "grbl_controller", "ecra", "ipg_laser",
    "tdk_lambda",
]


def mono(size):
    for p in (
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
    ):
        if os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def render_page(name, index):
    frame = Image.new("RGB", (W, H), BG)
    src = Image.open(os.path.join(PAGES, name + ".png")).convert("RGB")
    scale = min(W / src.width, H / src.height)
    nw = max(1, int(round(src.width * scale)))
    nh = max(1, int(round(src.height * scale)))
    shot = src.resize((nw, nh), Image.LANCZOS)
    x = (W - nw) // 2
    y = (H - nh) // 2
    frame.paste(shot, (x, y))
    # Small index in the left pillarbox, outside the screenshot area.
    dr = ImageDraw.Draw(frame)
    label = f"{index:02d} / {len(PAGES_ORDER)}"
    dr.text((8, H - 22), label, font=mono(9), fill=INK3)
    return frame


def generate(frames_dir):
    if os.path.exists(frames_dir):
        shutil.rmtree(frames_dir)
    os.makedirs(frames_dir)
    hold = int(round(FPS * SECONDS_PER_PAGE))
    total = int(round(FPS * DURATION))
    unique = {}
    for i, name in enumerate(PAGES_ORDER):
        img = render_page(name, i + 1)
        p = os.path.join(frames_dir, f"page_{i:02d}.png")
        img.save(p, compress_level=1)
        unique[i] = p
    for f in range(total):
        idx = min(len(PAGES_ORDER) - 1, f // hold)
        os.link(unique[idx], os.path.join(frames_dir, f"f_{f:05d}.png"))
    print(f"rendered {len(PAGES_ORDER)} pages, {total} frames")


def encode(frames_dir, out_gif, fps=FPS):
    pattern = os.path.join(frames_dir, "f_%05d.png")
    vf = (
        f"fps={fps},split[a][b];"
        f"[a]palettegen=max_colors=128:stats_mode=diff[p];"
        f"[b][p]paletteuse=dither=bayer:bayer_scale=3:diff_mode=rectangle"
    )
    cmd = [
        "ffmpeg", "-y", "-loglevel", "error", "-framerate", str(fps),
        "-i", pattern, "-filter_complex", vf, "-loop", "0", out_gif,
    ]
    subprocess.run(cmd, check=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--frames", default="/tmp/n32_slideshow_frames")
    ap.add_argument("--out", default=OUT_GIF)
    args = ap.parse_args()
    generate(args.frames)
    encode(args.frames, args.out)
    print("wrote", args.out, os.path.getsize(args.out), "bytes")


if __name__ == "__main__":
    main()
