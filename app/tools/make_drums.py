#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The 121 rhythm sounds, all synthesised here from scratch (no recordings, nothing of Yamaha's): the same kinds of
sound in the same order as the instrument list in the AN200's manual, so its patterns call up something that fits.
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
add(12, sat(np.sin(2 * np.pi * 32.703 * t) + 0.12 * np.sin(4 * np.pi * 32.703 * t), 1.4) * dec(t, 0.9) * np.minimum(t / 0.004, 1), 8000, 1.0)
x = ks(t, f, 0.32, 5000); add(24, sat(lp(x, 2600) * 2 + 0.5 * hp(noise(t), 1500) * dec(t, 0.004), 1.5) * dec(t, 0.6), 22050)
for b in (0, 12, 24):
    for k in range(1, 12): S[b + k] = b, k
# bass drums. Recordings of the instrument show how its house kicks move: from about 300 Hz down to 65 with a time constant near 27 ms,
# held flat for the first 45 ms, then gone 20 dB by 90 ms: short, round, high. These follow that shape, each its own way
def hold(t, at, tau, tail=.0, tt=.12): return np.minimum(1, np.exp(-(t - at) / tau)) * (1 - tail) + tail * dec(t, tt)
t = T(0.95); add(36, (sweep(t, 49, 105, 0.018) * dec(t, 0.33) + 0.25 * lp(noise(t), 3000) * dec(t, 0.002)), 11025, 1.1)
t = T(0.30); add(37, sat(sweep(t, 66, 280, 0.022) * hold(t, .03, .05, .1), 1.6) + 0.3 * bp(noise(t), 1500, 5000) * dec(t, 0.004))
t = T(0.16); add(38, sat(sweep(t, 72, 330, 0.018) * dec(t, 0.12), 2.2) * gate(t, 0.105, 0.002) + 0.35 * bp(noise(t), 900, 4000) * dec(t, 0.006))
t = T(0.34); add(39, crush(sat(sweep(t, 62, 210, 0.026) * dec(t, 0.19), 2.0) * 0.9 + 0.10 * lp(noise(t), 2500) * dec(t, 0.12), 7, 4) * gate(t, 0.25, 0.012), 16000)
t = T(0.17); add(40, sat(sweep(t, 88, 300, 0.012) * dec(t, 0.10), 1.8) * gate(t, 0.10, 0.004) + 0.45 * bp(noise(t), 1800, 7000) * dec(t, 0.009))
t = T(0.55); add(41, sat(sweep(t, 58, 200, 0.026) * dec(t, 0.19), 2.4) + 0.2 * bp(noise(t), 800, 3500) * dec(t, 0.006), 16000, 1.1)
t = T(0.26); add(42, sat(sweep(t, 64, 230, 0.018) * dec(t, 0.25), 4.0) * gate(t, 0.17, 0.008) + 0.25 * bp(noise(t), 1000, 5000) * dec(t, 0.007))
t = T(0.36); add(43, sat((sweep(t, 62, 330, 0.026) + .5 * sweep(t, 62, 2400, .006) * dec(t, .02)) * hold(t, .055, .055, .18, .13), 2.2) + 0.2 * hp(noise(t), 3000) * dec(t, 0.002))
t = T(0.42); add(44, sat(lp(sat(sweep(t, 57, 420, 0.021) * dec(t, 0.2), 14.0), 5500), 1.5) * gate(t, 0.34, 0.03), 22050, 0.9)
t = T(0.34); add(45, sat(sweep(t, 64, 480, 0.017) * hold(t, .06, .065, .15), 4.0) + 0.2 * bp(noise(t), 1500, 6000) * dec(t, 0.004), 22050, 0.95)
t = T(0.17); v = saw(t, 118 - 40 * t / 0.17); add(46, 0.6 * hp(noise(t), 2800) * dec(t, 0.012) + 1.5 * (bp(v, 450, 800) + 0.5 * bp(v, 1000, 1400)) * np.clip((t - .018) / .008, 0, 1) * dec(t, 0.055))
t = T(0.2); v = saw(t, 105 - 45 * t / 0.2); add(47, sweep(t, 70, 170, 0.02) * dec(t, 0.05) + 1.4 * (bp(v, 350, 700) + 0.35 * bp(v, 900, 1200)) * dec(t, 0.06), 16000)
t = T(0.40); add(48, sat(sweep(t, 47, 900, 0.017) * dec(t, 0.2), 1.9) + 0.3 * hp(noise(t), 4000) * dec(t, 0.0025))
t = T(0.36); k9 = sweep(t, 64, 325, 0.0265) * hold(t, .058, .062, .27, .14); c9 = 0.38 * bp(noise(t), 700, 8000) * dec(t, 0.004)
add(49, sat(k9 * 1.2 + c9, 5.5), 22050, 0.95); add(50, sat(k9, 1.4) + c9, 22050, 1.1)
# snares
def sn(d, f, ft, nb, nt, na, ta=1.0, sw=1.6, g=None, dr=1.2):
    t = T(d); b = sum(a * sweep(t, q, q * sw, 0.012) for q, a in f) * dec(t, ft) * ta
    n = (bp(noise(t), *nb) if nb[1] < 20000 else hp(noise(t), nb[0])) * dec(t, nt) * na
    x = sat(b + n, dr); return x * (gate(t, g) if g else 1)
x = sn(0.30, [(185, 1), (330, .5)], 0.055, (1500, 9000), 0.075, 1.9); y = np.zeros(len(x))
for dl, a in ((0.011, .3), (0.019, .24), (0.031, .18), (0.047, .1)): y[int(dl * SR):] += a * x[:len(x) - int(dl * SR)]
add(51, x + lp(y, 5000), 32000)
add(52, sn(0.24, [(210, 1), (410, .5)], 0.035, (2500, 21000), 0.06, 1.7, sw=2.4, dr=2.0), 32000)
add(53, sn(0.26, [(230, .9), (360, .5)], 0.045, (2200, 12000), 0.085, 2.4, dr=1.6), 32000)
t = T(0.34); add(54, 0.75 * sweep(t, 176, 230, .01) * dec(t, .06) + 0.45 * sweep(t, 331, 400, .01) * dec(t, .035) + 0.55 * hp(noise(t), 1400) * dec(t, 0.085), 32000)
add(55, sn(0.33, [(165, 1), (290, .5)], 0.07, (900, 7000), 0.20, 1.7, g=0.23, dr=1.8), 26000)
add(56, crush(lp(sn(0.27, [(175, 1), (300, .4)], 0.06, (700, 5000), 0.075, 2.0, dr=1.8), 5200), 8, 3), 18000)
add(57, sn(0.31, [(200, 1), (355, .6)], 0.06, (1200, 11000), 0.24, 2.3, g=0.21, dr=3.0), 32000, .9)
add(58, sn(0.17, [(255, 1), (440, .5)], 0.04, (2000, 11000), 0.06, 2.0, sw=1.9, dr=2.0), 32000)
add(59, sn(0.10, [(290, 1), (520, .6)], 0.022, (2500, 12000), 0.028, 2.2, sw=2.2, g=0.07, dr=2.5), 32000)
t = T(0.33); add(60, sat(metal(t, 310, [1, 1.51, 2.27, 3.13, 4.41], False) * dec(t, .07) * 1.5 + bp(noise(t), 800, 6000) * dec(t, .05) + sweep(t, 120, 300, .01) * dec(t, .06), 2.5), 28000)
add(61, sn(0.29, [(215, .8), (390, .5)], 0.05, (3000, 21000), 0.11, 2.2, dr=2.2), 36000)
s9 = lambda n1, n2, a: (lambda t: 0.8 * sweep(t, 172, 310, .014) * dec(t, .07) + 0.5 * sweep(t, 325, 560, .012) * dec(t, .035) + a * hp(noise(t), 1900) * dec(t, n1) + .5 * hp(noise(t), 5000) * dec(t, n2))(T(0.32))
add(62, sat(s9(.11, .03, .8), 4.5), 32000, .9); add(63, sat(s9(.105, .03, .75), 1.3), 32000); add(64, sat(s9(.05, .015, .7), 1.4)[:int(.18 * SR)], 32000)
t = T(0.09); add(65, sat(bp(noise(t), 900, 6000) * dec(t, .004) * 2 + sweep(t, 1720, 1900, .004) * dec(t, .013) + .6 * sweep(t, 470, 520, .004) * dec(t, .02), 2), 32000)
add(66, 0.8 * sweep(t, 1650, 1720, .004) * dec(t, .009) + .4 * sweep(t, 820, 860, .004) * dec(t, .012) + .3 * hp(noise(t), 4000) * dec(t, .002), 32000, .8)
# hi-hats
def hh(d, tau, base, mix, f=6800, rat=A808, r=44100, g=1.15): t = T(d); return hp(metal(t, base, rat) * mix + noise(t) * (1 - mix), f, 4) * dec(t, tau) * 2.2, r, g
add(67, *hh(.09, .018, 420, .35, 5200)); x = hh(.30, .075, 420, .35, 5000, r=36000); t = T(.30); add(68, x[0] * gate(t, .20, .012), *x[1:])
add(69, *hh(.07, .013, 317, .45, 7600)); add(70, *hh(.42, .13, 205.3 * 1.5, .8, 6600, r=36000))
t = T(.06); add(71, crush(hp(noise(t), 6000), 6, 2) * dec(t, .014), 36000, 1.1); t = T(.26); add(72, crush(hp(noise(t), 5500), 6, 2) * dec(t, .075), 32000, 1.1)
add(73, *hh(.10, .024, 317, .5, 6900)); add(74, *hh(.40, .115, 317, .5, 6500, r=36000))
# toms
t = T(.42); add(75, sat(sweep(t, 98, 190, .035) * dec(t, .16), 4.0) + .15 * lp(noise(t), 3000) * dec(t, .01), 16000, .9)
add(76, sweep(t, 110, 300, .07) * dec(t, .15) + .25 * bp(noise(t), 500, 3500) * dec(t, .05), 18000); add(77, sweep(t, 112, 185, .03) * dec(t, .17) + .15 * lp(noise(t), 4000) * dec(t, .008), 18000)
t = T(.38); add(78, svf(saw(t, 90.0), 200 + 5000 * dec(t, .05), 12) * dec(t, .13), 26000, .9); add(79, sweep(t, 330, 620, .05) * dec(t, .11), 16000)
# cymbals
CY = [1, 1.411, 1.583, 1.932, 2.273, 2.541, 2.932, 3.461, 4.187, 5.03]
t = T(1.15); add(80, hp(metal(t, 412, CY) * .35 + noise(t) * .65, 3200) * (dec(t, .34) + .5 * dec(t, .03)), 30000, .8)
t = T(.85); add(81, hp(metal(t, 523, CY, False) * .8 + noise(t) * .22, 3000) * (dec(t, .32) + .6 * dec(t, .012)), 28000, .8)
add(82, (sum(np.sin(2 * np.pi * f * t) * a for f, a in ((812, .7), (1540, .6), (2290, .5), (3370, .4), (4710, .3))) + .15 * hp(noise(t), 5000)) * (dec(t, .28) + .5 * dec(t, .02)) * .6, 26000, .8)
# hand percussion
t = T(.24); j = sum(np.sin(2 * np.pi * f * t + i) for i, f in enumerate((5210, 6340, 7430, 8870, 10120))) / 5
add(83, (j * .8 + hp(noise(t), 6000) * .5) * (dec(t, .055) + .7 * np.where(t > .028, dec(t - .028, .03), 0)), 32000, .8)
t = T(.42); add(84, sweep(t, 196, 165, .06) * dec(t, .16) + .5 * np.sin(2 * np.pi * 392 * t) * dec(t, .09) + .3 * np.sin(2 * np.pi * 588 * t) * dec(t, .05) + .2 * bp(noise(t), 1500, 5000) * dec(t, .004), 18000)
t = T(.13); add(85, sweep(t, 310, 420, .01) * dec(t, .025) + .5 * bp(noise(t), 900, 4500) * dec(t, .008)); t = T(.32); add(86, .8 * np.sin(2 * np.pi * 415 * t) * dec(t, .10) + .5 * np.sin(2 * np.pi * 835 * t) * dec(t, .07) + .35 * np.sin(2 * np.pi * 1250 * t) * dec(t, .04) + .3 * hp(noise(t), 2500) * dec(t, .003))
t = T(.45); add(87, sweep(t, 92, 66, .09) * dec(t, .17), 11025); t = T(.30); add(88, sweep(t, 205, 150, .05) * dec(t, .085), 11025); t = T(.12); add(89, bp(noise(t), 500, 2200) * dec(t, .012) * 2 + .7 * sweep(t, 420, 460, .01) * dec(t, .02), 18000)
t = T(.09); add(90, np.sin(2 * np.pi * 2500 * t) * dec(t, .017), 22050, .8); t = T(.08); add(91, hp(noise(t), 5000) * np.minimum(t / .006, 1) * dec(t, .013), 40000, 1.1)
t = T(.16); add(92, bp(noise(t), 4500, 13000) * np.minimum(t / .03, 1) * dec(t, .035) * 1.6, 36000, 1.1)
t = T(.36); e = sum(np.where(t >= d, dec(t - d, .0075), 0) for d in (0, .0105, .021)) + np.where(t >= .031, .8 * dec(t - .031, .075), 0); add(93, bp(noise(t), 900, 3200) * e * 1.6 + .3 * hp(noise(t), 3500) * e, 28000)
# scratches, zaps, noises
def scr(d, c, a, q=2.5): t = T(d); p = np.interp(t / d, *zip(*c)); s = lp(saw(t, 60 + 420 * np.abs(p)) + noise(t) * .7, 6000); return svf(s, 300 + 3800 * np.abs(p), q, 'bp') * np.minimum(np.abs(p) * 3, 1) * a
add(94, scr(.24, [(0, .1), (.5, 1), (1, .15)], 1.2)); add(95, scr(.24, [(0, 1), (.4, .5), (1, .05)], 1.2)); add(96, scr(.38, [(0, .1), (.22, 1), (.45, 0), (.7, -.9), (1, 0)], 1.2)); add(97, scr(.42, [(0, .8), (.2, 0), (.38, -1), (.55, 0), (.75, .7), (1, 0)], 1.2))
t = T(.45); add(98, sat(bp(noise(t), 200, 2500) * (1 + .8 * np.sign(np.sin(2 * np.pi * 47 * t))) * 3, 3) * dec(t, .22), 18000, .8)
t = T(.26); add(99, sat(sweep(t, 180, 3200, .035) + .4 * noise(t) * dec(t, .05), 3) * dec(t, .09), 26000, .9); add(100, sweep(t, 320, 9500, .045) * dec(t, .10), 32000, .9)
t = T(.9); add(101, lp(sum(np.sin(2 * np.pi * f * t + i) for i, f in enumerate((82, 123, 165, 247, 331))) / 3 + .35 * noise(t), 1200) * (t / .9) ** 2.2, 11025)
t = T(.8); add(102, (np.sin(2 * np.pi * 1450 * t + 9 * np.sin(2 * np.pi * 7.5 * t)) + .25 * bp(noise(t), 1200, 3000)) * np.minimum(t / .03, 1) * dec(t, .4), 16000, .8)
t = T(.42); add(103, metal(t, 377, [1, 1.47, 2.09, 2.56, 3.39, 4.08], False) * dec(t, .12) * 1.6, 28000); t = T(.05); add(104, svf(noise(t), 400 + 5000 * dec(t, .006), 6, 'bp') * dec(t, .012) * 2, 28000)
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
