#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The 121 rhythm sounds: the same kinds of sound in the same order as the instrument list in the AN200's manual, so its patterns call up
something that fits. Nothing of Yamaha's: the bass drums, the plucked basses, the hats and the cymbals are public domain recordings (free_samples.py, samples/),
all the others are synthesised here from scratch.
They follow measurements of recordings: single hits of the DX200, which has the same sounds, by Legowelt, and patterns of the
AN200 captured by P. J. Drongowski, audio beside MIDI. Pitch curves, levels and decay times are numbers typed in here; no audio.
Writes dsp/drums.h: 4-bit ADPCM, or six bits where there is noise (logq.py), and a table of where each one is. --wav DIR writes them out to listen to."""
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

# ---- what single hits show. The DX200 has the same rhythm sounds as the AN200 (the same list in both manuals, the same waves in recordings of
# both), and Legowelt's recordings of them, one by one, are on the Internet Archive. Measured on those: pitch, level and decay of the body, level and decay of the
# noise in half octaves, partials of what rings (drum_fit.py), and below the harmonics and movements of the basses, chords and effects.
_N = np.random.default_rng(11).uniform(-1, 1, 1 << 18)
def md(d, tone=(), noise=(), modes=(), drive=0, gate=None):
    """tone: (ms, Hz, dB).. a gliding sine through those points; noise: (Hz, dB, ms[, dB, ms]).. half octaves; modes: (Hz, dB, ms).."""
    t = T(d); o = np.zeros(len(t))
    if tone:
        a = np.array(tone, float); f = np.exp(np.interp(t * 1000, a[:, 0], np.log(a[:, 1]))); g = 10 ** (np.interp(t * 1000, a[:, 0], a[:, 2]) / 20); s = np.sin(2 * np.pi * np.cumsum(f) / SR) * g
        o += np.tanh(s * drive) / np.tanh(drive) if drive else s
    for f, a, q in modes: o += 10 ** (a / 20) * np.sin(2 * np.pi * f * t + f) * np.exp(-t * 1000 / q)
    if noise:
        n = 1 << int(np.ceil(np.log2(len(t) + 4000))); F = np.fft.rfft(np.roll(_N, int(d * 1e4))[:n]); f = np.maximum(np.fft.rfftfreq(n, 1 / SR), 1)
        for c, *z in noise:
            y = np.fft.irfft(F * np.exp(-.5 * (np.log2(f / c) / .2) ** 2), n)[:len(t)]; y /= np.sqrt((y ** 2).mean() + 1e-12); o += .4 * y * sum(10 ** (z[k] / 20) * np.exp(-t * 1000 / z[k + 1]) for k in range(0, len(z), 2))
    if gate: o *= np.where(t * 1000 < gate, 1, np.exp(-(t * 1000 - gate) / 4))
    return o
def be(d, ms, bands):                    # noise whose octaves follow levels at these times
    t = T(d); n = 1 << int(np.ceil(np.log2(len(t) + 4000))); F = np.fft.rfft(np.roll(_N, 777)[:n]); f = np.maximum(np.fft.rfftfreq(n, 1 / SR), 1); o = np.zeros(len(t))
    for c, z in bands: y = np.fft.irfft(F * np.exp(-.5 * (np.log2(f / c) / .36) ** 2), n)[:len(t)]; o += y / np.sqrt((y ** 2).mean()) * 10 ** (np.interp(t * 1000, ms, z) / 20)
    return o * .4
def glide(t, *q): a = np.array(q, float); return np.exp(np.interp(t * 1000, a[:, 0], np.log(a[:, 1])))
def lev(t, *q): a = np.array(q, float); return 10 ** (np.interp(t * 1000, a[:, 0], a[:, 1]) / 20)
def hs(f, amp, top=16000, sr=SR):        # harmonics of a moving pitch: amp(h, Hz) or their levels in dB
    p = 2 * np.pi * np.cumsum(f) / sr; o = np.zeros(len(f)); h = 1
    while (h <= len(amp)) if isinstance(amp, (list, tuple)) else (h * f.min() < top and h < 400):
        a = np.full(len(f), 10 ** (amp[h - 1] / 20)) if isinstance(amp, (list, tuple)) else amp(h, h * f); o += np.where(h * f < min(top, .47 * sr), a, 0) * np.sin(h * p); h += 1
    return o
LOOP = {}
def held(i, x, rate, loop, fall=0, gain=1.0): S[i] = (np.asarray(x, float), rate, gain, 0); LOOP[i] = (loop, fall)   # goes on from sample `loop` while the note is held, dying by fall/10 s
from drum_fit import FIT
for i, (d, rate, drive, g, tone, noi, modes) in FIT.items(): add(i, md(d, tone, noi, modes, drive, g), rate)
t = T(.40); e = lev(t, (0, -3), (4, -4), (9, -30), (12, -1), (16, -4), (21, -30), (24, -5), (29, -12), (33, -1), (50, -6), (80, -12), (140, -22), (250, -30), (400, -45))
add(93, bn(.40, [(566, -16, 999), (800, -4, 999), (1131, 0, 999), (1600, -4, 999), (2263, -5, 999), (3200, -6, 999), (4525, -7, 999), (6400, -9, 999), (9051, -13, 999), (12800, -17, 999)]) * e, 36000)
add(91, bn(.045, [(4525, -13, 999), (6400, -5, 999), (9051, 0, 999), (12800, -1, 999)]) * lev(T(.045), (0, -24), (2, -13), (5, -6), (11, 0), (23, -2), (28, -10), (33, -28), (45, -45)), 40000)
add(92, bn(.085, [(2263, -22, 999), (3200, -12, 999), (4525, -2, 999), (6400, 0, 999), (9051, -3, 999), (12800, -7, 999)]) * lev(T(.085), (0, -32), (4, -18), (10, -8), (20, -1), (42, -3), (50, -9), (60, -21), (85, -42)), 38000)
# scratches: how the octaves rise and fall, and the tone that is dragged through them
ms = (0, 20, 40, 65, 90, 120, 150, 180, 210, 240, 280); SW = ([(0, 900), (95, 1900), (190, 900)], [(0, 800), (125, 1900), (265, 500)], [(0, 1400), (70, 1200), (118, 300), (170, 1200), (235, 1500)], [(0, 1500), (50, 1100), (95, 300), (170, 1300), (200, 1600), (270, 700)])
SB = ([(110, [-29, -19, -15, -18, -3, -8, -18, -45]), (230, [-19, -25, -22, -6, -5, -12, -17, -55]), (460, [-22, -12, -27, -13, -16, -15, -20, -60]), (920, [-22, -11, -10, -4, -5, -11, -21, -60]), (1850, [-26, -16, -12, -3, -5, -10, -26, -60]), (3700, [-33, -19, -12, -6, -4, -15, -40, -60]), (7400, [-36, -33, -15, -5, -6, -22, -54, -60])],
      [(110, [-24, -16, -12, -6, -3, -17, -21, -22, -28, -18, -28]), (230, [-24, -20, -13, -16, -5, -20, -22, -23, -17, -20, -32]), (460, [-23, -16, -15, -18, -18, -24, -15, -11, -23, -24, -37]), (920, [-32, -15, -13, -8, -6, -11, -5, -17, -22, -24, -44]), (1850, [-44, -20, -13, -10, -8, -8, -15, -19, -29, -47, -55]), (3700, [-57, -27, -18, -10, -6, -5, -14, -26, -50, -59, -60]), (7400, [-60, -43, -27, -14, -10, -9, -25, -46, -58, -60, -60])],
      [(110, [-27, -18, -10, -13, -23, -6, -18, -13, -15, -45, -52]), (230, [-33, -20, -21, -22, -15, -12, -15, -22, -20, -60, -60]), (460, [-39, -20, -18, -6, -10, -17, -8, -14, -19, -60, -60]), (920, [-37, -7, -10, -8, -8, -28, -12, -7, -9, -60, -60]), (1850, [-35, -6, -5, -7, -9, -43, -8, -3, -5, -60, -60]), (3700, [-37, -8, -4, -12, -25, -52, -22, -3, -8, -60, -60]), (7400, [-46, -24, -20, -31, -41, -58, -39, -23, -22, -60, -60])],
      [(110, [-20, -18, -9, -21, -14, -13, -13, -13, -13, -20, -45]), (230, [-22, -21, -12, -24, -13, -8, -7, -8, -18, -23, -60]), (460, [-25, -11, -12, -18, -12, -12, -10, -11, -21, -26, -60]), (920, [-22, -8, -8, -21, -24, -15, -4, -5, -11, -26, -60]), (1850, [-18, -2, -7, -28, -30, -25, -6, -2, -5, -24, -60]), (3700, [-18, -7, -17, -30, -30, -32, -13, -8, -8, -33, -60]), (7400, [-33, -26, -35, -44, -45, -46, -32, -26, -26, -51, -60])])
for k in range(4): d = (.23, .30, .285, .28)[k]; t = T(d); q = SB[k]; p = 2 * np.pi * np.cumsum(glide(t, *SW[k])) / SR; e = lev(t, *zip(ms, q[3][1])); add(94 + k, be(d, ms[:len(q[0][1])], q) * .55 + (np.sin(p) + .8 * np.sin(1.62 * p + 1) + .5 * np.sin(2.7 * p) + .3 * np.sin(4.1 * p)) * e * .5, 26000 if k < 2 else 20000)
# a distorted saw that sinks and breaks into single strokes; a saw falling an octave each 91 ms until its edges are heard one by one
t = T(.49); f = glide(t, (0, 300), (10, 262), (20, 160), (50, 129), (80, 96), (120, 84), (170, 79), (230, 68), (300, 50), (380, 38), (450, 32)); add(98, sat(hs(f, lambda h, F: 1 / h ** .75 / (1 + (F / 5000) ** 2), 9000) * 1.5, 2) * lev(t, (0, -5), (300, 0), (420, -3), (465, -10), (490, -40)), 18000)
t = T(.66); add(99, hs(1536 * 2 ** (-t / .091), lambda h, F: 1 / h / (1 + (F / 9000) ** 4), 11000) * lev(t, (0, 0), (600, 0), (660, -12)), 21000)
t = T(.57); f = 5250 * 2 ** (-np.maximum(t - .073, 0) / .072); add(100, np.sin(2 * np.pi * np.cumsum(f * (1 + .24 * np.sin(2 * np.pi * 131 * t))) / SR) * lev(t, (0, -9), (75, -8), (200, -6), (330, -1), (400, 0), (480, -8), (520, -20), (570, -40)), 24000)
rm = (0, 60, 120, 180, 240, 300, 360, 420, 500, 600, 700, 790); add(101, be(.80, rm, [(100, [-35, -28, -29, -21, -8, -11, -29, -12, -14, -14, -14, -24]), (200, [-33, -28, -25, -22, -9, -15, -28, -20, -17, -15, -24, -29]), (420, [-40, -44, -40, -31, -26, -21, -34, -28, -27, -23, -33, -44]), (850, [-48, -55, -50, -44, -37, -31, -29, -26, -20, -22, -35, -52]), (1700, [-49, -47, -40, -33, -24, -24, -16, -17, -10, -16, -26, -48]), (3300, [-48, -43, -37, -30, -20, -20, -16, -16, -8, -13, -22, -46]), (6500, [-53, -51, -46, -40, -29, -31, -30, -32, -27, -30, -35, -52])]), 20000)
t = T(.42); w = 2 * np.pi * 34.2 * t; u = .55 - .45 * np.cos(2 * np.pi * 28.6 * t + .3); add(102, (np.sin(2 * np.pi * 3390 * t + 2.6 * np.sin(w)) + .36 * np.sin(2 * np.pi * 2750 * t + 2 * np.sin(w + 1)) + .14 * be(.42, (0, 400), [(1200, [-9, -9]), (400, [-10, -10]), (5200, [0, 0]), (11000, [0, 0])])) * u * lev(t, (0, 0), (50, -1), (100, -6), (200, -14), (300, -25), (420, -38)), 24000)
t = T(.62); f = glide(t, (0, 3500), (4, 1700), (10, 800), (16, 620), (60, 480), (420, 62), (620, 56)); add(78, (np.sin(2 * np.pi * np.cumsum(f) / SR) + .16 * np.sin(4 * np.pi * np.cumsum(f) / SR)) * lev(t, (0, -20), (8, -13), (60, -13), (150, -9), (250, -6), (340, -1), (405, 0), (425, -13), (480, -14), (555, -20), (585, -40)) + be(.62, (0, 6, 30, 120, 300), [(1500, [-18, -24, -34, -40, -60]), (4000, [-22, -32, -42, -52, -60])]), 12000)
t = T(.18); add(104, np.sin(2 * np.pi * np.cumsum(glide(t, (0, 1300), (28, 1700), (40, 2150), (64, 2756), (88, 3675), (100, 4410), (136, 5512))) / SR) * lev(t, (0, -4), (15, -3), (30, -5), (50, -9), (70, -12), (90, -16), (110, -23), (140, -31), (180, -44)) + be(.18, (0, 15, 30, 50, 90, 140, 180), [(1200, [-10, -12, -22, -32, -48, -60, -60]), (2400, [-18, -13, -15, -17, -30, -55, -60]), (4800, [-26, -24, -23, -22, -21, -36, -46]), (9600, [-36, -34, -35, -34, -34, -42, -50])]), 26000)
# guitars: a fifth on C, its harmonics all multiples of 65.4 Hz; the first with the filter closing over it
GA = {2: -15, 3: -11, 5: -11, 6: -9, 8: 0, 9: -3, 10: -10, 11: -12, 12: 0, 13: -15, 14: -17, 18: -15, 20: -17, 26: -17, 29: -14, 32: -13, 33: -16, 34: -10, 36: -18, 39: -16, 42: -16, 53: -17}
GP = {2: -14, 3: -10, 6: -2, 7: -14, 8: -5, 9: -4, 12: -6, 14: -10, 16: -11, 17: -15, 18: 0, 21: -3, 22: -7, 24: -6, 25: -14, 26: -10, 27: -11, 28: -13, 30: -11, 31: -14, 33: -11, 39: -14, 45: -17, 52: -18, 60: -20, 70: -24}
t = T(.50); add(105, sum(10 ** (a / 20) * np.sin(2 * np.pi * 65.406 * h * t + h * h) * lev(t, (0, 0), (120, -1 - h * .12), (230, -3 - h * .3), (300, -9 - h * .5), (400, -18 - h * .6), (500, -32 - h * .7)) for h, a in GA.items()), 20000)
r = 13081; n = 200 * 24; k = np.arange(n + 1200); held(106, sum(10 ** (a / 20) * (np.sin(2 * np.pi * h * k / 200 + h * h) + .5 * np.sin(2 * np.pi * (h + ((h % 3) - 1) / 24) * k / 200 + h)) for h, a in GP.items()), r, 1200)
t = T(.37); f = glide(t, (0, 1.045), (20, 1.01), (50, 1)); p = 2 * np.pi * np.cumsum(f) / SR
add(107, sum(10 ** (a / 20) * np.sin(q * p + q) * lev(t, (0, 0), (28, 0), (50, -7 + c), (150, -10 + c), (300, -15 + c), (370, -24 + c)) for q, a, c in ((260, -7, 2), (311, -8, 2), (392, -4, 1), (523, -12, 0), (627, 0, -3), (790, -2, 3), (1042, -14, 0), (1248, -15, 0), (1575, -10, -1), (1880, -16, 0), (2100, -9, 0), (2496, -10, 0), (3150, -15, 0), (4190, -20, -4))), 18000)
# the basses. A square, filtered; a plucked string an octave under its loudest partials; a drone, a saw through a filter closed, half open, open and ringing
def per(n, m, amp): k = np.arange(n * m); return sum(10 ** (amp(h) / 20) * np.sin(2 * np.pi * h * k / n) for h in range(1, int(.47 * n)))
SQ = ((0, 0), (981, -1), (1373, -2), (2027, -4), (2680, -7), (3334, -11), (3988, -16), (4640, -22), (5300, -28), (5950, -35)); held(0, per(180, 6, lambda h: -20 * np.log10(h) + np.interp(h * 65.406, *zip(*SQ)) if h & 1 else -200), 11773, 360)
PB = ((-13, -15, -17, -18, -20, -26), (0, 0, 0, -2, -4, -10), (-1, -1, -2, -6, -9, -15), (-7, -8, -10, -20, -25, -31), (-14, -16, -19, -29, -31, -37), (-26, -25, -28, -47, -50, -56), (-27, -27, -29, -54, -62, -66), (-25, -27, -31, -62, -67, -73), (-27, -32, -36, -70, -80, -80), (-33, -41, -41, -75, -80, -80), (-42, -46, -53, -80, -80, -80), (-49, -51, -50, -80, -80, -80))
k = np.arange(256 * 40); t = k / 8372 * 1000; x = sum(10 ** (np.interp(t, (10, 60, 150, 400, 1000, 1250), z[:5] + (z[4] - 1,)) / 20) * np.sin(2 * np.pi * h * k / 256 + h) for h, z in enumerate(PB, 1)); y = resample_poly(bn(.05, [(1131, -10, 4), (2263, -12, 3), (3200, -16, 2)]), 299, 1575); x[:len(y)] += y; held(24, x, 8372, 256 * 36, 23)
DR = (-16, 0, -5, -19, -29, -46); a = lambda h: DR[h - 1] if h <= 6 else -200; held(109, per(64, 12, a), 4186, 256, 26); k = np.arange(64 * 24); held(108, per(64, 24, a) * np.minimum(k / 4186 / .16, 1), 4186, 64 * 20, 40)
def lpf(fc, q=0): return lambda h: -20 * np.log10(h) - 10 * np.log10(1 + (h * 65.406 / fc) ** 8) + (q / (1 + ((h * 65.406 - fc) / (fc * .09)) ** 2) if q else 0)
RS = ((1, -5), (3, 0), (13, 0), (15, 1), (17, 4), (19, 9), (21, 17), (23, 11), (25, 3), (27, -6), (29, -17), (31, -13), (33, -9), (40, -3), (50, -4), (60, -9), (80, -18), (110, -40))
held(110, per(64, 8, lpf(230)), 4186, 128); held(111, per(160, 6, lpf(1000)), 10465, 320); held(112, per(340, 4, lambda h: -20 * np.log10(h)), 22238, 680); held(113, per(240, 4, lambda h: -20 * np.log10(h) + np.interp(h, *zip(*RS))), 15697, 480)
# digital waves: a third harmonic falling an octave each 857 ms under a saw-shaped tremolo; two sitars; a siren; a note that dips and springs up
n = int(3.45 * 8372) // 128 * 128; k = np.arange(n + 1280); t = k / 8372; f = np.maximum(1066 * 2 ** (-t / .857), 65.406); m = t * 10.77 % 1; w = np.clip(1.15 - t / 3.45, 0, 1); x = hs(f, [-20, -13, 0, -5, -24, -32], 4000, 8372) * (.62 + .38 * t / 3.5) * (1 - w * m) ** 1.6; held(114, x, 8372, n)
SI = [-24, -14, 0, -3, -20, -60, -20, -21, -40, -12, -17, -40, -34, -40, -40, -40, -22]; held(115, per(64, 40, lambda h: SI[h - 1] if h <= 17 else -200), 16744, 64 * 20, 50)
t = T(.44); f = 261.63 * (1 + .17 * np.exp(-t / .022)) * (1 + .034 * np.where(t > .1, (t / .080 % 1) - .5, 0)); add(116, hs(f, SI) * lev(t, (0, 2), (50, -1), (100, -4), (150, -8), (200, -11), (300, -17), (440, -26)), 12000)
n = 902; k = np.arange(n * 2); w = 2 * np.pi * k / n; p = 2 * np.pi * 112 * k / n + 1056 * .078 / 9.42 * np.sin(w); held(117, np.sin(p) + .45 * np.sin(2 * p) + .22 * np.sin(3 * p), 8500, n)
t = T(.80); f = glide(t, (0, 550), (20, 412), (40, 292), (60, 211), (80, 152), (92, 138), (100, 142), (120, 203), (140, 290), (160, 397), (185, 525)) * (1 + .025 * np.sin(2 * np.pi * 7 * t) * (t > .185)); add(118, hs(f, lambda h, F: 1 / h ** 1.25, 9000) * lev(t, (0, 1), (25, 0), (50, -1), (100, -3), (150, -5), (200, -7), (300, -11), (400, -15), (600, -23), (800, -32)), 16000)
# What a second round of measuring showed: beside the hits, the sounds above were 2 to 5 dB quieter at the same peak and short of their lowest octave,
# so thin and hidden under the synth. HIT makes the ones that were furthest off anew, FINISH fills out the others octave by octave and drives them until
# they are as dense, LEVEL is how loud each one is at the level all the hits were recorded at (effects louder, as in whole patterns).
from drum_hits import HIT, FINISH, LEVEL
NB = [250 * 2 ** (k / 2) for k in range(13)]
_M = np.random.default_rng(23).uniform(-1, 1, 1 << 17); _B = {}
def nband(n, k):
    if k not in _B: F = np.fft.rfft(_M); f = np.maximum(np.fft.rfftfreq(len(_M), 1 / SR), 1); y = np.fft.irfft(F * np.exp(-.5 * (np.log2(f / NB[k]) / .2) ** 2)); _B[k] = y / np.sqrt((y ** 2).mean())
    return np.take(_B[k], np.arange(k * 3000, k * 3000 + n), mode='wrap')
def hit(q):
    n = int(q['ms'] * 44.1); t = np.arange(n) / 44.1; o = np.zeros(n); P = q['t']; at = lambda z: 10 ** (np.interp(t, P, z) / 20)
    if q['hz']:
        p = 2 * np.pi * np.cumsum(np.exp(np.interp(t, P, np.log(q['hz'])))) / SR + q['ph']
        for h, z in enumerate(q['tone'], 1): o += at(z) * np.sin(h * p)
    for on, f, a, d in q['ring']: u = np.maximum(t - on, 0); o += (t >= on) * 10 ** (a / 20) * np.exp(-u / d) * np.sin(2 * np.pi * f * u / 1000)
    for k, z in enumerate(q['noise']):
        if z: o += nband(n, k) * at(z)
    return np.tanh(o * q['drive']) if q['drive'] else o
def finish(x, g, dr):                    # octave gains, minimum phase: nothing sounds before the stroke
    n = 1 << int(np.ceil(np.log2(len(x) + 8192))); f = np.maximum(np.fft.rfftfreq(n, 1 / SR), 1); m = np.interp(np.log2(f), np.log2([45, 90, 180, 350, 700, 1400, 2800, 5600, 11200]), g) * np.log(10) / 20
    w = np.zeros(n); w[0] = w[n // 2] = 1; w[1:n // 2] = 2; y = np.fft.irfft(np.fft.rfft(x, n) * np.exp(np.fft.rfft(np.fft.irfft(m, n) * w)), n)[:len(x)]; y /= np.abs(y).max(); return np.tanh(y * dr) / np.tanh(dr) if dr else y
for i, (r, q) in HIT.items(): add(i, hit(q), r)
from free_samples import FREE                       # what was made above for these numbers makes way
def load(n): w = wave.open(os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + '/samples/' + n, 'rb'); return np.frombuffer(w.readframes(w.getnframes()), '<i2') / 32768.
for i, (g, dr) in FINISH.items(): S[i] = (finish(S[i][0], g, dr),) + S[i][1:]
for i, x in S.items():
    if len(x) == 4: S[i] = x[:2] + (LEVEL.get(i, 85) / 100, 0)
for i, (n, r, g, lo, fl) in FREE.items():
    LOOP.pop(i, 0); S[i] = (load(n), r, g / 100, 0)
    if lo: LOOP[i] = (lo, fl)

from free_samples import METAL, OURS
import logq
for i, (n, r, g) in METAL.items(): S[i] = (resample_poly(load(n), SR // gcd(r, SR), r // gcd(r, SR)), r, S[i][2] * g, 0)
for i, (n, r, g, _) in OURS.items(): S[i] = (load(n), r, g, 0)
# four bits are good for a kick (30 to 50 dB) and put sand under all that is noise (12 dB): that gets eight, on a logarithmic scale, 38 dB at every
# level, down into the last of a tail; or six, 27 dB, led under the sound's own spectrum
EIGHT = {51, 52, 53, 54, 55, 56, 57, 58, 60, 61, 62, 63, 64, 65, 66, 67, 69, 71, 73, 90, 91, 92, 93, 94, 95, 97, 99, 106, 115, 118, 119}
SIX = {59, 68, 70, 72, 74, 76, 80, 81, 82, 83, 89, 96, 102, 103, 104, 116, 120}
EIGHT |= {i for i, q in OURS.items() if q[3] == 8}; EIGHT -= {i for i, q in OURS.items() if q[3] == 6}; SIX = (SIX - EIGHT) | {i for i, q in OURS.items() if q[3] == 6}

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]
def adpcm(X, keep=24):                   # all sounds at once; of every path through the codes the `keep` best go on, and the first step size is chosen too
    ST = np.array(STEP); IX = np.array(IDX); m = len(X); n = max(map(len, X)); Y = np.zeros((m, n)); L = np.array([len(x) for x in X])
    for j, x in enumerate(X): Y[j, :len(x)] = x
    codes = np.arange(16); lo = codes & 7; sg = np.where(codes & 8, -1, 1)
    p = np.zeros((m, 89), int); i = np.tile(np.arange(89), (m, 1)); e = np.zeros((m, 89)); back = []; sel = []; r = np.arange(m)[:, None]
    for t in range(n):
        st = ST[i][:, :, None]; d = (st >> 3) + np.where(lo & 4, st, 0) + np.where(lo & 2, st >> 1, 0) + np.where(lo & 1, st >> 2, 0)
        q = np.clip(p[:, :, None] + sg * d, -32768, 32767); c = e[:, :, None] + (q - Y[:, t, None, None]) ** 2; k = c.shape[1]; c = c.reshape(m, -1)
        o = np.argpartition(c, keep, 1)[:, :keep]; back.append(o // 16); sel.append(o % 16); e = c[r, o]; e -= e.min(1)[:, None]; p = q.reshape(m, -1)[r, o]; i = np.clip(i[r, o // 16] + IX[lo[o % 16]], 0, 88)
        done = t + 1 >= L; e[done] = np.where(np.arange(keep) == e[done].argmin(1)[:, None], 0, 1e18) if done.any() else e[done]
    w = e.argmin(1); C = np.zeros((m, n), int); q = np.arange(m)
    for t in range(n - 1, -1, -1): C[:, t] = sel[t][q, w]; w = back[t][q, w]
    out = []
    for j in range(m):
        c = C[j, :L[j]]; k = int(w[j]); pr = 0; b = np.empty(L[j]); i0 = k
        for t, v in enumerate(c):
            st = STEP[k]; d = (st >> 3) + (st if v & 4 else 0) + (st >> 1 if v & 2 else 0) + (st >> 2 if v & 1 else 0); pr = max(-32768, min(32767, pr - d if v & 8 else pr + d)); k = max(0, min(88, k + IDX[v & 7])); b[t] = pr
        c = np.append(c, 0) if len(c) & 1 else c; out.append((bytes([i0]) + bytes((c[::2] | c[1::2] << 4).tolist()), b))   # the first byte: the step size to begin with
    return out
data = bytearray(); tab = [None] * 121; done = {}
wav = sys.argv[sys.argv.index('--wav') + 1] if '--wav' in sys.argv else None
if wav: os.makedirs(wav, exist_ok=True)
Y = {}
for i in range(121):
    if len(S[i]) == 4: x, rate = S[i][:2]; k = gcd(rate, SR); y = x if i in LOOP else resample_poly(x, rate // k, SR // k); Y[i] = y / max(1e-9, np.abs(y).max()) * 30500
order = sorted(Y, key=lambda i: len(Y[i])); CODE = {}
def pcm(y): y = np.round(y).astype('<i2'); return bytes([255]) + y.tobytes(), y.astype(float)    # a wave of a few periods goes round clean, in 16 bits: 255 where the step size would be
CODE.update({i: pcm(Y[i]) for i in order if i in LOOP and len(Y[i]) <= 1500}); CODE.update({i: (lambda q: (bytes([253 if i in EIGHT else 254]) + bytes(q[0]), q[1] * 32768.))(logq.enc(Y[i] / 32768., 8 if i in EIGHT else 6)) for i in order if i in SIX | EIGHT and i not in LOOP}); order = [i for i in order if i not in CODE]
for k in range(0, len(order), 22): g = order[k:k + 22]; CODE.update(zip(g, adpcm([Y[i] for i in g])))   # the short ones together
for i in range(121):
    e = S[i]
    if len(e) == 2: b, k = e; o, n, lp0, r, g, fl, _ = done[b]; tab[i] = (o, n, lp0, r, g, fl, k * 100); continue
    x, rate, gain, tune = e; lp0, fl = LOOP.get(i, (0, 0)); y = Y[i]; c, back = CODE[i]
    done[i] = tab[i] = (len(data), len(y), lp0, rate, min(255, int(round(gain * 100))), fl, tune); data += c
    if wav:
        w = wave.open(f'{wav}/{i:03d}.wav', 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate); z = back if i not in LOOP else np.concatenate([back] + [back[lp0:]] * int(1 + 2.5 * rate / (len(back) - lp0)))[:int(2.5 * rate)] * (np.exp(-np.maximum(np.arange(int(2.5 * rate)) - lp0, 0) / rate / (fl / 10)) if fl else 1); w.writeframes(np.asarray(z).astype('<i2').tobytes()); w.close()
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
with open(here + '/dsp/drums.h', 'w') as f:
    f.write('/* made by tools/make_drums.py: every sound synthesised there. SPDX-License-Identifier: MPL-2.0 */\n#pragma once\n#include <stdint.h>\n'
            'typedef struct { uint32_t off, n, loop; uint16_t rate; uint8_t gain, fall; int16_t tune; } drum_smp_t;   /* loop: from here again while held (0: to the end and out), dying by fall tenths of a second */\n')
    f.write('static const drum_smp_t DRUM[121] = {\n' + ''.join('    {%d, %d, %d, %d, %d, %d, %d},\n' % t for t in tab) + '};\n')
    f.write('static const uint8_t DRUM_DATA[%d] = {\n' % len(data)); 
    for k in range(0, len(data), 32): f.write(','.join(map(str, data[k:k + 32])) + ',\n')
    f.write('};\n')
print(len(data), 'bytes of sounds;', sum(1 for i in S if len(S[i]) == 4), 'sounds,', round(sum(d[1] / d[3] for d in done.values()), 1), 's')
