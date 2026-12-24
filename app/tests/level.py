#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The synth beside the rhythm in every factory pattern. In recordings of the instrument's own patterns the rhythm is about as loud as all the rest
together, and stays so on a small speaker (from 250 Hz up); this measures loudness as broadcasters do and finds the synth volumes that give the same.
--write puts them into tools/make_patterns.py. Needs /tmp/render (tests/build.sh)."""
import os, re, subprocess, sys
import numpy as np
from scipy.signal import butter, sosfilt
H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, H + '/../tools')
import make_patterns as M
SR = 44100; HP = butter(2, 250 / (SR / 2), 'high', output='sos'); K1 = butter(2, 38 / (SR / 2), 'high', output='sos'); K2 = butter(1, 1500 / (SR / 2), 'high', output='sos')
def rend(b, mute, ms=8000): open('/tmp/p.bin', 'wb').write(b); return np.frombuffer(subprocess.run(['/tmp/render'], input=f'init pat /tmp/p.bin mute {mute} play run {ms}\n'.encode(), capture_output=True).stdout, np.float32).reshape(-1, 2)
def loud(x):                             # LUFS
    y = sosfilt(K1, x, axis=0); y = y + .58 * sosfilt(K2, y, axis=0); n = int(.4 * SR); c = np.cumsum(np.vstack([np.zeros((1, 2)), y ** 2]), 0); p = ((c[n::n // 4] - c[:-n:n // 4]) / n).sum(1); p = p[p > 1e-7]
    return -.7 + 10 * np.log10(p[p > p.mean() * .1].mean()) if len(p) else -70.
def small(x): return loud(sosfilt(HP, x, axis=0))
def heavy(x): e = np.sort((x[:len(x) // 2205 * 2205].reshape(-1, 2205, 2) ** 2).mean((1, 2))); return 10 * np.log10(e[-len(e) // 10:].mean() + 1e-9)
W = {}; KI = {}; VOL = M.O['el'] + M.E['VOL']; PV = M.O['part']; D = []
for n, b in M.PATS:
    b = bytearray(b); was = (b[PV], b[VOL]); r = rend(b, 1); lr = loud(r)
    if lr > -12.9:                       # a long, low bass drum: down to where the others are
        for _ in range(4): b[PV + 5] = max(30, round(b[PV + 5] * 10 ** ((-13.2 - loud(r)) / 32))); r = rend(b, 1)
    if n in M.KICK or lr > -12.9: KI[n] = b[PV + 5]
    lr, sr = loud(r), small(r)
    for _ in range(3):
        x = rend(b, 14); ls, ss = loud(x), small(x)
        if lr < -30: g = -15.5 - ls              # hardly any rhythm: the synth is the pattern
        else: g = lr + .3 - ls; g = max(min(g, sr + 3 - ss), g - 3); g = max(min(g, -14.5 - ls), -20 - ls)
        g = min(g, -13.5 - heavy(x))
        if abs(g) < .3: break
        v = b[PV] * 10 ** (g / 40)
        if v > 127: b[VOL] = min(127, round(b[VOL] * (v / 127))); v = 127
        b[PV] = round(v)
    x = rend(b, 14); W[n] = (b[PV], b[VOL]); a = rend(b, 0); D.append((loud(r) - loud(x), small(r) - small(x), loud(a), np.abs(a).max()))
    print(f'{n:12} {was} -> {W[n]}  synth {loud(x):6.1f} rhythm {lr:6.1f} all {loud(a):6.1f} | rhythm beside synth {D[-1][0]:5.1f}, small speaker {D[-1][1]:5.1f} | peak {np.abs(a).max():.2f}')
print('median: rhythm beside synth %.1f, on a small speaker %.1f, all %.1f LUFS, peak %.2f' % tuple(np.median(np.array(D), 0)))
if '--write' in sys.argv:
    p = H + '/../tools/make_patterns.py'; s = open(p).read(); s = re.sub(r'#LEVEL#.*\n(?:LEVEL\.update.*\n)?(?:KICK\.update.*\n)?', lambda m: '#LEVEL#\nLEVEL.update(' + repr(W) + ')\nKICK.update(' + repr(KI) + ')\n', s); open(p, 'w').write(s)
