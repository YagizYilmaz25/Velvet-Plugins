# Keys (electric pianos, FM pianos, clav-like), organs and bells / mallets.
from core import preset, O, macros, fxs, echo, verb, chorus, arp, LFOW, DIV, FILTER, MODE, FMR

def merge(*ds):
    out = {}
    for d in ds:
        if d: out.update(d)
    return out

K = 'Keys'
G = 'Organ'
BL = 'Bells'

# ---------------- tine electric pianos: two FM pairs (body 1:1 on osc 2, tine 1:14 on osc 4)
def tine(name, tags, desc, body=6, bodyEnv=28, bodyDecay=1.0, tine=18, tineDecay=0.2, vel=70, decay=2.6, sus=0.18,
         trem=18, cut=12000, detune=0.05, drive=10, space=(15, 18), fx=None, **kw):
    preset(K, name, tags, desc, [None, O('sine', '8', 0, 100), None, O('sine', '8', detune, 55)],
           amp=(0.002, decay, sus, 0.45),
           mac=macros(bright=0, move=('lfo1depth', 100, 0), space=space, char=('fm', 18), wheel=None),
           mods=[('m1', 'fm2', 12), ('m1', 'fm', 8)],
           fmratio=FMR['1'], fm=body, fmenv=bodyEnv, fmdecay=bodyDecay, fm2ratio=FMR['14'], fm2env=tine, fm2decay=tineDecay,
           **merge(dict(fmvel=vel, cutoff=cut, reso=0, envamt=0, keytrack=0, mixdrive=drive, velamp=60, polyphony=12,
                        lfoamp=trem, lforate=4.6, lfowave=LFOW['sine'], wheel=100, analog=20), fx, kw))

tine('Tine EP Classic', 'rnb lofi warm vintage', 'İki FM çiftiyle klasik "tine" elektrik piyano: yumuşak gövde, sert basınca çınlayan vuruş.',
     fx=fxs(chorus('vI', 25), verb('room', 1.6, 15)))
tine('Tine EP Bright 80s', 'synthpop pop bright vintage', '80\'lerin baladlarındaki gibi parlak, çınlayan dijital elektrik piyano.',
     body=9, bodyEnv=35, tine=28, tineDecay=0.3, vel=55, decay=2.2, fx=fxs(chorus('II', 35), verb('plate', 2.2, 20)))
preset(K, 'Tine EP Soft Tremolo', 'rnb soft warm', 'Sürekli stereo tremolosu olan, yumuşak ve yuvarlak elektrik piyano.',
       [None, O('sine', '8', 0, 100), None, O('sine', '8', 0.04, 45)], amp=(0.003, 2.8, 0.2, 0.5),
       mods=[('lfo1', 'pan', 45), ('m1', 'fm2', 12)],
       mac=macros(bright=0, move=('lfo1depth', 100, 60), space=(15, 18), char=('fm', 18)),
       fmratio=FMR['1'], fm=4, fmenv=20, fmdecay=1.2, fm2ratio=FMR['14'], fm2env=12, fm2decay=0.18, fmvel=75,
       cutoff=9000, reso=0, envamt=0, keytrack=0, mixdrive=10, velamp=60, polyphony=12,
       lfoamp=25, lforate=4.2, lfowave=LFOW['sine'], wheel=0, analog=20, **fxs(chorus('vI', 20), verb('room', 1.8, 18)))
tine('Tine EP Dark Lo-Fi', 'lofi hiphop warm vintage soft', 'Kısık tizleri ve bant hışırtısıyla tozlu, koyu lo-fi elektrik piyano.',
     body=5, bodyEnv=18, tine=10, cut=2600, decay=2.4, drive=25, analog=55, chorushiss=30,
     fx=fxs(chorus('vI', 30), verb('room', 1.5, 18)))
tine('EP Wide Chorus', 'rnb pop wide soft', 'Geniş chorus ve yankıyla stereo alana yayılan elektrik piyano.',
     body=6, bodyEnv=25, tine=16, fx=fxs(chorus('vIII', 45), echo('1/4.', 30, 35, 15), verb('hall', 2.8, 22)))
tine('Stage EP Drive', 'rock funk aggressive warm', 'Sahne amfisinden sürülmüş gibi kirli, ısırgan elektrik piyano.',
     body=8, bodyEnv=30, tine=22, vel=60, drive=50, dist=1, distdrive=30, disttone=48, distlevel=46,
     fx=fxs(verb('room', 1.2, 12)))

# ---------------- reed-style electric pianos: velocity drives the mixer, so hard notes "bark"
def reed(name, tags, desc, bark=40, fb=40, decay=1.8, trem=0, fx=None, **kw):
    preset(K, name, tags, desc, [None, O('sine', '8', 0, 100), None, O('tri', '8', 0.03, 30)],
           amp=(0.002, decay, 0.25, 0.35), mods=[('vel', 'drive', bark), ('m1', 'fm', 12)],
           mac=macros(bright=0, move=('lfo1depth', 100, 0), space=(15, 15), char=('drive', 35)),
           fmratio=FMR['1'], fm=5, fmenv=26, fmdecay=0.7, fmfb=fb, fmvel=80, cutoff=6000, reso=0, envamt=0, keytrack=20,
           **merge(dict(mixdrive=30, velamp=55, polyphony=12, lfoamp=trem, lforate=5.2, wheel=100, analog=25), fx, kw))

reed('Reed EP Warm', 'rnb funk warm vintage', 'Kamışlı elektrik piyano tınısı: yumuşak çalınca sıcak, sert çalınca hırlayan.',
     fx=fxs(chorus('vI', 15), verb('room', 1.4, 15)))
reed('Reed EP Bark', 'funk rock aggressive vintage', 'Sert basınca belirgin şekilde "havlayan", sürülmüş kamışlı elektrik piyano.',
     bark=70, fb=55, decay=1.5, dist=1, distdrive=20, disttone=50, distlevel=48, fx=fxs(verb('room', 1.0, 10)))
preset(K, 'Reed EP Tremolo', 'rnb funk warm vintage soft', 'Sürekli hızlı tremolosu olan, 60\'lar soul kayıtları gibi kamışlı piyano.',
       [None, O('sine', '8', 0, 100), None, O('tri', '8', 0.03, 30)], amp=(0.002, 1.8, 0.25, 0.35),
       mods=[('vel', 'drive', 30), ('m1', 'fm', 12)],
       mac=macros(bright=0, move=('lfo1depth', 100, 60), space=(15, 15), char=('drive', 35)),
       fmratio=FMR['1'], fm=5, fmenv=24, fmdecay=0.7, fmfb=35, fmvel=80, cutoff=6000, reso=0, envamt=0, keytrack=20,
       mixdrive=30, velamp=55, polyphony=12, lfoamp=40, lforate=5.6, lfowave=LFOW['sine'], wheel=0, analog=25,
       **fxs(chorus('vI', 15), verb('room', 1.4, 15)))

# ---------------- FM pianos / digital
preset(K, 'FM Piano Bright', 'pop synthpop bright clean', '1:1 FM gövde ve 1:3 çekiç vuruşuyla parlak dijital piyano.',
       [None, O('sine', '8', 0, 100), None, O('sine', '8', -0.03, 45)], amp=(0.001, 2.0, 0.0, 0.4),
       mods=[('m1', 'fm', 12)], mac=macros(bright=0, move=None, space=(10, 20), char=('fm2', 15)),
       fmratio=FMR['1'], fm=6, fmenv=36, fmdecay=0.6, fm2ratio=FMR['3'], fm2env=18, fm2decay=0.12, fmvel=60,
       cutoff=12000, reso=0, envamt=0, keytrack=0, mixdrive=10, velamp=55, polyphony=14, **fxs(chorus('II', 20), verb('plate', 1.8, 18)))
preset(K, 'FM Piano Mellow', 'rnb ambient soft warm', 'Hafif FM ile yuvarlak, yumuşak ve sıcak dijital piyano.',
       [None, O('sine', '8', 0, 100), None, O('sine', '4', 0.02, 22)], amp=(0.002, 2.4, 0.1, 0.5),
       mods=[('m1', 'fm', 12)], mac=macros(bright=0, move=None, space=(10, 20), char=('drive', 30)),
       fmratio=FMR['1'], fm=3, fmenv=18, fmdecay=0.9, fmvel=70, cutoff=8000, reso=0, envamt=0, mixdrive=15, velamp=60, polyphony=14,
       **fxs(chorus('vI', 20), verb('hall', 2.5, 22)))
preset(K, 'Digital Piano 80s', 'synthpop bright vintage', '1:2 ve 1:5 FM katmanlarıyla 80\'lerin dijital klavyeleri gibi parlak piyano.',
       [None, O('sine', '8', 0, 100), None, O('sine', '8', 0.05, 45)], amp=(0.001, 1.6, 0.15, 0.35),
       mods=[('m1', 'fm', 12)], mac=macros(bright=0, move=None, space=(15, 18), char=('fm2', 15)),
       fmratio=FMR['2'], fm=7, fmenv=25, fmdecay=0.5, fm2ratio=FMR['5'], fm2env=12, fm2decay=0.15, fmvel=50,
       cutoff=12000, reso=0, envamt=0, mixdrive=10, polyphony=12, **fxs(chorus('II', 35), verb('plate', 2.0, 18)))
preset(K, 'House Piano Stab', 'house pop bright punchy', '90\'lar house kayıtlarının parlak, kısa sönen piyano stab\'ı.',
       [None, O('sine', '8', 0, 100), None, O('sine', '4', -0.04, 40)], amp=(0.001, 0.9, 0.0, 0.25),
       mods=[('m1', 'fm', 12)], mac=macros(bright=0, move=None, space=(15, 18), char=('fm2', 15)),
       fmratio=FMR['1'], fm=8, fmenv=40, fmdecay=0.35, fm2ratio=FMR['3'], fm2env=20, fm2decay=0.1, fmvel=40,
       cutoff=12000, reso=0, envamt=0, mixdrive=20, prehpf=120, polyphony=12, **fxs(verb('room', 1.4, 20)))
preset(K, 'Synth Piano 80s', 'synthpop warm vintage', 'Testere ve karenin filtre zarfıyla çalan, 80\'lerin analog "piyano" sesi.',
       [O('saw', '8', 0, 100), O('sq', '8', 0.05, 60), None, None], amp=(0.001, 1.4, 0.2, 0.35), flt=(0.001, 0.5, 0.15, 0.3),
       mac=macros(bright=25, move=None, space=(15, 18), char=('drive', 30)),
       cutoff=600, reso=10, envamt=45, velfilter=50, polyphony=12, **fxs(chorus('I', 35), verb('plate', 1.8, 18)))

# ---------------- clav-like / funk
preset(K, 'Funk Clav Bite', 'funk rnb bright punchy', 'Dar pulse ve hızlı filtre zarfıyla tel gibi ısırgan, funk clav benzeri klavye.',
       [O('narrow', '8', 0, 100), O('wide', '4', 0, 30), None, None], amp=(0.001, 0.4, 0.5, 0.06), flt=(0.001, 0.12, 0.25, 0.06),
       mac=macros(bright=25, move=None, space=(10, 10), char=('reso', 20)),
       filtertype=FILTER['l12'], cutoff=1100, reso=30, envamt=55, velfilter=70, mixdrive=30, polyphony=10)
preset(K, 'Wah Clav Keys', 'funk bright vintage', 'Bant geçiren filtrenin zarfla "wah" diye açıldığı clav benzeri klavye; mod tekeri pedal gibi.',
       [O('narrow', '8', 0, 100), O('saw', '8', 0.04, 40), None, None], amp=(0.001, 0.5, 0.5, 0.08), flt=(0.001, 0.25, 0.2, 0.1),
       mac=macros(bright=25, move=None, space=(10, 10), char=('drive', 30), wheel=('cutoff', 35)),
       filtertype=FILTER['bp'], cutoff=700, reso=55, envamt=50, velfilter=60, mixdrive=30, polyphony=10)
preset(K, 'Funk Synth Keys', 'funk synthpop punchy bright', 'Velocity ile açılan, kısa ve parlak pulse funk klavyesi.',
       [O('wide', '8', 0, 100), O('saw', '8', 0.06, 60), None, None], amp=(0.001, 0.45, 0.3, 0.12), flt=(0.001, 0.2, 0.25, 0.1),
       mac=macros(bright=25, move=None, space=(12, 12), char=('drive', 30)),
       cutoff=900, reso=20, envamt=40, velfilter=70, polyphony=10, **fxs(chorus('II', 25), verb('room', 1.0, 12)))

# ---------------- other keys
preset(K, 'Trap Dark Keys', 'trap drill dark soft', 'Koyu, yumuşak FM tuşlu ve uzun salonlu trap klavyesi.',
       [O('tri', '8', 0, 40), O('sine', '8', 0, 100), None, None], amp=(0.002, 2.5, 0.2, 1.0),
       mac=macros(bright=0, move=None, space=(15, 25), char=('fm', 15)),
       fmratio=FMR['2'], fm=3, fmenv=15, fmdecay=0.5, fmvel=60, cutoff=2000, reso=0, envamt=0, polyphony=12,
       **fxs(echo('1/4', 30, 35, 12), verb('hall', 4.0, 30)))
preset(K, 'Cinematic Felt Keys', 'cinematic soft warm', 'Keçe çekiçli piyano gibi yumuşak, kısık ve yakın sinematik klavye.',
       [O('tri', '8', 0, 100), O('sine', '8', 0.02, 60), O('sine', '4', 0, 15), None], amp=(0.006, 2.2, 0.15, 0.8),
       flt=(0.002, 0.8, 0.2, 0.6), mac=macros(bright=20, move=None, space=(10, 25), char=('drive', 25)),
       cutoff=500, reso=0, envamt=30, velfilter=80, velamp=70, polyphony=14, analog=25, **fxs(verb('hall', 3.0, 25)))
preset(K, 'Ambient Glass Keys', 'ambient bright airy', 'Cam dalga tablosuyla çınlayan, uzun reverb\'lü ince klavye.',
       [O('glass', '8', 0, 100), O('sine', '8', 0, 50), None, None], amp=(0.002, 3.0, 0.1, 1.5),
       mac=macros(bright=0, move=('wtpos', 30, 0), space=(20, 30), char=('drive', 25)),
       wtpos=35, cutoff=9000, reso=0, envamt=0, polyphony=14, **fxs(echo('1/4.', 35, 45, 18), verb('hall', 5.0, 35)))
preset(K, 'Chiptune Piano', 'chiptune bright clean', 'Oyun konsolu kare dalgasıyla kısa sönen, eğlenceli chiptune piyanosu.',
       [O('chip', '8', 0, 100), O('chip', '4', 0, 25), None, None], amp=(0.001, 0.6, 0.0, 0.1),
       mac=macros(bright=0, move=('wtpos', -25, 0), space=(10, 0), char=('drive', 25)),
       wtpos=100, cutoff=20000, reso=0, envamt=0, mixdrive=0, analog=0, polyphony=8)
preset(K, 'Rock Synth Keys', 'rock aggressive warm', 'Drive pedalından geçen, rock aranjmanlarına uygun kısa synth klavyesi.',
       [O('saw', '8', 0, 100), O('sq', '8', -0.05, 70), None, None], amp=(0.002, 0.8, 0.5, 0.2), flt=(0.001, 0.3, 0.4, 0.2),
       mac=macros(bright=25, move=None, space=(10, 12), char=('drive', 30)),
       cutoff=1200, reso=15, envamt=30, mixdrive=40, dist=1, distdrive=35, disttone=50, distlevel=45, polyphony=10)

# ==================================================================== ORGANS (drawbar wavetable)
def organ(name, tags, desc, pos, *, rot=True, perc=0, click=0, drive=0, cut=7000, space=(0, 15), fx=None, **kw):
    mods = [('wheel', 'lfo1rate', 75)]
    if perc: mods += [('menv', 'l2', perc)]
    if click: mods += [('menv', 'noise', click)]
    osc2 = O('sine', '4', 0, 0) if perc else None
    preset(G, name, tags, desc, [O('organ', '8', 0, 100), osc2, None, None], amp=(0.004, 0.5, 1.0, 0.08),
           menv=(0.001, 0.25, 0.0, 0.05), mods=mods,
           mac=macros(bright=0, move=('wtpos', 35, 0), space=space, char=('drive', 40)),
           **merge(dict(wtpos=pos, cutoff=cut, reso=0, envamt=0, keytrack=30, velamp=0, polyphony=12, mixdrive=20 + drive,
                        lfopitch=6 if rot else 0, lfoamp=8 if rot else 0, lforate=0.8, lfowave=LFOW['sine'], wheel=0, noisecolor=1,
                        noisetone=40, analog=15), fx, kw))

organ('Drawbar Jazz Organ', 'funk rnb warm vintage', 'Yumuşak drawbar ayarı ve dönen hoparlör hissiyle caz orgu; mod tekeri hızı artırır.', 27,
      perc=45, fx=fxs(chorus('vIII', 35), verb('room', 1.2, 12)))
organ('Gospel Full Organ', 'rnb funk bright fat', 'Bütün drawbarları açık, sürülmüş ve geniş gospel orgu.', 87, drive=30,
      fx=fxs(chorus('vIII', 40), verb('hall', 2.2, 18)))
organ('Rock Organ Drive', 'rock aggressive warm vintage', 'Distortion\'lı amfiden çalan, kükreyen rock orgu.', 55, drive=25, click=12,
      dist=1, distdrive=45, disttone=45, distlevel=44, fx=fxs(chorus('III', 25), verb('room', 1.4, 15)))
preset(G, 'House Organ Stab', 'house bright punchy', '90\'lar house\'unun kısa, parlak org akoru stab\'ı.',
       [O('organ', '8', 0, 100), O('organ', '4', 0.02, 40), None, None], amp=(0.001, 0.32, 0.0, 0.12),
       mac=macros(bright=0, move=('wtpos', 35, 0), space=(15, 20), char=('drive', 35)),
       wtpos=45, cutoff=8000, reso=0, envamt=0, mixdrive=25, polyphony=10, prehpf=150, **fxs(verb('room', 1.4, 20)))
organ('Soft Flute Organ', 'ambient soft warm', 'Yalnız 8\' ve 4\' çekili, flüt gibi yumuşak org.', 7, perc=0,
      fx=fxs(chorus('vI', 30), verb('hall', 2.5, 20)))
organ('Church Organ Hall', 'cinematic warm wide', 'Büyük salonda çalan, tam registerli kilise orgu.', 80, rot=False, cut=6000,
      space=(0, 25), fx=fxs(verb('hall', 6.0, 40)), unicount=2, unidetune=8)
preset(G, 'Combo Organ 60s', 'rock funk bright vintage', 'İnce, parlak ve hafif vibratolu 60\'lar garaj rock orgu.',
       [O('organ', '8', 0, 100), O('narrow', '4', 0, 25), None, None], amp=(0.003, 0.5, 1.0, 0.06),
       mods=[('wheel', 'lfo1rate', 40)], mac=macros(bright=20, move=('wtpos', 30, 0), space=(10, 15), char=('drive', 35)),
       wtpos=62, cutoff=5000, reso=0, envamt=0, mixdrive=30, prehpf=200, polyphony=10, lfopitch=8, lforate=6.5, wheel=0,
       **fxs(chorus('II', 20), verb('room', 1.0, 12)))
organ('Anadolu Psych Organ', 'anatolian rock vintage warm', '70\'lerin Anadolu psikedelik rock\'ı gibi yankılı, vibratolu org.', 40,
      fx=fxs(chorus('vI', 35), echo('1/4.', 40, 35, 25), verb('plate', 2.5, 22)))
preset(G, 'Lo-Fi Organ Warble', 'lofi hiphop warm vintage', 'Eski bir banttan çalar gibi yalpalayan, tozlu org.',
       [O('organ', '8', 0, 100), None, None, None], amp=(0.006, 0.5, 1.0, 0.15),
       mac=macros(bright=0, move=('lfo1depth', 100, 60), space=(10, 15), char=('drive', 35)),
       wtpos=20, cutoff=2500, reso=0, envamt=0, mixdrive=35, analog=70, lfopitch=8, lforate=0.5, lfowave=LFOW['smooth'], wheel=0,
       chorushiss=40, polyphony=10, **fxs(chorus('vI', 35), verb('room', 1.5, 18)))
organ('Percussive Click Organ', 'funk rnb punchy vintage', 'Tuş tıklaması ve ikinci harmonik vuruşu olan perküsif caz orgu.', 15,
      perc=60, click=22, fx=fxs(chorus('vIII', 30), verb('room', 1.2, 12)))

# ==================================================================== BELLS & MALLETS
def bell(name, tags, desc, oscs, ratio, fm, env, fdecay, decay, *, ratio2=None, fm2env=0, fm2decay=0.3, rel=1.5, space=(15, 30),
         fx=None, **kw):
    extra = dict(fm2ratio=FMR[ratio2], fm2env=fm2env, fm2decay=fm2decay) if ratio2 else {}
    preset(BL, name, tags, desc, oscs, amp=(0.001, decay, 0.0, rel),
           mods=[('m1', 'fm', 12)], mac=macros(bright=0, move=None, space=space, char=('fm2' if ratio2 else 'ring', 20)),
           **merge(dict(fmratio=FMR[ratio], fm=fm, fmenv=env, fmdecay=fdecay, fmvel=45, cutoff=14000, reso=0, envamt=0, keytrack=0,
                        mixdrive=8, velamp=55, polyphony=14), extra, fx, kw))

bell('FM Bell Classic', 'synthpop ambient bright metallic', '1:3.5 FM oranıyla akortsuz kısmi sesleri olan klasik FM zili.',
     [None, O('sine', '8', 0, 100), None, None], '3.5', 8, 40, 1.5, 3.5, fx=fxs(chorus('vI', 20), verb('hall', 3.0, 25)))
bell('Tubular Bell', 'cinematic bright metallic', '1:2.76 ve 1:5.4 oranlarıyla uzun çınlayan, kilise çanı benzeri tüp zil.',
     [None, O('sine', '8', 0, 100), None, O('sine', '8', 0, 45)], '2.76', 6, 35, 2.5, 6.0, ratio2='5.4', fm2env=25, fm2decay=1.0, rel=3.0,
     space=(10, 35), fx=fxs(verb('hall', 5.0, 30)))
bell('Glass Bell', 'ambient bright airy', 'Cam dalga tablosunun zil karesiyle ince, kristal gibi zil.',
     [O('glass', '8', 0, 100), O('sine', '4', 0, 30), None, None], '1', 0, 0, 0.5, 3.0, wtpos=40, fx=fxs(echo('1/4.', 30, 50, 15), verb('hall', 4.0, 30)))
bell('Music Box', 'ambient lofi soft bright', 'İki oktav yukarıda çalan, hafif akortsuz tınılarıyla müzik kutusu.',
     [None, O('sine', '4', 0, 100), None, O('sine', '4', 0.08, 50)], '7', 2, 22, 0.25, 1.4, ratio2='3', fm2env=10, fm2decay=0.1, rel=1.0,
     fx=fxs(verb('room', 1.8, 25)))
bell('Celesta Keys', 'cinematic soft bright', 'Bir oktav yukarıda, yumuşak FM\'li celesta benzeri tuşlu zil.',
     [None, O('sine', '4', 0, 100), None, O('sine', '8', 0, 25)], '4', 3, 18, 0.4, 1.8, rel=1.0, fx=fxs(verb('hall', 2.5, 25)))
bell('Marimba Wood', 'house pop warm punchy', 'Çok kısa FM vuruşuyla tahta tuşlu marimba benzeri mallet.',
     [None, O('sine', '8', 0, 100), None, O('sine', '16', 0, 20)], '4', 0, 45, 0.06, 0.7, rel=0.4, space=(10, 18),
     fx=fxs(verb('room', 1.2, 15)))
bell('Vibraphone Soft', 'rnb lofi soft warm', 'Tremololu, yumuşak çınlamalı vibrafon benzeri mallet.',
     [None, O('sine', '8', 0, 100), None, O('sine', '4', 0.01, 35)], '1', 1, 12, 0.5, 3.0, rel=1.5, lfoamp=30, lforate=5.5,
     lfowave=LFOW['sine'], wheel=100, fx=fxs(chorus('vI', 15), verb('room', 2.0, 20)))
bell('Kalimba Pluck', 'lofi ambient warm soft', 'Parmakla çekilen metal dil gibi yuvarlak, hafif akortsuz kalimba sesi.',
     [None, O('sine', '8', 0, 100), None, None], '5.4', 0, 20, 0.08, 0.9, rel=0.6, space=(15, 20), fx=fxs(verb('room', 1.4, 20)))
bell('Santur Shimmer', 'anatolian bright metallic', 'Tokmakla vurulan teller gibi parlak ve çınlayan, santura yakın zil.',
     [O('narrow', '8', 0, 70), O('sine', '8', 0, 100), O('glass', '4', 0.06, 40), None], '2', 4, 30, 0.2, 2.4, rel=1.2, wtpos=30,
     fx=fxs(chorus('II', 30), verb('hall', 2.8, 25)))
bell('Trap Bell Hard', 'trap drill bright metallic', 'Sert vuruşlu, akortsuz trap zili; reverb ile geniş.',
     [None, O('sine', '8', 0, 100), None, O('sine', '4', 0, 30)], '3.5', 10, 45, 0.6, 1.8, rel=1.0, space=(20, 30),
     fx=fxs(echo('1/8', 25, 45, 12), verb('hall', 3.5, 28)))
bell('Drill Glock', 'drill trap bright', 'İki oktav yukarıda çalan, keskin drill glockenspiel\'i.',
     [None, O('sine', '2', 0, 100), None, O('sine', '4', 0, 30)], '2.76', 3, 25, 0.25, 1.4, rel=0.8,
     fx=fxs(echo('1/8.', 25, 45, 12), verb('hall', 3.0, 25)))
bell('Synthwave Chime', 'synthwave bright airy', 'Cam tablosu ve noktalı sekizlik yankıyla gece gökyüzü gibi çınlayan zil.',
     [O('glass', '4', 0, 100), O('sine', '8', 0, 40), None, None], '1', 0, 0, 0.5, 2.5, wtpos=60, rel=1.5, space=(30, 30),
     fx=fxs(chorus('vI', 30), echo('1/8.', 40, 45, 25), verb('plate', 3.0, 28)))
bell('Chip Bell', 'chiptune bright', '%12,5 pulse dalgasıyla iki oktav yukarıda çınlayan chiptune zili.',
     [O('chip', '4', 0, 100), None, None, None], '1', 0, 0, 0.5, 0.9, wtpos=50, rel=0.3, space=(15, 0), analog=0, mixdrive=0,
     fx=fxs(echo('1/8', 30, 60, 15)))
preset(BL, 'Steel Pan Synth', 'funk pop bright warm', 'Hafif perde vuruşu ve 1:2 FM ile çelik davul (steel pan) benzeri tını.',
       [None, O('sine', '8', 0, 100), None, O('sine', '4', -0.06, 25)], amp=(0.001, 1.2, 0.0, 0.6), menv=(0.001, 0.05, 0.0, 0.05),
       mods=[('menv', 'pitch', 1.5), ('m1', 'fm', 12)], mac=macros(bright=0, move=None, space=(12, 18), char=('ring', 20)),
       fmratio=FMR['2'], fm=2, fmenv=30, fmdecay=0.3, fmvel=45, cutoff=12000, reso=0, envamt=0, keytrack=0, mixdrive=10, polyphony=12,
       **fxs(verb('room', 1.4, 18)))
bell('Ambient Singing Bowl', 'ambient soft evolving metallic', 'Çok uzun sönen, iki yakın sesin dalgalandığı şarkı söyleyen kâse.',
     [None, O('sine', '8', 0, 100), None, O('sine', '8', 0.04, 70)], '2.76', 2, 12, 3.0, 9.0, ratio2='5.4', fm2env=8, fm2decay=2.0,
     rel=5.0, space=(10, 40), fx=fxs(verb('hall', 8.0, 40)))
bell('Cinematic Glock Hall', 'cinematic bright airy', 'Salonda çalan, iki oktav yukarıda parlak glockenspiel.',
     [O('glass', '2', 0, 60), O('sine', '2', 0, 100), None, None], '3.5', 2, 18, 0.3, 2.0, wtpos=30, rel=1.5, space=(10, 40),
     fx=fxs(verb('hall', 5.0, 40)))
bell('Pop Bell Pluck', 'pop bright clean', 'Chorus\'lu, kısa ve parlak modern pop zili.',
     [O('sine', '4', 0, 40), O('sine', '8', 0, 100), None, None], '3', 3, 30, 0.25, 0.9, rel=0.5, space=(20, 20),
     fx=fxs(chorus('II', 30), echo('1/8', 25, 50, 12), verb('plate', 1.8, 18)))
bell('Digital Bell 80s', 'synthpop bright metallic vintage', '1:14 oranlı FM ile 80\'lerin dijital synth zilleri gibi keskin zil.',
     [None, O('sine', '8', 0, 100), None, O('sine', '8', 0.02, 50)], '14', 2, 20, 0.6, 2.5, ratio2='3.5', fm2env=25, fm2decay=0.8,
     rel=1.5, fx=fxs(chorus('II', 30), verb('plate', 2.5, 25)))
