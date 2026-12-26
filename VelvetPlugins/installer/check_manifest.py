#!/usr/bin/env python3
"""Checks the manifest Velvet Hub reads: right release, every product has a Windows (and Mac) file
that downloads with the size the manifest says.
  python3 installer/check_manifest.py <manifest-url> [expected-tag]
"""
import json, sys, time, urllib.request

url = sys.argv[1]
want_tag = sys.argv[2] if len(sys.argv) > 2 else None


def fetch(u, tries=5):
    for i in range(tries):
        try:
            with urllib.request.urlopen(u, timeout=60) as r:
                return r.read()
        except Exception as e:
            print("fetch failed", u, e)
            time.sleep(10 * (i + 1))
    raise SystemExit("cannot fetch " + u)


def size_of(u, tries=4):
    for i in range(tries):
        try:
            req = urllib.request.Request(u, method="HEAD")
            with urllib.request.urlopen(req, timeout=60) as r:
                return int(r.headers.get("Content-Length", "-1"))
        except Exception as e:
            print("HEAD failed", u, e)
            time.sleep(5 * (i + 1))
    return -1


m = json.loads(fetch(url))
# sizes of the release's files, from one API call (HEAD on each download is slow and some proxies refuse it)
assets = {}
try:
    repo = url.split("github.com/")[1].split("/releases")[0]
    tag = m.get("release")
    rel = json.loads(fetch(f"https://api.github.com/repos/{repo}/releases/tags/{tag}", tries=3))
    assets = {a["browser_download_url"]: a["size"] for a in rel.get("assets", [])}
except SystemExit:
    print("release API not reachable, falling back to HEAD requests")
errors = []
if want_tag and m.get("release") != want_tag:
    errors.append(f"latest release is {m.get('release')}, expected {want_tag}")
hub = m.get("hub", {})
if not hub.get("version") or not hub.get("url"):
    errors.append("hub entry incomplete")
if not hub.get("macUrl"):
    errors.append("hub has no Mac package")
ids = set()
for p in m.get("products", []):
    pid = p.get("id")
    if pid in ids:
        errors.append(f"duplicate id {pid}")
    ids.add(pid)
    for key, entry in (("win", p), ("mac", p.get("mac"))):
        if not isinstance(entry, dict) or not entry.get("url"):
            errors.append(f"{pid}: no {key} file")
            continue
        got = assets[entry["url"]] if entry["url"] in assets else (size_of(entry["url"]) if not assets else -1)
        if got != entry.get("size"):
            errors.append(f"{pid}: {key} size {got} != manifest {entry.get('size')}")
print(f"{len(m.get('products', []))} products checked, release {m.get('release')}, hub {hub.get('version')}")
if errors:
    print("PROBLEMS:\n  " + "\n  ".join(errors))
    sys.exit(1)
print("manifest OK")
