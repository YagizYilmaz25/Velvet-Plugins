#!/usr/bin/env python3
"""Writes dist/manifest.json for Velvet Hub.

Windows entries come from dist/<Dir>-Setup.exe, Mac entries from dist/<Dir>-mac.pkg.
When this run built no Mac packages (the Mac job only runs on demand), the Mac entries of the
current public manifest are carried over, so Mac users keep seeing the last Mac build.

  python3 installer/make_manifest.py <tag> [dist-dir]
"""
import hashlib, json, os, sys, urllib.request

REPO = "YagizYilmaz25/Velvet-Audio"
DIRS = {"reverb": "VelvetReverb", "eq": "VelvetEQ", "halftime": "VelvetHalfTime",
        "sidechain": "VelvetSidechain", "delay": "VelvetDelay", "chorus": "VelvetChorus",
        "sampler": "VelvetSampler", "layer": "VelvetLayer", "piano": "VelvetPiano", "synth": "VelvetSynth", "drive": "VelvetDrive", "vox": "VelvetVox", "rewind": "VelvetRewind", "comp": "VelvetComp", "limit": "VelvetLimit", "lofi": "VelvetLofi", "bass808": "Velvet808", "tune": "VelvetTune",
        "amp": "VelvetAmp", "drummer": "VelvetDrummer", "mixdoc": "VelvetLens"}

tag = sys.argv[1]
dist = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), "..", "dist")
here = os.path.dirname(os.path.abspath(__file__))
versions = json.load(open(os.path.join(here, "versions.json"), encoding="utf-8"))
base = f"https://github.com/{REPO}/releases/download/{tag}/"


def info(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return os.path.getsize(path), h.hexdigest()


previous = {}
try:
    with urllib.request.urlopen(f"https://github.com/{REPO}/releases/latest/download/manifest.json", timeout=30) as r:
        previous = json.load(r)
except Exception as e:  # first release, or no network
    print("no previous manifest:", e)
prev_mac = {p["id"]: p["mac"] for p in previous.get("products", []) if isinstance(p.get("mac"), dict)}
prev_hub_mac = previous.get("hub", {}).get("macUrl")

products = []
for pid in sorted(DIRS):
    d = DIRS[pid]
    exe = os.path.join(dist, d + "-Setup.exe")
    if not os.path.exists(exe):
        continue                       # e.g. Velvet Ud has no Windows single-product installer yet
    size, sha = info(exe)
    entry = {"id": pid, "version": versions[pid], "url": base + d + "-Setup.exe", "size": size, "sha256": sha}
    pkg = os.path.join(dist, d + "-mac.pkg")
    if os.path.exists(pkg):
        msize, msha = info(pkg)
        entry["mac"] = {"version": versions[pid], "url": base + d + "-mac.pkg", "size": msize, "sha256": msha}
    elif pid in prev_mac:
        entry["mac"] = prev_mac[pid]
    products.append(entry)

hub = {"version": versions["hub"], "url": base + "Velvet-Hub-Setup.exe"}
if os.path.exists(os.path.join(dist, "Velvet-Hub-mac.pkg")):
    hub["macUrl"] = base + "Velvet-Hub-mac.pkg"
elif prev_hub_mac:
    hub["macUrl"] = prev_hub_mac

manifest = {"release": tag, "hub": hub, "products": products}
with open(os.path.join(dist, "manifest.json"), "w", encoding="utf-8") as f:
    json.dump(manifest, f, indent=2, ensure_ascii=False)
print(json.dumps(manifest, indent=2, ensure_ascii=False))
