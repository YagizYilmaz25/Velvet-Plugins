#!/usr/bin/env python3
"""Builds the Velvet Piano sample library from the free source libraries.

Sources (both on GitHub, both allow commercial use and redistribution):
  * Salamander Grand Piano V3 (Yamaha C5) by Alexander Holm - CC-BY 3.0
      https://github.com/sfzinstruments/SalamanderGrandPiano
  * Upright Piano KW (Kawai upright) by FreePats - CC0
      https://github.com/freepats/upright-piano-KW  (branch: compact)

The script selects velocity layers, trims inaudible tails (with a fade), converts to
16-bit FLAC and writes manifest.json, which the plugin reads.

usage: build_piano_data.py <salamander_dir> <upright_dir> <out_dir>
needs: python3 + numpy, ffmpeg on PATH
"""
import json, os, re, subprocess, sys
import numpy as np

SAL, UPR, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
GRAND_LAYERS = [1, 3, 5, 7, 8, 10, 12, 13, 14, 16]   # 10 of the 16 layers (2.0: was 6)
# original Salamander velocity ranges per layer (from Data/notes.txt)
SAL_RANGES = {1: (1, 26), 2: (27, 34), 3: (35, 36), 4: (37, 43), 5: (44, 46), 6: (47, 50), 7: (51, 56), 8: (57, 64),
              9: (65, 72), 10: (73, 80), 11: (81, 88), 12: (89, 96), 13: (97, 104), 14: (105, 112), 15: (113, 120), 16: (121, 127)}


def max_len_for(key):
    # seconds kept per register (low strings ring longest)
    if key < 48: return 12.0
    if key < 60: return 10.0
    if key < 72: return 8.0
    if key < 84: return 6.0
    return 4.5


def load(path):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-f', 'f32le', '-ac', '2', '-'], capture_output=True, check=True).stdout
    sr = int(subprocess.run(['ffprobe', '-v', 'error', '-show_entries', 'stream=sample_rate', '-of', 'csv=p=0', path],
                            capture_output=True, check=True, text=True).stdout.split()[0])
    return np.frombuffer(raw, np.float32).reshape(-1, 2).copy(), sr


def save(x, sr, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    pcm = np.clip(x, -1, 1)
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'f32le', '-ar', str(sr), '-ac', '2', '-i', '-',
                    '-sample_fmt', 's16', '-c:a', 'flac', '-compression_level', '8', path],
                   input=pcm.astype(np.float32).tobytes(), check=True)


def trim(x, sr, key, floor_db=-66.0):
    """Cut the tail where it falls below floor_db (relative to peak) or at the register limit, with a fade."""
    m = np.abs(x).max(axis=1)
    pk = max(1e-9, float(m.max()))
    hop = int(sr * 0.05)
    env = np.array([m[i:i + hop].max() for i in range(0, len(m), hop)])
    alive = np.where(env > pk * 10 ** (floor_db / 20))[0]
    end = (alive[-1] + 2) * hop if len(alive) else len(x)
    end = min(end, len(x), int(max_len_for(key) * sr))
    y = x[:end].copy()
    fade = min(int(sr * (1.0 if end < len(x) else 0.15)), len(y) // 3)
    if fade > 0:
        y[-fade:] *= (np.cos(np.linspace(0, np.pi / 2, fade)) ** 2)[:, None]
    # remove leading silence before the hammer (keeps 1 ms)
    start = int(np.argmax(m > pk * 10 ** (-50 / 20)))
    start = max(0, start - int(sr * 0.001))
    return y[start:], start


def note_name_to_midi(n):
    m = re.match(r'([A-G])(#?)(-?\d)', n)
    base = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}[m.group(1)] + (1 if m.group(2) else 0)
    return base + (int(m.group(3)) + 1) * 12


manifest = {"version": 1, "sets": {}}

# ---------------------------------------------------------------- grand (Salamander)
regions_txt = open(os.path.join(SAL, 'Data', 'region.txt')).read()
tune = {int(a): int(b) for a, b in re.findall(r'\$TUNE(\d+)\s+(-?\d+)', open(os.path.join(SAL, 'Data', 'tune_ret.txt')).read())}
notes = []
for lab, lo, hi, kc, name in re.findall(r'region_label=(\d+).*?lokey=(\d+) hikey=(\d+) pitch_keycenter=(\d+) sample=([A-G]#?\d)\$VEL', regions_txt):
    notes.append(dict(label=int(lab), lo=int(lo), hi=int(hi), key=int(kc), name=name))
grand = {"name": "Grand", "source": "Salamander Grand Piano V3 by Alexander Holm (CC-BY 3.0)", "regions": [], "releases": [], "pedal": []}
for li, layer in enumerate(GRAND_LAYERS):
    lo_v, hi_v = SAL_RANGES[layer]
    for n in notes:
        src = os.path.join(SAL, 'Samples', f"{n['name']}v{layer}.flac")
        x, sr = load(src)
        y, _ = trim(x, sr, n['key'])
        rel = f"grand/{n['name'].replace('#', 's')}_v{layer}.flac"
        save(y, sr, os.path.join(OUT, rel))
        grand["regions"].append(dict(file=rel, key=n['key'], lokey=n['lo'], hikey=n['hi'], layer=li,
                                     vel=(lo_v + hi_v) / 2.0, tune=tune.get(n['label'], 0)))
    print(f"grand layer v{layer} done", flush=True)
for k in range(21, 109):
    src = os.path.join(SAL, 'Samples', f"rel{k - 20}.flac")
    if os.path.exists(src):
        x, sr = load(src)
        rel = f"grand/rel_{k}.flac"
        save(x, sr, os.path.join(OUT, rel))
        grand["releases"].append(dict(file=rel, key=k))
# release string resonances (the harmonics left ringing as the damper falls): harmL for loud notes, harmS for soft
grand["resonances"] = []
str_res = open(os.path.join(SAL, 'Data', 'str_res.txt')).read()
for grp in str_res.split('<group>')[1:]:
    kind = 'L' if 'group_label=harmL' in grp else ('S' if 'group_label=harmS' in grp else None)
    if kind is None:
        continue
    for lo, hi, kc, name in re.findall(r'lokey=(\d+) hikey=(\d+) pitch_keycenter=(\d+) sample=(harm[LS][A-G]#?\d)\.', grp):
        src = os.path.join(SAL, 'Samples', name + '.flac')
        if not os.path.exists(src):
            continue
        x, sr = load(src)
        y, _ = trim(x, sr, int(kc), floor_db=-60.0)
        rel = "grand/" + name.replace('#', 's') + ".flac"
        save(y, sr, os.path.join(OUT, rel))
        grand["resonances"].append(dict(file=rel, key=int(kc), lokey=int(lo), hikey=int(hi), loud=(kind == 'L')))
print("resonances:", len(grand["resonances"]), flush=True)
for nm in ['pedalD1', 'pedalD2', 'pedalU1', 'pedalU2']:
    x, sr = load(os.path.join(SAL, 'Samples', nm + '.flac'))
    rel = f"grand/{nm}.flac"
    save(x, sr, os.path.join(OUT, rel))
    grand["pedal"].append(dict(file=rel, down=nm.startswith('pedalD')))
grand["layers"] = len(GRAND_LAYERS)
manifest["sets"]["grand"] = grand

# ---------------------------------------------------------------- upright (KW)
# "-" as the upright dir keeps the upright set (manifest entry + files) from the existing PianoData next to this script
if UPR == "-":
    import shutil
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'PianoData')
    manifest["sets"]["upright"] = json.load(open(os.path.join(here, 'manifest.json')))["sets"]["upright"]
    shutil.copytree(os.path.join(here, 'upright'), os.path.join(OUT, 'upright'), dirs_exist_ok=True)
    UPR = None
if UPR:
    sfz = open([os.path.join(UPR, f) for f in os.listdir(UPR) if f.endswith('.sfz')][0]).read()
    upright = {"name": "Upright", "source": "Upright Piano KW by FreePats (CC0)", "regions": [], "releases": [], "pedal": []}
    for gi, group in enumerate(sfz.split('<group>')[1:]):
        hv = re.search(r'hivel=(\d+)', group); lv = re.search(r'lovel=(\d+)', group)
        lo_v = int(lv.group(1)) if lv else 1
        hi_v = int(hv.group(1)) if hv else 127
        layer = 0 if hi_v <= 80 else 1
        for reg in group.split('<region>')[1:]:
            f = re.search(r'sample=(\S+)', reg).group(1)
            key = re.search(r'pitch_keycenter=(\d+)', reg) or re.search(r'key=(\d+)', reg)
            kc = int(key.group(1))
            lo = re.search(r'lokey=(\d+)', reg); hi = re.search(r'hikey=(\d+)', reg)
            lo = int(lo.group(1)) if lo else kc
            hi = int(hi.group(1)) if hi else kc
            x, sr = load(os.path.join(UPR, f))
            y, _ = trim(x, sr, kc, floor_db=-62.0)
            rel = "upright/" + os.path.basename(f).replace('#', 's')
            save(y, sr, os.path.join(OUT, rel))
            upright["regions"].append(dict(file=rel, key=kc, lokey=lo, hikey=hi, layer=layer, vel=(lo_v + hi_v) / 2.0, tune=0))
        print(f"upright group {gi} done", flush=True)
    upright["layers"] = 2
    manifest["sets"]["upright"] = upright

with open(os.path.join(OUT, 'manifest.json'), 'w') as fp:
    json.dump(manifest, fp, indent=1)
with open(os.path.join(OUT, 'CREDITS.txt'), 'w') as fp:
    fp.write("Velvet Sedef (formerly Velvet Piano) sample sources\n\n"
             "Grand: Salamander Grand Piano V3 by Alexander Holm, licensed under CC-BY 3.0\n"
             "  https://creativecommons.org/licenses/by/3.0/  (samples trimmed and converted to 16-bit by Velvet Audio)\n\n"
             "Upright: Upright Piano KW by FreePats (Gonzalo and Roberto), CC0 1.0 public domain dedication\n")
print("regions:", len(grand["regions"]), len(manifest["sets"]["upright"]["regions"]))
