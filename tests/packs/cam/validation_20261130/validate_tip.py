#!/usr/bin/env python3
"""validate_tip.py — P1..P11 validation on the OTA'd tip build (Cam-M .9).

Runs the checks the T44 items promised but could not prove without an OTA, plus
the photo/video sweep across every resolution. Prints a markdown table and writes
the JSON it used. Config is restored at the end.

Usage: python3 validate_tip.py [--host 192.168.1.9] [--skip-media]
"""
import argparse, base64, json, os, statistics, subprocess, sys, time, urllib.request

PASS, FAIL = "PASS", "FAIL"
rows = []


class Dev:
    def __init__(self, host, auth="admin:admin"):
        self.base = host if host.startswith("http") else "http://" + host
        self.hdr = {"Authorization": "Basic " + base64.b64encode(auth.encode()).decode()}

    def req(self, path, data=None, timeout=15, raw=False):
        r = urllib.request.Request(self.base + path, data=data, headers=self.hdr)
        t0 = time.perf_counter()
        with urllib.request.urlopen(r, timeout=timeout) as f:
            body = f.read()
        return (body if raw else body.decode()), (time.perf_counter() - t0) * 1000.0

    def status(self):
        return json.loads(self.req("/api/camera/status")[0])

    def cfg(self):
        return json.loads(self.req("/api/camera/config")[0])

    def post_cfg(self, body):
        return json.loads(self.req("/api/camera/config", body.encode())[0])

    def post(self, path, body=b""):
        return json.loads(self.req(path, body)[0])


def row(item, check, expected, got, ok):
    rows.append((item, check, expected, str(got), PASS if ok else FAIL))
    print(f"  [{'ok ' if ok else 'FAIL'}] {item:5s} {check}: expected {expected}, got {got}")


def drain(d):
    for _ in range(20):
        if d.status().get("streamClients", 0) == 0:
            return
        time.sleep(1.5)


def set_mode(d, fs, q=None, fps=None):
    body = f"framesize={fs}"
    if q is not None:
        body += f"&quality={q}"
    if fps is not None:
        body += f"&fps={fps}"
    d.post_cfg(body)
    time.sleep(0.8)


def stream(d, seconds, samples=True):
    """Run a viewer, sample status mid-stream, return (frames, fps, samples)."""
    p = subprocess.Popen(["curl", "-s", "--max-time", str(seconds), d.base + "/cam/stream",
                          "-o", "/tmp/val_stream.bin"],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(min(5, seconds / 3))
    a = d.status()
    t0 = time.perf_counter()
    mid = []
    if samples:
        for _ in range(6):
            time.sleep(1.0)
            mid.append(d.status())
    b = d.status()
    dt = max(0.001, time.perf_counter() - t0)
    p.wait(timeout=seconds + 15)
    frames = b.get("streamFrames", 0) - a.get("streamFrames", 0)
    return frames, frames / dt, mid


def latency(d, n=40, gap=0.04):
    out = []
    for _ in range(n):
        try:
            out.append(d.req("/api/camera/status")[1])
        except Exception:
            out.append(10000.0)
        time.sleep(gap)
    out.sort()
    return {"n": n, "p50": round(statistics.median(out), 1),
            "p95": round(out[min(n - 1, int(0.95 * n))], 1), "max": round(out[-1], 1)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="192.168.1.9")
    ap.add_argument("--skip-media", action="store_true")
    ap.add_argument("--media-dir", default="/tmp/p11val")
    a = ap.parse_args()
    d = Dev(a.host)
    before = d.cfg()
    print("config:", {k: before[k] for k in ("framesize", "quality", "fps")})
    if not d.status().get("ready"):
        d.post("/api/camera/start")
        for _ in range(20):
            if d.status().get("ready"):
                break
            time.sleep(2)

    # ── P7: fps 0 = auto ────────────────────────────────────────────────
    set_mode(d, 11, fps=0)
    st = d.status()
    row("P7", "fps auto @800x600", 15, st.get("fps"), st.get("fps") == 15 and st.get("fpsAuto") is True)
    set_mode(d, 10, fps=0)
    st = d.status()
    row("P7", "fps auto @640x480", 20, st.get("fps"), st.get("fps") == 20)

    # ── P2: framebuffers ────────────────────────────────────────────────
    set_mode(d, 10)
    row("P2", "fbCount @640x480", 4, d.status().get("fbCount"), d.status().get("fbCount") == 4)
    set_mode(d, 12)
    row("P2", "fbCount @1024x768", 3, d.status().get("fbCount"), d.status().get("fbCount") == 3)

    # ── P1: XCLK ────────────────────────────────────────────────────────
    set_mode(d, 11, fps=10)
    d.post_cfg("xclk=20")
    d.post("/api/camera/stop"); time.sleep(2)
    d.post("/api/camera/start")
    for _ in range(20):
        if d.status().get("ready"):
            break
        time.sleep(2)
    st = d.status()
    row("P1", "xclkActive after POST xclk=20", 20, st.get("xclkActive"), st.get("xclkActive") == 20)
    d.post_cfg("xclk=10")
    d.post("/api/camera/stop"); time.sleep(2)
    d.post("/api/camera/start")
    for _ in range(20):
        if d.status().get("ready"):
            break
        time.sleep(2)
    st = d.status()
    row("P1", "xclkActive back to 10", 10, st.get("xclkActive"), st.get("xclkActive") == 10)

    # ── P3/P4/P10 + P5a: stream, cadence, refs, counters, latency ───────
    set_mode(d, 11, q=12, fps=15)
    lat_idle = latency(d, 20)
    frames, fps, mid = stream(d, 22)
    s = mid[-1] if mid else d.status()
    row("P3", "capIntervalN > 0 while streaming", ">0", s.get("capIntervalN"), (s.get("capIntervalN") or 0) > 0)
    row("P3", "capIntervalP95 >= capIntervalMs", ">=mean",
        f"{s.get('capIntervalP95Ms')}/{s.get('capIntervalMs')}",
        (s.get("capIntervalP95Ms") or 0) >= (s.get("capIntervalMs") or 0))
    row("P4", "fbHeld <= 3 while streaming", "<=3", s.get("fbHeld"), 0 < (s.get("fbHeld") or 0) <= 3)
    row("P4", "fbHeld back to 0 idle", 0, d.status().get("fbHeld"), d.status().get("fbHeld") == 0)
    row("P10", "fbNullCount present", "int", s.get("fbNullCount"), isinstance(s.get("fbNullCount"), int))
    row("P10", "memcpyUs present", "int", s.get("memcpyUs"), isinstance(s.get("memcpyUs"), int))
    row("P10", "sdWriteMs present", "int", s.get("sdWriteMs"), isinstance(s.get("sdWriteMs"), int))
    row("P10", "busyPct present", "int", s.get("busyPct"), isinstance(s.get("busyPct"), int))
    print(f"      stream: {fps:.2f} fps, counters={ {k: s.get(k) for k in ('capIntervalMs','capJitterMs','capIntervalP95Ms','fbHeld','fbNullCount','memcpyUs','sdWriteMs','busyPct')} }")
    # P5a: latency during a stream (same method as the pre-P5a baseline)
    p = subprocess.Popen(["curl", "-s", "--max-time", "40", d.base + "/cam/stream",
                          "-o", "/dev/null"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(5)
    lat_stream = latency(d)
    p.wait(timeout=60)
    drain(d)
    row("P5a", "status p95 idle (ms)", "<=120", lat_idle["p95"], lat_idle["p95"] <= 120)
    row("P5a", "status p95 during stream (ms)", "<200", lat_stream["p95"], lat_stream["p95"] < 200)
    print(f"      latency idle={lat_idle} stream={lat_stream}")

    # ── P6: two viewers ─────────────────────────────────────────────────
    set_mode(d, 11, q=12, fps=15)
    p1 = subprocess.Popen(["curl", "-s", "--max-time", "20", d.base + "/cam/stream", "-o", "/tmp/v1.bin"],
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(3)
    p2 = subprocess.Popen(["curl", "-s", "--max-time", "15", d.base + "/cam/stream", "-o", "/tmp/v2.bin"],
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(4)
    a1 = d.status(); time.sleep(6); a2 = d.status()
    p1.wait(timeout=40); p2.wait(timeout=40)
    size1 = os.path.getsize("/tmp/v1.bin") if os.path.exists("/tmp/v1.bin") else 0
    size2 = os.path.getsize("/tmp/v2.bin") if os.path.exists("/tmp/v2.bin") else 0
    row("P6", "two viewers admitted", 2, a1.get("streamClients"), a1.get("streamClients") == 2)
    row("P6", "both receive bytes", ">0", f"{size1}/{size2}", size1 > 0 and size2 > 0)
    row("P6", "minHeap with 2 viewers (KB)", ">60", (a2.get("minHeap") or 0) // 1024,
        (a2.get("minHeap") or 0) > 60 * 1024)
    drain(d)

    # ── P11: quality floor gone ─────────────────────────────────────────
    set_mode(d, 12, q=12, fps=10)
    f12, _, _ = stream(d, 12, samples=False)
    s12 = os.path.getsize("/tmp/val_stream.bin") / max(1, f12)
    set_mode(d, 12, q=20, fps=10)
    f20, _, _ = stream(d, 12, samples=False)
    s20 = os.path.getsize("/tmp/val_stream.bin") / max(1, f20)
    row("P11", "XGA q12 bytes/frame != q20", "q12 > q20", f"{s12:.0f} vs {s20:.0f}", s12 > s20 * 1.02)
    drain(d)

    # ── media sweep: photo + short video per resolution ────────────────
    media = []
    if not a.skip_media:
        os.makedirs(os.path.join(a.media_dir, "photos"), exist_ok=True)
        os.makedirs(os.path.join(a.media_dir, "videos"), exist_ok=True)
        modes = [("qvga", 6), ("vga", 10), ("svga", 11), ("xga", 12), ("uxga", 15)]
        for name, fs in modes:
            set_mode(d, fs, q=12, fps=10)
            ph = d.req("/cam/snapshot", timeout=25, raw=True)[0]
            ppath = os.path.join(a.media_dir, "photos", f"{name}.jpg")
            open(ppath, "wb").write(ph)
            d.post("/api/camera/recording/start")
            time.sleep(3)
            st = d.status()
            d.post("/api/camera/recording/stop")
            time.sleep(1)
            vpath = st.get("recPath") or ""
            local = os.path.join(a.media_dir, "videos", f"{name}.avi")
            if vpath:
                data = d.req("/api/camera/files/download?file=" + vpath, timeout=60, raw=True)[0]
                open(local, "wb").write(data)
                # keep the card clean: the repo copy is the artefact
                d.req("/api/camera/delete", ("file=" + vpath).encode())
            media.append({"mode": name, "framesize": fs, "photo_bytes": len(ph),
                          "photo_jpeg": ph[:3] == b"\xff\xd8\xff",
                          "video_bytes": os.path.getsize(local) if os.path.exists(local) else 0,
                          "video_path": vpath,
                          "rec_frames": st.get("recFrames"), "rec_elapsed": st.get("recElapsed"),
                          "freeHeap": st.get("freeHeap"), "fbCount": st.get("fbCount")})
            print(f"  media {name:5s} photo={len(ph)}B video={media[-1]['video_bytes']}B "
                  f"frames={st.get('recFrames')}/{st.get('recElapsed')}s fbCount={st.get('fbCount')}")
            drain(d)
    # restore
    d.post_cfg(f"framesize={before['framesize']}&quality={before['quality']}&fps={before['fps']}")
    time.sleep(1)
    after = d.cfg()
    print("restored:", {k: after[k] for k in ("framesize", "quality", "fps")})

    out = {"rows": rows, "latency": {"idle": lat_idle, "stream": lat_stream},
           "media": media, "config_before": before, "config_after": after,
           "status_final": {k: d.status().get(k) for k in ("ready", "streamClients", "freeHeap", "minHeap")}}
    json.dump(out, open(os.path.join(a.media_dir, "results.json"), "w"), indent=1)
    bad = [r for r in rows if r[4] == FAIL]
    print(f"\n{len(rows) - len(bad)}/{len(rows)} checks pass")
    return 0 if not bad else 1


if __name__ == "__main__":
    sys.exit(main())
