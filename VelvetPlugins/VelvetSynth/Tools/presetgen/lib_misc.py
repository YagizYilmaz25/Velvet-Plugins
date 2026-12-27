# Plucks, brass & strings, arps / sequences, chords & stabs.
from core import preset, O, macros, fxs, echo, verb, chorus, arp, LFOW, DIV, FILTER, MODE, FMR

def merge(*ds):
    out = {}
    for d in ds:
        if d: out.update(d)
    return out

# ==================================================================== PLUCKS
PL = 'Pluck'
def pluck(name, tags, desc, oscs, *, decay=0.6, fdecay=0.26, cutoff=650, env=55, reso=20, rel=0.35, space=(25, 22), char=('drive', 30),
          move=None, mods=(), fx=None, **kw):
    preset(PL, name, tags, desc, oscs, amp=(0.001, decay, kw.pop('sus', 0.08), rel), flt=(0.001, fdecay, 0.0, 0.2), mods=list(mods),
           mac=macros(bright=30, move=move, space=space, char=char),
           **merge(dict(cutoff=cutoff, envamt=env, reso=reso, velfilter=45, polyphony=12), fx, kw))

pluck('Pop Pluck Bright', 'pop modern bright clean', 'Üç sesli unison testereyle parlak, kısa ve temiz pop pluck\'ı.',
      [O('saw', '8', 0, 100), O('saw', '8', 0.06, 70), None, None], unicount=3, unidetune=22, width=75, prehpf=150, sus=0.12,
      fx=fxs(echo('1/8', 25, 55, 15), verb('plate', 1.6, 18)))
pluck('Future Bass Pluck', 'edm pop modern bright wide', 'Başında küçük perde vuruşu olan, geniş süper testere future bass pluck\'ı.',
      [O('saw', '8', 0, 100), O('saw', '8', 0.04, 80), None, None], unicount=5, unidetune=35, width=90, prehpf=180, decay=0.45,
      menv=(0.001, 0.05, 0.0, 0.05), mods=[('menv', 'pitch', 6)], fx=fxs(echo('1/8.', 30, 50, 18), verb('hall', 2.5, 25)))
pluck('Deep House Pluck', 'house warm soft', 'Kare ve testerenin SEM filtreden geçtiği yumuşak deep house pluck\'ı.',
      [O('sq', '8', 0, 100), O('saw', '8', 0.05, 50), None, None], filtertype=FILTER['sem'], cutoff=500, env=50, decay=0.4,
      fx=fxs(chorus('II', 25), echo('1/4', 30, 35, 15), verb('room', 1.4, 18)))
pluck('Trance Gate Pluck', 'trance edm bright', 'Noktalı sekizlik yankısıyla kapı gibi kesik çalan trance pluck\'ı.',
      [O('saw', '8', 0, 100), O('saw', '8', 0.05, 80), None, None], unicount=4, unidetune=30, width=80, decay=0.36, fdecay=0.2,
      fx=fxs(echo('1/8.', 45, 55, 28), verb('hall', 2.0, 18)))
pluck('Synthwave Echo Pluck', 'synthwave bright wide', 'Neon yankısıyla notalar arasını dolduran synthwave pluck\'ı.',
      [O('saw', '8', 0, 100), O('sq', '8', 0.04, 50), None, None], decay=0.55, chorus=4, chorusmix=35,
      fx=fxs(echo('1/8.', 40, 45, 28), verb('plate', 2.0, 20)))
pluck('80s Digital Pluck', 'synthpop bright metallic vintage', '1:3 FM ile 80\'lerin dijital, camsı pluck sesi.',
      [None, O('sine', '8', 0, 100), None, O('sine', '4', 0.03, 30)], decay=0.6, cutoff=12000, env=0, reso=0, mixdrive=10,
      fmratio=FMR['3'], fm=2, fmenv=40, fmdecay=0.2, fmvel=50, char=('fm', 20), fx=fxs(chorus('II', 30), verb('plate', 1.8, 20)))
pluck('Saz Pluck', 'anatolian bright warm', 'Dar pulse ve oktav testereyle bağlama teli gibi parlak, kısa pluck.',
      [O('narrow', '8', 0, 100), O('saw', '4', 0.05, 40), None, None], filtertype=FILTER['l12'], cutoff=1800, env=40, reso=25,
      decay=1.2, fdecay=0.25, rel=0.3, bend=1, glide=0.02, fx=fxs(chorus('II', 20), verb('room', 1.4, 18)))
pluck('Bağlama Tremolo Pluck', 'anatolian bright evolving', 'Tempolu tremoloyla teli hızlı hızlı tezene vuruyormuş gibi çalan bağlama pluck\'ı.',
      [O('narrow', '8', 0, 100), O('saw', '4', 0.04, 45), None, None], filtertype=FILTER['l12'], cutoff=2000, env=35, reso=25,
      decay=1.8, fdecay=0.4, rel=0.3, lfoamp=60, lfowave=LFOW['sq'], lfosync=1, lfodiv=DIV['1/16'], lforetrig=1, wheel=0,
      move=('lfo1depth', 100, 70), fx=fxs(chorus('II', 20), verb('room', 1.6, 20)))
pluck('Kanun Sparkle Pluck', 'anatolian bright clean', 'İnce telli kanunu anımsatan parlak, kısa ve çınlayan pluck.',
      [O('saw', '4', 0, 80), O('glass', '8', 0, 100), None, None], wtpos=35, cutoff=2500, env=40, reso=15, decay=0.9, fdecay=0.2,
      fx=fxs(chorus('I', 20), verb('room', 1.8, 22)))
pluck('Drill Pluck Dark Glide', 'drill trap dark glide', 'Mono ve kaymalı, koyu reverb\'lü drill pluck\'ı.',
      [O('saw', '8', 0, 100), O('tri', '8', 0.05, 60), None, None], mode=1, legato=1, glide=0.1, cutoff=500, env=45, decay=0.7,
      fx=fxs(echo('1/8.', 30, 35, 18), verb('hall', 3.5, 30)))
pluck('Hip-Hop Soul Pluck', 'hiphop warm vintage', 'Plak örneği gibi sıcak ve tozlu soul pluck\'ı.',
      [O('tri', '8', 0, 100), O('saw', '8', 0.05, 50), None, None], cutoff=700, env=40, decay=0.5, analog=50, chorushiss=20,
      fx=fxs(chorus('vI', 30), verb('room', 1.2, 15)))
pluck('R&B Glass Pluck', 'rnb soft bright', 'Cam dalga tablosuyla yumuşak ve parlak R&B pluck\'ı.',
      [O('glass', '8', 0, 100), O('sine', '8', 0, 50), None, None], wtpos=25, cutoff=4000, env=20, reso=0, decay=0.7,
      fx=fxs(chorus('vI', 25), echo('1/4', 30, 40, 15), verb('hall', 2.8, 25)))
pluck('Ambient Drop Pluck', 'ambient soft clean', 'Su damlası gibi yumuşak, uzun yankılı sinüs pluck.',
      [O('sine', '8', 0, 100), O('tri', '4', 0, 30), None, None], cutoff=5000, env=10, reso=0, decay=0.6,
      fx=fxs(echo('1/4.', 50, 40, 30), verb('hall', 5.0, 35)))
pluck('Chip Blip Pluck', 'chiptune bright punchy', '%12,5 pulse ile kısa, kuru chiptune blip\'i.',
      [O('chip', '8', 0, 100), None, None, None], wtpos=50, cutoff=20000, env=0, reso=0, decay=0.45, rel=0.12, sus=0.35, analog=0, mixdrive=0,
      fx=fxs(echo('1/16', 20, 60, 10)))
pluck('DnB Liquid Pluck', 'dnb soft warm', 'Liquid drum & bass için yumuşak, akan yankılı pluck.',
      [O('tri', '8', 0, 100), O('saw', '8', 0.05, 40), None, None], cutoff=900, env=35, decay=0.45,
      fx=fxs(chorus('vI', 25), echo('1/8.', 35, 40, 20), verb('hall', 2.8, 25)))
pluck('Funk Wah Pluck', 'funk bright punchy', 'Bant geçiren filtrenin hızlı açıldığı "uak" diye öten funk pluck\'ı.',
      [O('saw', '8', 0, 100), O('sq', '8', 0, 50), None, None], filtertype=FILTER['bp'], cutoff=500, env=55, reso=45, decay=0.6,
      fdecay=0.22, mixdrive=45, fx=fxs(verb('room', 1.0, 12)))
pluck('Sync Pluck', 'edm techno bright aggressive', 'Mod zarfının sync\'li osilatörü süpürdüğü, keskin pluck.',
      [O('saw', '8', 0, 0), O('saw', '8', 0, 100), None, None], sync=1, menv=(0.001, 0.15, 0.0, 0.1), mods=[('menv', 'p2', 30)],
      cutoff=3000, env=20, decay=0.35, fx=fxs(echo('1/8', 30, 50, 18), verb('plate', 1.5, 15)))
pluck('Vocal Pluck', 'pop edm modern evolving', 'Her notada vokal tablosunu "ya" diye açan, kısa vokal pluck\'ı.',
      [O('vocal', '8', 0, 100), O('vocal', '8', 0.05, 60), None, None], wtpos=0, menv=(0.001, 0.2, 0.0, 0.1),
      mods=[('menv', 'wtpos', 45)], cutoff=4000, env=15, reso=0, decay=0.65, unicount=3, unidetune=20,
      fx=fxs(echo('1/8.', 30, 50, 18), verb('plate', 1.8, 20)))
pluck('Harp Pluck', 'cinematic soft clean', 'Üçgen ve yumuşak testereyle arp benzeri uzun sönen pluck.',
      [O('tri', '8', 0, 100), O('saw', '8', 0.03, 30), None, None], cutoff=1500, env=30, decay=1.6, fdecay=0.6, rel=1.0, polyphony=14,
      fx=fxs(chorus('vI', 20), verb('hall', 3.5, 30)))
pluck('Rock Muted Pluck', 'rock punchy dark', 'Avuç içiyle susturulmuş gitar gibi kısa, kalın ve kirli pluck.',
      [O('saw', '8', 0, 100), O('sq', '8', -0.05, 70), None, None], cutoff=400, env=40, decay=0.18, fdecay=0.1, rel=0.08, mixdrive=50,
      dist=1, distdrive=40, disttone=45, distlevel=45, fx=fxs(verb('room', 0.8, 10)))
pluck('Lo-Fi Toy Pluck', 'lofi chiptune soft', 'Oyuncak klavye gibi küçük, sevimli ve hafif akortsuz pluck.',
      [O('sq', '4', 0, 100), O('tri', '8', 0.12, 50), None, None], cutoff=2200, env=20, decay=0.3, analog=70, chorushiss=25,
      fx=fxs(chorus('vI', 30), verb('room', 1.0, 15)))
pluck('Glass Arp Pluck', 'ambient pop bright airy', 'PWM ve cam tablolarıyla ince, ışıltılı pluck.',
      [O('glass', '8', 0, 100), O('pwm', '8', 0.05, 50), None, None], wtpos=55, cutoff=6000, env=10, reso=0, decay=0.5,
      fx=fxs(echo('1/8.', 35, 55, 22), verb('hall', 3.0, 28)))
pluck('Techno Echo Stab Pluck', 'techno dark punchy', 'Rezonanslı ve kısa, yankısı ritmi dolduran techno pluck\'ı.',
      [O('saw', '8', 0, 100), None, None, None], cutoff=400, env=60, reso=55, decay=0.4, fdecay=0.18,
      fx=fxs(echo('1/8.', 55, 35, 30), verb('room', 1.2, 15)))

# ==================================================================== BRASS & STRINGS
BS = 'Brass & Strings'
def brass(name, tags, desc, oscs, *, fa=0.08, fd=0.6, fs=0.5, env=50, cutoff=500, amp=(0.02, 0.6, 0.9, 0.3), vib=5, vibdelay=0.5,
          space=(10, 25), move=None, mods=(), fx=None, **kw):
    preset(BS, name, tags, desc, oscs, amp=amp, flt=(fa, fd, fs, 0.3), mods=list(mods),
           mac=macros(bright=25, move=move, space=space, char=('drive', 30)),
           **merge(dict(cutoff=cutoff, envamt=env, reso=10, velfilter=50, lfopitch=vib, lforate=5.0, lfodelay=vibdelay, wheel=0,
                        polyphony=10), fx, kw))

brass('Synth Brass Swell', 'synthpop cinematic warm vintage', 'Parlaklığı sesten sonra gelen, yavaş kabaran gerçekçi synth brass.',
      [O('saw', '8', 0, 100), O('saw', '8', -0.07, 95), None, None], fa=0.25, fd=0.8, env=55, amp=(0.06, 0.6, 0.9, 0.35),
      fx=fxs(chorus('I', 25), verb('hall', 2.8, 25)))
brass('Brass Stab Punch', 'funk synthpop punchy bright', 'Kısa, vurucu ve parlak brass stab\'ı.',
      [O('saw', '8', 0, 100), O('saw', '8', 0.08, 90), None, None], fa=0.01, fd=0.25, fs=0.3, env=55, amp=(0.005, 0.3, 0.6, 0.15),
      unicount=3, unidetune=20, vib=0, fx=fxs(verb('room', 1.2, 15)))
brass('Synthwave Power Brass', 'synthwave fat bright wide', 'Dört sesli unison ve chorus ile duvar gibi synthwave brass\'ı.',
      [O('saw', '8', 0, 100), O('sq', '8', 0.05, 60), None, None], fa=0.05, fd=0.5, env=50, unicount=4, unidetune=25, width=80,
      fx=fxs(chorus('vI', 35), verb('plate', 2.5, 22)))
brass('Soft Horn Section', 'rnb soft warm', 'SEM filtreli, yavaş ataklı ve yumuşak korno bölümü.',
      [O('saw', '8', 0, 80), O('tri', '8', 0.04, 100), None, None], fa=0.12, fd=0.7, env=40, cutoff=450, amp=(0.08, 0.6, 0.9, 0.4),
      filtertype=FILTER['sem'], fx=fxs(chorus('vI', 20), verb('hall', 2.5, 22)))
brass('Cinematic Low Brass', 'cinematic dark fat aggressive', 'Alçak oktavda, sürülmüş ve kalın sinematik bakır nefesli.',
      [O('saw', '16', 0, 100), O('saw', '8', 0.05, 80), O('sq', '32', 0, 30), None], fa=0.2, fd=1.0, env=45, cutoff=260,
      amp=(0.1, 0.8, 0.9, 0.8), mixdrive=50, vib=0, fx=fxs(verb('hall', 5.0, 35)))
brass('String Machine Classic', 'synthpop vintage warm wide', '70\'lerin string machine\'i gibi ensemble chorus\'lu yaylılar.',
      [O('saw', '8', 0, 100), O('saw', '4', 0.03, 60), None, None], fa=0.3, env=0, cutoff=3500, amp=(0.3, 1.0, 1.0, 1.2), prehpf=250,
      vib=0, filtertype=FILTER['l12'], fx=fxs(chorus('vIII', 70), verb('hall', 3.0, 25)))
brass('Cinematic Strings Swell', 'cinematic warm wide evolving', 'Beş sesli unison ve gecikmeli vibratoyla yavaşça büyüyen film yaylıları.',
      [O('saw', '8', 0, 100), O('saw', '8', 0.05, 80), None, None], fa=1.2, fd=2.0, fs=0.7, env=30, cutoff=900,
      amp=(1.0, 1.0, 0.9, 1.8), unicount=5, unidetune=25, width=90, vib=4, vibdelay=0.8, polyphony=12,
      fx=fxs(chorus('vI', 30), verb('hall', 5.0, 35)))
brass('Pizzicato Synth', 'cinematic soft punchy', 'Kısa ve yumuşak, parmakla çekilmiş yaylı (pizzicato) benzeri ses.',
      [O('saw', '8', 0, 100), O('tri', '8', 0.04, 60), None, None], fa=0.001, fd=0.16, fs=0.0, env=45, cutoff=700,
      amp=(0.001, 0.55, 0.0, 0.35), vib=0, polyphony=12, fx=fxs(verb('hall', 2.6, 32)))
brass('Staccato Strings', 'cinematic punchy bright', 'Kısa, kesik ve parlak staccato yaylılar.',
      [O('saw', '8', 0, 100), O('saw', '8', -0.06, 80), None, None], fa=0.01, fd=0.2, fs=0.5, env=30, cutoff=1500,
      amp=(0.01, 0.15, 0.6, 0.12), unicount=3, unidetune=20, vib=0, fx=fxs(verb('room', 1.6, 22)))
brass('Disco Strings Glide', 'funk synthpop bright', 'Her notada aşağıdan kayarak gelen, disko yaylıları gibi parlak ses.',
      [O('saw', '8', 0, 100), O('saw', '4', 0.05, 40), None, None], fa=0.05, env=20, cutoff=3000, amp=(0.04, 0.6, 0.9, 0.5),
      menv=(0.001, 0.18, 0.0, 0.1), mods=[('menv', 'pitch', -8)], vib=4, fx=fxs(chorus('III', 35), verb('plate', 2.0, 20)))
brass('R&B Silk Strings', 'rnb soft warm wide', 'SEM filtreli, ipek gibi yumuşak R&B yaylıları.',
      [O('saw', '8', 0, 80), O('tri', '8', 0.05, 100), None, None], fa=0.6, env=15, cutoff=1400, amp=(0.5, 1.0, 0.9, 1.5),
      filtertype=FILTER['sem'], vib=3, polyphony=12, fx=fxs(chorus('vIII', 40), verb('hall', 3.5, 28)))
brass('Hip-Hop Brass Hit', 'hiphop punchy fat vintage', 'Orkestra kesiti gibi kısa, kalın ve tozlu brass vuruşu.',
      [O('saw', '8', 0, 100), O('saw', '16', 0.05, 60), O('sq', '8', 0, 40), None], fa=0.01, fd=0.3, fs=0.2, env=55,
      amp=(0.005, 0.4, 0.2, 0.3), mixdrive=45, dist=1, distdrive=25, disttone=45, distlevel=46, vib=0, analog=50,
      fx=fxs(verb('hall', 2.0, 22)))
brass('Trap Dark Strings', 'trap drill dark wide', 'Koyu, uzun kuyruklu ve geniş trap yaylıları.',
      [O('saw', '8', 0, 100), O('saw', '8', 0.07, 80), None, None], fa=0.5, env=10, cutoff=800, amp=(0.4, 1.0, 0.9, 2.0),
      unicount=3, unidetune=22, width=90, vib=3, fx=fxs(verb('hall', 5.0, 35)))
brass('Anadolu Yaylıları', 'anatolian cinematic warm', 'Gecikmeli, hızlı vibratoyla Anadolu film müziklerindeki yaylı grubu.',
      [O('saw', '8', 0, 100), O('wide', '8', 0.05, 60), None, None], fa=0.2, env=20, cutoff=1500, amp=(0.15, 1.0, 0.9, 1.0),
      vib=9, vibdelay=0.4, unicount=3, unidetune=18, width=80, glide=0.04, fx=fxs(chorus('vI', 25), verb('hall', 3.5, 28)))
brass('Lo-Fi String Tape', 'lofi warm vintage soft', 'Bant gibi yalpalayan, tozlu ve sıcak yaylılar.',
      [O('saw', '8', 0, 100), O('tri', '8', 0.05, 60), None, None], fa=0.4, env=10, cutoff=1300, amp=(0.4, 1.0, 0.9, 1.2), analog=70,
      vib=6, vibdelay=0.0, lforate=0.6, lfowave=LFOW['smooth'], chorushiss=40, fx=fxs(chorus('vI', 40), verb('room', 2.0, 25)))
brass('Trance Strings Airy', 'trance edm airy wide bright', 'Ön HPF ile incelmiş, havalı ve geniş trance yaylıları.',
      [O('saw', '8', 0, 100), O('saw', '8', 0.04, 90), None, None], fa=0.3, env=10, cutoff=4500, amp=(0.25, 1.0, 0.9, 1.2),
      unicount=6, unidetune=30, width=100, prehpf=350, vib=0, fx=fxs(echo('1/8.', 30, 50, 12), verb('hall', 4.0, 30)))
brass('Wavetable Bowed Strings', 'cinematic evolving warm', 'Analog dalga tablosunun yay sürtünmesi gibi yavaşça açıldığı yaylılar.',
      [O('analog', '8', 0, 100), O('analog', '8', 0.06, 80), None, None], fa=0.3, env=0, cutoff=4000, amp=(0.5, 1.0, 0.9, 1.5),
      wtpos=30, menv=(0.8, 1.5, 0.5, 1.0), mods=[('menv', 'wtpos', 30)], vib=4, vibdelay=0.6, filtertype=FILTER['sem'],
      fx=fxs(chorus('vI', 30), verb('hall', 4.0, 30)))
brass('Brass Ensemble Wide', 'synthpop cinematic wide fat', 'Altı sesli unison ile geniş ve dolgun brass topluluğu.',
      [O('saw', '8', 0, 100), O('saw', '4', 0.03, 35), None, None], fa=0.1, env=45, unicount=6, unidetune=28, width=95,
      fx=fxs(chorus('II', 25), verb('hall', 3.0, 28)))

# ==================================================================== ARPS & SEQUENCES (hold a chord)
AR = 'Arp'
def arpp(name, tags, desc, oscs, a, *, decay=0.25, fdecay=0.15, cutoff=900, env=45, reso=20, space=(25, 20), move=None, mods=(), fx=None, **kw):
    preset(AR, name, tags, desc, oscs, amp=(0.001, decay, 0.0, 0.15), flt=(0.001, fdecay, 0.0, 0.1), mods=list(mods),
           mac=macros(bright=30, move=move, space=space, char=('drive', 30)),
           **merge(dict(cutoff=cutoff, envamt=env, reso=reso, polyphony=8), a, fx, kw))

arpp('Synthwave Night Arp', 'synthwave bright', 'İki oktava yayılan on altılık testere arpeji, noktalı yankıyla.',
     [O('saw', '8', 0, 100), O('sq', '8', 0.05, 50), None, None], arp('up', '1/16', 2, 55), fx=fxs(chorus('vI', 30), echo('1/8.', 35, 45, 22), verb('plate', 2.0, 18)))
arpp('80s Bass Sequence', 'synthpop synthwave punchy dark', 'Bas oktavında yukarı-aşağı koşan 80\'ler sekans bası.',
     [O('saw', '8', 0, 100), O('wide', '8', 0.04, 60), None, None], arp('updown', '1/16', 1, 50), cutoff=500, env=50, transpose=-12,
     fx=fxs(verb('room', 1.2, 12)))
arpp('Trance Gate Arp', 'trance edm bright wide', 'Üç oktava yayılan süper testere arpeji: kesik ve parlak.',
     [O('saw', '8', 0, 100), O('saw', '8', 0.04, 80), None, None], arp('up', '1/16', 3, 40), unicount=4, unidetune=30, width=85,
     cutoff=1200, fx=fxs(echo('1/8.', 40, 55, 25), verb('hall', 2.5, 22)))
arpp('Progressive Bounce Arp', 'house trance bright', 'Kare ve testereyle zıplayan progressive house arpeji.',
     [O('sq', '8', 0, 100), O('saw', '8', 0.05, 60), None, None], arp('updown', '1/16', 2, 50), filtertype=FILTER['l12'],
     fx=fxs(echo('1/8', 30, 50, 18), verb('plate', 1.8, 15)))
arpp('Techno Hypnotic Sequence', 'techno dark evolving', 'Basılış sırasıyla dönen, LFO ile filtresi yavaşça açılan hipnotik sekans.',
     [O('saw', '8', 0, 100), None, None, None], arp('played', '1/16', 1, 45), cutoff=350, env=55, reso=60, lfofilter=25, lforate=0.08,
     wheel=0, move=('lfo1depth', 100, 60), fx=fxs(echo('1/8.', 45, 35, 25), verb('room', 1.4, 15)))
arpp('Ambient Glass Arp', 'ambient bright airy', 'Cam tablosuyla üç oktava yayılan, uzun yankılı sekizlik arpej.',
     [O('glass', '8', 0, 100), O('sine', '4', 0, 30), None, None], arp('up', '1/8', 3, 70), wtpos=40, cutoff=8000, env=0, reso=0,
     decay=0.8, fx=fxs(echo('1/4.', 50, 45, 30), verb('hall', 5.0, 35)))
arpp('Chip Arp Fast', 'chiptune bright', 'Otuz ikilik hızla akor çalan klasik oyun konsolu arpeji.',
     [O('chip', '8', 0, 100), None, None, None], arp('up', '1/32', 2, 85), wtpos=75, cutoff=20000, env=0, reso=0, decay=0.15,
     analog=0, mixdrive=0, space=(10, 0))
arpp('Chip Arp Triplet', 'chiptune bright punchy', 'Triole ve rastgele sırayla zıplayan chiptune arpeji.',
     [O('chip', '8', 0, 100), O('chip', '4', 0, 25), None, None], arp('random', '1/16T', 2, 60), wtpos=50, cutoff=20000, env=0,
     reso=0, decay=0.2, analog=0, mixdrive=0, space=(15, 0))
arpp('Lo-Fi Dreamy Arp', 'lofi soft warm vintage', 'Yumuşak üçgen ve bant hışırtısıyla rüya gibi sekizlik arpej.',
     [O('tri', '8', 0, 100), O('sine', '4', 0.06, 35), None, None], arp('updown', '1/8', 2, 70), cutoff=2000, env=15, reso=0, decay=0.6,
     analog=60, chorushiss=25, fx=fxs(chorus('vI', 35), echo('1/4', 30, 35, 18), verb('room', 1.8, 22)))
arpp('Cinematic Pulse Sequence', 'cinematic dark punchy', 'Gerilim sahneleri için tek oktavda, basılış sırasıyla atan koyu sekans.',
     [O('saw', '8', 0, 100), O('sq', '16', 0, 50), None, None], arp('played', '1/16', 1, 50), cutoff=400, env=40, decay=0.2,
     fx=fxs(echo('1/8.', 35, 35, 20), verb('hall', 4.0, 25)))
arpp('Trap Bell Arp', 'trap bright metallic', 'Triole akan, FM zilli trap arpeji.',
     [None, O('sine', '8', 0, 100), None, None], arp('up', '1/16T', 2, 60), fmratio=FMR['3.5'], fm=4, fmenv=35, fmdecay=0.3, fmvel=40,
     cutoff=12000, env=0, reso=0, decay=0.5, fx=fxs(echo('1/8', 25, 45, 12), verb('hall', 3.0, 25)))
arpp('Neo-Soul Sparkle Arp', 'rnb soft warm', 'Tine elektrik piyanoyla çalan yumuşak sekizlik arpej.',
     [None, O('sine', '8', 0, 100), None, O('sine', '8', 0.04, 45)], arp('updown', '1/8', 2, 75), fmratio=FMR['1'], fm=5, fmenv=25,
     fmdecay=0.8, fm2ratio=FMR['14'], fm2env=14, fm2decay=0.15, fmvel=60, cutoff=10000, env=0, reso=0, decay=1.5,
     fx=fxs(chorus('vI', 25), verb('room', 1.6, 18)))
arpp('House Organ Arp', 'house bright vintage', 'Drawbar orgla yukarı-aşağı çalan house arpeji.',
     [O('organ', '8', 0, 100), None, None, None], arp('updown', '1/8', 2, 50), wtpos=45, cutoff=8000, env=0, reso=0, decay=0.4,
     fx=fxs(verb('room', 1.4, 18)))
arpp('EDM Pluck Arp', 'edm bright wide modern', 'Süper testere pluck\'ıyla iki oktav koşan EDM arpeji.',
     [O('saw', '8', 0, 100), O('saw', '8', 0.05, 80), None, None], arp('up', '1/16', 2, 50), unicount=5, unidetune=30, width=90,
     prehpf=150, fx=fxs(echo('1/8.', 35, 55, 20), verb('hall', 2.5, 22)))
arpp('DnB Liquid Arp', 'dnb soft warm', 'Liquid drum & bass için yumuşak, yankılı on altılık arpej.',
     [O('tri', '8', 0, 100), O('saw', '8', 0.05, 40), None, None], arp('updown', '1/16', 2, 55), cutoff=1100, env=30, decay=0.3,
     fx=fxs(chorus('vI', 25), echo('1/8.', 40, 40, 22), verb('hall', 2.8, 22)))
arpp('Funk Disco Arp', 'funk synthpop bright punchy', 'Sekizliklerle oktav atlayan parlak funk arpeji.',
     [O('wide', '8', 0, 100), O('saw', '8', 0.04, 60), None, None], arp('updown', '1/8', 2, 50), cutoff=1200, env=40,
     fx=fxs(chorus('II', 25), verb('room', 1.2, 12)))
arpp('Random S&H Sequence', 'techno cinematic metallic evolving', 'Rastgele sırayla çalan notaların filtresini S&H LFO\'nun zıplattığı sekans.',
     [O('sq', '8', 0, 100), O('saw', '8', 0.05, 50), None, None], arp('random', '1/16', 2, 50), cutoff=700, env=30, reso=55,
     lfofilter=30, lfowave=LFOW['sh'], lfosync=1, lfodiv=DIV['1/16'], wheel=0, move=('lfo1depth', 100, 60),
     fx=fxs(echo('1/8.', 40, 40, 20), verb('room', 1.4, 15)))
arpp('Kanun Arp Cascade', 'anatolian bright', 'Yukarıdan aşağı otuz ikiliklerle dökülen, kanun gibi parlak arpej.',
     [O('saw', '4', 0, 80), O('glass', '8', 0, 100), None, None], arp('down', '1/32', 2, 70), wtpos=35, cutoff=2500, env=35, reso=15,
     decay=0.5, fx=fxs(chorus('I', 20), verb('hall', 2.5, 22)))
arpp('Synth-Pop Pulse Arp', 'synthpop vintage bright', '80\'ler synth-pop\'u gibi sekizlik pulse arpeji.',
     [O('wide', '8', 0, 100), O('sq', '4', 0.05, 30), None, None], arp('up', '1/8', 2, 55), filtertype=FILTER['l12'], cutoff=1000,
     fx=fxs(chorus('I', 35), echo('1/8.', 30, 50, 15), verb('plate', 1.8, 15)))
arpp('Rock Arp Drive', 'rock aggressive punchy', 'Drive pedalından geçen, gitar riff\'i gibi sekizlik arpej.',
     [O('saw', '8', 0, 100), O('sq', '8', -0.05, 70), None, None], arp('updown', '1/8', 1, 60), cutoff=1000, env=35, mixdrive=45,
     dist=1, distdrive=45, disttone=50, distlevel=44, fx=fxs(verb('room', 1.0, 12)))

# ==================================================================== CHORDS & STABS
CH = 'Chords'
def stab(name, tags, desc, oscs, *, decay=0.5, fdecay=0.24, sus=0.15, cutoff=750, env=45, reso=15, rel=0.25, space=(25, 25), move=None,
         mods=(), fx=None, **kw):
    preset(CH, name, tags, desc, oscs, amp=(0.001, decay, sus, rel), flt=(0.001, fdecay, 0.1, 0.2), mods=list(mods),
           mac=macros(bright=30, move=move, space=space, char=('drive', 30)),
           **merge(dict(cutoff=cutoff, envamt=env, reso=reso, polyphony=10), fx, kw))

stab('Classic House Stab', 'house warm punchy vintage', '90\'lar house\'unun SEM filtreli, kısa ve sıcak akor stab\'ı.',
     [O('saw', '8', 0, 100), O('sq', '8', 0.05, 70), None, None], filtertype=FILTER['sem'], cutoff=900, fx=fxs(verb('room', 1.4, 20)))
stab('Rave Stab 90s', 'techno edm aggressive bright', 'Başında perde düşüşü olan, unison\'lı 90\'lar rave stab\'ı.',
     [O('saw', '8', 0, 100), O('saw', '8', 0.1, 90), O('sq', '4', 0, 40), None], unicount=5, unidetune=40, width=80, decay=0.4,
     menv=(0.001, 0.08, 0.0, 0.05), mods=[('menv', 'pitch', 10)], cutoff=1200, mixdrive=45, fx=fxs(verb('hall', 2.0, 20)))
stab('Dub Techno Chord', 'techno house dark evolving', 'Koyu yankısı uzun süren, dub techno akor stab\'ı.',
     [O('saw', '8', 0, 100), O('sq', '8', 0.06, 60), None, None], cutoff=450, env=40, reso=25, decay=0.3,
     fx=fxs(echo('1/8.', 70, 25, 40), verb('hall', 4.0, 25)))
stab('Future Bass Saw Chord', 'edm pop modern wide evolving', 'Tempolu LFO 2 ile her akorda nefes alan, geniş future bass akorları.',
     [O('saw', '8', 0, 100), O('saw', '8', 0.05, 80), None, None], decay=1.5, sus=0.8, rel=0.4, cutoff=2500, env=15, unicount=5,
     unidetune=35, width=95, lfo2wave=LFOW['saw'], lfo2sync=1, lfo2div=DIV['1/8'], mods=[('lfo2', 'amp', 35), ('lfo2', 'cutoff', 12)],
     move=('lfo2depth', 100, 60), fx=fxs(verb('hall', 2.5, 22)))
stab('Future Bass Vocal Chord', 'edm pop modern evolving', 'Vokal tablosu tempolu LFO ile ağız açıp kapatan future bass akorları.',
     [O('vocal', '8', 0, 100), O('vocal', '8', 0.06, 70), None, None], decay=1.5, sus=0.8, rel=0.4, cutoff=5000, env=0, reso=0,
     unicount=3, unidetune=25, width=90, lfo2wave=LFOW['tri'], lfo2sync=1, lfo2div=DIV['1/8'], mods=[('lfo2', 'wtpos', 35)],
     move=('lfo2depth', 100, 60), wtpos=20, fx=fxs(verb('hall', 2.5, 22)))
stab('Trance Stab Super', 'trance edm bright wide', 'Yedi sesli süper testereyle parlak, kısa trance stab\'ı.',
     [O('saw', '8', 0, 100), O('saw', '8', 0.03, 85), None, None], unicount=7, unidetune=42, width=95, cutoff=1500, decay=0.3,
     fx=fxs(echo('1/8.', 35, 50, 18), verb('hall', 2.5, 22)))
stab('Big Room Stab', 'edm aggressive fat bright', 'Oktav katmanlı ve drive\'lı, festival drop\'u stab\'ı.',
     [O('saw', '8', 0, 100), O('saw', '4', 0.04, 60), O('sq', '8', 0, 40), None], unicount=6, unidetune=38, width=85, cutoff=1800,
     decay=0.25, dist=1, distdrive=30, disttone=60, distlevel=45, fx=fxs(verb('hall', 2.0, 20)))
stab('Disco Chord Stab', 'funk synthpop bright punchy', 'Pulse ve testereyle parlak, chorus\'lu disko akor stab\'ı.',
     [O('wide', '8', 0, 100), O('saw', '8', 0.05, 60), None, None], cutoff=1200, decay=0.3, fx=fxs(chorus('III', 35), verb('plate', 1.6, 18)))
stab('Synthwave Chord Stab', 'synthwave warm vintage', '80\'ler chorus\'lu, sıcak synthwave akor stab\'ı.',
     [O('saw', '8', 0, 100), O('saw', '8', -0.08, 90), None, None], cutoff=900, decay=0.45, fx=fxs(chorus('vI', 40), echo('1/8.', 30, 45, 15), verb('plate', 2.0, 20)))
stab('Pop Chord Pluck Wide', 'pop modern wide clean', 'Geniş ve temiz, modern pop nakaratları için akor pluck\'ı.',
     [O('saw', '8', 0, 100), O('tri', '8', 0.04, 60), None, None], unicount=4, unidetune=25, width=90, prehpf=200, cutoff=1500, decay=0.5,
     fx=fxs(echo('1/8', 25, 55, 12), verb('plate', 1.8, 18)))
stab('Lo-Fi Jazz Chord', 'lofi hiphop warm soft vintage', 'Yumuşak üçgen ve sinüsle tozlu, caz akoru gibi lo-fi stab.',
     [O('tri', '8', 0, 100), O('sine', '8', 0.05, 60), None, None], cutoff=1500, env=20, reso=0, decay=1.0, sus=0.3, rel=0.4,
     analog=60, chorushiss=30, fx=fxs(chorus('vI', 30), verb('room', 1.5, 20)))
stab('Hip-Hop Soul Chord', 'hiphop warm vintage punchy', 'Plaktan kesilmiş gibi sıcak ve kirli soul akoru.',
     [O('saw', '8', 0, 100), O('tri', '8', 0.04, 70), None, None], cutoff=800, env=35, decay=0.6, sus=0.2, mixdrive=40, analog=50,
     chorushiss=20, fx=fxs(chorus('vI', 25), verb('room', 1.2, 15)))
stab('Trap Dark Chord', 'trap drill dark', 'Koyu FM tınılı, uzun reverb\'lü trap akoru.',
     [O('tri', '8', 0, 60), O('sine', '8', 0, 100), None, None], fmratio=FMR['2'], fm=4, fmenv=20, fmdecay=0.4, cutoff=1500, env=10,
     reso=0, decay=1.5, sus=0.2, rel=1.0, fx=fxs(echo('1/4', 30, 30, 12), verb('hall', 4.0, 30)))
stab('Dubstep Chord Growl', 'dubstep aggressive dark', 'FM ve drive ile hırlayan dubstep akor vuruşu.',
     [O('saw', '8', 0, 100), O('saw', '8', 0.1, 90), None, None], fm=15, fmmode=1, unicount=3, unidetune=30, cutoff=1200, env=30,
     decay=0.5, dist=1, distdrive=50, disttone=50, distlevel=42, fx=fxs(verb('hall', 2.0, 18)))
stab('Rock Power Chord Synth', 'rock aggressive fat', 'Beşli aralıklı iki testereyle tek tuşta "power chord" çalan, sürülmüş synth.',
     [O('saw', '8', 0, 100), O('saw', '8', 7.0, 85), O('saw', '16', 0, 50), None], cutoff=2000, env=20, decay=1.2, sus=0.7, rel=0.3,
     mixdrive=50, dist=1, distdrive=55, disttone=50, distlevel=42, fx=fxs(verb('room', 1.2, 15)))
stab('Chip Chord', 'chiptune bright punchy', 'Oyun konsolu kare dalgasıyla kısa akor vuruşu.',
     [O('chip', '8', 0, 100), O('chip', '4', 0, 30), None, None], wtpos=100, cutoff=20000, env=0, reso=0, decay=0.25, analog=0,
     mixdrive=0, space=(15, 0))
stab('UK Garage Organ Chord', 'house punchy warm', 'Garaj house\'unun kısa, swing\'li org akorları.',
     [O('organ', '8', 0, 100), O('sine', '4', 0, 30), None, None], wtpos=35, cutoff=6000, env=0, reso=0, decay=0.4, sus=0.25, prehpf=150,
     fx=fxs(verb('room', 1.2, 18)))
stab('Neo-Soul Stab', 'rnb warm soft', 'SEM filtreli, yumuşak ve sıcak neo-soul akor vuruşu.',
     [O('tri', '8', 0, 100), O('saw', '8', 0.04, 50), None, None], filtertype=FILTER['sem'], cutoff=1000, env=30, decay=0.7, sus=0.2,
     rel=0.4, fx=fxs(chorus('vIII', 35), verb('room', 1.6, 18)))
