#!/usr/bin/env python3
"""Writes installer/LICENCES.txt: the notices of everything Velvet programs are built from. Every installer
puts this file on the computer and Velvet Hub opens it from its menu. Run again when JUCE or a bundled part changes:
  python3 installer/make_licences.py <JUCE folder>"""
import os, re, sys
here = os.path.dirname(os.path.abspath(__file__)); root = os.path.dirname(here); juce = sys.argv[1]
def rd(*p):
    b = open(os.path.join(*p), "rb").read()
    try: t = b.decode("utf-8")
    except UnicodeDecodeError: t = b.decode("latin-1")
    return t.lstrip("\ufeff").replace("\r\n", "\n").strip()
J = lambda *p: rd(juce, "modules", *p)
def lead_comment(t): return re.search(r"/\*(.*?)\*/", t, re.S).group(1).strip("* \n")
version = re.search(r"JUCE_MAJOR_VERSION\s+(\d+).*?JUCE_MINOR_VERSION\s+(\d+).*?JUCE_BUILDNUMBER\s+(\d+)", J("juce_core", "system", "juce_StandardHeader.h"), re.S).groups()
mit = rd(root, "VelvetAmp", "ThirdParty", "ResamplingContainer", "LICENSE-AudioDSPTools.txt")
mit_body = mit[mit.index("Permission is hereby"):]
apache = J("juce_graphics", "unicode", "sheenbidi", "LICENSE")
parts = [
 ("JUCE " + ".".join(version), "all Velvet programs", "Copyright (c) Raw Material Software Limited. https://juce.com\nUsed under the JUCE 8 End User Licence Agreement: https://juce.com/legal/juce-8-licence/"),
 ("VST 3 SDK", "all Velvet plugins", J("juce_audio_processors_headless", "format_types", "VST3_SDK", "LICENSE.txt") + "\n\nVST is a registered trademark of Steinberg Media Technologies GmbH."),
 ("Inter typeface", "all Velvet programs", rd(root, "Shared", "fonts", "Inter-LICENSE.txt")),
 ("HarfBuzz", "all Velvet programs", J("juce_graphics", "fonts", "harfbuzz", "COPYING")),
 ("SheenBidi", "all Velvet programs", "Copyright (C) Muhammad Tayyab Akram. Licensed under the Apache License 2.0 (text below)."),
 ("Audio Unit SDK", "the Mac Audio Unit plugins", "Copyright (c) Apple Inc. Licensed under the Apache License 2.0 (text below)."),
 ("libpng", "all Velvet programs", J("juce_graphics", "image_formats", "pnglib", "LICENSE")),
 ("libjpeg", "all Velvet programs", "This software is based in part on the work of the Independent JPEG Group.\nCopyright (C) 1991-1998, Thomas G. Lane."),
 ("zlib", "all Velvet programs", "Copyright (C) Jean-loup Gailly and Mark Adler. https://zlib.net"),
 ("FLAC", "programs that read or write audio files", J("juce_audio_formats", "codecs", "flac", "Flac Licence.txt")),
 ("Ogg Vorbis", "programs that read or write audio files", J("juce_audio_formats", "codecs", "oggvorbis", "Ogg Vorbis Licence.txt")),
 ("Neural Amp Modeler Core", "Velvet AmpRig", rd(root, "VelvetAmp", "ThirdParty", "NAM", "LICENSE-NeuralAmpModelerCore.txt")),
 ("AudioDSPTools (ResamplingContainer)", "Velvet AmpRig", mit),
 ("WDL", "Velvet AmpRig", lead_comment(rd(root, "VelvetAmp", "ThirdParty", "ResamplingContainer", "Dependencies", "WDL", "ptrlist.h"))),
 ("iPlug 2 (LanczosResampler)", "Velvet AmpRig", lead_comment(rd(root, "VelvetAmp", "ThirdParty", "ResamplingContainer", "Dependencies", "LanczosResampler.h"))),
 ("JSON for Modern C++", "Velvet AmpRig", "MIT License\n\nCopyright (c) 2013-2025 Niels Lohmann\n\n" + mit_body),
 ("Eigen 3.4.0", "Velvet AmpRig", "Licensed under the Mozilla Public License 2.0: https://www.mozilla.org/MPL/2.0/\nUsed unchanged. Source code: https://gitlab.com/libeigen/eigen/-/tree/3.4.0"),
 ("MTS-ESP client", "Velvet Ud", rd(root, "VelvetUd", "ThirdParty", "MTS-ESP", "LICENSE")),
 ("Piano recordings", "Velvet Piano", rd(root, "VelvetPiano", "PianoData", "CREDITS.txt")),
 ("Apache License 2.0", "SheenBidi and the Audio Unit SDK", apache),
]
head = """Velvet Audio - Lisanslar / Licences

TR: Velvet programları aşağıdaki parçalarla yapıldı. Her birinin lisansı ve sahibi burada yazıyor.
AmpRig Kayıt Paketi ayrı bir indirmedir ve bu programların parçası değildir. Paketteki kayıtlar GNU GPL v3
lisanslıdır; lisans metni (COPYING.txt) ve kaydedenlerin listesi (CREDITS.txt) paketin içindedir.

EN: Velvet programs are built with the parts below, listed with their owners and licences.
The AmpRig capture pack is a separate download and not part of these programs. Its captures are licensed under
the GNU GPL v3; the licence (COPYING.txt) and the authors (CREDITS.txt) come with the pack.
"""
line = "=" * 100
out = [head, "\n".join(f"{i + 1:2}. {n} ({w})" for i, (n, w, _) in enumerate(parts)), ""]
for i, (n, w, t) in enumerate(parts): out += [line, f"{i + 1}. {n}", f"Used in: {w}", line, "", t, ""]
with open(os.path.join(here, "LICENCES.txt"), "w", encoding="utf-8-sig", newline="\r\n") as f: f.write("\n".join(out))
print(f"LICENCES.txt: {len(parts)} parts, JUCE {'.'.join(version)}")
