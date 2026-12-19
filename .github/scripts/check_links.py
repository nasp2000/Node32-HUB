#!/usr/bin/env python3
"""Link checker for the public pages (site/ and README.md).

    python3 .github/scripts/check_links.py

Definitive failures (exit 1): HTTP 400, 404, 410, 451, 5xx.
Soft (printed, exit 0): timeouts, DNS, 403/429 (bot blocks) — a weekly cron
should not go red because a site throttles a GitHub runner.
"""
import glob
import os
import re
import sys
import urllib.error
import urllib.request

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
TIMEOUT = 15
UA = "Mozilla/5.0 (Node32-HUB link check)"
HARD = {400, 404, 410, 451}
PATTERN = re.compile(r"https?://[^\s\"'<>)\]]+")


def strip_url(u):
    return u.rstrip(".,;:")


def sources():
    out = ["README.md"]
    for base in ("site/packs", "site/common", "site"):
        for p in glob.glob(os.path.join(ROOT, base, "*.html")):
            out.append(os.path.relpath(p, ROOT))
    return sorted(set(out))


def main():
    urls = {}
    for rel in sources():
        text = open(os.path.join(ROOT, rel), encoding="utf-8", errors="ignore").read()
        for m in PATTERN.finditer(text):
            u = strip_url(m.group(0))
            if ("localhost" in u or "127.0.0.1" in u or "&lt;" in u or "&gt;" in u
                    or ".local" in u or "example." in u
                    or "github.com/nasp2000/Node32-HUB/releases/download" in u):
                continue  # placeholders in examples (http://<device-ip>/ota, cam-m.local)
            urls.setdefault(u, set()).add(rel)

    hard, soft, ok = [], [], 0
    for u in sorted(urls):
        req = urllib.request.Request(u, headers={"User-Agent": UA}, method="GET")
        try:
            with urllib.request.urlopen(req, timeout=TIMEOUT) as r:
                ok += 1
        except urllib.error.HTTPError as e:
            if e.code in HARD or e.code >= 500:
                hard.append((u, e.code, sorted(urls[u])))
            else:
                soft.append((u, e.code, sorted(urls[u])))
        except Exception as e:  # noqa: BLE001 — DNS/TLS/timeout
            soft.append((u, type(e).__name__, sorted(urls[u])))

    for u, code, where in soft:
        print(f"SOFT {code} {u}  ({', '.join(where[:2])})")
    for u, code, where in hard:
        print(f"BROKEN {code} {u}  ({', '.join(where[:2])})")
    print(f"[links] {ok} ok, {len(soft)} soft, {len(hard)} broken, {len(urls)} checked")
    return 1 if hard else 0


if __name__ == "__main__":
    sys.exit(main())
