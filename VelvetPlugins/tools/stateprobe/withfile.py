"""Settings that point at a file on disk (a loaded sample, the user's own cabinet).

  withfile.py make <folder>                          writes sample.wav and cab.wav
  withfile.py put <in.comp> <out.comp> <key> <path>   sets <key> to <path> in saved settings
"""
import math, random, struct, sys, wave
from pathlib import Path
from xml.sax.saxutils import quoteattr
import re

def wav (path, x, rate=44100):
    with wave.open (str (path), "wb") as w:
        w.setnchannels (1); w.setsampwidth (2); w.setframerate (rate)
        w.writeframes (b"".join (struct.pack ("<h", int (max (-1, min (1, v)) * 32000)) for v in x))

def make (folder):
    folder = Path (folder); folder.mkdir (parents=True, exist_ok=True); r = random.Random (7)
    wav (folder / "sample.wav", [0.6 * math.exp (-((i % 11025) / 4000)) * (math.sin (i * (0.03 + 0.01 * (i // 11025))) + 0.3 * r.uniform (-1, 1)) for i in range (44100 * 3)])
    wav (folder / "cab.wav", [0.8 * math.exp (-i / 300) * math.cos (i * 0.12) + 0.1 * math.exp (-i / 900) * r.uniform (-1, 1) for i in range (8192)])

def put (src, dst, key, value):
    b = Path (src).read_bytes()
    magic, size = struct.unpack_from ("<II", b)
    if magic != 0x21324356: raise SystemExit (f"{src}: not a settings block this tool knows")
    xml = b[8:8 + size].decode ("utf-8"); rest = b[8 + size:]
    attr = f"{key}={quoteattr (value)}"
    new, n = re.subn (rf'(?<=\s){key}="[^"]*"', lambda m: attr, xml, count=1)
    if n == 0: new = re.sub (r"(<\w+)(\s|>)", lambda m: f"{m[1]} {attr}{m[2]}", re.sub (r"^\s*<\?xml.*?\?>\s*", "", xml), count=1)
    out = new.encode ("utf-8")
    Path (dst).write_bytes (struct.pack ("<II", magic, len (out)) + out + rest)

{"make": make, "put": put}[sys.argv[1]] (*sys.argv[2:])
