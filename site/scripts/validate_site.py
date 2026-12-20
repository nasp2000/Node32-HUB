#!/usr/bin/env python3
"""Site guard — the static pages must match the release manifest, with no ghosts.

Run from the repo root:  python3 site/scripts/validate_site.py

Checks
  1. Manifest: every variant's `page` has site/packs/<page>.html, and that page
     links the variant's release (`releases?q=<slug>`); every data-slug is a variant.
  2. Page shape: each pack page opens the shared shell (product-body + #main), has
     the reference strip, an Install and a Hardware heading, and a release link.
  3. Links: every relative href/src resolves to a file in site/ (generated files
     pinout.html, releases.html, search-index.json are allowed).
  4. Versions: a vX.YY literal is only allowed where the build rewrites it
     (Download vX, firmware vX) or in a data-site-version / data-slug marker.
     The index must carry the data-site-version marker.
  5. Ghosts: no root/root login, webhook, PACK_PSRAM, UNIKON_RTS_PIN, "UART default".
  6. Compare: one row per pack page, each pack page linked.
"""
import json
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SITE = os.path.join(ROOT, "site")
MANIFEST = os.path.join(ROOT, ".github", "release_targets.json")

GENERATED = {"pinout.html", "releases.html", "search-index.json", "sitemap.xml", "robots.txt"}
GHOSTS = [
    ("root / root", "web login root / root was never a default"),
    ("root/root", "web login root/root was never a default"),
    ("webhook", "no webhook module exists"),
    ("PACK_PSRAM", "PACK_PSRAM does not exist (it is PACK_RS232)"),
    ("UNIKON_RTS_PIN", "no GPIO-driven RTS in the firmware"),
    ("UART default", "S3 CNC is USB-OTG only"),
]


def html_files():
    out = []
    for base in ("packs", "common", ""):
        d = os.path.join(SITE, base)
        if not os.path.isdir(d):
            continue
        for name in sorted(os.listdir(d)):
            p = os.path.join(d, name)
            if name.endswith(".html") and os.path.isfile(p):
                out.append(p)
        if base in ("packs", "common"):
            for sub in sorted(os.listdir(d)):
                sp = os.path.join(d, sub)
                if os.path.isdir(sp):
                    for name in sorted(os.listdir(sp)):
                        if name.endswith(".html"):
                            out.append(os.path.join(sp, name))
    return out


def enabled_variants():
    """Variants the release workflow actually offers (uncommented options)."""
    path = os.path.join(ROOT, ".github", "workflows", "release.yml")
    try:
        text = open(path, encoding="utf-8").read()
    except OSError:
        return None
    block = text[text.index("options:"):text.index("description:", text.index("options:"))] \
        if "options:" in text else ""
    return {m.group(1) for m in re.finditer(r"^\s+-\s+([A-Z0-9_]+)\s*$", block, re.M)}


def main():
    variants = json.load(open(MANIFEST, encoding="utf-8"))["variants"]
    enabled = enabled_variants()
    if enabled is None:
        enabled = set(variants)
    pages = {}
    for f in sorted(os.listdir(os.path.join(SITE, "packs"))):
        if f.endswith(".html"):
            pages[f[:-5]] = os.path.join(SITE, "packs", f)

    errors = []
    warnings = []
    files = html_files()
    texts = {p: open(p, encoding="utf-8").read() for p in files}

    # 1. manifest <-> pages
    slugs = set()
    for key, meta in variants.items():
        slug = meta.get("slug", key.lower())
        slugs.add(slug)
        page = meta.get("page", slug)
        path = pages.get(page)
        if not path:
            msg = f"variant {key}: page site/packs/{page}.html missing"
            if key in enabled:
                errors.append(msg)
            else:
                warnings.append(msg + " (variant not enabled, no site page yet)")
            continue
        if f"releases?q={slug}" not in texts[path]:
            msg = f"variant {key}: site/packs/{page}.html has no releases?q={slug} link"
            if key in enabled:
                errors.append(msg)
            else:
                warnings.append(msg + " (variant not enabled)")
    for p, s in texts.items():
        for slug in re.findall(r'data-slug="([a-z0-9-]+)"', s):
            if slug not in slugs:
                errors.append(f"{os.path.relpath(p, ROOT)}: data-slug {slug!r} is not a manifest variant")

    # 2. page shape (strict for released pages, advisory for the rest)
    released_pages = {variants[k].get("page", variants[k].get("slug", k.lower()))
                      for k in variants if k in enabled}
    for name, path in pages.items():
        s = texts[path]
        rel = os.path.relpath(path, ROOT)
        hard = name in released_pages
        out = errors if hard else warnings
        tag = "" if hard else " (not a release target)"
        if 'class="product-body"' not in s or 'id="main"' not in s:
            out.append(f"{rel}: does not open the shared shell (product-body + #main){tag}")
        ref = os.path.join(os.path.dirname(path), name, "reference.html")
        if not os.path.isfile(ref):
            errors.append(f"{rel}: reference page missing (packs/{name}/reference.html)")
        elif f'href="{name}/reference.html"' not in s:
            out.append(f"{rel}: no refstrip link to {name}/reference.html{tag}")
        for h2 in ("Install", "Hardware"):
            if f"<h2>{h2}</h2>" not in s:
                out.append(f"{rel}: no <h2>{h2}</h2> section{tag}")
        if "releases?q=" not in s and hard:
            errors.append(f"{rel}: no release link")

    # 3. internal links
    for p, s in texts.items():
        for attr, val in re.findall(r'(href|src)="([^"]+)"', s):
            if val.startswith(("http://", "https://", "#", "mailto:", "data:")):
                continue
            if any(ch in val for ch in "'\"+"):  # JS-built href in a template
                continue
            target = val.split("#")[0].split("?")[0]
            if not target:
                continue
            base = os.path.dirname(p)
            tp = os.path.normpath(os.path.join(base, target))
            if os.path.isdir(tp):
                continue
            if not os.path.exists(tp):
                if os.path.basename(tp) in GENERATED or target in GENERATED:
                    continue
                errors.append(f"{os.path.relpath(p, ROOT)}: broken link {val!r}")

    # 4. version literals (outside tags: SVG path data has vX.Y too)
    for p, s in texts.items():
        tags = [(m.start(), m.end()) for m in re.finditer(r"<[^>]*>", s)]
        for m in re.finditer(r"\bv\d+\.\d+\b", s):
            if any(a <= m.start() < b for a, b in tags):
                continue
            before = s[max(0, m.start() - 24):m.start()]
            prior = [t for t in tags if t[1] <= m.start()]
            open_tag = s[prior[-1][0]:prior[-1][1]] if prior else ""
            line_start = s.rfind("\n", 0, m.start()) + 1
            line = s[line_start:s.find("\n", m.start())]
            ok = (
                re.search(r"(Download|[Ff]irmware)\s*$", before)
                or "data-site-version" in open_tag
                or "data-slug" in open_tag
            )
            if not ok:
                errors.append(
                    f"{os.path.relpath(p, ROOT)}: literal {m.group(0)} not rewritten by the build "
                    f"(context: {line.strip()[:70]!r})")

    idx = texts.get(os.path.join(SITE, "index.html"), "")
    if "data-site-version" not in idx:
        errors.append("site/index.html: no data-site-version marker on the version rail")

    # 5. ghosts
    for p, s in texts.items():
        for needle, why in GHOSTS:
            if needle in s:
                errors.append(f"{os.path.relpath(p, ROOT)}: {needle!r} — {why}")

    # 6. compare table
    cmp = texts.get(os.path.join(SITE, "compare.html"), "")
    pack_rows = re.findall(r'<tr>\s*<td data-label="Pack"><a href="packs/([a-z0-9-]+)\.html"', cmp)
    for name in sorted(released_pages):
        if name in pages and name not in pack_rows:
            errors.append(f"site/compare.html: no row for pack {name}")
    for name in pages:
        if name not in pack_rows and name not in released_pages:
            warnings.append(f"site/compare.html: no row for {name} (not a release target)")
    for name in pack_rows:
        if name not in pages:
            errors.append(f"site/compare.html: row for unknown pack {name}")
    if len(pack_rows) != len(set(pack_rows)):
        errors.append("site/compare.html: duplicate pack rows")

    for w in warnings:
        print(f"[site] warn {w}")
    for e in errors:
        print(f"[site] ERROR {e}")
    if errors:
        print(f"[site] FAIL: {len(errors)} error(s)")
        return 1
    print(f"[site] OK ({len(pages)} pack pages, {len(variants)} variants, {len(files)} html files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
