# Basses (category "Bass"): mono unless noted, played around C1-C2.
from core import preset, O, macros, fxs, echo, verb, chorus, arp, LFOW, DIV, FILTER, MODE, FMR

B = 'Bass'

# ---------------- trap / drill / hip-hop subs (sine with a pitch punch, like the classic drum-machine kick bass)
def boom(name, tags, desc, decay, sus, drive, glide, punch=22, body=30, tone=40, extra=None, **kw):
    preset(B, name, tags, desc, [O('sine', '8', 0, 100), O('sine', '4', 0, body), None, None],
           amp=(0.002, decay, sus, 0.12), flt=(0.001, 0.4, 1.0, 0.2), menv=(0.001, 0.045, 0.0, 0.05),
           mods=[('menv', 'pitch', punch), ('m1', 'l2', 40)] + (extra or []),
           mac=macros(bright=0, move=None, space=(0, 15), char=('drive', 45)),
           mode=1, legato=1, glide=glide, cutoff=3200, reso=0, envamt=0, keytrack=30, mixdrive=20,
           oscphase=3, dist=1 if drive > 0 else 0, distdrive=drive, disttone=tone, distlevel=48, width=0,
           analog=10, velamp=30, bend=12, **kw)

boom('Trap Boom Sub', 'trap hiphop punchy mono glide', 'Kısa bir perde vuruşuyla açılan, kaymalı trap alt bası; nakarat altına oturur.',
     1.4, 0.0, 22, 0.08)
boom('Drill Slide Sub', 'drill trap glide dark mono', 'Uzun sürdürülen, belirgin kaymalı drill bası; notaları üst üste çalınca süzülür.',
     2.5, 0.55, 34, 0.13, punch=18, body=38)
boom('Distorted Boom Sub', 'trap aggressive fat mono glide', 'Sert distortion ile küçük hoparlörde de duyulan, kalın trap alt bası.',
     1.6, 0.25, 62, 0.09, punch=26, body=40, tone=58)
boom('Long Tail Sub', 'trap hiphop clean mono glide', 'Neredeyse saf, uzun kuyruklu alt bas; yavaş trap ve R&B altyapıları için.',
     3.5, 0.0, 0, 0.1, punch=14, body=18)
boom('Punch Knock Sub', 'trap drill punchy mono', 'Başında kuru bir vuruş olan, kısa ve sıkı alt bas.',
     0.7, 0.0, 28, 0.05, punch=40, body=34, tone=55, extra=[('menv', 'cutoff', 20)])

preset(B, 'Round Sine Sub', 'pop rnb clean soft mono glide', 'Yumuşak, yuvarlak ve sürekli sinüs alt bas; pop ve R&B için temiz zemin.',
       [O('sine', '8', 0, 100), O('tri', '8', 0, 18), None, None], amp=(0.006, 0.6, 1.0, 0.12),
       mac=macros(bright=20, move=None, space=(0, 12), char=('drive', 40)),
       mode=1, legato=1, glide=0.04, cutoff=1200, reso=0, envamt=0, mixdrive=22, width=0, analog=15, oscphase=3, velamp=25)
preset(B, 'R&B Sine Glide', 'rnb soft glide mono warm', 'Uzun kaymalı, sıcak sinüs bas; legato çalınca notadan notaya süzülür.',
       [O('sine', '8', 0, 100), O('tri', '4', 0, 22), None, None], amp=(0.01, 0.8, 0.9, 0.2),
       mac=macros(bright=18, move=None, space=(0, 15), char=('drive', 35), wheel=('cutoff', 20)),
       mode=1, legato=1, glide=0.16, cutoff=900, reso=5, envamt=10, mixdrive=30, width=0, analog=25, velamp=35)

# ---------------- reese / dnb / dubstep
preset(B, 'Reese Classic', 'dnb dubstep dark fat mono', 'İki akortsuz testerenin birbirine sürtünerek dalgalandığı klasik reese bas.',
       [O('saw', '8', 0, 100), O('saw', '8', -0.16, 100), O('sine', '16', 0, 45), None],
       amp=(0.005, 0.5, 1.0, 0.15), flt=(0.005, 0.6, 0.6, 0.2),
       mods=[('lfo2', 'cutoff', 6)],
       mac=macros(bright=30, move=('detune', 40, 0), space=(15, 15), char=('drive', 40)),
       mode=1, legato=1, glide=0.03, cutoff=650, reso=15, envamt=12, mixdrive=40, width=25, analog=30,
       lfo2wave=LFOW['sine'], lfo2rate=0.25)
preset(B, 'Reese Phaser', 'dnb dubstep evolving dark wide', 'SEM filtrenin oyuğu yavaşça gezen, fazer gibi dönen geniş reese.',
       [O('saw', '8', 0, 100), O('saw', '8', 0.12, 90), O('sine', '16', 0, 50), None],
       amp=(0.005, 0.5, 1.0, 0.15),
       mods=[('lfo2', 'morph', 32), ('lfo2', 'cutoff', 8)],
       mac=macros(bright=25, move=('lfo2rate', 40, 0), space=(15, 20), char=('drive', 40)),
       mode=1, legato=1, glide=0.03, filtertype=FILTER['sem'], filtermorph=40, cutoff=1100, reso=45, envamt=0,
       mixdrive=35, unicount=3, unidetune=35, width=40, lfo2wave=LFOW['tri'], lfo2rate=0.4)
preset(B, 'Reese Growl Drive', 'dnb dubstep aggressive fat', 'Drive pedalı ve yavaş filtre hareketiyle hırlayan sert reese.',
       [O('saw', '8', 0, 100), O('saw', '8', -0.21, 100), O('sq', '16', 0, 45), None],
       amp=(0.004, 0.5, 1.0, 0.12), mods=[('lfo2', 'cutoff', 12), ('lfo2', 'drive', 20)],
       mac=macros(bright=30, move=('lfo2rate', 45, 0), space=(10, 15), char=('reso', 30)),
       mode=1, legato=1, glide=0.025, filtertype=FILTER['l18'], cutoff=800, reso=30, envamt=15, mixdrive=55,
       dist=1, distdrive=45, disttone=45, distlevel=40, width=20, lfo2wave=LFOW['smooth'], lfo2rate=0.7)
preset(B, 'Neuro FM Reese', 'dnb dubstep aggressive metallic modern', 'Üstel FM ile metalik bir yüzeyi olan, modern neuro reese.',
       [O('saw', '8', 0, 70), O('saw', '8', 0.1, 100), O('sine', '16', 0, 50), None],
       amp=(0.004, 0.5, 1.0, 0.12), mods=[('lfo2', 'fm', 12), ('lfo2', 'cutoff', 10)],
       mac=macros(bright=30, move=('lfo2depth', 100, 50), space=(10, 12), char=('fm', 25)),
       mode=1, legato=1, glide=0.02, fm=14, fmmode=1, cutoff=1400, reso=25, envamt=10, mixdrive=45,
       dist=1, distdrive=35, disttone=55, distlevel=42, width=15, lfo2wave=LFOW['tri'], lfo2sync=1, lfo2div=DIV['1/4'])
preset(B, 'Liquid DnB Sub', 'dnb clean soft mono glide', 'Liquid drum & bass için yumuşak, temiz ve kaymalı alt bas.',
       [O('sine', '8', 0, 100), O('tri', '4', 0, 28), None, None], amp=(0.004, 0.5, 1.0, 0.1),
       mac=macros(bright=20, move=None, space=(0, 12), char=('drive', 45)),
       mode=1, legato=1, glide=0.035, cutoff=1800, reso=0, envamt=0, mixdrive=28, width=0, oscphase=3, analog=15)
preset(B, 'DnB Rolling Saw', 'dnb dark punchy mono', 'Hızlı breakbeat altında yuvarlanan, sıkı ve koyu testere bas.',
       [O('saw', '8', 0, 100), O('sq', '16', 0, 50), None, None], amp=(0.002, 0.35, 0.7, 0.08), flt=(0.001, 0.22, 0.25, 0.1),
       mac=macros(bright=30, move=None, space=(10, 10), char=('drive', 40)),
       mode=1, legato=1, glide=0.02, cutoff=420, reso=35, envamt=40, mixdrive=40, width=0, velfilter=45)

def wobble(name, tags, desc, wave1, wave2, div, dst_cut=38, drive=55, ring=0, morph=None, **kw):
    kw.setdefault('lfowave', LFOW['sine'])
    mods = [('lfo1', 'cutoff', dst_cut)]
    if morph is not None: mods.append(('lfo1', 'wtpos', morph))
    preset(B, name, tags, desc, [O(wave1, '8', 0, 100), O(wave2, '8', 0.08, 80), O('sine', '16', 0, 55), None],
           amp=(0.003, 0.5, 1.0, 0.12), mods=mods,
           mac=macros(bright=25, move=('lfo1rate', 30, 0), space=(10, 15), char=('drive', 35)),
           mode=1, legato=1, glide=0.03, lfosync=1, lfodiv=DIV[div], lforetrig=1, wheel=0,
           cutoff=350, reso=45, envamt=10, mixdrive=45, dist=1, distdrive=drive, disttone=50, distlevel=40,
           ring=ring, width=10, **kw)

wobble('Wobble Talk', 'dubstep edm aggressive evolving', 'Vokal dalga tablosu ve tempolu LFO ile "konuşan" wobble bas.', 'vocal', 'saw', '1/8', morph=60, dst_cut=30)
wobble('Wobble Triplet Growl', 'dubstep aggressive fat', 'Triole bölünmüş, FM ile hırlayan wobble.', 'saw', 'sq', '1/8T', fm=18, fmmode=1, dst_cut=42)
preset(B, 'Riddim Square Wobble', 'dubstep aggressive dark', 'Kare dalgalı, sert ve kesik riddim wobble bası.',
       [O('sq', '8', 0, 100), O('sq', '8', 0.05, 70), O('sine', '16', 0, 55), None], amp=(0.003, 0.5, 1.0, 0.1),
       mods=[('lfo1', 'cutoff', 34), ('lfo1', 'drive', 25)],
       mac=macros(bright=25, move=('lfo1rate', 30, 0), space=(8, 10), char=('ring', 30)),
       mode=1, legato=1, glide=0.02, lfosync=1, lfodiv=DIV['1/16'], lforetrig=1, wheel=0, lfowave=LFOW['sq'],
       cutoff=300, reso=40, envamt=0, mixdrive=55, dist=1, distdrive=70, disttone=48, distlevel=38, width=0)
wobble('Digital Wobble Growl', 'dubstep dnb aggressive metallic', 'Dijital dalga tablosunun karelerinde gezen, ring modlu metalik wobble.', 'digital', 'saw', '1/4',
       morph=70, dst_cut=26, ring=25, filtertype=FILTER['l12'], fm=10, fmmode=1, lfowave=LFOW['tri'])

preset(B, 'Growl Formant Bass', 'dubstep aggressive evolving', 'Her notada yeniden başlayan LFO ile vokal formantları arasında gezen hırıltılı bas.',
       [O('vocal', '8', 0, 100), O('saw', '8', -0.1, 60), O('sine', '16', 0, 55), None], amp=(0.003, 0.5, 1.0, 0.1),
       mods=[('lfo2', 'wtpos', 45), ('lfo2', 'cutoff', 15), ('menv', 'wtpos', 25)],
       mac=macros(bright=25, move=('lfo2rate', 40, 0), space=(8, 12), char=('drive', 35)),
       mode=1, legato=1, glide=0.03, wtpos=30, filtertype=FILTER['l12'], cutoff=1200, reso=35, envamt=0, mixdrive=50,
       dist=1, distdrive=50, disttone=55, distlevel=40, lfo2wave=LFOW['tri'], lfo2sync=1, lfo2div=DIV['1/8'], width=10)
preset(B, 'FM Metal Growl', 'dubstep aggressive metallic', 'Akortsuz FM oranı ve geri beslemeyle çelik gibi çınlayan sert bas.',
       [O('sine', '16', 0, 55), O('sine', '8', 0, 100), None, None], amp=(0.003, 0.5, 1.0, 0.1),
       mods=[('lfo2', 'fm', 18), ('lfo2', 'cutoff', 12)],
       mac=macros(bright=25, move=('lfo2depth', 100, 50), space=(8, 12), char=('drive', 35)),
       mode=1, legato=1, glide=0.02, fmratio=FMR['1.41'], fm=22, fmfb=45, cutoff=2400, reso=20, envamt=0, mixdrive=45,
       dist=1, distdrive=55, disttone=50, distlevel=40, lfo2wave=LFOW['sine'], lfo2sync=1, lfo2div=DIV['1/8'], width=0)
preset(B, 'FM Digital Bass', 'dnb techno modern punchy', 'Geri beslemeli 1:3 FM ile parlak ve dijital, vurucu bas.',
       [O('sine', '16', 0, 45), O('sine', '8', 0, 100), None, None], amp=(0.002, 0.4, 0.7, 0.1),
       mac=macros(bright=25, move=None, space=(10, 10), char=('fm', 30)),
       mode=1, legato=1, glide=0.02, fmratio=FMR['3'], fm=10, fmenv=22, fmdecay=0.25, fmfb=30, fmvel=50,
       filtertype=FILTER['l12'], cutoff=3000, reso=10, envamt=0, mixdrive=35, width=0)

# ---------------- acid / techno / house
def acid(name, tags, desc, wave, ftype, cutoff, reso, env, decay, drive=0, extra=None, **kw):
    preset(B, name, tags, desc, [O(wave, '8', 0, 100), None, None, None], amp=(0.002, 0.3, 0.85, 0.06),
           flt=(0.001, decay, 0.0, 0.08), mods=[('vel', 'reso', 12)] + (extra or []),
           mac=macros(bright=30, move=None, space=(25, 10), char=('reso', 20)),
           mode=1, legato=1, glide=0.06, filtertype=FILTER[ftype], cutoff=cutoff, reso=reso, envamt=env, keytrack=40,
           velfilter=60, mixdrive=35, dist=1 if drive else 0, distdrive=drive, disttone=55, distlevel=42, width=0, **kw)

acid('Acid Rubber Line', 'techno house aggressive glide mono', 'Rezonanslı ladder ve kısa filtre zarfıyla lastik gibi esneyen acid hattı.', 'saw', 'l24', 240, 76, 62, 0.18)
acid('Acid Square Drive', 'techno aggressive mono glide', 'Kare dalga ve drive pedalıyla ısıran, kirli acid hattı.', 'sq', 'l24', 280, 72, 55, 0.22, drive=50)
acid('Acid Bubble 18dB', 'techno house mono glide', '18 dB filtrede baloncuk gibi öten, yumuşak acid.', 'saw', 'l18', 190, 84, 50, 0.12)
acid('Acid Sweep Hypnotic', 'techno trance evolving mono', 'Bir ölçülük LFO ile kendiliğinden açılıp kapanan, hipnotik acid.', 'saw', 'l24', 220, 74, 45, 0.2,
     extra=[('lfo1', 'cutoff', 22)], lfosync=1, lfodiv=DIV['1/1'], wheel=0)
preset(B, 'Techno Pulse Bass', 'techno dark punchy', 'Geniş pulse ile kısa, koyu ve vurucu techno bası.',
       [O('wide', '8', 0, 100), O('sine', '8', 0, 60), None, None], amp=(0.001, 0.32, 0.15, 0.08), flt=(0.001, 0.14, 0.05, 0.08),
       mac=macros(bright=30, move=None, space=(20, 15), char=('drive', 40)),
       mode=1, cutoff=260, reso=40, envamt=45, mixdrive=45, prehpf=35, width=0, oscphase=3)
preset(B, 'Techno Rumble Sub', 'techno dark fat', 'Uzun reverb kuyruğunun altında gürleyen, koyu techno alt bası.',
       [O('sine', '8', 0, 100), O('tri', '8', 0.04, 50), None, None], amp=(0.002, 0.45, 0.0, 0.3), menv=(0.001, 0.03, 0.0, 0.05),
       mods=[('menv', 'pitch', 10)],
       mac=macros(bright=20, move=None, space=(0, 25), char=('drive', 40)),
       mode=1, cutoff=600, reso=10, envamt=20, mixdrive=55, dist=1, distdrive=30, disttone=35, distlevel=50,
       verbtype=2, verbdecay=4.0, verbmix=18, width=0, oscphase=3)
preset(B, 'House Organ Bass', 'house warm vintage', '90\'lar house kayıtlarındaki gibi drawbar orglu, kısa ve tok bas.',
       [O('organ', '8', 0, 100), O('sine', '16', 0, 40), None, None], amp=(0.002, 0.35, 0.2, 0.08), flt=(0.001, 0.25, 0.3, 0.1),
       mac=macros(bright=30, move=('wtpos', 30, 0), space=(10, 12), char=('drive', 35)),
       mode=1, wtpos=28, cutoff=1600, reso=10, envamt=25, mixdrive=30, width=0, velamp=60)
preset(B, 'Deep House Sub Pluck', 'house warm punchy', 'Yumuşak tıklamalı, sıcak deep house bas pluck\'ı.',
       [O('tri', '8', 0, 100), O('sine', '8', 0, 70), O('sq', '16', 0, 25), None], amp=(0.001, 0.4, 0.15, 0.1), flt=(0.001, 0.2, 0.15, 0.1),
       mac=macros(bright=25, move=None, space=(15, 12), char=('drive', 35)),
       mode=1, cutoff=500, reso=20, envamt=40, mixdrive=35, width=0, oscphase=3)
preset(B, 'Tech House Rubber', 'house techno punchy glide', 'Küçük bir perde düşüşüyle zıplayan, lastik gibi tech house bası.',
       [O('saw', '8', 0, 80), O('sq', '8', 0, 80), None, None], amp=(0.001, 0.3, 0.35, 0.07), flt=(0.001, 0.14, 0.1, 0.08),
       menv=(0.001, 0.08, 0.0, 0.05), mods=[('menv', 'pitch', -6)],
       mac=macros(bright=30, move=None, space=(15, 10), char=('reso', 30)),
       mode=1, legato=1, glide=0.05, filtertype=FILTER['l12'], cutoff=380, reso=45, envamt=48, mixdrive=40, width=0, oscphase=3)
preset(B, 'Trance Offbeat Bass', 'trance edm punchy', 'Vuruş arasına oturan, kısa ve parlak trance bası.',
       [O('saw', '8', 0, 100), O('saw', '8', 0.08, 80), O('sine', '8', 0, 60), None], amp=(0.001, 0.32, 0.18, 0.06), flt=(0.001, 0.15, 0.05, 0.06),
       mac=macros(bright=30, move=None, space=(15, 10), char=('drive', 35)),
       mode=1, cutoff=600, reso=25, envamt=50, mixdrive=45, prehpf=40, width=0)

# ---------------- synthwave / synth-pop / pop
preset(B, 'Synthwave Rolling Eighths', 'synthwave synthpop punchy', 'Tek tuşa basınca sekizlik oktavlarla koşan klasik synthwave bası.',
       [O('saw', '8', 0, 100), O('sq', '8', 0.05, 60), None, None], amp=(0.002, 0.25, 0.4, 0.08), flt=(0.001, 0.18, 0.2, 0.1),
       mac=macros(bright=30, move=None, space=(20, 15), char=('drive', 35)),
       mode=0, polyphony=4, cutoff=600, reso=25, envamt=40, mixdrive=35, width=20, **arp('up', '1/8', 2, 50))
preset(B, 'Synthwave Fat Saw Bass', 'synthwave fat warm mono', 'İki testere ve kare sub ile dolgun, sıcak synthwave bası.',
       [O('saw', '8', 0, 100), O('saw', '8', -0.09, 90), O('sq', '16', 0, 45), None], amp=(0.003, 0.5, 0.85, 0.12),
       flt=(0.002, 0.32, 0.35, 0.15),
       mac=macros(bright=30, move=None, space=(15, 15), char=('drive', 35)),
       mode=1, legato=1, glide=0.02, cutoff=480, reso=20, envamt=38, mixdrive=40, chorus=4, chorusmix=18, width=15)
preset(B, 'Retrowave Pluck Bass', 'synthwave punchy bright', 'Kısa ve parlak, gece sürüşü parçalarına uyan pluck bas.',
       [O('saw', '8', 0, 100), O('narrow', '8', 0, 50), None, None], amp=(0.001, 0.3, 0.3, 0.08), flt=(0.001, 0.15, 0.15, 0.08),
       mac=macros(bright=30, move=None, space=(25, 15), char=('drive', 35)),
       mode=1, cutoff=650, reso=30, envamt=48, mixdrive=30, width=10, **echo('1/8.', 25, 40, 12))
preset(B, 'Synth-Pop Sequenced Bass', 'synthpop punchy vintage', '80\'ler synth-pop sekanslarına uygun, kısa ve tok pulse bas.',
       [O('wide', '8', 0, 100), O('saw', '8', 0.06, 60), None, None], amp=(0.001, 0.25, 0.25, 0.08), flt=(0.001, 0.16, 0.1, 0.08),
       mac=macros(bright=30, move=None, space=(15, 15), char=('drive', 30)),
       mode=1, filtertype=FILTER['l12'], cutoff=550, reso=30, envamt=45, mixdrive=25, chorus=1, chorusmix=15, width=10)
preset(B, 'Pop Pluck Sub', 'pop modern punchy clean', 'Sinüs gövdesine kısa bir testere tıklaması eklenmiş modern pop bası.',
       [O('sine', '8', 0, 100), O('saw', '8', 0, 45), None, None], amp=(0.002, 0.55, 0.6, 0.1), flt=(0.001, 0.12, 0.0, 0.1),
       mac=macros(bright=25, move=None, space=(0, 10), char=('drive', 35)),
       mode=1, legato=1, glide=0.02, cutoff=300, reso=10, envamt=55, mixdrive=25, width=0, oscphase=3)

# ---------------- funk / disco / rnb / hip-hop / lo-fi
preset(B, 'Funk Slap Synth', 'funk punchy bright', 'Çok hızlı filtre zarfıyla "pop" diye açılan, slap gibi funk synth bası.',
       [O('sq', '8', 0, 100), O('saw', '8', 0, 70), None, None], amp=(0.001, 0.3, 0.5, 0.08), flt=(0.001, 0.09, 0.1, 0.08),
       mac=macros(bright=30, move=None, space=(10, 10), char=('reso', 25)),
       mode=1, legato=1, glide=0.02, filtertype=FILTER['l12'], cutoff=420, reso=38, envamt=72, velfilter=70, mixdrive=30, width=0)
preset(B, 'Disco Octave Bass', 'funk synthpop punchy', 'Tuşu basılı tutunca yukarı-aşağı oktav çalan disko bası.',
       [O('saw', '8', 0, 100), O('wide', '8', 0, 60), None, None], amp=(0.001, 0.2, 0.5, 0.06), flt=(0.001, 0.12, 0.2, 0.06),
       mac=macros(bright=30, move=None, space=(15, 10), char=('drive', 30)),
       mode=0, polyphony=4, cutoff=700, reso=25, envamt=40, mixdrive=30, width=15, **arp('updown', '1/8', 2, 45))
preset(B, 'Talkbox Funk Bass', 'funk rnb glide evolving', 'Mod zarfı vokal tablosunu her notada "uaa" diye açan, konuşan funk bası.',
       [O('vocal', '8', 0, 100), O('sine', '16', 0, 45), None, None], amp=(0.003, 0.5, 0.8, 0.1), menv=(0.02, 0.35, 0.2, 0.2),
       mods=[('menv', 'wtpos', 55)],
       mac=macros(bright=25, move=('wtpos', 30, 0), space=(10, 15), char=('drive', 30), wheel=('wtpos', 40)),
       mode=1, legato=1, glide=0.06, wtpos=95, filtertype=FILTER['l12'], cutoff=2400, reso=15, envamt=0, mixdrive=30, width=0)
preset(B, 'FM Pluck Bass', 'funk synthpop punchy bright', '80\'lerin dijital "slap" bası: 1:1 FM, hızlı sönen parlaklık.',
       [None, O('sine', '8', 0, 100), None, O('sine', '16', 0, 35)], amp=(0.001, 0.6, 0.35, 0.1),
       mac=macros(bright=0, move=None, space=(12, 12), char=('fm', 25)),
       mode=1, legato=1, glide=0.015, fmratio=FMR['1'], fm=6, fmenv=48, fmdecay=0.28, fmvel=60, fmfb=15,
       cutoff=9000, reso=0, envamt=0, mixdrive=20, width=0)
preset(B, 'FM Wood Bass', 'rnb funk warm soft', 'Ahşap gibi sıcak, hafif FM vuruşlu yuvarlak bas.',
       [None, O('sine', '8', 0, 100), None, O('tri', '8', 0, 35)], amp=(0.002, 0.9, 0.3, 0.15),
       mac=macros(bright=0, move=None, space=(10, 15), char=('fm', 20)),
       mode=1, legato=1, glide=0.03, fmratio=FMR['2'], fm=3, fmenv=25, fmdecay=0.18, fmvel=70,
       cutoff=2500, reso=0, envamt=0, mixdrive=25, width=0, analog=25)
preset(B, 'Neo-Soul Round Bass', 'rnb warm soft mono', 'Koyu filtreli, yuvarlak ve sıcak neo-soul bası.',
       [O('saw', '8', 0, 100), O('tri', '8', 0, 60), None, None], amp=(0.004, 0.6, 0.8, 0.12), flt=(0.003, 0.4, 0.35, 0.12),
       mac=macros(bright=25, move=None, space=(10, 15), char=('drive', 30)),
       mode=1, legato=1, glide=0.05, cutoff=320, reso=28, envamt=28, mixdrive=35, width=0, analog=40)
preset(B, 'Boom Bap Sub Bass', 'hiphop warm vintage', 'Sıcak, hafif kirli ve tok boom bap bası.',
       [O('sine', '8', 0, 100), O('saw', '8', 0, 30), None, None], amp=(0.003, 0.5, 0.6, 0.12), flt=(0.002, 0.5, 0.5, 0.12),
       mac=macros(bright=25, move=None, space=(0, 12), char=('drive', 40)),
       mode=1, cutoff=380, reso=10, envamt=20, mixdrive=45, width=0, analog=40, chorus=4, chorusmix=10, chorushiss=10)
preset(B, 'Lo-Fi Upright Synth', 'lofi hiphop warm soft vintage', 'Kontrbas gibi yumuşak atak ve tozlu bant hissi olan lo-fi bas.',
       [O('tri', '8', 0, 100), O('sine', '8', 0, 60), None, None], amp=(0.006, 0.7, 0.4, 0.15), flt=(0.004, 0.3, 0.4, 0.15),
       mac=macros(bright=20, move=None, space=(10, 15), char=('drive', 35)),
       mode=1, legato=1, glide=0.03, cutoff=520, reso=15, envamt=25, mixdrive=40, analog=60, width=0,
       lfopitch=4, lforate=0.6, wheel=0, lfowave=LFOW['smooth'], chorus=4, chorusmix=15, chorushiss=25)

# ---------------- rock / anatolian / chiptune / cinematic
preset(B, 'Rock Synth Bass Drive', 'rock aggressive punchy', 'Gitar amfisi gibi sürülmüş, öne çıkan rock synth bası.',
       [O('saw', '8', 0, 100), O('sq', '8', 0, 70), None, None], amp=(0.002, 0.4, 0.8, 0.1), flt=(0.002, 0.3, 0.4, 0.12),
       mac=macros(bright=30, move=None, space=(10, 10), char=('drive', 30)),
       mode=1, legato=1, glide=0.02, filtertype=FILTER['l18'], cutoff=700, reso=20, envamt=32, mixdrive=50,
       dist=1, distdrive=55, disttone=52, distlevel=42, width=0)
preset(B, 'Anadolu Fuzz Bas', 'anatolian rock warm vintage glide', '70\'lerin Anadolu rock kayıtlarını anımsatan sıcak, fuzz\'lı ve kaymalı bas.',
       [O('saw', '8', 0, 100), O('sq', '16', 0, 40), None, None], amp=(0.003, 0.5, 0.85, 0.12), flt=(0.003, 0.35, 0.5, 0.15),
       mac=macros(bright=30, move=None, space=(15, 15), char=('drive', 30)),
       mode=1, legato=1, glide=0.07, cutoff=600, reso=22, envamt=28, mixdrive=45, dist=1, distdrive=40, disttone=42,
       distlevel=45, analog=55, width=0, bend=2)
preset(B, 'Chip Pulse Bass', 'chiptune punchy bright', 'Oyun konsolu pulse dalgasıyla (%25) kuru, kısa chiptune bası.',
       [O('chip', '8', 0, 100), None, None, None], amp=(0.001, 0.25, 0.6, 0.03),
       mac=macros(bright=0, move=('wtpos', 25, 0), space=(10, 0), char=('drive', 30)),
       mode=1, wtpos=75, cutoff=20000, reso=0, envamt=0, mixdrive=0, analog=0, width=0, velamp=20)
preset(B, 'Chip Triangle Bass', 'chiptune soft clean', '4 bitlik basamaklı üçgen dalgayla yumuşak chiptune bası.',
       [O('chip', '8', 0, 100), None, None, None], amp=(0.001, 0.3, 0.9, 0.03),
       mac=macros(bright=0, move=('wtpos', 25, 0), space=(10, 0), char=('drive', 30)),
       mode=1, wtpos=0, cutoff=20000, reso=0, envamt=0, mixdrive=0, analog=0, width=0, velamp=10)
preset(B, 'Cinematic Low Pulse', 'cinematic dark evolving', 'On altılıklarla atan, gerilim sahnelerine uygun koyu bas nabzı.',
       [O('saw', '8', 0, 100), O('sine', '16', 0, 60), None, None], amp=(0.01, 0.6, 1.0, 0.4),
       mods=[('lfo2', 'cutoff', 15)],
       mac=macros(bright=25, move=('lfo1depth', 100, 70), space=(10, 30), char=('drive', 35)),
       mode=1, cutoff=320, reso=20, envamt=0, mixdrive=40, lfoamp=70, lfowave=LFOW['sq'], lfosync=1, lfodiv=DIV['1/16'],
       wheel=0, lforetrig=1, lfo2wave=LFOW['sine'], lfo2rate=0.15, verbtype=2, verbdecay=5.0, verbmix=22, width=10)
preset(B, 'Saw Drop Bass', 'edm aggressive fat', 'Süper unison testerelerle drop\'larda duvar gibi duran kalın EDM bası.',
       [O('saw', '8', 0, 100), O('saw', '8', 0.04, 80), O('sine', '16', 0, 50), None], amp=(0.003, 0.5, 1.0, 0.12),
       mac=macros(bright=30, move=('detune', 30, 0), space=(10, 12), char=('drive', 35)),
       mode=1, legato=1, glide=0.025, unicount=5, unidetune=40, width=35, cutoff=1500, reso=15, envamt=10, mixdrive=45,
       dist=1, distdrive=35, disttone=55, distlevel=42, prehpf=25)
preset(B, 'Future Bass Growl', 'edm modern aggressive', 'Tempolu LFO 2 ile her notada açılıp kapanan modern future bass bası.',
       [O('saw', '8', 0, 100), O('sq', '8', 0.07, 70), O('sine', '16', 0, 45), None], amp=(0.003, 0.5, 1.0, 0.12),
       mods=[('lfo2', 'cutoff', 28)],
       mac=macros(bright=25, move=('lfo2depth', 100, 60), space=(12, 15), char=('drive', 35)),
       mode=1, legato=1, glide=0.03, unicount=3, unidetune=30, cutoff=500, reso=30, envamt=0, mixdrive=40,
       lfo2wave=LFOW['saw'], lfo2sync=1, lfo2div=DIV['1/8'], width=25)
preset(B, 'Sync Snarl Bass', 'edm techno aggressive', 'Mod zarfının osilatör 2 akordunu süpürdüğü, hırlayan sync bas.',
       [O('saw', '8', 0, 0), O('saw', '8', 0, 100), O('sine', '16', 0, 55), None], amp=(0.002, 0.4, 0.8, 0.1),
       menv=(0.001, 0.22, 0.15, 0.1), mods=[('menv', 'p2', 30)],
       mac=macros(bright=25, move=None, space=(10, 10), char=('drive', 35), wheel=('p2', 25)),
       mode=1, legato=1, glide=0.02, sync=1, cutoff=2600, reso=10, envamt=0, mixdrive=40, width=0)
