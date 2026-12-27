#!/usr/bin/env python3
"""Writes the compiled-in product list of Velvet Hub (HubModel.h, between the GENERATED markers) from
installer/catalog.json. The Hub shows this list before (or without) the online manifest; the manifest's
own copy of catalog.json overrides it at run time.   python3 installer/sync_catalogue.py"""
import json, os, re
here = os.path.dirname(os.path.abspath(__file__))
hub = os.path.join(here, "..", "VelvetHub", "Source", "HubModel.h")
cat = json.load(open(os.path.join(here, "catalog.json"), encoding="utf-8"))["products"]

def cstr(s):
    s = s.replace("\\", "\\\\").replace('"', '\\"')
    return f'juce::String::fromUTF8 ("{s}")' if any(ord(ch) > 127 for ch in s) else f'juce::String ("{s}")'

lines = []
for c in cat:
    lines.append(f'        {{ "{c["id"]}", {cstr(c["name"])}, {cstr(c["category"])}, {cstr(c["tagline"])}, {cstr(c.get("vst3", ""))}, '
                 f'0xff{c["colour"][1:]}, mb ({int(c.get("approxMB", 5))}), {cstr(c.get("formerName", ""))}, {cstr(" ".join(c.get("aliases", [])))}, '
                 f'{cstr(c.get("short", ""))}, {cstr(c.get("facts", ""))}' + (f', {cstr(c["addonOf"])}' if c.get("addonOf") else "") + " },")
src = open(hub, encoding="utf-8").read()
pat = re.compile(r"(// BEGIN GENERATED catalogue[^\n]*)\n.*?(\n?[ \t]*// END GENERATED catalogue)", re.S)
if not pat.search(src):
    raise SystemExit("markers not found in HubModel.h")
new = pat.sub(lambda m: m.group(1) + "\n" + "\n".join(lines) + "\n        // END GENERATED catalogue", src, count=1)
open(hub, "w", encoding="utf-8").write(new)
print(f"wrote {len(lines)} products into HubModel.h")
