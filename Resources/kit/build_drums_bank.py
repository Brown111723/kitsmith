"""Builds KitsmithDrums.bin (KPB1 format) from the Salamander Drumkit (CC BY-SA 3.0, Alexander Holm):
a trimmed subset of each articulation at three or four dynamics with up to three hits each."""
import io, os, struct, sys, numpy as np, soundfile as sf

src = sys.argv[1]; out = sys.argv[2]
OH = os.path.join(src, 'OH')
# (prefix, kind, our name, dynamics, hits per dynamic, seconds, stereo)
plan = [
  ('kick',        'kick',  'Kick A',        ['FF','F','P'], 3, 1.2, False),
  ('kick2',       'kick',  'Kick B',        ['FF','F','P'], 3, 1.2, False),
  ('snare',       'snare', 'Snare A',       ['FF','F','MP','Ghost'], 3, 1.4, False),
  ('snare2',      'snare', 'Snare B',       ['FF','F','MP','Ghost'], 3, 1.4, False),
  ('snareOFF',    'snare', 'Snare A Off',   ['F','P'], 2, 0.9, False),
  ('snare2OFF',   'snare', 'Snare B Off',   ['F','P'], 2, 0.9, False),
  ('snareStick',  'stick', 'Cross Stick',   ['F'], 3, 0.6, False),
  ('hiTom',       'tom',   'Tom High',      ['FF','F','P'], 3, 2.2, False),
  ('loTom',       'tom',   'Tom Floor',     ['FF','MP','PP'], 3, 2.6, False),
  ('hihatClosed', 'hat',   'Hat Closed',    ['F','P'], 4, 0.6, True),
  ('hihatFoot',   'hat',   'Hat Pedal',     ['MP'], 3, 0.6, True),
  ('hihatSemiOpen3','hat', 'Hat Half',      ['F','P'], 2, 1.2, True),
  ('hihatOpen',   'hat',   'Hat Open',      ['FF','F','P'], 2, 2.2, True),
  ('crash1',      'crash', 'Crash 18',      ['FF','P'], 2, 3.8, True),
  ('crash2',      'crash', 'Crash 20 Thin', ['FF','P'], 2, 4.2, True),
  ('crash3',      'crash', 'Crash 16',      ['FF'], 2, 3.4, True),
  ('china1',      'china', 'China 20',      ['FF'], 3, 3.2, True),
  ('china2',      'china', 'China 18',      ['FF'], 2, 3.0, True),
  ('splash1',     'splash','Splash 8',      ['F','P'], 2, 1.6, True),
  ('ride1',       'ride',  'Ride 20',       ['FF','MP'], 3, 3.0, True),
  ('ride1Bell',   'bell',  'Ride Bell',     ['F'], 3, 2.6, True),
  ('ride2',       'ride',  'Ride 20 Dark',  ['FF','MP','PP'], 2, 3.0, True),
  ('ride2Bell',   'bell',  'Ride Bell Dark',['F'], 2, 2.6, True),
  ('ride2Crash',  'crash', 'Ride Crash',    ['FF'], 2, 4.0, True),
  ('cowbell',     'perc',  'Cowbell',       ['FF','MP','P'], 2, 0.8, True),
]
SR = 44100
entries = []
for prefix, kind, name, dyns, hits, secs, stereo in plan:
    group = []
    for d in dyns:
        files = sorted([f for f in os.listdir(OH) if f.startswith(prefix + '_OH_' + d + '_') or f.startswith(prefix + '_' + d + '_')],
                       key=lambda f: int(f.rsplit('_',1)[1].split('.')[0]))
        if not files: print('missing', prefix, d); continue
        # spread the picks across the takes
        idx = np.linspace(0, len(files)-1, min(hits, len(files))).round().astype(int)
        for n, i in enumerate(sorted(set(idx))):
            x, sr = sf.read(os.path.join(OH, files[i]), always_2d=True)
            if sr != SR:
                import scipy.signal as ss
                x = ss.resample_poly(x, SR, sr, axis=0)
            # start a hair before the hit
            env = np.abs(x).max(axis=1)
            on = int(np.argmax(env > env.max() * 0.05))
            x = x[max(0, on - int(0.0015*SR)):]
            x = x[:int(secs*SR)]
            fade = min(len(x), int(0.25*SR) if secs > 1 else int(0.08*SR))
            x[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
            if not stereo: x = x.mean(axis=1, keepdims=True)
            group.append((f'{name} {d} {n+1}', kind, x))
    # one gain for the whole articulation: its loudest hit to -1 dBFS (dynamics stay)
    peak = max(np.abs(g[2]).max() for g in group)
    for nm, kd, x in group:
        y = x * (10**(-1/20) / peak)
        b = io.BytesIO(); sf.write(b, y, SR, format='FLAC', subtype='PCM_16')
        entries.append((nm, kd, b.getvalue()))
with open(out, 'wb') as f:
    f.write(b'KPB1'); f.write(struct.pack('<I', len(entries)))
    for nm, kd, data in entries:
        for s in (nm, kd):
            e = s.encode(); f.write(struct.pack('<H', len(e))); f.write(e)
        f.write(struct.pack('<I', len(data))); f.write(data)
print(len(entries), 'samples', os.path.getsize(out)//1024, 'KB')
