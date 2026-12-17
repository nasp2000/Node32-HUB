#!/usr/bin/env python3
"""Repo guards for Node32-HUB (cheap, fail-fast, no firmware build).

Checks:
  1. Blob sizes: tracked files above their allowlist cap (default 512 KB) fail.
     Allowlist lives in .github/blob-size-allowlist.txt (fnmatch globs, '*' crosses '/').
  2. Workflow YAML: every .github/workflows/*.yml parses, has no duplicate keys and
     declares 'on' + 'jobs'.
  3. Secrets boundary: secrets.OTA_PRIVATE_PEM only in build.yml and release.yml;
     any other repo secret only in release.yml.
  4. Agent guide size: root AGENTS.md <= 12000 chars, nested AGENTS.md <= 30000 chars
     (skipped when the files are not tracked / not present).

Run locally from the repo root:  python3 .github/scripts/check_repo_guards.py
"""
import fnmatch
import os
import re
import subprocess
import sys

ROOT = subprocess.run(["git", "rev-parse", "--show-toplevel"], capture_output=True, text=True,
                      check=True).stdout.strip()
DEFAULT_KB = 512
ALLOWLIST = os.path.join(ROOT, ".github", "blob-size-allowlist.txt")
AGENTS_ROOT_CAP = 12000
AGENTS_NESTED_CAP = 30000

problems = []


def load_allowlist():
    rules = []
    if not os.path.exists(ALLOWLIST):
        return rules
    with open(ALLOWLIST, encoding="utf-8") as fh:
        for raw in fh:
            line = raw.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split()
            if len(parts) < 2 or not parts[1].isdigit():
                continue
            rules.append((parts[0], int(parts[1])))
    return rules


def cap_for(path, rules):
    cap = DEFAULT_KB
    for pattern, kb in rules:
        if fnmatch.fnmatch(path, pattern):
            cap = max(cap, kb)
    return cap


def check_blobs():
    listing = subprocess.run(["git", "ls-tree", "-r", "-l", "HEAD"], cwd=ROOT,
                             capture_output=True, text=True, check=True).stdout
    rules = load_allowlist()
    for line in listing.splitlines():
        m = re.match(r"^\d+ \w+ [0-9a-f]+\s+(\d+)\t(.+)$", line)
        if not m:
            continue
        size_kb, path = int(m.group(1)) // 1024, m.group(2)  # ls-tree -l prints bytes
        if size_kb <= 0:
            continue
        cap = cap_for(path, rules)
        if size_kb > cap:
            problems.append(f"blob too big: {path} = {size_kb} KB (cap {cap} KB; "
                            f"raise the cap in .github/blob-size-allowlist.txt only if intended)")


def _dup_key_loader():
    """Return a yaml Loader that rejects duplicate mapping keys (if pyyaml exists)."""
    try:
        import yaml
    except ImportError:
        return None
    class Loader(yaml.SafeLoader):
        pass
    def construct_mapping(loader, node, deep=False):
        seen = set()
        for key_node, _ in node.value:
            key = loader.construct_object(key_node, deep=deep)
            if key in seen:
                raise yaml.constructor.ConstructorError(
                    None, None, f"duplicate key {key!r}", key_node.start_mark)
            seen.add(key)
        return loader.construct_mapping(node, deep)
    Loader.add_constructor(yaml.resolver.BaseResolver.DEFAULT_MAPPING_TAG, construct_mapping)
    return Loader


def check_workflows():
    wf_dir = os.path.join(ROOT, ".github", "workflows")
    if not os.path.isdir(wf_dir):
        return
    Loader = _dup_key_loader()
    if Loader is None:
        print("SKIP: pyyaml not installed — workflow YAML check skipped")
        return
    import yaml
    for name in sorted(os.listdir(wf_dir)):
        if not (name.endswith(".yml") or name.endswith(".yaml")):
            continue
        path = os.path.join(wf_dir, name)
        try:
            with open(path, encoding="utf-8") as fh:
                data = yaml.load(fh, Loader=Loader)
        except Exception as exc:  # noqa: BLE001
            problems.append(f"workflow invalid: .github/workflows/{name}: {exc}")
            continue
        if not isinstance(data, dict):
            problems.append(f"workflow invalid: .github/workflows/{name}: not a mapping")
            continue
        if "on" not in data and True not in data:  # YAML 1.1 parses bare 'on' as True
            problems.append(f"workflow invalid: .github/workflows/{name}: missing 'on'")
        if "jobs" not in data:
            problems.append(f"workflow invalid: .github/workflows/{name}: missing 'jobs'")


# Secrets are a security boundary (opencode repo rule): only these workflows may use them.
SECRET_ALLOWED = {
    "OTA_PRIVATE_PEM": {".github/workflows/build.yml", ".github/workflows/release.yml"},
}


def check_secrets():
    wf_dir = os.path.join(ROOT, ".github", "workflows")
    if not os.path.isdir(wf_dir):
        return
    for name in sorted(os.listdir(wf_dir)):
        if not (name.endswith(".yml") or name.endswith(".yaml")):
            continue
        rel = f".github/workflows/{name}"
        with open(os.path.join(wf_dir, name), encoding="utf-8", errors="replace") as fh:
            text = fh.read()
        for secret in set(re.findall(r"secrets\.([A-Za-z0-9_]+)", text)):
            if secret == "GITHUB_TOKEN":
                continue  # built-in token; keep the existing pages/release usage
            allowed = SECRET_ALLOWED.get(secret, {".github/workflows/release.yml"})
            if rel not in allowed:
                problems.append(f"secret {secret} used in {rel} (allowed only in "
                                f"{', '.join(sorted(allowed))})")


def check_agents_docs():
    root_doc = os.path.join(ROOT, "AGENTS.md")
    if os.path.exists(root_doc):
        n = len(open(root_doc, encoding="utf-8", errors="replace").read())
        if n > AGENTS_ROOT_CAP:
            problems.append(f"AGENTS.md too long: {n} chars (cap {AGENTS_ROOT_CAP}) — "
                            "move detail into the area AGENTS.md files")
    for dirpath, dirnames, filenames in os.walk(ROOT):
        dirnames[:] = [d for d in dirnames if d not in (".git", ".pio", "node_modules", "build")]
        if "AGENTS.md" in filenames and os.path.abspath(dirpath) != os.path.abspath(ROOT):
            p = os.path.join(dirpath, "AGENTS.md")
            n = len(open(p, encoding="utf-8", errors="replace").read())
            if n > AGENTS_NESTED_CAP:
                rel = os.path.relpath(p, ROOT)
                problems.append(f"{rel} too long: {n} chars (cap {AGENTS_NESTED_CAP})")


def main():
    check_blobs()
    check_workflows()
    check_secrets()
    check_agents_docs()
    if problems:
        print("REPO GUARDS FAILED:")
        for p in problems:
            print("  - " + p)
        return 1
    print("repo guards OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
