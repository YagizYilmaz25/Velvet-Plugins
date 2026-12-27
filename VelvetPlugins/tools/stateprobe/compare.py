#!/usr/bin/env python3
"""Compares two `stateprobe check` outputs of the same states: a = the released plugin, b = the new build.
  compare.py <name> <states dir> <a dir> <b dir> [<a dir, second run>]
Every parameter has to read the same (id, value, text). Audio has to be the same too; where the released plugin does
not repeat itself exactly (noise, random phases), the difference is judged against its own second run."""
import array, json, math, os, sys
name, states, da, db = sys.argv[1:5]; da2 = sys.argv[5] if len(sys.argv) > 5 else None
RENAMED = {("Flex Tune", "Flex")}      # parameter titles changed on purpose
load = lambda d, s: json.load(open(os.path.join(d, s + ".json"), encoding="utf-8", errors="replace"))
def audio(d, s): a = array.array("f"); a.frombytes(open(os.path.join(d, s + ".f32"), "rb").read()); return a
rms = lambda x: math.sqrt(sum(v * v for v in x) / max(1, len(x)))
db_ = lambda x: 20 * math.log10(max(x, 1e-9))
def spectrum(x, n=2048):     # loudness in 24 bands over time-averaged power, enough to hear-check noisy sounds
    try: import numpy as np
    except ImportError: return None
    a = np.asarray(x, dtype=float)[::2]; w = np.hanning(n); k = [i for i in range(0, len(a) - n, n // 2)]
    if not k: return None
    p = sum(np.abs(np.fft.rfft(a[i:i + n] * w)) ** 2 for i in k) / len(k)
    e = np.unique(np.geomspace(2, len(p) - 1, 25).astype(int)); return [10 * math.log10(p[a_:b_].mean() + 1e-12) for a_, b_ in zip(e, e[1:])]
stems = sorted(f[:-5] for f in os.listdir(da) if f.endswith(".json")); bad = []; exact = close = 0; worst = -999.0
if not stems or stems != sorted(f[:-5] for f in os.listdir(db) if f.endswith(".json")): bad.append("not the same list of states")
for s in stems:
    try: a, b = load(da, s), load(db, s)
    except Exception as e: bad.append(f"{s}: {e}"); continue
    if a["cid"] != b["cid"]: bad.append(f"{s}: plugin id {a['cid']} -> {b['cid']}")
    if a["latency"] != b["latency"]: bad.append(f"{s}: latency {a['latency']} -> {b['latency']}")
    pa, pb = {p["id"]: p for p in a["params"]}, {p["id"]: p for p in b["params"]}
    if [p["id"] for p in a["params"]] != [p["id"] for p in b["params"]]: bad.append(f"{s}: parameter list or order differs ({len(pa)} / {len(pb)})")
    for i, p in pa.items():
        q = pb.get(i)
        if q is None: continue
        for k in ("steps", "units", "text"):
            if p[k] != q[k]: bad.append(f"{s}: {p['title']} {k} '{p[k]}' -> '{q[k]}'")
        if p["title"] != q["title"] and (p["title"], q["title"]) not in RENAMED: bad.append(f"{s}: title '{p['title']}' -> '{q['title']}'")
        if abs(p["v"] - q["v"]) > 1e-6: bad.append(f"{s}: {p['title']} {p['v']} -> {q['v']}")
    x, y = audio(da, s), audio(db, s)
    if len(x) != len(y): bad.append(f"{s}: audio length"); continue
    if any(v != v or abs(v) > 100 for v in y): bad.append(f"{s}: broken audio"); continue
    d = db_(rms([p - q for p, q in zip(x, y)])) - max(-60.0, db_(rms(x))); worst = max(worst, d)
    if x == y: exact += 1; continue
    if d < -80: close += 1; continue
    own = None
    if da2: z = audio(da2, s); own = db_(rms([p - q for p, q in zip(x, z)])) - max(-60.0, db_(rms(x)))
    sa, sb = spectrum(x), spectrum(y); far = max((abs(p - q) for p, q in zip(sa, sb) if max(p, q) > max(sa) - 60), default=0) if sa and sb else 99
    ref = 0
    if da2 and sa: sz = spectrum(z); ref = max((abs(p - q) for p, q in zip(sa, sz) if max(p, q) > max(sa) - 60), default=0)
    if own is not None and own > -80 and (d < own + 6 or far < max(1.5, 2 * ref)): close += 1; print(f"   {s}: random by design: difference {d:.0f} dB, the released plugin against itself {own:.0f} dB, tone within {far:.1f} dB"); continue
    bad.append(f"{s}: audio differs by {d:.1f} dB (released against itself: {'-' if own is None else format(own, '.1f')}), tone up to {far:.1f} dB")
print(f"{'FAIL' if bad else 'PASS'}  {name}: {len(stems)} states, sound identical in {exact}, equal within limits in {close}, worst difference {worst:.0f} dB")
for l in bad[:14]: print("   " + l)
if len(bad) > 14: print(f"   ... {len(bad) - 14} more")
sys.exit(1 if bad else 0)
