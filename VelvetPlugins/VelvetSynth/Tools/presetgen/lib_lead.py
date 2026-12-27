# Leads (category "Lead"). The mod wheel adds vibrato where the LFO is wheel-controlled (wheel = 100).
from core import preset, O, macros, fxs, echo, verb, chorus, arp, LFOW, DIV, FILTER, MODE, FMR

L = 'Lead'

def lead(name, tags, desc, oscs, *, glide=0.04, mono=True, vib=12, vibrate=5.5, vibdelay=0.0, wheelvib=True,
         cutoff=2500, reso=20, env=25, flt=(0.005, 0.5, 0.5, 0.3), amp=(0.004, 0.4, 0.9, 0.3), space=(25, 25),
         char=('drive', 30), move=None, bright=25, wheel=None, mods=(), mode=None, **kw):
    preset(L, name, tags, desc, oscs, amp=amp, flt=flt, mods=list(mods),
           mac=macros(bright=bright, move=move, space=space, char=char, wheel=wheel),
           mode=(1 if mono else 0) if mode is None else mode, legato=1 if mono else 0, glide=glide, lfopitch=vib, lforate=vibrate, lfodelay=vibdelay,
           wheel=100 if wheelvib else 0, cutoff=cutoff, reso=reso, envamt=env, **kw)

# ---- synthwave / 80s
lead('Synthwave Hero Lead', 'synthwave synthpop bright wide vintage', 'İki testere ve kare ile parlayan, gecikmeli vibratolu synthwave kahraman lead\'i.',
     [O('saw', '8', 0, 100), O('saw', '8', 0.08, 90), O('sq', '4', 0, 30), None], vib=10, vibdelay=0.35, wheelvib=False,
     cutoff=2600, reso=22, env=28, unicount=3, unidetune=18, width=60, **fxs(chorus('vI', 30), echo('1/8.', 35, 45, 22), verb('plate', 2.2, 22)))
lead('Synthwave Square Soft', 'synthwave soft warm vintage', 'PWM ile yumuşakça dalgalanan, sıcak kare dalga lead.',
     [O('sq', '8', 0, 100), O('wide', '8', -0.06, 60), None, None], vib=8, vibdelay=0.4, wheelvib=False,
     cutoff=1600, reso=15, env=20, lfopw=30, **fxs(chorus('vII', 35), echo('1/4', 30, 40, 18), verb('plate', 2.5, 25)))
lead('80s Poly Lead', 'synthpop synthwave bright vintage', 'Akor da çalabilen, chorus\'lu parlak 80\'ler poly lead\'i.',
     [O('saw', '8', 0, 100), O('saw', '4', 0.05, 45), None, None], mono=False, vib=6, wheelvib=True, cutoff=2200, env=35,
     flt=(0.005, 0.35, 0.45, 0.3), **fxs(chorus('I', 40), echo('1/8.', 30, 50, 15), verb('plate', 2.0, 18)))
lead('New Romantic Lead', 'synthpop warm vintage glide', 'Sinüs ve kare karışımı, hafif kaymalı, duygulu 80\'ler lead\'i.',
     [O('sq', '8', 0, 80), O('sine', '8', 0, 100), O('tri', '4', 0, 30), None], glide=0.07, vib=10, vibdelay=0.3, wheelvib=False,
     cutoff=1800, reso=10, env=15, filtertype=FILTER['sem'], **fxs(chorus('vI', 30), echo('1/4.', 35, 40, 22), verb('hall', 3.0, 22)))

# ---- modern pop / rnb
lead('Modern Pop Saw Lead', 'pop modern bright wide', 'Süper unison testerelerle parlak, temiz modern pop lead\'i.',
     [O('saw', '8', 0, 100), O('saw', '8', 0.03, 70), None, None], cutoff=4200, reso=10, env=15, unicount=5, unidetune=22,
     width=70, prehpf=180, **fxs(echo('1/8', 25, 55, 15), verb('plate', 1.6, 15)))
lead('Pop Vocal Chop Lead', 'pop edm modern evolving', 'Vokal dalga tablosunda "a"dan "o"ya giden, vokal kesiti gibi lead.',
     [O('vocal', '8', 0, 100), O('vocal', '8', 0.06, 70), None, None], glide=0.03, vib=6, cutoff=5000, reso=10, env=0,
     menv=(0.005, 0.25, 0.3, 0.2), mods=[('menv', 'wtpos', 35)], move=('wtpos', 40, 0), wtpos=20, unicount=3, unidetune=15,
     **fxs(echo('1/8.', 30, 50, 18), verb('plate', 1.8, 20)))
lead('R&B Silk Sine Lead', 'rnb soft glide warm', 'Sinüs ve üçgenle ipek gibi yumuşak, kaymalı R&B lead\'i.',
     [O('sine', '8', 0, 100), O('tri', '8', 0.04, 50), None, None], glide=0.09, vib=10, vibrate=5.0, cutoff=3000, reso=0, env=0,
     mixdrive=25, **fxs(chorus('vI', 30), echo('1/4', 30, 40, 18), verb('hall', 2.8, 22)))
lead('Neo-Soul Square Lead', 'rnb soft warm vintage', 'SEM filtreli, yuvarlak ve yumuşak kare dalga neo-soul lead\'i.',
     [O('sq', '8', 0, 100), O('tri', '4', 0, 30), None, None], glide=0.05, vib=8, cutoff=1500, reso=15, env=20,
     filtertype=FILTER['sem'], filtermorph=10, velfilter=40, **fxs(chorus('vII', 25), verb('room', 1.4, 18)))
lead('Soft Whistle Sine', 'rnb ambient soft airy', 'Bir oktav yukarıda ıslık gibi çalan, nefesli sinüs lead.',
     [O('sine', '4', 0, 100), None, None, None], glide=0.08, vib=14, vibrate=5.2, vibdelay=0.25, wheelvib=False, cutoff=8000, reso=0,
     env=0, noise=12, noisecolor=1, noisetone=55, amp=(0.05, 0.4, 0.9, 0.35), **fxs(echo('1/4.', 35, 40, 20), verb('hall', 3.5, 28)))

# ---- trap / drill / hip-hop
lead('Trap Pluck Lead Glide', 'trap modern glide bright', 'Notanın başında küçük bir perde vuruşu olan, kaymalı trap lead\'i.',
     [O('saw', '8', 0, 100), O('saw', '4', 0.04, 45), None, None], glide=0.07, cutoff=2400, reso=15, env=30,
     menv=(0.001, 0.06, 0.0, 0.05), mods=[('menv', 'pitch', 8)], unicount=4, unidetune=28, width=70,
     amp=(0.002, 0.5, 0.75, 0.25), **fxs(echo('1/8', 30, 45, 18), verb('hall', 3.0, 30)))
lead('Trap Flute Lead', 'trap drill airy soft glide', 'Kamış tablosunun flüt ucuyla nefesli, kaymalı trap flütü.',
     [O('reed', '8', 0, 100), None, None, None], glide=0.06, vib=10, vibrate=5.4, vibdelay=0.2, wheelvib=False, cutoff=6000, reso=0,
     env=0, wtpos=8, noise=10, noisecolor=1, noisetone=45, amp=(0.03, 0.4, 0.9, 0.3),
     mods=[('noise', 'amp', 8)], **fxs(echo('1/8.', 25, 40, 15), verb('hall', 3.0, 30)))
lead('Drill Dark Sine Lead', 'drill trap dark glide', 'Koyu, uzun kaymalı ve salon reverb\'lü drill melodisi.',
     [O('sine', '8', 0, 100), O('saw', '8', 0.05, 35), None, None], glide=0.12, cutoff=1300, reso=15, env=10,
     amp=(0.005, 0.5, 0.85, 0.4), mixdrive=30, **fxs(echo('1/8.', 30, 35, 15), verb('hall', 4.0, 32)))
lead('West Coast Sine Whine', 'hiphop funk glide vintage', 'Uzun portamentolu, vibratolu sinüs "whine" lead\'i (90\'lar batı yakası tarzı).',
     [O('sine', '8', 0, 100), O('tri', '8', 0.03, 40), None, None], glide=0.2, vib=16, vibrate=5.8, vibdelay=0.2, wheelvib=False,
     cutoff=3500, reso=0, env=0, mixdrive=25, **fxs(chorus('vI', 25), verb('room', 1.2, 15)))
lead('Boom Bap Square Hook', 'hiphop lofi warm vintage', 'Tozlu, kare dalgalı ve kısa kuyruklu boom bap melodisi.',
     [O('sq', '8', 0, 100), O('saw', '8', -0.05, 40), None, None], glide=0.02, cutoff=1400, reso=18, env=25,
     analog=55, chorushiss=20, chorus=4, chorusmix=20, **fxs(verb('room', 1.0, 15)))

# ---- techno / trance / edm / dubstep / dnb
lead('Acid Lead Screamer', 'techno aggressive bright glide', 'Yüksek rezonans ve drive ile çığlık atan acid lead.',
     [O('saw', '8', 0, 100), None, None, None], glide=0.05, cutoff=900, reso=80, env=55, flt=(0.001, 0.25, 0.2, 0.2),
     dist=1, distdrive=50, disttone=55, distlevel=40, velfilter=60, char=('reso', 15), **fxs(echo('1/8.', 40, 45, 25), verb('plate', 1.5, 12)))
lead('Trance Supersaw Lead', 'trance edm wide bright fat', 'Yedi sesli süper testereyle göğe yükselen trance lead\'i.',
     [O('saw', '8', 0, 100), O('saw', '8', 0.02, 85), None, None], mono=False, vib=6, cutoff=6000, reso=10, env=10,
     unicount=7, unidetune=45, uniblend=80, width=90, prehpf=150, **fxs(echo('1/8.', 35, 50, 25), verb('hall', 3.0, 28)))
lead('Trance Sync Lead', 'trance bright aggressive', 'Sync\'li osilatörü LFO ile tarayan, parlak trance lead\'i.',
     [O('saw', '8', 0, 0), O('saw', '8', 0, 100), O('saw', '8', 0.06, 50), None], glide=0.03,
     cutoff=5000, reso=10, env=0, sync=1, lfo2wave=LFOW['tri'], lfo2rate=0.8, mods=[('lfo2', 'p2', 18)],
     move=('lfo2depth', 100, 60), **fxs(echo('1/8.', 35, 50, 22), verb('plate', 2.0, 20)))
lead('EDM Big Room Lead', 'edm aggressive fat wide', 'Oktav katmanlı süper unison ve hafif drive ile festival lead\'i.',
     [O('saw', '8', 0, 100), O('saw', '4', 0.03, 60), O('sq', '8', 0, 40), None], mono=False, cutoff=4500, reso=12, env=15,
     unicount=6, unidetune=40, width=85, dist=1, distdrive=25, disttone=60, distlevel=46, **fxs(verb('hall', 2.5, 20)))
lead('Future Bass Saw Lead', 'edm modern wide bright', 'Pitch bend ile bükülmeye hazır, geniş future bass lead\'i.',
     [O('saw', '8', 0, 100), O('saw', '8', 0.05, 80), None, None], mono=False, cutoff=3800, reso=12, env=15, bend=12,
     unicount=5, unidetune=32, width=80, lfo2wave=LFOW['sine'], lfo2sync=1, lfo2div=DIV['1/4'], mods=[('lfo2', 'amp', 25)],
     move=('lfo2depth', 100, 0), **fxs(echo('1/8', 30, 45, 15), verb('hall', 2.5, 25)))
lead('Dubstep Screech Lead', 'dubstep aggressive metallic', 'Sync, FM ve LFO ile cızırdayan dubstep çığlığı.',
     [O('saw', '8', 0, 60), O('saw', '8', 0, 100), None, None], glide=0.03, cutoff=4000, reso=25, env=0, sync=1, fm=18, fmmode=1,
     lfosync=1, lfodiv=DIV['1/16'], lfowave=LFOW['sh'], wheelvib=False, vib=0,
     mods=[('lfo1', 'p2', 22), ('lfo1', 'cutoff', 15)], move=('lfo1depth', 100, 70),
     dist=1, distdrive=60, disttone=55, distlevel=38, **fxs(verb('room', 1.0, 12)))
lead('DnB Neuro Lead', 'dnb aggressive metallic modern', 'Dijital dalga tablosunu LFO 2 ile tarayan, metalik neuro lead.',
     [O('digital', '8', 0, 100), O('saw', '8', -0.08, 50), None, None], glide=0.03, cutoff=3500, reso=20, env=10, wtpos=30,
     lfo2wave=LFOW['tri'], lfo2sync=1, lfo2div=DIV['1/8'], mods=[('lfo2', 'wtpos', 35)], move=('lfo2depth', 100, 60),
     dist=1, distdrive=40, disttone=55, distlevel=42, **fxs(echo('1/8', 25, 45, 12), verb('plate', 1.5, 12)))
lead('Hard Sync Modern Lead', 'edm rock aggressive bright', 'Her notada mod zarfının osilatör 2\'yi süpürdüğü, yırtan sync lead.',
     [O('saw', '8', 0, 0), O('saw', '8', 0, 100), O('sq', '16', 0, 30), None], glide=0.03, cutoff=6000, reso=10, env=0, sync=1,
     menv=(0.001, 0.5, 0.3, 0.3), mods=[('menv', 'p2', 28)], wheel=('p2', 25),
     dist=1, distdrive=35, disttone=60, distlevel=42, **fxs(echo('1/8.', 30, 50, 18), verb('plate', 1.8, 15)))
lead('Screaming Unison Lead', 'rock edm aggressive fat', 'Unison modunda dört sesin üst üste bindiği, distortion\'lı çığlık lead.',
     [O('saw', '8', 0, 100), O('sq', '8', 0.1, 70), None, None], glide=0.04, cutoff=2600, reso=30, env=20,
     mode=2, unidetune=40, width=80, dist=1, distdrive=70, disttone=55, distlevel=36, **fxs(echo('1/8.', 30, 45, 18), verb('plate', 1.5, 15)))

# ---- lo-fi / ambient / cinematic
lead('Lo-Fi Detuned Lead', 'lofi soft warm vintage', 'Bant gibi yavaşça kayan akorduyla sıcak lo-fi lead.',
     [O('tri', '8', 0, 100), O('saw', '8', 0.08, 35), None, None], glide=0.04, vib=6, vibrate=0.7, wheelvib=False,
     lfowave=LFOW['smooth'], cutoff=1500, reso=10, env=10, analog=70, chorus=4, chorusmix=25, chorushiss=30,
     **fxs(echo('1/4', 30, 30, 15), verb('room', 1.5, 20)))
lead('Ambient Glass Lead', 'ambient bright airy evolving', 'Cam dalga tablosunda yavaşça dolaşan, büyük reverb\'lü ince lead.',
     [O('glass', '8', 0, 100), O('sine', '4', 0, 35), None, None], glide=0.06, cutoff=7000, reso=0, env=0, wtpos=40,
     lfo2wave=LFOW['sine'], lfo2rate=0.25, mods=[('lfo2', 'wtpos', 25)], move=('lfo2depth', 100, 60),
     amp=(0.04, 0.5, 0.9, 1.0), **fxs(echo('1/4.', 45, 40, 28), verb('hall', 6.0, 40)))
lead('Cinematic Solo Lead', 'cinematic warm soft', 'Yavaş atak ve gecikmeli vibratoyla film müziği solo sesi.',
     [O('saw', '8', 0, 80), O('tri', '8', 0.04, 100), None, None], glide=0.08, vib=10, vibrate=5.0, vibdelay=0.6, wheelvib=False,
     cutoff=1600, reso=10, env=25, flt=(0.25, 1.0, 0.6, 0.5), amp=(0.12, 0.6, 0.9, 0.6), filtertype=FILTER['sem'],
     **fxs(verb('hall', 4.5, 30)))
lead('Soft Mono Triangle', 'lofi rnb soft clean', 'Üçgen dalgalı, yumuşak ve temiz mono lead.',
     [O('tri', '8', 0, 100), O('tri', '4', 0.03, 25), None, None], glide=0.04, vib=8, cutoff=4000, reso=0, env=0,
     amp=(0.01, 0.4, 0.9, 0.25), **fxs(echo('1/8.', 25, 40, 12), verb('room', 1.2, 15)))
lead('Wavetable Vocal Lead', 'pop ambient evolving glide', 'Vokal dalga tablosunu LFO ile tarayan, şarkı söyler gibi kaymalı lead.',
     [O('vocal', '8', 0, 100), O('sine', '8', 0, 30), None, None], glide=0.07, vib=10, vibdelay=0.3, wheelvib=False,
     cutoff=4500, reso=0, env=0, wtpos=10, lfo2wave=LFOW['tri'], lfo2rate=0.35, mods=[('lfo2', 'wtpos', 40)],
     move=('lfo2depth', 100, 50), wheel=('wtpos', 40), **fxs(echo('1/4', 30, 45, 18), verb('hall', 3.0, 25)))
lead('Digital FM Lead', 'synthpop modern bright metallic', '1:2 FM ve geri beslemeyle parlak, dijital lead.',
     [None, O('sine', '8', 0, 100), O('saw', '8', 0.05, 30), None], glide=0.03, cutoff=8000, reso=0, env=0, fmratio=4,
     fm=14, fmfb=40, fmenv=15, fmdecay=0.5, fmvel=40, char=('fm', 20), **fxs(chorus('II', 25), echo('1/8.', 30, 50, 15), verb('plate', 1.8, 15)))
lead('FM Bell Lead', 'synthpop ambient bright metallic', 'Zil gibi parlak atağı olan, uzun sürdürülen FM lead.',
     [None, O('sine', '8', 0, 100), None, O('sine', '4', 0.02, 40)], glide=0.02, cutoff=9000, reso=0, env=0, fmratio=6,
     fm=6, fmenv=35, fmdecay=0.8, fmvel=50, char=('fm', 20), **fxs(echo('1/4', 35, 50, 20), verb('hall', 3.0, 25)))

# ---- funk / rock
lead('Funk Square Solo', 'funk bright punchy glide', 'Isırgan filtre zarflı, kaymalı funk solo sesi.',
     [O('sq', '8', 0, 100), O('saw', '8', 0.06, 70), None, None], glide=0.04, cutoff=1100, reso=35, env=45,
     flt=(0.002, 0.3, 0.35, 0.2), velfilter=60, **fxs(chorus('I', 20), verb('room', 1.0, 12)))
lead('Prog Rock Square Lead', 'rock vintage bright glide', '70\'ler progresif rock\'undaki gibi kare dalgalı, kaymalı solo.',
     [O('sq', '8', 0, 100), O('sq', '8', 0.12, 80), O('saw', '16', 0, 30), None], glide=0.06, vib=12, cutoff=2200, reso=30, env=20,
     filtertype=FILTER['l18'], mixdrive=45, **fxs(echo('1/4', 30, 40, 15), verb('hall', 2.5, 18)))
lead('Rock Synth Solo Drive', 'rock aggressive fat', 'Gitar soloları gibi sürülmüş, kalın testere lead.',
     [O('saw', '8', 0, 100), O('saw', '8', -0.1, 90), O('sq', '16', 0, 40), None], glide=0.03, cutoff=3000, reso=15, env=15,
     dist=1, distdrive=60, disttone=50, distlevel=40, mixdrive=40, **fxs(echo('1/4', 25, 40, 15), verb('hall', 2.0, 15)))

# ---- Anatolian (makam-friendly: glide, narrow bend for comma bends, vibrato)
lead('Makam Glide Lead', 'anatolian warm glide vintage', 'Uzun kaymalı ve dar bend aralıklı, makam süslemelerine uygun sıcak lead.',
     [O('saw', '8', 0, 100), O('tri', '8', 0.03, 60), None, None], glide=0.12, vib=12, vibrate=5.6, cutoff=2000, reso=15, env=20,
     bend=1, mixdrive=30, **fxs(echo('1/4', 30, 40, 15), verb('hall', 3.0, 25)))
lead('Ney Breath Lead', 'anatolian ambient soft airy', 'Nefesli flüt tablosu ve gürültüyle ney gibi üfleyen, yavaş vibratolu lead.',
     [O('reed', '8', 0, 100), O('sine', '8', 0, 35), None, None], glide=0.1, vib=10, vibrate=4.6, vibdelay=0.45, wheelvib=False,
     cutoff=4500, reso=0, env=0, wtpos=4, noise=22, noisecolor=1, noisetone=35, amp=(0.09, 0.5, 0.9, 0.45), bend=1,
     mods=[('noise', 'amp', 10), ('noise', 'pitch', 0.6)], bright=20, **fxs(echo('1/4.', 30, 35, 15), verb('hall', 4.5, 35)))
lead('Zurna Reed Lead', 'anatolian bright aggressive', 'Çift kamış tablosuyla nazal ve keskin, zurnayı anımsatan lead.',
     [O('reed', '8', 0, 100), O('reed', '8', 0.04, 60), None, None], glide=0.05, vib=9, vibrate=6.4, vibdelay=0.25, wheelvib=False,
     cutoff=5000, reso=10, env=10, wtpos=68, mixdrive=45, bend=1, filtertype=FILTER['l12'], **fxs(verb('room', 1.4, 20)))
lead('Saz Lead Sıcak', 'anatolian warm glide', 'Dar pulse ve testereyle bağlama tınısına yakın, kaymalı ve sıcak lead.',
     [O('narrow', '8', 0, 100), O('saw', '4', 0.04, 45), None, None], glide=0.07, vib=8, vibrate=6.0, cutoff=2600, reso=25, env=30,
     flt=(0.001, 0.3, 0.45, 0.25), bend=1, filtertype=FILTER['l12'], **fxs(chorus('II', 20), verb('room', 1.5, 22)))

# ---- chiptune
lead('Chip Square Lead', 'chiptune bright clean', 'Oyun konsolu kare dalgası (%50) ve gecikmeli hızlı vibratoyla chiptune lead.',
     [O('chip', '8', 0, 100), None, None, None], glide=0.0, vib=14, vibrate=7.0, vibdelay=0.3, wheelvib=False, cutoff=20000, reso=0,
     env=0, wtpos=100, mixdrive=0, analog=0, amp=(0.001, 0.2, 0.85, 0.05), bright=0, char=('drive', 30), move=('wtpos', -25, 0))
lead('Chip Pulse Lead 25', 'chiptune bright punchy', '%25 pulse dalgasıyla ince, keskin chiptune lead.',
     [O('chip', '8', 0, 100), None, None, None], glide=0.02, vib=10, vibrate=6.5, vibdelay=0.25, wheelvib=False, cutoff=20000, reso=0,
     env=0, wtpos=75, mixdrive=0, analog=0, amp=(0.001, 0.2, 0.8, 0.05), bright=0, char=('drive', 30), move=('wtpos', -25, 0),
     **fxs(echo('1/8', 20, 60, 10)))
lead('Chip Thin Lead', 'chiptune bright', '%12,5 pulse dalgasıyla en ince, eski el konsolu lead\'i.',
     [O('chip', '8', 0, 100), O('chip', '8', 0.08, 40), None, None], glide=0.0, vib=0, cutoff=20000, reso=0, env=0, wtpos=50,
     mixdrive=0, analog=0, amp=(0.001, 0.15, 0.7, 0.04), bright=0, char=('drive', 30), move=('wtpos', 25, 0))
