#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The 121 rhythm sounds, all synthesised here from scratch (no recordings, nothing of Yamaha's): the same kinds of
sound in the same order as the instrument list in the AN200's manual, so its patterns call up something that fits.
Where recordings of the instrument could be measured (its patterns as captured by P. J. Drongowski, audio beside MIDI), pitch
curves, levels and decay times follow the measurements: numbers typed in below, no audio.
Writes dsp/drums.h: 4-bit ADPCM, and a table of where each one is. --wav DIR writes them out to listen to."""
import sys, os, wave
import numpy as np
from scipy.signal import butter, sosfilt, resample_poly
from math import gcd
SR = 44100
R = np.random.default_rng(5)
def T(s): return np.arange(int(s * SR)) / SR
def dec(t, tau): return np.exp(-t / tau)
def sweep(t, f0, f1, tau, ph=0.0): return np.sin(2 * np.pi * (f0 * t + (f1 - f0) * tau * (1 - np.exp(-t / tau))) + ph)
def noise(t): return R.uniform(-1, 1, len(t))
def filt(x, kind, f, o=2): return sosfilt(butter(o, np.array(f) / (SR / 2) if not np.isscalar(f) else f / (SR / 2), kind, output='sos'), x)
def lp(x, f, o=2): return filt(x, 'low', f, o)
def hp(x, f, o=2): return filt(x, 'high', f, o)
def bp(x, a, b, o=2): return filt(x, 'band', [a, b], o)
def sat(x, d): return np.tanh(x * d) / np.tanh(d)
def gate(t, at, rel=0.006): return np.where(t < at, 1.0, np.exp(-(t - at) / rel))
def fade(x, s=0.004):
    n = min(int(s * SR), len(x)); x = x.copy(); x[-n:] *= np.linspace(1, 0, n); return x
def crush(x, bits, hold):
    x = np.repeat(x[::hold], hold)[:len(x)]; q = 2 ** (bits - 1); return np.round(x * q) / q
def saw(t, f, det=0.0): p = np.cumsum(np.broadcast_to(f * (1 + det), t.shape)) / SR; return 2 * (p % 1) - 1
def svf(x, fc, q, mode='lp'):            # a swept filter
    fc = np.broadcast_to(fc, x.shape); g = np.tan(np.pi * np.minimum(fc, 19000) / SR); k = 1 / q; a = b = 0.0; o = np.empty_like(x)
    for i in range(len(x)):
        gi = g[i]; v3 = x[i] - b; v1 = (a + gi * v3) / (1 + gi * (gi + k)); v2 = b + gi * v1; a = np.tanh(2 * v1 - a); b = 2 * v2 - b
        o[i] = v2 if mode == 'lp' else v1 if mode == 'bp' else x[i] - k * v1 - v2
    return o
def ks(t, f, damp=0.5, bright=6000):     # a plucked string
    n = int(SR / f); b = lp(R.uniform(-1, 1, n + 64), bright)[64:]; o = np.empty(len(t)); prev = 0.0
    for i in range(len(t)):
        j = i % n; y = b[j]; o[i] = y; b[j] = 0.998 * ((1 - damp) * y + damp * prev); prev = y
    return o
def metal(t, base, ratios, sq=True):     # the ring of squares inside an analog hi-hat
    s = sum(np.sign(np.sin(2 * np.pi * base * r * t + i)) if sq else np.sin(2 * np.pi * base * r * t + i) for i, r in enumerate(ratios)); return s / len(ratios)
A808 = [1.0, 1.342, 1.232, 1.800, 2.543, 3.948]   # 205.3, 304.4 ... scaled
S = {}
def add(i, x, rate=22050, gain=1.0, tune=0): S[i] = (fade(np.asarray(x, float)), rate, gain, tune)

# 0..35: three basses, an octave each: one sound, tuned
t = T(1.1); f = 65.406
w = np.where((f * t) % 1 < 0.3, 1.0, -1.0) + 0.4
add(0, svf(w * 0.6, 180 + 1500 * dec(t, 0.09), 1.6) * dec(t, 0.55), 16000)
add(12, np.sin(2 * np.pi * f * t) * (.4 * dec(t, .08) + .6 * dec(t, .55)) * np.minimum(t / .003, 1), 8000, 1.0)
add(24, (sum(10 ** (a / 20) * np.sin(2 * np.pi * f * h * t + h) * dec(t, q) for h, a, q in ((1, 0, .75), (2, -8, .5), (3, -25, .3), (4, -25, .25), (5, -30, .2), (6, -32, .15), (8, -33, .1), (11, -36, .06))) + .05 * bp(noise(t), 700, 4000) * dec(t, .006)) * np.minimum(t / .002, 1), 12000)
for b in (0, 12, 24):
    for k in range(1, 12): S[b + k] = b, k
def bn(d, bands, src=None):              # noise (or src) in half octaves: (centre Hz, dB, decay ms[, dB, ms])
    t = T(d); n = 1 << int(np.ceil(np.log2(len(t) + 4000))); F = np.fft.rfft(noise(np.zeros(n)) if src is None else np.pad(src, (0, n - len(src)))); f = np.maximum(np.fft.rfftfreq(n, 1 / SR), 1); o = np.zeros(len(t))
    for c, *z in bands:
        y = np.fft.irfft(F * np.exp(-.5 * (np.log2(f / c) / .2) ** 2), n)[:len(t)]; y = y / np.sqrt((y[:min(len(y), 2000)] ** 2).mean() + 1e-12)
        o += y * sum(10 ** (z[k] / 20) * dec(t, z[k + 1] / 1000) for k in range(0, len(z), 2))
    return o * .4
# bass drums. Recordings of the instrument show how its house kicks move: from about 300 Hz down to 65 with a time constant near 27 ms,
# held flat for the first 45 ms, then gone 20 dB by 90 ms: short, round, high. These follow that shape, each its own way
def hold(t, at, tau, tail=.0, tt=.12): return np.minimum(1, np.exp(-(t - at) / tau)) * (1 - tail) + tail * dec(t, tt)
t = T(0.62); add(36, sweep(t, 61, 160, .008) * hold(t, .12, .085, .06, .2) + .22 * lp(noise(t), 3000) * dec(t, .002), 11025, 1.1)
t = T(0.30); add(37, sat(sweep(t, 49, 150, .012) * np.minimum(1, .35 + t / .018) * hold(t, .045, .055, .15), 1.3) + .8 * bn(.30, [(1131, -12, 20), (1600, -14, 20), (2263, -12, 19), (3200, -13, 17), (4525, -14, 16), (6400, -14, 11), (9051, -18, 8)]), 22050)
t = T(0.17); add(38, sat(sweep(t, 60, 330, .0078) * hold(t, .035, .034), 1.5) + .5 * bn(.17, [(800, -12, 4), (1600, -16, 3), (3200, -20, 4), (6400, -24, 12)]))
t = T(0.34); add(39, crush(sat(sweep(t, 62, 210, 0.026) * dec(t, 0.19), 2.0) * 0.9 + 0.10 * lp(noise(t), 2500) * dec(t, 0.12), 7, 4) * gate(t, 0.25, 0.012), 16000)
t = T(0.17); add(40, sat(sweep(t, 88, 300, 0.012) * dec(t, 0.10), 1.8) * gate(t, 0.10, 0.004) + 0.45 * bp(noise(t), 1800, 7000) * dec(t, 0.009))
t = T(0.36); add(41, sat(sweep(t, 45, 160, .022) * hold(t, .075, .085, .05), 1.8) + .35 * bn(.36, [(400, -14, 5), (800, -20, 10), (2263, -28, 30)]), 12000, 1.15)
t = T(0.17); add(42, sat((sweep(t, 60, 175, .017) + .35 * sweep(t, 60, 700, .003) * dec(t, .01)) * hold(t, .035, .09), 3.0) * gate(t, .118, .006) + .4 * bn(.17, [(400, -11, 11), (566, -13, 12), (800, -14, 5), (1600, -18, 3)]))
t = T(0.30); add(43, sat(sweep(t, 66, 350, .026) * dec(t, .028) + .45 * np.sin(2 * np.pi * 56 * t) * dec(t, .11), 2.0) + .7 * bn(.30, [(566, -8, 18), (800, -7, 22), (1131, -11, 19), (1600, -14, 30), (2263, -15, 32), (3200, -16, 20), (4525, -17, 30), (6400, -22, 30)]))
t = T(0.36); add(44, sat(lp(sat(sweep(t, 57, 420, 0.021) * dec(t, 0.2), 14.0), 5500), 1.5) * gate(t, 0.30, 0.03), 22050, 0.9)
t = T(0.15); add(45, sat(sweep(t, 50, 215, .043) * hold(t, .09, .06), 4.0) * gate(t, .112, .007) + .4 * bn(.15, [(400, -14, 20), (800, -14, 3), (1600, -22, 3)]), 22050, .95)
t = T(0.17); v = saw(t, 118 - 40 * t / 0.17); add(46, 0.6 * hp(noise(t), 2800) * dec(t, 0.012) + 1.5 * (bp(v, 450, 800) + 0.5 * bp(v, 1000, 1400)) * np.clip((t - .018) / .008, 0, 1) * dec(t, 0.055))
t = T(0.2); v = saw(t, 105 - 45 * t / 0.2); add(47, sweep(t, 62, 215, 0.022) * np.minimum(1, .3 + t / .012) * hold(t, .03, .04) + 1.0 * (bp(v, 350, 700) + 0.35 * bp(v, 900, 1200)) * dec(t, 0.06), 16000)
t = T(0.34); add(48, sat(sweep(t, 43, 320, .047) * (.5 + .5 * np.minimum(1, t / .07)) * hold(t, .15, .06), 1.6) + .8 * bn(.34, [(566, -3, 3), (800, -6, 9), (1131, -8, 7), (1600, -5, 6), (2263, -6, 3), (3200, -13, 12), (4525, -11, 11), (6400, -11, 8), (9051, -12, 4)]), 22050)
k9 = sweep(t, 57, 236, .0445); c9 = bn(.34, [(400, -8, 3), (566, -9, 3.5), (800, -7, 3), (1131, -8, 1.8), (1600, -10, 1.6), (2263, -14, 1.6), (4525, -26, 3)])
add(49, sat(k9 * hold(t, .115, .06) * 1.15 + .8 * c9, 4.0), 22050, .97); add(50, sat(k9 * hold(t, .122, .046), 1.3) + .7 * c9, 22050, 1.1)
# snares
def sn(d, f, ft, nb, nt, na, ta=1.0, sw=1.6, g=None, dr=1.2):
    t = T(d); b = sum(a * sweep(t, q, q * sw, 0.012) for q, a in f) * dec(t, ft) * ta
    n = (bp(noise(t), *nb) if nb[1] < 20000 else hp(noise(t), nb[0])) * dec(t, nt) * na
    x = sat(b + n, dr); return x * (gate(t, g) if g else 1)
def tn(t, *q): return sum(10 ** (a / 20) * sweep(t, f, f * k, .010) * dec(t, d / 1000) for f, k, a, d in q)   # bodies: Hz, how much higher it starts, dB, ms
x = sn(0.30, [(185, 1), (330, .5)], 0.055, (1500, 9000), 0.075, 1.9); y = np.zeros(len(x))
for dl, a in ((0.011, .3), (0.019, .24), (0.031, .18), (0.047, .1)): y[int(dl * SR):] += a * x[:len(x) - int(dl * SR)]
add(51, x + lp(y, 5000), 32000)
t = T(.24); add(52, tn(t, (198, 1.5, 0, 14), (300, 1.4, -6, 7)) + bn(.24, [(566, -12, 30), (800, -11, 4, -20, 60), (1131, -13, 12), (1600, -15, 11), (2263, -17, 11), (3200, -19, 14), (4525, -19, 25), (6400, -18, 27), (9051, -17, 25), (12800, -17, 22)]), 32000)
t = T(.16); add(53, sat(tn(t, (210, 1.3, -14, 25), (560, 1.1, -6, 18)) + 1.2 * bn(.16, [(566, -9, 19), (800, -3, 15), (1131, 0, 17), (1600, -3, 16), (2263, -2, 12), (3200, -9, 13), (4525, -14, 22), (6400, -11, 13), (9051, -12, 11), (12800, -20, 10)]), 1.3), 32000)
t = T(.24); add(54, tn(t, (172, 1.25, 0, 30), (331, 1.2, -5, 20)) + bn(.24, [(800, -17, 15), (1131, -16, 20), (1600, -15, 24), (2263, -13, 28), (3200, -11, 32), (4525, -9, 34), (6400, -8, 34), (9051, -9, 30), (12800, -15, 26)]), 32000)
t = T(.20); add(55, sat(tn(t, (155, 1.2, 0, 34), (375, 1.1, -8, 22)) + bn(.20, [(283, -12, 60), (566, -9, 30), (800, -10, 46), (1131, -7, 50), (1600, -9, 58), (2263, -9, 62), (3200, -15, 72), (4525, -20, 80), (6400, -25, 78), (9051, -34, 70)]), 1.4) * gate(t, .118, .010), 26000)
t = T(.20); add(56, crush(tn(t, (186, 1.3, 0, 20), (400, 1.2, -3, 7)) + bn(.20, [(800, -9, 3, -19, 30), (1131, -17, 26), (1600, -18, 40), (2263, -16, 50), (3200, -17, 44), (4525, -18, 34), (6400, -24, 34)]), 9, 2), 22050)
t = T(.25); add(57, sat(tn(t, (200, 1.4, 0, 17), (400, 1.3, -5, 8)) + bn(.25, [(566, -11, 90), (800, -11, 60), (1131, -11, 60), (1600, -11, 90), (2263, -9, 82), (3200, -7, 52), (4525, -9, 62), (6400, -8, 46), (9051, -7, 40), (12800, -12, 34)]), 1.8) * gate(t, .155, .012), 32000, .95)
t = T(.19); add(58, tn(t, (290, 1.2, -5, 48), (420, 1.1, -7, 40), (640, 1.1, -7, 30)) + bn(.19, [(566, -8, 30), (800, -1, 26), (1131, -5, 31), (1600, -9, 28), (2263, -6, 28), (3200, -9, 33), (4525, -14, 39), (6400, -18, 48), (9051, -25, 40)]), 28000)
t = T(.16); add(59, tn(t, (430, 1.2, -1, 28), (610, 1.1, -6, 26)) + bn(.16, [(566, -7, 27), (800, -5, 20), (1131, -4, 25), (1600, -4, 38), (2263, -3, 42), (3200, -4, 35), (4525, -13, 34), (6400, -13, 33), (9051, -14, 34), (12800, -20, 38)]), 32000)
t = T(.30); add(60, sat(tn(t, (190, 1.3, 0, 60), (283, 1.2, -4, 47)) + bn(.30, [(566, -4, 100), (800, -3, 120), (1131, -3, 120), (1600, -3, 110), (2263, -7, 100)], metal(t, 290, [1, 1.51, 2.27, 3.13, 4.41, 5.7, 7.3], False)) + bn(.30, [(3200, -12, 42), (4525, -11, 29), (6400, -11, 27), (9051, -8, 18)]), 1.8), 26000)
def s9(d, a, b, z, g=1.0): t = T(d); return tn(t, (196, 1.35, 0, 26), (322, 1.25, -5, 22)) + 10 ** (a / 20) * bn(d, [(566, -16, 40), (800, -11, 26), (1131, -8, 48 * z), (1600, -7, 5, -13, 62 * z), (2263, -7, 46 * z), (3200, -9, 42 * z), (4525, -7, 41 * z), (6400, -5, 3, -9, 40 * z), (9051, -13 + b, 38 * z), (12800, -18 + b, 33 * z)])
add(61, sat(s9(.27, 5, 5, 1.6), 1.6), 36000); add(62, sat(s9(.30, 3, 2, 1.6), 4.5), 32000, .9); add(63, s9(.30, 2, 2, 1.6), 32000, 1.05); add(64, s9(.21, 1, 0, 1), 32000, 1.05)
t = T(.13); add(65, tn(t, (580, 1.0, -3, 16), (1036, 1.0, -4, 20), (2290, 1.0, -8, 18)) + bn(.13, [(283, -13, 18), (400, -12, 26), (566, -5, 16), (800, -4, 19), (1131, -4, 20), (1600, -5, 21), (2263, -4, 20), (3200, -1, 21), (4525, -9, 27), (6400, -13, 32), (9051, -19, 30)]), 28000, 1.05)
t = T(.08); add(66, tn(t, (820, 1.0, -4, 11), (1650, 1.0, 0, 10)) + bn(.08, [(800, -9, 12), (1600, -6, 12), (2263, -7, 12), (3200, -8, 13), (4525, -14, 14), (6400, -19, 14)]), 28000, .9)
# hi-hats
add(67, bn(.13, [(1600, -20, 28), (2263, -16, 32), (3200, -17, 20), (4525, -14, 26), (6400, -8, 28), (9051, -4, 29), (12800, 0, 26)]), 40000, 1.15)
t = T(.27); add(68, bn(.27, [(2263, -9, 250), (3200, -5, 260), (4525, -3, 240), (6400, -2, 190), (9051, 0, 140), (12800, -1, 80)]) * gate(t, .20, .018), 36000, 1.1)
add(69, bn(.085, [(2263, -21, 19), (3200, -13, 23), (4525, -10, 22), (6400, -2, 18), (9051, 0, 18), (12800, 0, 17)]), 40000, 1.15)
t = T(.26); add(70, bn(.26, [(2263, -17, 60), (3200, -14, 60), (4525, -7, 50), (6400, -3, 55), (9051, 0, 48), (12800, -12, 48)], metal(t, 205.3 * 2, A808)) + .4 * bn(.26, [(6400, -3, 55), (9051, 0, 45), (12800, -8, 45)]), 36000, 1.1)
t = T(.055); add(71, bn(.055, [(6400, -32, 14), (9051, -16, 11.5), (12800, 0, 10.6)]) + .5 * np.sin(2 * np.pi * 13540 * t) * dec(t, .0106), 44100, 1.0)
add(72, bn(.24, [(3200, -22, 21), (4525, -20, 40), (6400, -10, 39), (9051, -3, 38, -14, 110), (12800, 0, 44, -12, 120)]), 40000, 1.05)
add(73, bn(.11, [(2263, -17, 20), (3200, -20, 23), (4525, -1, 21.5), (6400, 0, 22.5), (9051, -2, 22.5), (12800, -10, 24)]), 40000, 1.15)
t = T(.24); add(74, bn(.24, [(2263, -13, 60), (3200, -6, 70), (4525, -5, 190), (6400, 0, 190), (9051, -1, 190), (12800, -6, 170)]) * gate(t, .185, .016), 36000, 1.1)
# toms
t = T(.42); add(75, sat(sweep(t, 98, 190, .035) * dec(t, .16), 4.0) + .15 * lp(noise(t), 3000) * dec(t, .01), 16000, .9)
add(76, sweep(t, 110, 300, .07) * dec(t, .15) + .25 * bp(noise(t), 500, 3500) * dec(t, .05), 18000); add(77, sweep(t, 112, 185, .03) * dec(t, .17) + .15 * lp(noise(t), 4000) * dec(t, .008), 18000)
t = T(.38); add(78, svf(saw(t, 90.0), 200 + 5000 * dec(t, .05), 12) * dec(t, .13), 26000, .9); add(79, sweep(t, 330, 620, .05) * dec(t, .11), 16000)
# cymbals
CY = [1, 1.411, 1.583, 1.932, 2.273, 2.541, 2.932, 3.461, 4.187, 5.03]
t = T(1.15); add(80, hp(metal(t, 412, CY) * .35 + noise(t) * .65, 3200) * (dec(t, .34) + .5 * dec(t, .03)), 30000, .8)
t = T(.85); m = metal(t, 523, CY, False); add(81, bn(.85, [(1600, -24, 300), (2263, -13, 240), (3200, -9, 205), (4525, -2, 5, -9, 190), (6400, -1, 28, -10, 170), (9051, -8, 30, -13, 130)], m) + .5 * bn(.85, [(4525, -3, 8, -12, 180), (6400, -1, 28, -12, 160), (9051, -6, 30, -13, 120)]), 26000, .9)
add(82, (sum(np.sin(2 * np.pi * f * t) * a for f, a in ((812, .7), (1540, .6), (2290, .5), (3370, .4), (4710, .3))) + .15 * hp(noise(t), 5000)) * (dec(t, .28) + .5 * dec(t, .02)) * .6, 26000, .8)
# hand percussion
t = T(.24); j = sum(np.sin(2 * np.pi * f * t + i) for i, f in enumerate((4420, 5010, 5630, 7200, 8870, 11300))) / 6
add(83, (j * .8 + bp(noise(t), 4000, 13000) * .5) * (dec(t, .055) + .7 * np.where(t > .028, dec(t - .028, .03), 0)), 32000, .8)
t = T(.42); add(84, sweep(t, 196, 165, .06) * dec(t, .16) + .5 * np.sin(2 * np.pi * 392 * t) * dec(t, .09) + .3 * np.sin(2 * np.pi * 588 * t) * dec(t, .05) + .2 * bp(noise(t), 1500, 5000) * dec(t, .004), 18000)
t = T(.13); add(85, sweep(t, 310, 420, .01) * dec(t, .025) + .5 * bp(noise(t), 900, 4500) * dec(t, .008)); t = T(.32); add(86, .8 * np.sin(2 * np.pi * 415 * t) * dec(t, .10) + .5 * np.sin(2 * np.pi * 835 * t) * dec(t, .07) + .8 * np.sin(2 * np.pi * 1250 * t) * dec(t, .05) + .5 * np.sin(2 * np.pi * 1670 * t) * dec(t, .035) + .5 * bp(noise(t), 1800, 9000) * dec(t, .012))
t = T(.45); add(87, sweep(t, 92, 66, .09) * dec(t, .17) + .35 * bn(.45, [(566, -14, 30), (1131, -16, 14), (3200, -14, 16), (4525, -10, 18), (6400, -9, 17), (9051, -12, 14)]), 22050); t = T(.30); add(88, sweep(t, 205, 150, .05) * dec(t, .085), 11025); t = T(.16); add(89, tn(t, (795, 1.05, 0, 40), (2300, 1.0, -7, 11)) + bn(.16, [(1131, -13, 20), (1600, -9, 45), (2263, -4, 11), (3200, -5, 16), (4525, -9, 18), (6400, -16, 15)]), 22050)
t = T(.09); add(90, np.sin(2 * np.pi * 2480 * t) * dec(t, .0085) + .25 * np.sin(2 * np.pi * 3150 * t) * dec(t, .007), 28000, 1.0); t = T(.08); add(91, bn(.08, [(3200, -14, 13), (4525, -15, 18), (6400, -5, 14), (9051, -1, 12), (12800, -4, 13)]) * np.minimum(t / .004, 1), 40000, 1.1)
t = T(.16); add(92, bn(.16, [(3200, -16, 55), (4525, -4, 39), (6400, -1, 45), (9051, 0, 34), (12800, -9, 27)]) * np.minimum(t / .016, 1), 36000, 1.1)
t = T(.36); e = sum(np.where(t >= d, dec(t - d, .0065), 0) for d in (0, .0105, .021)) + np.where(t >= .031, .8 * dec(t - .031, .042), 0); add(93, bn(.36, [(566, -17, 999), (800, -7, 999), (1131, -5, 999), (1600, -4, 999), (2263, -4, 999), (3200, -4, 999), (4525, -3, 999), (6400, -3, 999), (9051, -5, 999), (12800, -10, 999)]) * e, 36000, 1.05)
# scratches, zaps, noises
def scr(d, c, a, q=2.5): t = T(d); p = np.interp(t / d, *zip(*c)); s = lp(saw(t, 60 + 420 * np.abs(p)) + noise(t) * .7, 6000); return svf(s, 300 + 3800 * np.abs(p), q, 'bp') * np.minimum(np.abs(p) * 3, 1) * a
add(94, scr(.24, [(0, .1), (.5, 1), (1, .15)], 1.2)); add(95, scr(.24, [(0, 1), (.4, .5), (1, .05)], 1.2)); add(96, scr(.38, [(0, .1), (.22, 1), (.45, 0), (.7, -.9), (1, 0)], 1.2)); add(97, scr(.42, [(0, .8), (.2, 0), (.38, -1), (.55, 0), (.75, .7), (1, 0)], 1.2))
t = T(.45); add(98, sat(bp(noise(t), 200, 2500) * (1 + .8 * np.sign(np.sin(2 * np.pi * 47 * t))) * 3, 3) * dec(t, .22), 18000, .8)
t = T(.26); add(99, sat(sweep(t, 180, 3200, .035) + .4 * noise(t) * dec(t, .05), 3) * dec(t, .09), 26000, .9); add(100, sweep(t, 320, 9500, .045) * dec(t, .10), 32000, .9)
t = T(.9); add(101, lp(sum(np.sin(2 * np.pi * f * t + i) for i, f in enumerate((82, 123, 165, 247, 331))) / 3 + .35 * noise(t), 1200) * (t / .9) ** 2.2, 11025)
t = T(.8); add(102, (np.sin(2 * np.pi * 1450 * t + 9 * np.sin(2 * np.pi * 7.5 * t)) + .25 * bp(noise(t), 1200, 3000)) * np.minimum(t / .03, 1) * dec(t, .4), 16000, .8)
t = T(.42); add(103, bn(.42, [(800, -20, 40), (1600, -18, 100), (2263, -13, 100), (3200, -11, 110), (4525, -2, 62), (6400, -6, 52), (9051, -14, 40)], metal(t, 940, [1, 1.47, 2.09, 2.56, 3.39, 4.08, 5.3, 6.7], False)), 30000); t = T(.05); add(104, svf(noise(t), 400 + 5000 * dec(t, .006), 6, 'bp') * dec(t, .012) * 2, 28000)
t = T(.36); add(105, svf(sat(ks(t, 146.8, .3, 7000), 3), 500 + 1900 * np.sin(np.pi * np.minimum(t / .22, 1)), 5, 'bp') * 1.6 * dec(t, .25), 22050)
t = T(1.0); g = ks(t, 82.41, .22, 7000) + ks(t, 123.47, .22, 7000) + ks(t, 164.81, .22, 7000); add(106, lp(sat(g, 9), 4200) * dec(t, .9), 18000, .85)
t = T(.42); add(107, sat(sum(sum(np.sin(2 * np.pi * f * h * t) * a for h, a in ((1, 1), (2, .7), (3, .4), (4, .3), (8, .2))) for f in (130.81, 155.56, 196.0, 261.63)) * .16, 1.5) * np.minimum(t / .002, 1) * gate(t, .2, .06), 26000)
t = T(1.1); add(108, lp(saw(t, 55.0) + saw(t, 55.0, .006), 420) * np.minimum(t / .18, 1) * dec(t, 1.4), 8000); add(109, sat(lp(saw(t, 55.0) + .4 * saw(t, 110.3), 600) * 1.4, 1.4) * (dec(t, .7)), 11025)
t = T(.8)
for n, (c, d, q) in enumerate(((260, .05, 1.5), (420, .12, 2.5), (900, .3, 2.0), (180, .16, 14))): add(110 + n, sat(svf(saw(t, 55.0) * .8, c + (3200 if n != 3 else 2600) * dec(t, d) * (.3 if n == 0 else 1), q), 1.5) * dec(t, .4), 16000 if n < 2 else 24000)
t = T(.7); l = 1 + .06 * np.sign(np.sin(2 * np.pi * 9 * t)); add(114, saw(t, 440 * dec(t, .5) * l) * .6 * dec(t, .25), 24000, .8)
t = T(.9); add(115, svf(ks(t, 196.0, .12, 9000) * 1.2, 500 + 5000 * dec(t, .3), 7) * dec(t, .5), 24000, .9); add(116, svf(ks(t, 196.0, .12, 9000) * (1 + .3 * np.sin(2 * np.pi * 6 * t)), 2600 + 1500 * np.sin(2 * np.pi * 6 * t), 5) * dec(t, .5), 24000, .9)
t = T(.8); add(117, np.sin(2 * np.pi * 1900 * t + 30 * np.sin(2 * np.pi * 5 * t)) * dec(t, .7), 16000, .7); t = T(.4); add(118, saw(t, 330 * (1 + 1.0 * (1 - dec(t, .03)))) * .6 * dec(t, .14), 26000, .8)
t = T(.9); add(119, sum(np.sin(2 * np.pi * 880 * r * (t + .008 * (1 - dec(t, .2)) * -1)) * a * dec(t, d) for r, a, d in ((1, .6, .35), (2.76, .45, .2), (5.4, .3, .1), (8.93, .2, .05))), 28000, .8)
t = T(.4); add(120, sum(np.sin(2 * np.pi * f * t) * a * dec(t, d) for f, a, d in ((640, .6, .07), (1130, .6, .09), (1874, .5, .06), (2960, .4, .04), (4130, .3, .03))) + .4 * bp(noise(t), 1500, 6000) * dec(t, .004), 26000, .9)

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]
def adpcm(x):
    p = i = 0; out = []; back = []
    for v in x:
        st = STEP[i]; d = int(v) - p; c = 0
        if d < 0: c = 8; d = -d
        if d >= st: c |= 4; d -= st
        if d >= st >> 1: c |= 2; d -= st >> 1
        if d >= st >> 2: c |= 1
        q = st >> 3
        if c & 4: q += st
        if c & 2: q += st >> 1
        if c & 1: q += st >> 2
        p = max(-32768, min(32767, p - q if c & 8 else p + q)); i = max(0, min(88, i + IDX[c & 7])); out.append(c); back.append(p)
    if len(out) & 1: out.append(0)
    return bytes(out[k] | out[k + 1] << 4 for k in range(0, len(out), 2)), np.array(back)
data = bytearray(); tab = [None] * 121; done = {}
wav = sys.argv[sys.argv.index('--wav') + 1] if '--wav' in sys.argv else None
if wav: os.makedirs(wav, exist_ok=True)
for i in range(121):
    e = S[i]
    if len(e) == 2: b, k = e; o, n, r, g, _ = done[b]; tab[i] = (o, n, r, g, k * 100); continue
    x, rate, gain, tune = e; k = gcd(rate, SR); y = resample_poly(x, rate // k, SR // k); y = y / max(1e-9, np.abs(y).max()) * 30500
    c, back = adpcm(y); done[i] = tab[i] = (len(data), len(y), rate, int(round(gain * 100)), tune); data += c
    if wav:
        w = wave.open(f'{wav}/{i:03d}.wav', 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate); w.writeframes(back.astype('<i2').tobytes()); w.close()
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
with open(here + '/dsp/drums.h', 'w') as f:
    f.write('/* made by tools/make_drums.py: every sound synthesised there. SPDX-License-Identifier: MPL-2.0 */\n#pragma once\n#include <stdint.h>\n'
            'typedef struct { uint32_t off, n; uint16_t rate; uint8_t gain, rsv; int16_t tune; } drum_smp_t;\n')
    f.write('static const drum_smp_t DRUM[121] = {\n' + ''.join('    {%d, %d, %d, %d, 0, %d},\n' % t for t in tab) + '};\n')
    f.write('static const uint8_t DRUM_DATA[%d] = {\n' % len(data)); 
    for k in range(0, len(data), 32): f.write(','.join(map(str, data[k:k + 32])) + ',\n')
    f.write('};\n')
print(len(data), 'bytes of sounds;', sum(1 for i in S if len(S[i]) == 4), 'sounds,', round(sum(d[1] / d[2] for d in done.values()), 1), 's')
