# Effects (risers, downlifters, impacts, lasers, sirens, ...) and synth percussion.
from core import preset, O, macros, fxs, echo, verb, chorus, arp, LFOW, DIV, FILTER, MODE, FMR

def merge(*ds):
    out = {}
    for d in ds:
        if d: out.update(d)
    return out

F = 'FX'
def fx(name, tags, desc, oscs, *, amp=(0.01, 1.0, 1.0, 1.5), menv=None, mods=(), space=(20, 30), char=('drive', 35), move=None,
       bright=25, fxp=None, **kw):
    preset(F, name, tags, desc, oscs, amp=amp, menv=menv, mods=list(mods),
           mac=macros(bright=bright, move=move, space=space, char=char),
           **merge(dict(mode=MODE['mono'], envamt=0, polyphony=6, wheel=0, velamp=20), fxp, kw))   # one-shot effects: a new note takes over

fx('Noise Riser', 'edm trance airy evolving', 'Basılı tuttukça dört saniyede incelip açılan beyaz gürültü riser\'ı.',
   [None, None, None, None], amp=(1.5, 1.0, 1.0, 1.0), menv=(4.0, 1.0, 1.0, 1.0), noise=100,
   mods=[('menv', 'noisetone', 60), ('menv', 'cutoff', 45)], cutoff=1500, reso=30, noisetone=-30, mixdrive=40,
   fxp=fxs(echo('1/8', 40, 60, 20), verb('hall', 4.0, 30)))
fx('Saw Riser Pitch', 'edm trance bright evolving', 'Tuş basılıyken bir oktav tırmanan süper testere riser\'ı.',
   [O('saw', '8', 0, 100), O('saw', '8', 0.1, 80), None, None], amp=(2.0, 1.0, 1.0, 1.0), menv=(5.0, 1.0, 1.0, 1.0),
   mods=[('menv', 'pitch', 50), ('menv', 'cutoff', 45)], cutoff=600, reso=25, unicount=6, unidetune=50, width=95,
   fxp=fxs(verb('hall', 4.0, 30)))
fx('Dubstep Riser Growl', 'dubstep edm aggressive evolving', 'Wobble\'ı giderek hızlanan, tırmanan dubstep riser\'ı.',
   [O('saw', '8', 0, 100), O('sq', '8', 0.08, 70), O('sine', '16', 0, 45), None], amp=(0.5, 1.0, 1.0, 0.8), menv=(5.0, 1.0, 1.0, 1.0),
   mods=[('menv', 'lfo1rate', 90), ('lfo1', 'cutoff', 30), ('menv', 'pitch', 25)], cutoff=500, reso=40, lforate=1.5, lfowave=LFOW['sine'],
   mixdrive=50, dist=1, distdrive=45, disttone=50, distlevel=42, fxp=fxs(verb('hall', 3.0, 20)))
fx('Downlifter Sweep', 'edm cinematic dark', 'Yüksekten başlayıp üç saniyede düşen perde ve filtreyle downlifter.',
   [O('saw', '8', 0, 100), None, None, None], amp=(0.01, 3.5, 0.0, 1.5), menv=(0.001, 3.0, 0.0, 1.0), noise=40,
   mods=[('menv', 'pitch', 60), ('menv', 'cutoff', 60)], cutoff=400, reso=20, unicount=4, unidetune=40, width=90,
   fxp=fxs(echo('1/8', 40, 40, 20), verb('hall', 4.0, 30)))
fx('White Noise Sweep Down', 'edm house airy', 'Filtresi kapanarak sönen gürültü süpürmesi; geçişlerde düşüş hissi için.',
   [None, None, None, None], amp=(0.005, 2.5, 0.35, 1.0), noise=100, noisecolor=1, flt=(0.001, 2.2, 0.0, 1.0), envamt=60, cutoff=1200, reso=20, mixdrive=60,
   fxp=fxs(verb('hall', 3.0, 30)))
fx('Noise Sweep Up', 'edm trance airy evolving', 'Filtresi alttan yukarı açılan beyaz gürültü süpürmesi.',
   [None, None, None, None], amp=(0.3, 1.0, 1.0, 0.8), menv=(3.0, 1.0, 1.0, 0.5), noise=100, mods=[('menv', 'cutoff', 70)],
   cutoff=400, reso=40, mixdrive=40, fxp=fxs(verb('plate', 2.5, 25)))
fx('Impact Boom', 'cinematic edm dark punchy', 'Düşen perdeli alt bas, gürültü patlaması ve dev reverb\'le sinematik vuruş.',
   [O('sine', '8', 0, 100), O('tri', '16', 0, 50), None, None], amp=(0.001, 2.5, 0.0, 2.0), menv=(0.001, 0.2, 0.0, 0.2),
   mods=[('menv', 'pitch', 40), ('menv', 'noise', 80)], noise=0, noisetone=-30, cutoff=1500, reso=0, mixdrive=55, oscphase=3,
   dist=1, distdrive=35, disttone=40, distlevel=48, fxp=fxs(verb('hall', 6.0, 35)))
fx('Explosion Noise Burst', 'cinematic aggressive dark', 'Gürültü ve alçak sinüsle patlama benzeri, sürülmüş vuruş.',
   [O('sine', '16', 0, 80), None, None, None], amp=(0.001, 2.0, 0.0, 1.5), noise=100, noisecolor=1, flt=(0.001, 1.5, 0.0, 1.0),
   envamt=60, cutoff=200, reso=10, mixdrive=70, dist=1, distdrive=60, disttone=35, distlevel=42, fxp=fxs(verb('hall', 5.0, 30)))
fx('Sci-Fi Laser', 'edm chiptune bright', 'İki oktav yukarıdan hızla düşen, yankılı lazer sesi.',
   [O('saw', '4', 0, 100), O('sq', '4', 0.1, 50), None, None], amp=(0.001, 0.5, 0.0, 0.3), menv=(0.001, 0.15, 0.0, 0.1),
   mods=[('menv', 'pitch', 100)], cutoff=5000, reso=20, fxp=fxs(echo('1/8', 50, 55, 30), verb('plate', 1.5, 15)))
fx('Laser Zap Short', 'edm techno punchy bright', 'Çok kısa, FM\'li ve keskin lazer "zap"ı.',
   [None, O('sine', '4', 0, 100), None, None], amp=(0.001, 0.18, 0.0, 0.1), menv=(0.001, 0.05, 0.0, 0.05),
   mods=[('menv', 'pitch', 80)], fmratio=FMR['1.5'], fm=10, fmenv=40, fmdecay=0.08, cutoff=12000, reso=0,
   fxp=fxs(echo('1/16', 35, 50, 15)))
fx('Siren Rise Fall', 'cinematic hiphop bright', 'Yavaş LFO ile inip çıkan klasik siren.',
   [O('sq', '8', 0, 100), O('saw', '8', 0.05, 40), None, None], amp=(0.05, 1.0, 1.0, 0.5), lfopitch=80, lforate=0.25,
   lfowave=LFOW['tri'], lforetrig=1, cutoff=3000, reso=10, move=('lfo1rate', 40, 0), fxp=fxs(verb('room', 1.5, 20)))
fx('Alarm Two Tone', 'cinematic techno bright', 'Kare LFO ile iki nota arasında atlayan alarm sesi.',
   [O('sq', '8', 0, 100), None, None, None], amp=(0.01, 1.0, 1.0, 0.2), lfopitch=50, lforate=1.6, lfowave=LFOW['sq'],
   lforetrig=1, cutoff=2500, reso=15, move=('lfo1rate', 40, 0), fxp=fxs(verb('room', 1.2, 15)))
fx('Robot Talk S&H', 'techno chiptune metallic evolving', 'S&H LFO\'nun vokal tablosu ve perdeyi zıplattığı robot konuşması.',
   [O('vocal', '8', 0, 100), O('sq', '8', 0, 40), None, None], amp=(0.01, 1.0, 1.0, 0.3), lfo2wave=LFOW['sh'], lfo2rate=9.0,
   mods=[('lfo2', 'wtpos', 50), ('lfo2', 'pitch', 8)], wtpos=50, ring=30, cutoff=3500, reso=20, move=('lfo2rate', 40, 0),
   fxp=fxs(verb('room', 1.2, 15)))
fx('Glitch Stutter', 'edm techno aggressive evolving', 'Otuz ikilik kapı ve rastgele perdeyle kekeleyen glitch efekti.',
   [O('saw', '8', 0, 100), O('sq', '8', 0.1, 70), None, None], amp=(0.005, 1.0, 1.0, 0.2), lfoamp=100, lfowave=LFOW['sq'],
   lfosync=1, lfodiv=DIV['1/32'], lforetrig=1, lfo2wave=LFOW['sh'], lfo2sync=1, lfo2div=DIV['1/16'], mods=[('lfo2', 'pitch', 15)],
   cutoff=3000, reso=20, move=('lfo2depth', 100, 60), fxp=fxs(echo('1/16', 40, 50, 15)))
fx('Space Ship Hum', 'cinematic ambient dark metallic', 'Ring mod ile alçak, kıpırdayan uzay gemisi uğultusu.',
   [O('sine', '16', 0, 80), O('saw', '16', 3.3, 100), None, None], amp=(1.5, 1.0, 1.0, 2.5), ring=90, lfo2wave=LFOW['smooth'],
   lfo2rate=0.2, mods=[('lfo2', 'p2', 2), ('lfo2', 'cutoff', 15)], cutoff=900, reso=30, noise=15, noisetone=-50,
   move=('lfo2depth', 100, 60), fxp=fxs(verb('hall', 6.0, 35)))
fx('Tape Stop Drop', 'lofi hiphop dark', 'Bant durur gibi bir saniyede yavaşlayıp kararan perde düşüşü.',
   [O('saw', '8', 0, 100), O('sq', '8', 0, 60), None, None], amp=(0.005, 1.2, 0.0, 0.2), menv=(1.0, 1.0, 1.0, 0.2),
   mods=[('menv', 'pitch', -100), ('menv', 'cutoff', -40)], cutoff=3000, reso=10, fxp=fxs(verb('room', 1.0, 10)))
fx('Falling Whistle', 'cinematic hiphop bright', 'Yukarıdan uzun bir kayışla düşen ıslık; bomba düşüşü gibi.',
   [O('sine', '4', 0, 100), None, None, None], amp=(0.05, 3.0, 0.0, 0.5), menv=(0.001, 3.0, 0.0, 0.5), mods=[('menv', 'pitch', 50)],
   cutoff=8000, reso=0, noise=8, noisecolor=1, noisetone=50, fxp=fxs(verb('hall', 3.0, 25)))
fx('Wind Gust', 'cinematic ambient airy', 'Rastgele kabaran ve dinen, bant geçiren gürültüyle rüzgâr esintisi.',
   [None, None, None, None], amp=(1.5, 1.0, 1.0, 2.0), noise=100, noisecolor=1, filtertype=FILTER['bp'], cutoff=900, reso=55,
   lfo2wave=LFOW['smooth'], lfo2rate=0.4, mods=[('lfo2', 'cutoff', 25), ('lfo2', 'amp', 50), ('lfo2', 'pan', 50)],
   move=('lfo2rate', 40, 0), fxp=fxs(verb('hall', 4.0, 30)))
fx('Chip Jump FX', 'chiptune bright punchy', 'Oyun karakteri zıplarken çıkan, hızla yükselen chiptune sesi.',
   [O('chip', '8', 0, 100), None, None, None], amp=(0.001, 0.3, 0.0, 0.05), menv=(0.12, 0.1, 1.0, 0.05), mods=[('menv', 'pitch', 30)],
   wtpos=75, cutoff=20000, reso=0, analog=0, mixdrive=0, bright=0, space=(10, 0))
fx('Chip Power Up', 'chiptune bright', 'Üç oktav tırmanan otuz ikilik arpejle "güç toplandı" efekti.',
   [O('chip', '8', 0, 100), None, None, None], amp=(0.001, 0.2, 0.9, 0.05), wtpos=50, cutoff=20000, reso=0, analog=0, mixdrive=0,
   bright=0, space=(10, 0), **arp('up', '1/32', 3, 90))
fx('Reverse Pad Swell', 'ambient cinematic airy', 'Tersine çalınmış gibi kabarıp aniden kesilen pad yükselmesi.',
   [O('saw', '8', 0, 100), O('glass', '8', 0.05, 60), None, None], amp=(2.5, 1.0, 1.0, 0.05), flt=(2.5, 1.0, 1.0, 0.05), envamt=40,
   cutoff=500, reso=10, wtpos=40, unicount=3, unidetune=25, width=90, fxp=fxs(verb('hall', 3.0, 35)))
fx('Computer Bleeps', 'chiptune cinematic bright', 'Rastgele perdelerde bip bip konuşan eski bilgisayar sesi.',
   [O('sq', '4', 0, 100), None, None, None], amp=(0.001, 1.0, 1.0, 0.1), lfopitch=100, lfowave=LFOW['sh'], lforate=8.0, cutoff=6000,
   reso=0, lfoamp=50, move=('lfo1rate', 40, 0), fxp=fxs(echo('1/16', 30, 60, 15), verb('room', 1.0, 12)))

# ==================================================================== PERCUSSION
PC = 'Percussion'
def perc(name, tags, desc, oscs, *, decay=0.4, punch=60, pdecay=0.05, mods=(), space=(0, 15), char=('drive', 40), fxp=None, **kw):
    preset(PC, name, tags, desc, oscs, amp=(0.001, decay, 0.0, 0.1), menv=(0.001, pdecay, 0.0, 0.05),
           mods=[('menv', 'pitch', punch)] + list(mods), mac=macros(bright=25, move=None, space=space, char=char),
           **merge(dict(mode=MODE['mono'], envamt=0, reso=0, cutoff=8000, oscphase=3, polyphony=4, velamp=70, analog=0, mixdrive=25), fxp, kw))   # a new hit chokes the last, like a drum machine voice

perc('Synth Kick Deep', 'techno house punchy dark', 'Sinüs gövdesi ve hızlı perde düşüşüyle derin elektronik kick.',
     [O('sine', '8', 0, 100), None, None, None], decay=0.45, punch=80, pdecay=0.05, cutoff=3000)
perc('Synth Kick Hard', 'techno edm aggressive punchy', 'Tık sesi ve distortion\'la sert, kısa elektronik kick.',
     [O('sine', '8', 0, 100), O('tri', '8', 0, 40), None, None], decay=0.3, punch=90, pdecay=0.035, mods=[('menv', 'noise', 60)],
     noisetone=50, mixdrive=50, dist=1, distdrive=55, disttone=45, distlevel=45)
perc('Synth Tom 80s', 'synthpop punchy warm vintage', '80\'ler davul makinesi gibi perde düşüşlü, dolgun synth tom.',
     [O('sine', '8', 0, 100), O('tri', '8', 0, 40), None, None], decay=0.6, punch=25, pdecay=0.15, noise=8, fxp=fxs(verb('room', 1.4, 18)))
perc('Electro Tom Disco', 'funk synthpop punchy bright', 'Uzun "piuu" perde kayışıyla disko elektro tom\'u.',
     [O('sine', '8', 0, 100), O('sq', '8', 0, 25), None, None], decay=0.7, punch=35, pdecay=0.35, fxp=fxs(verb('plate', 1.6, 20)))
perc('Zap Snare', 'edm techno punchy bright', 'Gürültü ve zap\'lı sinüsle elektronik trampet.',
     [O('sine', '8', 0, 70), None, None, None], decay=0.22, punch=40, pdecay=0.03, noise=80, noisetone=30, fxp=fxs(verb('room', 1.0, 18)))
perc('Noise Snap', 'hiphop trap punchy', 'Bant geçiren gürültüyle kısa, kuru "şaklama" sesi (snap ya da clap yerine).',
     [None, None, None, None], decay=0.3, punch=0, noise=100, noisecolor=1, filtertype=FILTER['l12'], cutoff=3500, reso=10, flt=(0.001, 0.12, 0.0, 0.05),
     envamt=30, mixdrive=60, prehpf=500, fxp=fxs(verb('room', 0.8, 20)))
perc('Metal Hi-Hat', 'techno house metallic bright', 'Ring modlu kare ve ince gürültüyle metalik hi-hat.',
     [O('sq', '2', 0, 80), O('sq', '2', 4.4, 80), None, None], decay=0.16, punch=0, noise=100, noisetone=70, ring=80, cutoff=14000,
     prehpf=700, mixdrive=50)
perc('Cowbell 80s', 'synthpop funk metallic', 'İki karenin bant geçirenden çıktığı 80\'ler davul makinesi kovboy zili.',
     [O('sq', '8', 0, 100), O('sq', '8', 6.8, 100), None, None], decay=0.4, punch=0, filtertype=FILTER['bp'], cutoff=850, reso=25, mixdrive=55)
perc('Laser Zap Perc', 'edm dnb punchy bright', 'Ritim aralarına serpiştirmek için kısa, perküsif lazer.',
     [O('saw', '4', 0, 100), None, None, None], decay=0.15, punch=100, pdecay=0.06, cutoff=6000, fxp=fxs(echo('1/16', 30, 50, 15)))
perc('Chip Noise Drum', 'chiptune punchy', 'Gürültü ve 4 bitlik dalgayla oyun konsolu davulu.',
     [O('chip', '8', 0, 80), None, None, None], decay=0.15, punch=60, pdecay=0.03, noise=60, wtpos=0, cutoff=20000, mixdrive=0)
perc('Trap Rim Click', 'trap drill punchy bright', 'FM tıklamalı, çok kısa trap rim sesi.',
     [None, O('sine', '4', 0, 100), None, None], decay=0.06, punch=20, pdecay=0.01, fmratio=FMR['3.5'], fm=8, fmenv=50, fmdecay=0.03,
     cutoff=12000, fxp=fxs(verb('room', 0.6, 12)))
