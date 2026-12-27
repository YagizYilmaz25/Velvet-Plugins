# Velvet Yakamoz preset generator: building blocks.
# A preset is written in the parameters' own units (as in Presets.h). Only values that differ from the
# plugin defaults are emitted.

W = dict(tri=0, shark=1, saw=2, sq=3, wide=4, narrow=5, sine=6, analog=7, vocal=8, digital=9, organ=10,
         glass=11, pwm=12, reed=13, chip=14)
RG = {'LO': 0, '32': 1, '16': 2, '8': 3, '4': 4, '2': 5}
SRC = dict(lfo1=1, lfo2=2, fenv=3, aenv=4, menv=5, vel=6, wheel=7, at=8, key=9, rand=10, bend=11, uni=12,
           m1=13, m2=14, m3=15, m4=16, noise=17)
DST = dict(pitch=1, p1=2, p2=3, p3=4, p4=5, l1=6, l2=7, l3=8, l4=9, pw=10, cutoff=11, reso=12, morph=13, amp=14,
           pan=15, lfo1rate=16, lfo2rate=17, drive=18, noise=19, detune=20, fm=21, echo=22, reverb=23, wtpos=24,
           fm2=25, ring=26, noisetone=27, lfo1depth=28, lfo2depth=29)
FMR = {'osc': 0, '0.5': 1, '1': 2, '1.5': 3, '2': 4, '3': 5, '3.5': 6, '4': 7, '5': 8, '7': 9, '9': 10, '14': 11,
       '1.41': 12, '2.76': 13, '5.4': 14, '11': 15}
LFOW = dict(tri=0, sq=1, saw=2, ramp=3, sh=4, smooth=5, sine=6)
DIV = {'1/1': 0, '1/2': 1, '1/4': 2, '1/4T': 3, '1/8': 4, '1/8T': 5, '1/16': 6, '1/16T': 7, '1/32': 8}
ECHO = {'1/16': 0, '1/8T': 1, '1/8': 2, '1/8.': 3, '1/4': 4, '1/4.': 5, '1/2': 6}
VERB = dict(plate=0, room=1, hall=2, chamber=3)
CHORUS = dict(off=0, I=1, II=2, III=3, vI=4, vII=5, vIII=6)
FILTER = dict(l24=0, l18=1, l12=2, sem=3, bp=4)
MODE = dict(poly=0, mono=1, unison=2, para=3)
ARPM = dict(up=0, down=1, updown=2, random=3, played=4)
ARPR = {'1/4': 0, '1/8': 1, '1/8T': 2, '1/16': 3, '1/16T': 4, '1/32': 5}

DEFAULTS = {
    'mode': 0, 'glide': 0, 'legato': 0, 'bend': 2, 'tune': 0, 'transpose': 0,
    'o1wave': 2, 'o1range': 3, 'o1tune': 0, 'o1level': 100, 'o2wave': 2, 'o2range': 3, 'o2tune': 0.07, 'o2level': 80,
    'o3wave': 3, 'o3range': 2, 'o3tune': 0, 'o3level': 0, 'o4wave': 0, 'o4range': 3, 'o4tune': 0, 'o4level': 0,
    'noise': 0, 'noisecolor': 0, 'mixdrive': 15, 'cutoff': 2200, 'reso': 20, 'envamt': 35, 'keytrack': 50, 'velfilter': 30,
    'fa': 0.005, 'fd': 0.45, 'fs': 0.3, 'fr': 0.35, 'aa': 0.003, 'ad': 0.4, 'as': 0.8, 'ar': 0.3, 'velamp': 50,
    'lfowave': 0, 'lforate': 5, 'lfosync': 0, 'lfodiv': 4, 'lfopitch': 0, 'lfofilter': 0, 'lfopw': 0, 'lfoamp': 0,
    'wheel': 100, 'atfilter': 30, 'analog': 35, 'unidetune': 25, 'width': 60,
    'dist': 0, 'distdrive': 45, 'disttone': 50, 'distlevel': 50, 'chorus': 0, 'chorusmix': 50,
    'arp': 0, 'arpmode': 0, 'arpoct': 1, 'arprate': 3, 'arpgate': 60, 'arplatch': 0, 'volume': -6,
    'hpf': 20, 'echodiv': 3, 'echofb': 35, 'echotone': 50, 'echomix': 0, 'verbtype': 0, 'verbdecay': 2.5, 'verbmix': 0,
    'unicount': 1, 'uniblend': 70, 'oscphase': 0, 'polyphony': 8, 'filtertype': 0, 'filtermorph': 0, 'prehpf': 20,
    'sync': 0, 'fm': 0, 'fmmode': 0, 'lfodelay': 0, 'lforetrig': 0, 'lfo2wave': 0, 'lfo2rate': 2, 'lfo2sync': 0, 'lfo2div': 4,
    'ma': 0.01, 'md': 0.5, 'ms': 0, 'mr': 0.5, 'macro1': 0, 'macro2': 0, 'macro3': 0, 'macro4': 0, 'chorushiss': 0, 'quality': 0,
    'wtpos': 0, 'noisetone': 0, 'ring': 0, 'fmratio': 0, 'fmfb': 0, 'fmenv': 0, 'fmdecay': 0.6, 'fmvel': 0,
    'fm2': 0, 'fm2ratio': 0, 'fm2env': 0, 'fm2decay': 0.3,
}
for i in range(1, 9):
    DEFAULTS['m%dsrc' % i] = 0; DEFAULTS['m%ddst' % i] = 0; DEFAULTS['m%damt' % i] = 0

ORDER = list(DEFAULTS.keys())

GENRES = ['synthwave', 'synthpop', 'pop', 'rnb', 'trap', 'drill', 'hiphop', 'house', 'techno', 'trance', 'edm',
          'dubstep', 'dnb', 'lofi', 'cinematic', 'ambient', 'funk', 'rock', 'anatolian', 'chiptune']
CHARS = ['warm', 'bright', 'dark', 'wide', 'mono', 'evolving', 'soft', 'aggressive', 'vintage', 'modern', 'clean',
         'fat', 'metallic', 'airy', 'punchy', 'glide']
CATS = ['Bass', 'Lead', 'Pad', 'Pluck', 'Keys', 'Organ', 'Bells', 'Brass & Strings', 'Arp', 'Chords', 'Atmosphere',
        'FX', 'Percussion']

LIB = []


def O(wave, rng='8', tune=0.0, level=100):
    return (wave, rng, tune, level)


def preset(cat, name, tags, desc, oscs, *, amp=None, flt=None, menv=None, mods=(), mac=None, fx=None, **kw):
    """oscs: up to 4 O(...) tuples (None = off). amp/flt/menv: (a, d, s, r). mods: (src, dst, amount).
    mac: dict from macros(). fx: dict of effect params. kw: any other parameter by its id."""
    assert cat in CATS, cat
    for t in tags.split():
        assert t in GENRES or t in CHARS, (name, t)
    v = {}
    for i in range(4):
        o = oscs[i] if i < len(oscs) else None
        n = 'o%d' % (i + 1)
        if o is None:
            v[n + 'level'] = 0
            continue
        w, r, t, l = o
        v[n + 'wave'] = W[w]; v[n + 'range'] = RG[r]; v[n + 'tune'] = t; v[n + 'level'] = l
    if amp: v['aa'], v['ad'], v['as'], v['ar'] = amp
    if flt: v['fa'], v['fd'], v['fs'], v['fr'] = flt
    if menv: v['ma'], v['md'], v['ms'], v['mr'] = menv
    allmods = list(mods)
    if mac:
        allmods += mac['mods']
        for k, val in mac['values'].items(): v[k] = val
    # 8 slots: if the design needs more, the mod-wheel slot goes first, then the character macro
    for drop in ('wheel', 'm4'):
        while len(allmods) > 8 and any(m[0] == drop for m in allmods):
            idx = max(i for i, m in enumerate(allmods) if m[0] == drop)
            allmods.pop(idx)
    assert len(allmods) <= 8, (name, len(allmods))
    for i, (s, d, a) in enumerate(allmods):
        v['m%dsrc' % (i + 1)] = SRC[s]; v['m%ddst' % (i + 1)] = DST[d]; v['m%damt' % (i + 1)] = a
    if fx: v.update(fx)
    for k, val in kw.items():
        assert k in DEFAULTS, (name, k)
        v[k] = val
    for k in v: assert k in DEFAULTS, (name, k)
    LIB.append(dict(cat=cat, name=name, tags=tags, desc=desc, values=v))


def macros(bright=25, move=None, space=(25, 30), char=('drive', 35), wheel=None):
    """Macro 1 brightness (cutoff), 2 movement (dst, amount, macro value), 3 space (echo, reverb),
    4 character (dst, amount); wheel: (dst, amount) for the mod wheel."""
    mods, vals = [], {}
    if bright: mods.append(('m1', 'cutoff', bright))
    if move:
        d, a, val = move
        mods.append(('m2', d, a))
        if val: vals['macro2'] = val
    if space:
        e, r = space
        if e: mods.append(('m3', 'echo', e))
        if r: mods.append(('m3', 'reverb', r))
    if char:
        mods.append(('m4', char[0], char[1]))
    if wheel:
        mods.append(('wheel', wheel[0], wheel[1]))
    return dict(mods=mods, values=vals)


def echo(div='1/8.', fb=35, tone=50, mix=20):
    return dict(echodiv=ECHO[div], echofb=fb, echotone=tone, echomix=mix)


def verb(kind='plate', decay=2.5, mix=20):
    return dict(verbtype=VERB[kind], verbdecay=decay, verbmix=mix)


def chorus(kind='vI', mix=40):
    return dict(chorus=CHORUS[kind], chorusmix=mix)


def fxs(*ds):
    out = {}
    for d in ds: out.update(d)
    return out


def arp(mode='up', rate='1/16', octaves=1, gate=60, latch=0):
    return dict(arp=1, arpmode=ARPM[mode], arprate=ARPR[rate], arpoct=octaves, arpgate=gate, arplatch=latch)
