#!/usr/bin/env python3
"""bench_stream_latency.py — p50/p95 latency of /api/camera/status with an MJPEG
viewer attached, used to decide P5a/P5b in docs/esp32-cam-mjpeg2sd-analise.md.

Why this exists: the MJPEG filler runs inside the AsyncTCP task, the same task
that serves every page. If it blocks there, *every* request pays for it — and
the only way to see that from outside is to time a cheap endpoint while a
stream is open.

Usage (stdlib only, no deps):
    python3 tests/packs/cam/bench_stream_latency.py                 # 192.168.1.9
    python3 tests/packs/cam/bench_stream_latency.py --host <ip> --auth user:pass
    python3 tests/packs/cam/bench_stream_latency.py --fps 5,10,20 --samples 40

It restores the camera config it changed and drains the viewer slot before
touching the config again (a dead viewer + resolution POST wedges the capture
path on the shipped build — PAGES/BACKLOG.md CAM-96).

Exit code 0 always: this is a measurement, not a pass/fail gate. The post-OTA
confirmation compares the numbers with the criterion recorded in
docs/esp32-cam-mjpeg2sd-analise.md §P5 (stream p95 must stay within ~5x the
control p95; an order of magnitude above reopens P5b).
"""
import argparse
import base64
import json
import statistics
import subprocess
import sys
import time
import urllib.request

DEFAULT_HOST = "192.168.1.9"


class Bench:
    def __init__(self, host, auth):
        self.base = host if host.startswith("http") else "http://" + host
        self.headers = {}
        if auth:
            self.headers["Authorization"] = "Basic " + base64.b64encode(auth.encode()).decode()

    def get(self, path, timeout=10):
        req = urllib.request.Request(self.base + path, headers=self.headers)
        t0 = time.perf_counter()
        with urllib.request.urlopen(req, timeout=timeout) as f:
            body = f.read()
        return body, (time.perf_counter() - t0) * 1000.0

    def status(self):
        return json.loads(self.get("/api/camera/status")[0])

    def post_config(self, body):
        req = urllib.request.Request(self.base + "/api/camera/config",
                                     data=body.encode(), headers=self.headers)
        urllib.request.urlopen(req, timeout=10).read()

    def latency(self, samples, gap):
        out = []
        for _ in range(samples):
            try:
                out.append(self.get("/api/camera/status")[1])
            except Exception:
                out.append(10000.0)      # timeout: a bad sample, never hidden
            time.sleep(gap)
        out.sort()
        return {"n": len(out),
                "p50": round(statistics.median(out), 1),
                "p95": round(out[min(len(out) - 1, int(0.95 * len(out)))], 1),
                "max": round(out[-1], 1)}

    def drain(self, tries=20):
        for _ in range(tries):
            if self.status().get("streamClients", 0) == 0:
                return True
            time.sleep(1.5)
        return False

    def stream_latency(self, fps, samples, gap, seconds):
        self.post_config(f"framesize=11&quality=10&fps={fps}")
        time.sleep(1)
        proc = subprocess.Popen(["curl", "-s", "--max-time", str(seconds),
                                 "-o", "/dev/null", self.base + "/cam/stream"],
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            time.sleep(5)
            a = self.status()
            t0 = time.perf_counter()
            m = self.latency(samples, gap)
            b = self.status()
            dt = max(0.001, time.perf_counter() - t0)
            measured = {"configured_fps": fps,
                        "wait_ms_old_filler": round(1000.0 / max(1, fps), 1),
                        "real_fps": round((b.get("streamFrames", 0) -
                                           a.get("streamFrames", 0)) / dt, 2),
                        "clients": b.get("streamClients")}
        finally:
            proc.wait(timeout=seconds + 10)
        self.drain()
        return m, measured


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default=DEFAULT_HOST)
    ap.add_argument("--auth", default="admin:admin")
    ap.add_argument("--samples", type=int, default=30)
    ap.add_argument("--gap", type=float, default=0.04)
    ap.add_argument("--fps", default="5,10,20")
    ap.add_argument("--stream-seconds", type=int, default=25)
    args = ap.parse_args()

    b = Bench(args.host, args.auth)
    before = json.loads(b.get("/api/camera/config")[0])
    print("config:", {k: before[k] for k in ("framesize", "quality", "fps")})

    control = b.latency(args.samples, args.gap)
    print("\ncontrol (no viewer):", control)

    rows = []
    for fps in [int(x) for x in args.fps.split(",") if x.strip()]:
        m, info = b.stream_latency(fps, args.samples, args.gap, args.stream_seconds)
        rows.append((fps, m, info))
        print(f"\nstream fps={fps} (old filler wait {info['wait_ms_old_filler']} ms, "
              f"real {info['real_fps']} fps):")
        print("  latency:", m)

    b.post_config(f"framesize={before['framesize']}&quality={before['quality']}"
                  f"&fps={before['fps']}")
    time.sleep(1)
    after = json.loads(b.get("/api/camera/config")[0])
    print("\nrestored:", {k: after[k] for k in ("framesize", "quality", "fps")})
    print("final:", {k: b.status().get(k) for k in ("ready", "streamClients", "freeHeap")})

    if rows:
        worst = max(r[1]["p95"] for r in rows)
        ratio = worst / max(1.0, control["p95"])
        print(f"\nworst stream p95 {worst} ms vs control p95 {control['p95']} ms "
              f"-> {ratio:.1f}x")
        print("decision hint (docs/esp32-cam-mjpeg2sd-analise.md §P5): "
              "<= ~5x = P5a enough; >= ~10x = reopen P5b")
    return 0


if __name__ == "__main__":
    sys.exit(main())
