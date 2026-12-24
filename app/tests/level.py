#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""How loud each factory pattern's synth is (the loudest tenth of its 50 ms stretches), and the volumes that put it where the others are.
--write puts them into tools/make_patterns.py. Needs /tmp/render (tests/build.sh)."""
import os, re, subprocess, sys
import numpy as np
H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, H + '/../tools')
import make_patterns as M
def rend(b, mute, ms=5000): open('/tmp/p.bin', 'wb').write(b); return np.frombuffer(subprocess.run(['/tmp/render'], input=f'init pat /tmp/p.bin mute {mute} play run {ms}\n'.encode(), capture_output=True).stdout, np.float32).reshape(-1, 2)
def loud(x): e = np.sort((x[:len(x) // 2205 * 2205].reshape(-1, 2205, 2) ** 2).mean((1, 2))); return 10 * np.log10(e[-len(e) // 10:].mean() + 1e-9)
W = {}; VOL = M.O['el'] + M.E['VOL']; PV = M.O['part']
for n, b in M.PATS:
    b = bytearray(b); x = rend(b, 14); f = np.abs(np.fft.rfft(x.mean(1))) ** 2; low = f[:len(f) * 120 // 22050].sum() / f.sum()
    want = -13.5 + 2.5 * low; g = want - loud(x); was = (b[PV], b[VOL])
    if abs(g) > 0.7:
        v = b[PV] * 10 ** (g / 40)
        if v > 127: b[VOL] = min(127, round(b[VOL] * (v / 127))); v = 127
        b[PV] = round(v)
    x = rend(b, 14); W[n] = (b[PV], b[VOL]); r = rend(b, 1); a = rend(b, 0); print(f'{n:12} {was} -> {W[n]}  synth {loud(x):6.1f} rhythm {loud(r):6.1f} all {loud(a):6.1f} peak {np.abs(a).max():.2f}')
if '--write' in sys.argv:
    p = H + '/../tools/make_patterns.py'; s = open(p).read(); s = re.sub(r'#LEVEL#.*\n(?:LEVEL\.update.*\n)?', '#LEVEL#\nLEVEL.update(' + repr(W) + ')\n', s); open(p, 'w').write(s)
