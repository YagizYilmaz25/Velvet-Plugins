# Pads (category "Pad") and atmospheres / textures (category "Atmosphere").
from core import preset, O, macros, fxs, echo, verb, chorus, arp, LFOW, DIV, FILTER, MODE, FMR

P = 'Pad'
A = 'Atmosphere'

def pad(name, tags, desc, oscs, *, cat=P, amp=(0.6, 1.0, 0.9, 1.8), flt=(0.6, 1.5, 0.6, 1.5), cutoff=1500, reso=15, env=20,
        move=None, space=(20, 30), char=('drive', 30), bright=25, wheel=('cutoff', 25), mods=(), **kw):
    kw.setdefault('polyphony', 12)
    kw.setdefault('wheel', 0)
    preset(cat, name, tags, desc, oscs, amp=amp, flt=flt, mods=list(mods),
           mac=macros(bright=bright, move=move, space=space, char=char, wheel=wheel),
           cutoff=cutoff, reso=reso, envamt=env, **kw)

# ---- warm / analog / vintage
pad('Warm Analog Pad', 'synthwave synthpop warm vintage wide', 'İki akortsuz testere ve 80\'ler chorus\'uyla sıcak, klasik analog pad.',
    [O('saw', '8', 0, 100), O('saw', '8', -0.1, 90), None, None], cutoff=1200, env=18, analog=50, lfofilter=6, lforate=0.3,
    move=('lfo1depth', 100, 50), **fxs(chorus('vI', 60), verb('hall', 3.5, 28)))
pad('80s Poly Pad', 'synthpop vintage warm', 'Testere ve PWM kare ile yoğun, chorus\'lu 80\'ler poly pad\'i.',
    [O('saw', '8', 0, 90), O('sq', '8', 0.05, 80), None, None], cutoff=1600, env=25, lfopw=35, lforate=0.6,
    move=('lfo1depth', 100, 60), **fxs(chorus('I', 55), verb('plate', 3.0, 25)))
pad('Synthwave Chrome Pad', 'synthwave bright wide', 'Süper unison testerelerle parlayan, yavaş kabaran synthwave pad\'i.',
    [O('saw', '8', 0, 100), O('saw', '4', 0.04, 40), None, None], flt=(1.2, 2.0, 0.7, 1.5), cutoff=900, env=40,
    unicount=4, unidetune=28, width=85, **fxs(chorus('vII', 40), echo('1/4.', 35, 40, 15), verb('hall', 4.0, 30)))
pad('R&B Velvet Pad', 'rnb dark soft warm wide', 'Üçgen ve testerenin SEM filtreden geçtiği koyu, kadife gibi pad.',
    [O('tri', '8', 0, 100), O('saw', '8', 0.06, 60), O('sine', '16', 0, 30), None], cutoff=900, reso=10, env=15, filtertype=FILTER['sem'],
    **fxs(chorus('vIII', 50), verb('hall', 3.5, 30)))
pad('Lo-Fi Warble Pad', 'lofi warm vintage soft', 'Bant gibi yalpalayan akorduyla tozlu, sıcak lo-fi pad.',
    [O('tri', '8', 0, 100), O('saw', '8', 0.07, 50), None, None], cutoff=1100, env=10, analog=75, lfopitch=7, lforate=0.55,
    lfowave=LFOW['smooth'], move=('lfo1depth', 100, 60), chorushiss=35, **fxs(chorus('vI', 45), verb('room', 2.0, 25)))
pad('Soft Sine Pad', 'ambient lofi soft clean', 'Sinüs ve oktav sinüsle saf, yumuşak ve sakin pad.',
    [O('sine', '8', 0, 100), O('sine', '4', 0.03, 45), O('tri', '16', 0, 30), None], cutoff=4000, reso=0, env=0,
    amp=(0.8, 1.0, 0.95, 2.2), **fxs(chorus('vI', 30), verb('hall', 4.5, 35)))
pad('Hollow Square Pad', 'synthpop dark soft', 'SEM filtrenin oyuk (notch) ayarıyla içi boş, havadar kare pad.',
    [O('sq', '8', 0, 100), O('sq', '8', 0.09, 80), None, None], cutoff=1400, reso=40, env=0, filtertype=FILTER['sem'], filtermorph=50,
    lfo2wave=LFOW['sine'], lfo2rate=0.2, mods=[('lfo2', 'morph', 15)], move=('lfo2depth', 100, 60), **fxs(chorus('II', 40), verb('plate', 3.0, 25)))
pad('Slow Bloom Pad', 'cinematic ambient evolving warm', 'Filtresi üç saniyede çiçek gibi açılan, yavaş kabaran pad.',
    [O('saw', '8', 0, 100), O('shark', '8', -0.08, 80), None, None], amp=(1.8, 2.0, 0.9, 3.0), flt=(3.0, 3.0, 0.6, 3.0),
    cutoff=350, env=55, **fxs(chorus('vI', 40), verb('hall', 6.0, 35)))

# ---- airy / modern / edm
pad('Airy Noise Pad', 'ambient pop airy wide', 'Testere gövdesinin üstünde ince bir nefes gürültüsü olan havalı pad.',
    [O('saw', '8', 0, 100), O('saw', '8', 0.08, 70), None, None], cutoff=2200, env=10, noise=35, noisecolor=1, noisetone=55,
    prehpf=220, unicount=3, unidetune=25, width=90, char=('noise', 30), **fxs(chorus('vII', 35), verb('hall', 4.0, 32)))
pad('Modern Pop Air Pad', 'pop modern airy bright wide', 'Altı sesli süper unison ve ön HPF ile ince, parlak modern pop pad\'i.',
    [O('saw', '8', 0, 100), O('saw', '8', 0.03, 70), None, None], cutoff=5000, reso=5, env=0, unicount=6, unidetune=30, width=95,
    prehpf=320, amp=(0.4, 1.0, 0.9, 1.5), **fxs(verb('hall', 3.0, 28)))
pad('Trance Euphoria Pad', 'trance edm wide bright', 'Yedi sesli süper testerenin yavaş filtre süpürmesiyle yükseldiği trance pad\'i.',
    [O('saw', '8', 0, 100), O('saw', '8', 0.05, 90), None, None], cutoff=1800, reso=15, env=10, unicount=7, unidetune=48, width=100,
    lfofilter=12, lforate=0.12, lfowave=LFOW['sine'], prehpf=150, move=('lfo1depth', 100, 60), **fxs(echo('1/8.', 30, 45, 12), verb('hall', 5.0, 30)))
pad('Wide Detune Pad', 'edm modern wide fat', 'Sekiz sesli, çok açık unison ile hoparlörlerin dışına taşan dev pad.',
    [O('saw', '8', 0, 100), O('saw', '4', 0.02, 50), None, None], cutoff=3000, env=0, unicount=8, unidetune=62, uniblend=85, width=100,
    prehpf=200, amp=(0.3, 1.0, 0.9, 1.4), **fxs(verb('hall', 3.0, 22)))
pad('Filter Sweep Pad', 'edm house evolving bright', 'Bir ölçülük LFO ile ritmik olarak açılıp kapanan rezonanslı pad.',
    [O('saw', '8', 0, 100), O('saw', '8', 0.09, 90), None, None], cutoff=700, reso=40, env=0, lfofilter=35, lfosync=1,
    lfodiv=DIV['1/1'], lfowave=LFOW['tri'], lforetrig=1, move=('lfo1depth', 100, 70), unicount=3, unidetune=25,
    **fxs(chorus('II', 30), verb('plate', 3.0, 25)))
pad('Rock Synth Pad Bright', 'rock bright fat', 'Gitarların arkasında duran, hafif sürülmüş parlak synth pad\'i.',
    [O('saw', '8', 0, 100), O('saw', '8', -0.07, 90), O('sq', '4', 0, 30), None], amp=(0.25, 1.0, 0.9, 1.0), cutoff=2600, env=10,
    prehpf=300, mixdrive=45, dist=1, distdrive=25, disttone=50, distlevel=48, **fxs(chorus('I', 30), verb('hall', 2.5, 20)))

# ---- dark / cinematic / choir
pad('Dark Cinematic Pad', 'cinematic dark wide', 'Alçak testere ve karenin koyu SEM filtreden geçtiği karanlık sinema pad\'i.',
    [O('saw', '16', 0, 100), O('sq', '8', 0.07, 70), None, None], amp=(1.5, 2.0, 0.9, 3.0), cutoff=600, reso=20, env=20,
    filtertype=FILTER['sem'], lfo2wave=LFOW['smooth'], lfo2rate=0.15, mods=[('lfo2', 'cutoff', 10)], move=('lfo2depth', 100, 60),
    **fxs(verb('hall', 7.0, 38)))
pad('Vocal Choir Pad', 'cinematic ambient airy wide', 'Vokal dalga tablosu "a" ile "e" arasında yavaşça gezen insan korosu benzeri pad.',
    [O('vocal', '8', 0, 100), O('vocal', '8', 0.08, 80), None, None], cutoff=3500, reso=0, env=0, wtpos=12, unicount=4, unidetune=20,
    width=90, lfo2wave=LFOW['sine'], lfo2rate=0.18, mods=[('lfo2', 'wtpos', 14)], move=('lfo2depth', 100, 50),
    lfopitch=3, lforate=5.0, lfodelay=0.6, **fxs(chorus('vI', 30), verb('hall', 5.0, 35)))
pad('Ooh Choir Pad', 'cinematic soft dark airy', 'Vokal tablosunun "o-u" ucunda kapalı ağızla söyleyen koro pad\'i.',
    [O('vocal', '8', 0, 100), O('vocal', '4', 0.05, 35), None, None], cutoff=2500, reso=0, env=0, wtpos=88, unicount=3, unidetune=18,
    width=80, amp=(1.0, 1.0, 0.9, 2.5), **fxs(chorus('vIII', 35), verb('hall', 6.0, 38)))
pad('Trap Ghost Pad', 'trap drill dark airy', 'Vokal tablosu ve nefes gürültüsüyle hayalet gibi, koyu trap pad\'i.',
    [O('vocal', '8', 0, 100), O('sine', '8', 0.04, 50), None, None], cutoff=1500, reso=10, env=0, wtpos=60, noise=25, noisecolor=1,
    noisetone=40, filtertype=FILTER['sem'], amp=(1.2, 1.0, 0.9, 3.0), **fxs(echo('1/4', 40, 30, 15), verb('hall', 7.0, 40)))
pad('Dark Evolving Drone Pad', 'cinematic ambient dark evolving', 'Dijital dalga tablosunun karelerinde çok yavaş gezen, koyu ve hareketli pad.',
    [O('digital', '8', 0, 100), O('saw', '16', 0.05, 50), None, None], cutoff=900, reso=20, env=0, wtpos=20, filtertype=FILTER['sem'],
    lfo2wave=LFOW['smooth'], lfo2rate=0.08, mods=[('lfo2', 'wtpos', 30), ('lfo2', 'morph', 12)], move=('lfo2depth', 100, 60),
    amp=(2.0, 2.0, 0.9, 4.0), **fxs(verb('hall', 8.0, 40)))
pad('Sci-Fi Motion Pad', 'cinematic metallic evolving', 'Ring mod ve yavaş LFO ile uzay gemisi içi gibi kıpırdayan metalik pad.',
    [O('tri', '8', 0, 60), O('saw', '8', 7.0, 100), None, None], cutoff=2000, reso=25, env=0, ring=55,
    lfo2wave=LFOW['tri'], lfo2rate=0.3, mods=[('lfo2', 'p2', 1.2), ('lfo2', 'pan', 40)], move=('lfo2depth', 100, 60),
    char=('ring', 30), **fxs(echo('1/4.', 45, 35, 20), verb('hall', 6.0, 35)))
pad('Cold Digital Pad', 'techno cinematic metallic dark', 'Dijital tablo ve bant geçiren SEM ile soğuk, metalik pad.',
    [O('digital', '8', 0, 100), O('digital', '8', 0.1, 70), None, None], cutoff=1800, reso=35, env=0, wtpos=55,
    filtertype=FILTER['bp'], lfo2wave=LFOW['sine'], lfo2rate=0.22, mods=[('lfo2', 'cutoff', 12)], move=('lfo2depth', 100, 60),
    **fxs(chorus('II', 30), verb('hall', 5.0, 30)))

# ---- wavetable / glass / evolving
pad('Evolving Wavetable Pad', 'ambient evolving wide modern', 'Analog dalga tablosunun her notada ayrı yavaşça açıldığı, canlı pad.',
    [O('analog', '8', 0, 100), O('analog', '8', 0.07, 80), None, None], cutoff=3000, reso=10, env=0, wtpos=25, unicount=3, unidetune=22,
    width=90, lfo2wave=LFOW['tri'], lfo2rate=0.12, mods=[('lfo2', 'wtpos', 25), ('uni', 'wtpos', 15)], move=('lfo2depth', 100, 60),
    **fxs(chorus('vI', 30), verb('hall', 4.5, 32)))
pad('PWM Dream Pad', 'synthpop ambient soft evolving', 'PWM dalga tablosu yavaşça daralıp genişleyen, rüya gibi pad.',
    [O('pwm', '8', 0, 100), O('pwm', '8', -0.08, 90), None, None], cutoff=2000, reso=10, env=0, wtpos=30,
    lfo2wave=LFOW['sine'], lfo2rate=0.3, mods=[('lfo2', 'wtpos', 30)], move=('lfo2depth', 100, 70),
    **fxs(chorus('vII', 40), verb('hall', 4.0, 30)))
pad('Glass Shimmer Pad', 'ambient bright airy wide', 'Cam dalga tablosu, chorus ve uzun reverb ile ışıldayan pad.',
    [O('glass', '8', 0, 100), O('glass', '4', 0.04, 50), None, None], cutoff=6000, reso=0, env=0, wtpos=45, width=90,
    lfo2wave=LFOW['sine'], lfo2rate=0.2, mods=[('lfo2', 'wtpos', 20)], move=('lfo2depth', 100, 50),
    **fxs(chorus('vIII', 45), echo('1/4.', 40, 50, 15), verb('hall', 6.0, 38)))
pad('Shimmer Octave Pad', 'ambient cinematic bright airy', 'Testere, oktav testere ve iki oktav yukarıda cam katmanıyla parıldayan pad.',
    [O('saw', '8', 0, 90), O('saw', '4', 0.05, 50), O('glass', '2', 0, 35), None], cutoff=2600, env=10, wtpos=60, unicount=2,
    unidetune=20, width=95, **fxs(chorus('vI', 40), verb('hall', 7.0, 40)))
pad('Frozen Glass Pad', 'ambient cinematic bright airy', 'Yüksek konumlu cam tablo ve ön HPF ile buz gibi ince pad.',
    [O('glass', '8', 0, 100), O('sine', '4', 0, 40), None, None], cutoff=8000, reso=0, env=0, wtpos=85, prehpf=400,
    amp=(1.2, 1.5, 0.9, 3.5), **fxs(chorus('vII', 40), verb('hall', 8.0, 42)))
pad('Ambient Granular Motion', 'ambient evolving airy wide', 'Rastgele LFO ile tablo konumu, pan ve perdeyi titreten tanecikli, kıpır kıpır pad.',
    [O('glass', '8', 0, 100), O('analog', '8', 0.03, 70), None, None], cutoff=5000, reso=0, env=0, wtpos=50, unicount=4, unidetune=15,
    width=100, lfo2wave=LFOW['sh'], lfo2rate=11.0, mods=[('lfo2', 'wtpos', 20), ('lfo2', 'pan', 50), ('lfo2', 'pitch', 0.4)],
    move=('lfo2depth', 100, 60), wheel=('lfo2rate', 40), char=None, **fxs(echo('1/16', 50, 50, 25), verb('hall', 6.0, 40)))
pad('Breath Pad', 'ambient soft airy evolving', 'Üçgen gövde ve nefes alıp veren pembe gürültüyle yaşayan, yumuşak pad.',
    [O('tri', '8', 0, 100), O('tri', '8', 0.06, 70), None, None], cutoff=2500, reso=0, env=0, noise=40, noisecolor=1, noisetone=20,
    lfo2wave=LFOW['sine'], lfo2rate=0.25, mods=[('lfo2', 'noise', 25)], move=('lfo2depth', 100, 60),
    **fxs(chorus('vI', 35), verb('hall', 5.0, 35)))

# ---- genre specifics
pad('Bozkır Pad', 'anatolian ambient warm evolving', 'Kamış tablosunun klarnet bölgesinde gezen, Anadolu bozkırı gibi geniş ve hüzünlü pad.',
    [O('reed', '8', 0, 100), O('saw', '8', 0.06, 40), None, None], cutoff=2400, reso=10, env=0, wtpos=40,
    lfo2wave=LFOW['smooth'], lfo2rate=0.15, mods=[('lfo2', 'wtpos', 20)], move=('lfo2depth', 100, 60), lfopitch=4, lforate=5.0,
    lfodelay=1.0, **fxs(chorus('vI', 30), verb('hall', 5.0, 35)))
pad('Chip Soft Pad', 'chiptune soft warm', '4 bitlik üçgen ve yumuşak attack ile oyun müziği menüsü gibi sakin pad.',
    [O('chip', '8', 0, 100), O('chip', '8', 0.1, 60), None, None], cutoff=5000, reso=0, env=0, wtpos=0, analog=0,
    amp=(0.3, 1.0, 0.9, 0.8), **fxs(chorus('I', 35), verb('room', 1.5, 18)))
pad('Deep House Dusk Pad', 'house warm soft', 'Deep house akorları için yumuşak attack\'lı, sıcak ve kısa kuyruklu pad.',
    [O('saw', '8', 0, 80), O('tri', '8', 0.04, 100), None, None], amp=(0.25, 1.0, 0.85, 0.8), cutoff=1300, env=15,
    filtertype=FILTER['sem'], **fxs(chorus('vII', 40), echo('1/4', 30, 35, 12), verb('plate', 2.5, 22)))
pad('Funk Disco Pad', 'funk synthpop bright warm', 'Disko yaylılarının arkasını dolduran parlak, chorus\'lu pad.',
    [O('saw', '8', 0, 100), O('wide', '8', 0.05, 70), None, None], amp=(0.15, 1.0, 0.9, 0.7), cutoff=2400, env=15,
    **fxs(chorus('III', 40), verb('plate', 2.0, 20)))
pad('Dubstep Dark Pad', 'dubstep dark aggressive', 'Kirli ve koyu, breakdown\'larda gerilim kuran dubstep pad\'i.',
    [O('saw', '8', 0, 100), O('sq', '8', 0.12, 80), O('sine', '16', 0, 40), None], cutoff=700, reso=30, env=10, mixdrive=55,
    dist=1, distdrive=30, disttone=40, distlevel=46, lfo2wave=LFOW['sine'], lfo2sync=1, lfo2div=DIV['1/2'],
    mods=[('lfo2', 'cutoff', 10)], move=('lfo2depth', 100, 60), **fxs(verb('hall', 5.0, 30)))
pad('Synth-Pop Glass Choir', 'synthpop airy bright', 'Vokal ve cam tablolarının karıştığı, 80\'lerin dijital koro sesi gibi pad.',
    [O('vocal', '8', 0, 100), O('glass', '8', 0.04, 60), None, None], cutoff=4000, reso=0, env=0, wtpos=30,
    **fxs(chorus('I', 45), verb('plate', 3.0, 28)))

# =============================================================================== ATMOSPHERE / TEXTURES
pad('Deep Space Drone', 'cinematic ambient dark evolving', 'İki alçak testerenin çok yavaş filtre hareketiyle dolaştığı derin uzay drone\'u.', cat=A,
    oscs=[O('saw', '32', 0, 100), O('saw', '16', 0.05, 80), O('sine', '16', 0, 40), None], amp=(3.0, 2.0, 1.0, 5.0),
    cutoff=400, reso=30, env=0, lfo2wave=LFOW['smooth'], lfo2rate=0.06, mods=[('lfo2', 'cutoff', 18)], move=('lfo2depth', 100, 60),
    **fxs(verb('hall', 10.0, 45)))
pad('Noise Wind Bed', 'ambient cinematic airy evolving', 'Rengi ve filtresi yavaşça değişen gürültüyle rüzgâr yatağı.', cat=A, mode=1,
    oscs=[None, None, None, None], amp=(2.0, 1.0, 1.0, 3.0), noise=100, noisecolor=1, cutoff=1500, reso=50, env=0,
    filtertype=FILTER['bp'], lfo2wave=LFOW['smooth'], lfo2rate=0.12, mods=[('lfo2', 'cutoff', 22), ('lfo2', 'noisetone', 25), ('lfo2', 'pan', 40)],
    move=('lfo2depth', 100, 60), char=('noisetone', 40), **fxs(verb('hall', 6.0, 35)))
pad('Granular Shimmer Cloud', 'ambient bright airy evolving wide', 'Cam tablosunda hızlı rastgele sıçramalarla tanecik bulutu gibi parlayan doku.', cat=A,
    oscs=[O('glass', '8', 0, 100), O('glass', '4', 0.07, 60), None, None], amp=(1.5, 1.0, 0.9, 4.0), cutoff=7000, reso=0, env=0,
    wtpos=50, unicount=4, unidetune=14, width=100, lfo2wave=LFOW['sh'], lfo2rate=16.0,
    mods=[('lfo2', 'wtpos', 30), ('lfo2', 'pan', 60), ('lfo2', 'amp', 30)], move=('lfo2rate', 40, 0),
    **fxs(echo('1/16', 55, 50, 30), verb('hall', 8.0, 45)))
pad('Haunted Choir Drone', 'cinematic dark airy evolving', 'Alçak vokal tablosunun yavaşça ağız değiştirdiği, ürkütücü koro drone\'u.', cat=A,
    oscs=[O('vocal', '16', 0, 100), O('vocal', '8', 0.12, 60), None, None], amp=(2.5, 2.0, 1.0, 5.0), cutoff=2000, reso=0, env=0,
    wtpos=50, lfo2wave=LFOW['smooth'], lfo2rate=0.07, mods=[('lfo2', 'wtpos', 45)], move=('lfo2depth', 100, 60),
    **fxs(chorus('vIII', 40), verb('hall', 9.0, 45)))
pad('Metallic Ring Texture', 'cinematic metallic dark evolving', 'Ring mod ile çan gibi çınlayan, perdesi kayan metalik doku.', cat=A,
    oscs=[O('sine', '8', 0, 50), O('tri', '8', 5.5, 100), None, None], amp=(1.0, 1.0, 1.0, 4.0), cutoff=4000, reso=10, env=0, ring=85,
    lfo2wave=LFOW['smooth'], lfo2rate=0.1, mods=[('lfo2', 'p2', 3)], move=('lfo2depth', 100, 60), char=('ring', -40),
    **fxs(echo('1/4.', 50, 35, 25), verb('hall', 7.0, 40)))
pad('Underwater Bubbles', 'ambient evolving soft', 'Rastgele rezonans sıçramalarıyla su altı baloncukları gibi doku.', cat=A,
    oscs=[O('tri', '8', 0, 80), None, None, None], amp=(0.5, 1.0, 1.0, 2.0), noise=30, noisecolor=1, cutoff=900, reso=85, env=0,
    filtertype=FILTER['l12'], lfo2wave=LFOW['sh'], lfo2rate=6.0, mods=[('lfo2', 'cutoff', 30)], move=('lfo2rate', 40, 0),
    **fxs(echo('1/8', 45, 30, 25), verb('hall', 5.0, 35)))
pad('Bozkır Rüzgarı', 'anatolian ambient airy evolving', 'Gürültü rüzgârının üstünde uzaktan duyulan kamış tınısıyla Anadolu bozkırı dokusu.', cat=A, mode=1,
    oscs=[O('reed', '8', 0, 55), None, None, None], amp=(2.5, 1.0, 1.0, 4.0), noise=80, noisecolor=1, noisetone=-20, cutoff=2200,
    reso=20, env=0, wtpos=20, filtertype=FILTER['sem'], lfo2wave=LFOW['smooth'], lfo2rate=0.1,
    mods=[('lfo2', 'noisetone', 30), ('lfo2', 'cutoff', 12)], move=('lfo2depth', 100, 60), **fxs(verb('hall', 7.0, 40)))
pad('Dark Pulse Texture', 'cinematic dark evolving', 'On altılıklarla atan, koyu ve gergin sinematik doku.', cat=A,
    oscs=[O('saw', '16', 0, 100), O('sq', '8', 0.1, 60), None, None], amp=(0.5, 1.0, 1.0, 2.0), cutoff=500, reso=25, env=0,
    lfoamp=80, lfowave=LFOW['sq'], lfosync=1, lfodiv=DIV['1/16'], lforetrig=1, move=('lfo1depth', 100, 70),
    **fxs(echo('1/8.', 40, 30, 20), verb('hall', 6.0, 30)))
pad('Analog Machine Hum', 'techno cinematic dark metallic', 'Alçak kare ve ring mod ile çalışan bir makinenin uğultusu gibi doku.', cat=A,
    oscs=[O('sq', '32', 0, 70), O('saw', '16', 0.3, 100), None, None], amp=(0.8, 1.0, 1.0, 2.0), cutoff=700, reso=35, env=0, ring=40,
    noise=20, noisetone=-40, lfo2wave=LFOW['sh'], lfo2rate=3.0, mods=[('lfo2', 'cutoff', 8)], move=('lfo2depth', 100, 60),
    **fxs(verb('room', 2.0, 25)))
pad('Choir Breath Cloud', 'ambient airy soft evolving', 'Vokal tablosu ve nefes gürültüsüyle bulut gibi yumuşak koro dokusu.', cat=A,
    oscs=[O('vocal', '8', 0, 80), O('vocal', '4', 0.05, 40), None, None], amp=(2.0, 1.0, 1.0, 4.0), noise=40, noisecolor=1, noisetone=45,
    cutoff=3000, reso=0, env=0, wtpos=30, unicount=3, unidetune=20, width=100, lfo2wave=LFOW['sine'], lfo2rate=0.15,
    mods=[('lfo2', 'wtpos', 20), ('lfo2', 'noise', 20)], move=('lfo2depth', 100, 60), **fxs(verb('hall', 8.0, 45)))
pad('Evolving Digital Field', 'techno ambient metallic evolving', 'Dijital tablo ve SEM morph\'un birlikte döndüğü, sürekli değişen alan.', cat=A,
    oscs=[O('digital', '8', 0, 100), None, None, None], amp=(1.0, 1.0, 1.0, 3.0), cutoff=2000, reso=40, env=0, wtpos=40,
    filtertype=FILTER['sem'], lfo2wave=LFOW['tri'], lfo2rate=0.2, mods=[('lfo2', 'wtpos', 40), ('lfo2', 'morph', 40)],
    move=('lfo2rate', 40, 0), **fxs(echo('1/4.', 40, 40, 20), verb('hall', 6.0, 35)))
pad('Rain Noise Bed', 'ambient lofi soft airy', 'Rastgele titreşen gürültüyle cama vuran yağmur gibi doku.', cat=A, mode=1,
    oscs=[None, None, None, None], amp=(1.0, 1.0, 1.0, 3.0), noise=90, noisecolor=0, noisetone=35, cutoff=6000, reso=0, env=0,
    mods=[('noise', 'amp', 70), ('lfo2', 'cutoff', 10)], lfo2wave=LFOW['smooth'], lfo2rate=0.2, move=('lfo2depth', 100, 50),
    char=('noisetone', -40), **fxs(verb('room', 2.5, 30)))
pad('Night City Drone', 'synthwave ambient dark wide', 'Uzaktaki şehrin ışıkları gibi koyu, geniş ve chorus\'lu synthwave drone\'u.', cat=A,
    oscs=[O('saw', '16', 0, 80), O('saw', '8', 0.12, 80), O('sine', '4', 0, 25), None], amp=(2.0, 2.0, 1.0, 4.0), cutoff=800, reso=20, env=0,
    lfofilter=8, lforate=0.1, move=('lfo1depth', 100, 60), **fxs(chorus('vI', 55), echo('1/4.', 40, 30, 15), verb('hall', 7.0, 40)))
pad('Tape Hiss Atmosphere', 'lofi ambient warm vintage', 'Bant hışırtısı ve yalpalayan akorla eski kayıt atmosferi.', cat=A,
    oscs=[O('tri', '8', 0, 80), O('sine', '4', 0.08, 40), None, None], amp=(1.5, 1.0, 1.0, 3.0), noise=22, noisecolor=1, noisetone=10,
    cutoff=1600, reso=0, env=0, analog=80, lfopitch=8, lforate=0.4, lfowave=LFOW['smooth'], chorushiss=60,
    move=('lfo1depth', 100, 60), **fxs(chorus('vI', 45), verb('room', 2.0, 25)))
pad('Frozen Lake Drone', 'ambient cinematic bright evolving', 'Cam tablosunun yüksek karelerinde donmuş göl gibi ince ve parlak drone.', cat=A,
    oscs=[O('glass', '4', 0, 100), O('sine', '8', 0.02, 50), None, None], amp=(3.0, 2.0, 1.0, 6.0), cutoff=9000, reso=0, env=0, wtpos=75,
    lfo2wave=LFOW['smooth'], lfo2rate=0.05, mods=[('lfo2', 'wtpos', 25)], move=('lfo2depth', 100, 60),
    **fxs(chorus('vII', 40), verb('hall', 10.0, 45)))
