#!/usr/bin/env python3
"""Fails when the product lists that the build, the installers, the manifest and Velvet Hub use disagree.
Run before a release (CI does):  python3 installer/check_consistency.py"""
import json, os, re, sys
here = os.path.dirname(os.path.abspath(__file__)); root = os.path.dirname(here)
rd = lambda *p: open(os.path.join(*p), encoding="utf-8").read()
versions = json.loads(rd(here, "versions.json"))
catalog = json.loads(rd(here, "catalog.json"))["products"]
ids = set(versions) - {"hub"}
errs = []
cat_ids = [c["id"] for c in catalog]
if len(cat_ids) != len(set(cat_ids)): errs.append("catalog.json has a duplicate id")
for c in catalog:
    for k in ("id", "name", "category", "tagline", "colour"):
        if not c.get(k): errs.append(f"catalog {c.get('id')}: missing {k}")
    if c.get("category") not in ("Efekt", "Enstrüman", "Gitar", "Araç"): errs.append(f"catalog {c['id']}: unknown category {c.get('category')}")
    if not re.fullmatch(r"#[0-9a-f]{6}", c.get("colour", "")): errs.append(f"catalog {c['id']}: colour must be #rrggbb")
if set(cat_ids) != ids: errs.append(f"catalog.json vs versions.json: only in catalog {set(cat_ids)-ids}, only in versions {ids-set(cat_ids)}")
mm = rd(here, "make_manifest.py"); dirs = dict(re.findall(r'"(\w+)":\s*"(Velvet\w+)"', mm[mm.index("DIRS"):mm.index("}", mm.index("DIRS"))]))
if not ids <= set(dirs): errs.append(f"make_manifest DIRS lacks: {ids - set(dirs)}")
wf = rd(root, "..", ".github", "workflows", "build.yml")
m = re.search(r'\$ids = (.*)', wf)
if not m or "versions" not in wf[max(0, m.start() - 400):m.end()] and "$v.PSObject" not in m.group(1):
    wids = set(re.findall(r'"(\w+)"', m.group(1))) if m else set()
    if wids != ids: errs.append(f"build.yml installer ids vs versions.json: {wids ^ ids}")
for d in sorted(set(dirs[i] for i in ids)):
    if f"{d}_VST3" not in wf and d not in ("VelvetDrummer", "VelvetLens", "VelvetAmpCaptures"): errs.append(f"build.yml Windows targets lack {d}_VST3")
pk = rd(here, "mac", "make_pkgs.sh"); mids = set(re.findall(r'^\s*"(\w+)\s+Velvet', pk, re.M))
if not ids <= mids: errs.append(f"make_pkgs.sh lacks: {ids - mids}")
iss = rd(here, "Product.iss"); iids = set(re.findall(r'Prod == "(\w+)"', iss))
if not ids <= iids: errs.append(f"Product.iss lacks: {ids - iids}")
for d in set(dirs.values()):
    if not os.path.isdir(os.path.join(root, d)): errs.append(f"missing folder {d}")
hub = rd(root, "VelvetHub", "Source", "HubModel.h")
hv = re.search(r'hubVersion\(\) \{ return "([\d.]+)"', hub)
if not hv or hv.group(1) != versions["hub"]: errs.append(f"HubModel hubVersion {hv and hv.group(1)} != versions.json hub {versions['hub']}")
for c in catalog:
    if f'"{c["id"]}"' not in hub: errs.append(f"HubModel.h compiled-in catalogue lacks {c['id']} (run installer/sync_catalogue.py)")
# licences: the VST3 SDK is MIT from JUCE 8.0.11 on (before that a signed Steinberg agreement was needed), JUCE 9 is
# another licence, the GPL captures stay out of every program installer, and no product uses another maker's name
for d in sorted(os.listdir(root)):
    cm = os.path.join(root, d, "CMakeLists.txt")
    if not os.path.exists(cm): continue
    for tag in re.findall(r"juce-framework/JUCE\.git\s+GIT_TAG\s+(\S+)", rd(cm)):
        v = tuple(int(x) for x in re.findall(r"\d+", tag)[:3])
        if not (8, 0, 11) <= v < (9,): errs.append(f"{d}: JUCE {tag}; use 8.0.11 or later, below 9")
lic = os.path.join(here, "LICENCES.txt")
if not os.path.exists(lic): errs.append("installer/LICENCES.txt is missing (run installer/make_licences.py)")
if "VelvetAmpCaptures\\*" in rd(here, "VelvetPlugins.iss"): errs.append("VelvetPlugins.iss packs the GPL capture pack")
for f in ("catalog.json", "changelog.json", "VelvetPlugins.iss"):
    if re.search(r"auto-?tune|flex-?\s?tune", rd(here, f), re.I): errs.append(f"{f} uses another maker's product name (Autotune / Flex-Tune)")
print("\n".join(errs) if errs else f"consistent: {len(ids)} products, hub {versions['hub']}")
sys.exit(1 if errs else 0)
