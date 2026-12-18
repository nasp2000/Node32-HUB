#!/usr/bin/env python3
"""Build the 120 s Node32-HUB firmware tour GIF (concept A) from PAGES/desktop.

Scripted tour over firmware screenshots: chapter cards, smooth zoom, cursor
with click halo, live counters/charts, English mono captions and a closing
URL/QR card. Only firmware pages from PAGES/desktop are used.
"""
import argparse
import math
import os
import shutil
import subprocess

import qrcode
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PAGES = os.path.join(ROOT, "PAGES", "desktop")
OUT_GIF = os.path.join(ROOT, "site", "assets", "img", "node32hub-demo.gif")

W, H = 960, 540
FPS = 12
DURATION = 120.0
HEADER_H = 46
FOOTER_H = 64
VW, VH = W, H - HEADER_H - FOOTER_H  # 960 x 430
VY = HEADER_H

BG = (16, 21, 20)
PAPER2 = (25, 32, 29)
INK = (238, 241, 236)
INK3 = (147, 160, 154)
ACCENT = (63, 180, 196)
RULE = (44, 53, 48)
URL = "https://nasp2000.github.io/Node32-HUB/"

CARD_DUR = 1.2
TRANS_DUR = 0.25
ZOOM_DUR = 1.0
FINAL_DUR = 4.0
ZOOM_MAX = 1.35


def find_font(candidates, size):
    for p in candidates:
        if os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def sans(size, bold=False):
    name = "DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf"
    return find_font([
        f"/usr/share/fonts/truetype/dejavu/{name}",
        f"/usr/share/fonts/truetype/liberation/LiberationSans-{'Bold' if bold else 'Regular'}.ttf",
    ], size)


def mono(size, bold=False):
    name = "DejaVuSansMono-Bold.ttf" if bold else "DejaVuSansMono.ttf"
    return find_font([
        f"/usr/share/fonts/truetype/dejavu/{name}",
        f"/usr/share/fonts/truetype/liberation/LiberationMono-{'Bold' if bold else 'Regular'}.ttf",
    ], size)


F_HEAD_NUM = mono(13, True)
F_HEAD_TITLE = sans(16, True)
F_HEAD_RIGHT = mono(11)
F_CAPTION = mono(18)
F_PAGE = mono(11)
F_PANEL_TITLE = mono(10, True)
F_PANEL_VAL = mono(24, True)
F_PANEL_SM = mono(11)
F_CARD_NUM = mono(132, True)
F_CARD_NAME = sans(46, True)
F_CARD_KICK = mono(13)
F_CARD_CAP = mono(19)
F_FINAL_LOGO = sans(64, True)
F_FINAL_SUB = mono(15)
F_FINAL_URL = mono(24, True)
F_FINAL_TAG = mono(13)

# 9 chapters, 12-14 s each, then a 4 s closing card; total 120 s.
CHAPTERS = [
    (0.0, 12.0, "01", "Live telemetry", None,
     dict(page="sensor_charts", motion="chart", tag="LIVE TREND",
          caption="Live sensor data arrives", focus=(0.50, 0.30), dest=(0.48, 0.44))),
    (12.0, 13.0, "02", "Modbus & S7", "Chapter 02 · Modbus & S7",
     dict(page="modbus_live", motion="rows", tag="MODBUS TCP",
          caption="Modbus registers update live", focus=(0.50, 0.34), dest=(0.54, 0.48),
          rows=[("REG 40001", "1240"), ("REG 40002", "0876"), ("REG 40003", "2311"), ("REG 40004", "0450")])),
    (25.0, 14.0, "03", "OEE & shift", "Chapter 03 · OEE & shift",
     dict(page="status", motion="counter", tag="OEE SHIFT",
          caption="OEE counters keep climbing", focus=(0.50, 0.32), dest=(0.50, 0.46),
          kpis=[("OEE", 87, 0, "%", 1.0), ("PIECES", 1842, 0, "", 1.0), ("STOPS", 4, 0, "", 0.6)])),
    (39.0, 14.0, "04", "RamBox arrivals", "Chapter 04 · RamBox arrivals",
     dict(page="rambox", motion="rows", tag="PARCEL ARRIVALS",
          caption="Parcels arrive in real time", focus=(0.50, 0.36), dest=(0.50, 0.50),
          rows=[("PKG 0041", "ARRIVED"), ("PKG 0042", "STORED"), ("PKG 0043", "ARRIVED"), ("PKG 0044", "LOCKED")])),
    (53.0, 13.0, "05", "GRBL CNC", "Chapter 05 · GRBL CNC",
     dict(page="grbl_controller", motion="chart", tag="G-CODE FEED",
          caption="G-code runs line by line", focus=(0.50, 0.40), dest=(0.48, 0.52))),
    (66.0, 13.0, "06", "Sensors & air", "Chapter 06 · Sensors & air",
     dict(page="sensor_config", motion="toggle", tag="SENSOR SETUP",
          caption="Calibrate sensors in seconds", focus=(0.50, 0.34), dest=(0.50, 0.46),
          toggles=[("POLL 2 s", True), ("AVERAGE", True), ("LOG CSV", False)])),
    (79.0, 12.0, "07", "Alerts & rules", "Chapter 07 · Alerts & rules",
     dict(page="commands", motion="rows", tag="RULE ENGINE",
          caption="Rules fire on schedule", focus=(0.50, 0.36), dest=(0.52, 0.48),
          rows=[("18:00:02", "CMD OK"), ("18:00:05", "SET DO1"), ("18:00:09", "READY"), ("18:00:12", "CMD OK")])),
    (91.0, 12.0, "08", "Network & security", "Chapter 08 · Network & security",
     dict(page="networks", motion="toggle", tag="INTERFACES",
          caption="Wi-Fi and Ethernet managed", focus=(0.50, 0.36), dest=(0.50, 0.46),
          toggles=[("ETHERNET", True), ("WI-FI", True), ("FALLBACK", False)])),
    (103.0, 13.0, "09", "OTA & fleet", "Chapter 09 · OTA & fleet",
     dict(page="ota", motion="counter", tag="OTA PROGRESS",
          caption="Firmware updates roll out", focus=(0.50, 0.36), dest=(0.50, 0.48),
          kpis=[("NODES", 28, 0, "", 1.0), ("UPDATED", 132, 0, "", 1.0), ("FAILED", 0, 0, "", 0.2)])),
]
FINAL_START = DURATION - FINAL_DUR

_imgs = {}


def load_page(name):
    if name not in _imgs:
        im = Image.open(os.path.join(PAGES, name + ".png")).convert("RGB")
        # Flatten antialias noise so the 128-colour GIF palette stays compact.
        im = im.quantize(colors=32, method=Image.Quantize.MEDIANCUT,
                         dither=Image.Dither.NONE).convert("RGB")
        _imgs[name] = im
    return _imgs[name]


def clamp(v, a, b):
    return a if v < a else b if v > b else v


def smooth(t):
    t = clamp(t, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def shot_transform(src, focus, dest, zoom, pan):
    sw, sh = src.size
    aspect = VW / VH
    w = sw / zoom
    h = w / aspect
    if h > sh:
        h = sh
        w = h * aspect
    ft = smooth(pan)
    fx = focus[0] + (dest[0] - focus[0]) * ft
    fy = focus[1] + (dest[1] - focus[1]) * ft
    cx = clamp(fx * sw, w / 2, sw - w / 2)
    cy = clamp(fy * sh, h / 2, sh - h / 2)
    box = (cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2)
    return src.resize((VW, VH), Image.BICUBIC, box=box)


def panel(dr, x, y, w, h, title, t):
    dr.rectangle((x, y, x + w, y + h), fill=BG + (255,))
    dr.rectangle((x, y, x + w, y + h), outline=RULE + (255,), width=1)
    dr.line((x, y, x + 28, y), fill=ACCENT + (255,), width=2)
    dr.line((x, y, x, y + 20), fill=ACCENT + (255,), width=2)
    dr.text((x + 12, y + 10), title, font=F_PANEL_TITLE, fill=ACCENT + (255,))
    dr.line((x + 12, y + 28, x + w - 12, y + 28), fill=RULE + (255,), width=1)
    tick = int(round(t * FPS))
    for i in range(4):
        bh = 3 + ((tick * (i + 1) + i * 2) % 7)
        bx = x + w - 34 + i * 5
        dr.line((bx, y + 17 - bh, bx, y + 17), fill=ACCENT + (255,), width=2)


def overlay_motion(dr, sub, t, scene_dur, click_t):
    m = sub["motion"]
    tag = sub.get("tag", "LIVE")
    if m == "chart":
        x, y, w, h = 576, 244, 352, 160
        panel(dr, x, y, w, h, tag, t)
        px, py, pw, ph = x + 12, y + 38, w - 24, h - 52
        for i in range(1, 4):
            gy = py + ph * i / 4
            dr.line((px, gy, px + pw, gy), fill=RULE + (255,), width=1)
        reveal_dur = max(2.0, scene_dur * 0.78)
        prog = clamp(0.06 + 0.94 * t / reveal_dur, 0.0, 1.0)
        n = 40
        upto = int(prog * n)
        pts = []
        for i in range(n + 1):
            u = i / n
            v = 0.5 + 0.28 * math.sin(u * 6.4) + 0.12 * math.sin(u * 15.0 + 1.0) + 0.05 * math.cos(u * 31.0)
            v = clamp(v, 0.12, 0.92)
            pts.append((px + pw * u, py + ph * (1 - v)))
        if upto >= 1:
            dr.line(pts[:upto + 1], fill=ACCENT + (255,), width=2, joint="curve")
        ex, ey = pts[upto]
        dr.ellipse((ex - 3, ey - 3, ex + 3, ey + 3), fill=INK + (255,))
        tick = int(t * 4.0)
        val = 40.0 + 26.0 * prog + 6.0 * math.sin(tick * 0.7)
        dr.text((x + w - 100, y + 8), f"{val:5.1f} C", font=F_PANEL_SM, fill=INK + (255,))
    elif m == "rows":
        x, y, w, h = 576, 220, 352, 196
        panel(dr, x, y, w, h, tag, t)
        rows = sub["rows"]
        tick = int(t * 3.0)
        base = tick % len(rows)
        for i in range(4):
            idx = (base + i) % len(rows)
            ry = y + 40 + i * 36
            if i == 0:
                dr.rectangle((x + 8, ry - 4, x + w - 8, ry + 24), fill=PAPER2 + (255,))
                dr.rectangle((x + 8, ry - 4, x + 10, ry + 24), fill=ACCENT + (255,))
            k, v = rows[idx]
            dr.text((x + 18, ry), str(k), font=F_PANEL_SM, fill=INK + (255,))
            dr.text((x + w - 96, ry), str(v), font=F_PANEL_SM, fill=ACCENT + (255,))
            dr.line((x + 12, ry + 26, x + w - 12, ry + 26), fill=RULE + (255,), width=1)
    elif m == "counter":
        x, y, w, h = 36, 34, 432, 140
        panel(dr, x, y, w, h, tag, t)
        kpis = sub["kpis"]
        tick = int(t * 3.0)
        cw = (w - 24) / len(kpis)
        for i, (lab, target, dec, suf, speed) in enumerate(kpis):
            kx = x + 12 + i * cw
            if i:
                dr.line((kx - 6, y + 38, kx - 6, y + h - 12), fill=RULE + (255,), width=1)
            dr.text((kx, y + 40), lab, font=F_PANEL_SM, fill=INK3 + (255,))
            prog = clamp(t / max(2.0, scene_dur * 0.6), 0.0, 1.0)
            v = target * (prog * speed) + (tick % 3) * speed * 0.4
            sv = f"{v:.{dec}f}{suf}" if dec else f"{int(round(v))}{suf}"
            dr.text((kx, y + 62), sv, font=F_PANEL_VAL, fill=INK + (255,))
    elif m == "toggle":
        x, y, w, h = 600, 48, 320, 146
        panel(dr, x, y, w, h, tag, t)
        toggles = sub["toggles"]
        clicked = t >= click_t
        for i, (lab, state) in enumerate(toggles):
            ry = y + 40 + i * 28
            on = state if i != 0 else ((not state) if clicked else state)
            dr.text((x + 12, ry + 1), lab, font=F_PANEL_SM, fill=INK + (255,))
            tx, ty = x + w - 58, ry
            dr.rectangle((tx, ty, tx + 40, ty + 18),
                         fill=(PAPER2 if not on else (24, 58, 62)) + (255,),
                         outline=RULE + (255,))
            cx = tx + 32 if on else tx + 8
            dr.ellipse((cx - 6, ty + 3, cx + 6, ty + 15),
                       fill=(ACCENT if on else INK3) + (255,))


def cursor_points(sub):
    p = sub["page"]
    if sub["motion"] == "toggle":
        return [(700, 150), (845, 130), (690, 100), (840, 160)]
    if sub["motion"] == "counter":
        return [(180, 120), (250, 88), (140, 140), (340, 95)]
    if p == "grbl_controller":
        return [(700, 330), (810, 300), (650, 360), (750, 330)]
    return [(640, 300), (790, 270), (680, 340), (820, 300)]


def cursor_state(t, scene_dur, sub):
    pts = cursor_points(sub)
    hop = 0.38
    plan = []
    time = 0.35
    for i in range(1, len(pts)):
        plan.append((time, time + hop, pts[i - 1], pts[i]))
        time += hop + 1.55
    x, y = pts[0]
    clicks = []
    for a, b, p0, p1 in plan:
        if t >= b:
            x, y = p1
            clicks.append(b + 0.05)
            continue
        if t >= a:
            u = smooth((t - a) / (b - a))
            x = p0[0] + (p1[0] - p0[0]) * u
            y = p0[1] + (p1[1] - p0[1]) * u
        break
    halo = None
    for ct in clicks:
        age = t - ct
        if 0.0 <= age <= 0.38:
            halo = (x, y, age)
            break
    return x, y, halo


def draw_cursor(dr, t, scene_dur, sub):
    x, y, halo = cursor_state(t, scene_dur, sub)
    if halo:
        hx, hy, age = halo
        k = age / 0.38
        r = 10 + 34 * k
        a = int(190 * (1 - k))
        dr.ellipse((hx - r, hy - r, hx + r, hy + r), outline=ACCENT + (a,), width=2)
        dr.ellipse((hx - 4, hy - 4, hx + 4, hy + 4), fill=ACCENT + (int(150 * (1 - k)),))
    s = 1.25
    arrow = [(0, 0), (0, 19), (5, 14), (9, 22), (12, 20.5), (8, 13), (15, 13)]
    pts = [(x + px * s, y + py * s) for px, py in arrow]
    dr.polygon(pts, fill=INK + (255,))
    dr.line(pts + [pts[0]], fill=BG + (255,), width=2, joint="curve")


def draw_chrome(img, dr, chapter_no, chapter_name, caption, page_name, elapsed):
    dr.rectangle((0, 0, W, HEADER_H - 1), fill=BG)
    dr.line((0, HEADER_H - 1, W, HEADER_H - 1), fill=RULE, width=1)
    dr.text((18, 15), chapter_no, font=F_HEAD_NUM, fill=ACCENT)
    nw = dr.textlength(chapter_no, font=F_HEAD_NUM)
    dr.text((18 + nw + 10, 12), chapter_name, font=F_HEAD_TITLE, fill=INK)
    right = "NODE32-HUB · FIRMWARE"
    rw = dr.textlength(right, font=F_HEAD_RIGHT)
    dr.text((W - 18 - rw, 17), right, font=F_HEAD_RIGHT, fill=INK3)
    fy = H - FOOTER_H
    dr.rectangle((0, fy, W, H), fill=BG)
    dr.line((0, fy, W, fy), fill=RULE, width=1)
    pw = int(W * clamp(elapsed / DURATION, 0.0, 1.0))
    if pw > 0:
        dr.line((0, H - 1, pw, H - 1), fill=ACCENT, width=2)
    if caption:
        dr.text((18, fy + 20), caption, font=F_CAPTION, fill=INK)
    if page_name:
        pw2 = dr.textlength(page_name, font=F_PAGE)
        dr.text((W - 18 - pw2, fy + 25), page_name, font=F_PAGE, fill=INK3)


def render_card(chapter_no, chapter_name, caption, t, dur):
    img = Image.new("RGB", (W, H), BG)
    dr = ImageDraw.Draw(img)
    dr.text((72, 74), f"CHAPTER {chapter_no} / 09", font=F_CARD_KICK, fill=INK3)
    dr.text((72, 110), chapter_no, font=F_CARD_NUM, fill=ACCENT)
    dr.text((72, 286), chapter_name, font=F_CARD_NAME, fill=INK)
    u = smooth(clamp(t / (dur * 0.85), 0.0, 1.0))
    x0, x1 = 72, W - 72
    dr.line((x0, 366, x1, 366), fill=RULE, width=1)
    dr.line((x0, 366, x0 + int((x1 - x0) * u), 366), fill=ACCENT, width=2)
    dr.text((72, 388), caption or "Node32-HUB firmware tour", font=F_CARD_CAP, fill=INK3)
    r = "NODE32-HUB · OPEN FIRMWARE"
    rw = dr.textlength(r, font=F_HEAD_RIGHT)
    dr.text((W - 72 - rw, 394), r, font=F_HEAD_RIGHT, fill=INK3)
    dr.rectangle((24, 24, W - 25, H - 25), outline=RULE, width=1)
    return img


def render_final_card(t, dur):
    img = Image.new("RGB", (W, H), BG)
    dr = ImageDraw.Draw(img)
    dr.rectangle((24, 24, W - 25, H - 25), outline=RULE, width=1)
    dr.text((72, 68), "NODE32-HUB · OPEN FIRMWARE", font=F_CARD_KICK, fill=ACCENT)
    dr.text((72, 110), "Node32-HUB", font=F_FINAL_LOGO, fill=INK)
    dr.line((72, 204, 604, 204), fill=RULE, width=1)
    dr.line((72, 204, 72 + int(180 * smooth(t / 0.9)), 204), fill=ACCENT, width=2)
    dr.text((72, 232), "ESP32-S3 / ESP32-P4 · open source", font=F_FINAL_SUB, fill=INK3)
    dr.text((72, 292), "nasp2000.github.io/Node32-HUB", font=F_FINAL_URL, fill=ACCENT)
    dr.text((72, 348), "Firmware, docs and releases", font=F_FINAL_SUB, fill=INK)
    dr.line((72, 400, 604, 400), fill=RULE, width=1)
    dr.text((72, 424), "Scan to explore the project", font=F_FINAL_TAG, fill=INK3)
    qr = qrcode.QRCode(border=0, box_size=1, error_correction=qrcode.constants.ERROR_CORRECT_M)
    qr.add_data(URL)
    qr.make(fit=True)
    mat = qr.get_matrix()
    n = len(mat)
    cell = max(1, 168 // n)
    qr_img = Image.new("RGB", (n * cell, n * cell), INK)
    qd = ImageDraw.Draw(qr_img)
    for r, row in enumerate(mat):
        for c, v in enumerate(row):
            if v:
                qd.rectangle((c * cell, r * cell, c * cell + cell - 1, r * cell + cell - 1), fill=BG)
    qx, qy = 706, 118
    dr.rectangle((qx - 10, qy - 10, qx + qr_img.width + 10, qy + qr_img.height + 10), fill=INK)
    img.paste(qr_img, (qx, qy))
    dr.text((qx, qy + qr_img.height + 26), "nasp2000.github.io", font=F_FINAL_TAG, fill=INK3)
    dr.text((72, 484), "Open hardware · field-proven · MIT", font=F_FINAL_TAG, fill=INK3)
    return img


def render_scene(ch, t):
    start, dur, no, name, card_cap, sub = ch
    scene_dur = dur - (CARD_DUR if card_cap else 0.0)
    img = Image.new("RGB", (W, H), BG)
    dr = ImageDraw.Draw(img)
    src = load_page(sub["page"])

    z0 = TRANS_DUR if card_cap else 0.0
    z1 = z0 + ZOOM_DUR
    if t <= z0:
        zoom, pan = 1.0, 0.0
    elif t >= z1:
        zoom, pan = ZOOM_MAX, 1.0
    else:
        e = smooth((t - z0) / (z1 - z0))
        zoom = 1.0 + (ZOOM_MAX - 1.0) * e
        pan = e
    shot = shot_transform(src, sub["focus"], sub["dest"], zoom, pan)
    img.paste(shot, (0, VY))

    ov = Image.new("RGBA", (VW, VH), (0, 0, 0, 0))
    odr = ImageDraw.Draw(ov)
    toggle_click = 0.78
    overlay_motion(odr, sub, t, scene_dur, toggle_click)
    draw_cursor(odr, t, scene_dur, sub)
    img.paste(ov, (0, VY), ov)

    draw_chrome(img, dr, no, name, sub["caption"], sub["page"] + ".png", start + t)
    if card_cap and t < TRANS_DUR:
        card_img = render_card(no, name, card_cap, CARD_DUR, CARD_DUR)
        a = smooth(t / TRANS_DUR)
        img = Image.blend(card_img, img, a)
    return img


def find_chapter(t):
    for ch in CHAPTERS:
        if ch[0] <= t < ch[0] + ch[1]:
            return ch
    return None


def render_frame(t):
    if t >= FINAL_START - 1e-6:
        ft = t - FINAL_START
        img = render_final_card(ft, FINAL_DUR)
        if ft < TRANS_DUR:
            prev = render_scene(CHAPTERS[-1], CHAPTERS[-1][1] - 1e-4)
            img = Image.blend(prev, img, smooth(ft / TRANS_DUR))
        return img
    ch = find_chapter(t)
    if ch is None:
        return render_final_card(0.0, FINAL_DUR)
    start, dur, no, name, card_cap, sub = ch
    lt = t - start
    if card_cap and lt < CARD_DUR:
        return render_card(no, name, card_cap, lt, CARD_DUR)
    scene_t = lt - (CARD_DUR if card_cap else 0.0)
    return render_scene(ch, scene_t)


def generate(frames_dir, fps=FPS):
    if os.path.exists(frames_dir):
        shutil.rmtree(frames_dir)
    os.makedirs(frames_dir, exist_ok=True)
    total = int(round(fps * DURATION))
    for f in range(total):
        t = f / fps
        img = render_frame(t)
        img.save(os.path.join(frames_dir, f"f_{f:05d}.png"), compress_level=1)
        if f % 120 == 0:
            print(f"frame {f}/{total}", flush=True)


def encode(frames_dir, out_gif, fps=FPS, dither_scale=3):
    pattern = os.path.join(frames_dir, "f_%05d.png")
    vf = (
        f"fps={fps},split[a][b];"
        f"[a]palettegen=max_colors=128:stats_mode=diff[p];"
        f"[b][p]paletteuse=dither=bayer:bayer_scale={dither_scale}:diff_mode=rectangle"
    )
    cmd = [
        "ffmpeg", "-y", "-loglevel", "error", "-framerate", str(fps),
        "-i", pattern, "-filter_complex", vf, "-loop", "0", out_gif,
    ]
    subprocess.run(cmd, check=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--frames", default="/tmp/n32_tour_frames")
    ap.add_argument("--out", default=OUT_GIF)
    ap.add_argument("--fps", type=int, default=FPS)
    ap.add_argument("--dither-scale", type=int, default=3)
    ap.add_argument("--skip-generate", action="store_true")
    args = ap.parse_args()
    if not args.skip_generate:
        generate(args.frames, args.fps)
    encode(args.frames, args.out, args.fps, args.dither_scale)
    print("wrote", args.out, os.path.getsize(args.out), "bytes")


if __name__ == "__main__":
    main()
