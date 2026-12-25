#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The factory patterns, all our own. Writes patterns.h: for each one, what differs from the default pattern."""
import math, os, re
NAMES = "KEYMODE PBUP PBDN PEGD PEGDEP PEGSW PMODE PORTA LRST L1W L1S L1S_ L1D L2S L2S_ SYNC SPIT SDEP SSRC SSW FMD FM1 FM2 W1 C1 F1 E1 PW1 PWMD1 PWMS1 PMD1 PMD1_ W2 C2 F2 E2 PW2 PWMD2 PWMS2 PMD2 PMD2_ LV1 LV2 RING NOISE FA FD FS FR HPF FT CUT RES FEGD FEGD_ FVEL KTRK FMOD AA AD AS AR FB VOL AVEL AMD DWET DSW".split()
E = {n: i for i, n in enumerate(NAMES)}; E.update(OCT=0x75, PEGA=0x76, L2W=0x77, ASG=0x78, ALGO=0x79)
TWO = ('L1S', 'L2S', 'PMD1', 'PMD2', 'FEGD'); SG64 = ('PEGDEP', 'SPIT', 'SDEP', 'FMD', 'C1', 'F1', 'PWMD1', 'C2', 'F2', 'PWMD2', 'FVEL', 'KTRK', 'FMOD', 'AVEL', 'AMD', 'OCT')
SC = dict(L1S=0, AA=2, AD=3, AS=4, AR=5, FA=6, FD=7, FS=8, FR=9, PORTA=10, SPIT=11, FMD=12, NOISE=13, FT=14, CUT=15, RES=16, FEGD=17)
O = dict(name=4, uni=15, det=16, beat=17, swing=18, reverse=19, bpm=20, gate=22, gain=24, drive=25, amp=26, dlpf=27, dlevel=28, eq=29, ftrig=36, floop=37, flen=38, fprm=39, fon=43,
         scene=47, bal=48, fxt=49, fxv=50, fxp=51, mute=52, part=53, el=73, sc=195, seq=243, feg=651, size=1420)
FXT = dict(delay1=(0, 0), delay2=(0, 1), delay3=(0, 2), reverb=(0, 3), flanger1=(1, 0), flanger2=(1, 1), chorus=(1, 2), phaser1=(2, 0), phaser2=(2, 1), phaser3=(2, 2), amp1=(3, 0), amp2=(3, 1), amp3=(3, 2))
def default():
    b = bytearray(O['size']); b[0:4] = (0x35504D41).to_bytes(4, 'little'); b[4:14] = b'INIT      '
    d = dict(PBUP=0x42, PBDN=0x3E, PEGDEP=0x40, PEGSW=3, L1S_=0x53, L2S_=0x1F, SPIT=0x40, SDEP=0x40, SSW=3, FMD=0x40, C1=0x40, F1=0x40, E1=100, PW1=0x40, PWMD1=0x40, PWMS1=4, PMD1=1,
             C2=0x40, F2=0x40, E2=127, PW2=0x40, PWMD2=0x40, PWMS2=4, PMD2=1, LV1=127, FD=64, FS=127, FR=85, CUT=100, RES=25, FEGD=1, FEGD_=0x20, FVEL=0x40, KTRK=0x40, FMOD=0x40, AD=64, AS=127, AR=36, VOL=105,
             AVEL=0x40, AMD=0x40, DWET=1, OCT=0x40, L2W=5, ALGO=3)
    for k, v in d.items(): b[O['el'] + E[k]] = v
    for i in range(15): b[O['el'] + 0x44 + 3 * i + 2] = 0x40
    b[O['det']] = 6; b[O['beat']] = 16; b[O['swing']] = 50; b[O['bpm']:O['bpm'] + 2] = (1200).to_bytes(2, 'little'); b[O['gate']] = 100
    b[O['drive']] = 50; b[O['amp']] = 1; b[O['dlpf']] = 0x30; b[O['dlevel']] = 60; b[O['eq']:O['eq'] + 7] = bytes([0x11, 0x40, 0x28, 0x40, 0x0A, 0x34, 0x40])
    b[O['ftrig']] = 3; b[O['floop']] = 1; b[O['flen']] = 5; b[O['bal']] = 64
    for t in range(4):
        b[O['part'] + 5 * t:O['part'] + 5 * t + 5] = bytes([(100, 121, 91, 116)[t], 64, 0, 64, 64]); q = O['seq'] + 102 * t; b[q] = 7; b[q + 1] = 16
        for i in range(16): b[q + 6 + i] = (60, 50, 73, 63)[t]; b[q + 0x16 + i] = 112 if t else 100; b[q + 0x26 + i] = 63 if t else 0x3C; b[q + 0x46 + i] = 1 if t else 0; b[q + 0x56 + i] = 1
    for s in (0, 1): scene(b, s)
    return b
def scene(b, s):
    e, q = O['el'], O['sc'] + 24 * s
    for k, a in SC.items():
        b[q + a] = b[e + E[k]]
        if k in TWO: b[q + a + 1] = b[e + E[k] + 1]
    b[q + 0x13] = b[O['bal']]; b[q + 0x14:q + 0x17] = b[O['part']:O['part'] + 3]; b[q + 0x17] = b[O['fxp']]
def setp(b, kw):
    for k, v in kw.items():
        if k in TWO: v += 128 if k in ('PMD1', 'PMD2', 'FEGD') else 0; b[O['el'] + E[k]] = v >> 7; b[O['el'] + E[k] + 1] = v & 127
        elif k in SG64: b[O['el'] + E[k]] = v + 64
        elif k == 'RES': b[O['el'] + E[k]] = v + 25
        elif k in E: b[O['el'] + E[k]] = v
        elif k == 'bal': b[O['bal']] = v + 64
        elif k == 'wet': b[O['part'] + 2] = v
        elif k == 'svol': b[O['part']] = v
        elif k == 'fxp': b[O['fxp']] = v
        else: b[O[k]] = v
def retime(kw):                          # the patterns were written for earlier curves: the same times and depths on today's
    LH = [0.03, 0.42, 0.84, 1.26, 1.68, 2.10, 2.52, 2.94, 3.36, 4.37, 5.72, 8.41, 12.1, 17.5, 27.5, 37.0, 41.7]; o = dict(kw)
    for k in ('AD', 'AR', 'FD', 'FR', 'PEGD'):
        if k in o: o[k] = max(0, min(127, round(1.341 * o[k] - 33.3)))
    for k in ('L1S', 'L2S'):
        if k in o: x = o[k] * 16 / 255; i = min(15, int(x)); h = LH[i] + (LH[i + 1] - LH[i]) * (x - i); o[k] = max(0, min(255, round(88 * (h / 5.5) ** (1 / 1.3) - 1)))
    if 'FMD' in o: o['FMD'] = round(o['FMD'] / 1.414)
    for k in ('PMD1', 'PMD2'):
        if k in o: o[k] = round(127 * math.sqrt(36 * (abs(o[k]) / 127) ** 3 / 96)) * (1 if o[k] > 0 else -1)
    return o
SEMI = dict(C=0, D=2, E=4, F=5, G=7, A=9, B=11)
def note(s): m = re.match(r'([A-G])([#b]?)(-?\d)', s); return SEMI[m[1]] + (m[2] == '#') - (m[2] == 'b') + 12 * (int(m[3]) + 2)   # C3 = 60
D = dict(k=36, d=37, j=40, h=41, g=42, t=43, x=44, o=45, T=48, K=50, D=49, s=53, a=54, i=55, l=56, H=57, J=58, b=61, S=63, q=64, r=65, R=66, c=69, O=70, p=67, P=68, e=71, E=72, y=73, Y=74, m=83, z=81, C=80, v=90, w=91, u=92, L=93, n=84, N=85, f=87, F=88, B=107, Z=99, M=77, V=94, G=95)
PATS = []
# dB off the synth: where the filter whistles, as loud as measured is louder than it sounds
SOFTER = {'ACID LOW': 3, 'ACID RAIN': 2.5, 'HARD ACID': 3, 'FEG RIDER': 2.5, 'WOBBLE': 2.5, 'SUB SLIDE': 2, 'REESE': 2, 'WIRE TAP': 2, 'SPEED CORE': 1.5, 'BLOCK ROCK': 1.5, 'LAST TRAIN': 1.5, 'IRON LINE': 1, 'BROKEN 2': 1, 'CLAV ALLEY': 1}
BVOL = {}                                # how loud the bass on track 3 is, measured too
KICK = {}                                # the same for bass drums that would drown the rest
LEVEL = {}                               # the synth's volume and, where that is not enough, the voice's: measured, so that all sit together (tests/level.py)
#LEVEL#
LEVEL.update({'ACID LOW': (95, 112), 'NIGHT BUS': (93, 102), 'DEEP ROOM': (110, 106), 'ORGANIC': (127, 127), 'DUSTY 88': (89, 110), 'VINYL BASS': (101, 118), 'COLD KEYS': (102, 123), 'SUB SLIDE': (64, 127), 'ICE BELLS': (104, 117), 'GHOST LEAD': (88, 104), 'IRON LINE': (89, 108), 'MACHINE': (127, 127), 'RUST DRONE': (69, 104), 'FROST PAD': (69, 100), 'HOOVER 91': (83, 100), 'BROKEN 2': (96, 108), 'JUNGLE AIR': (92, 127), 'TUBE STAB': (80, 110), 'FEG RIDER': (93, 108), 'WAVE DUEL': (83, 100), 'HALF MOON': (95, 112), 'NEON 12': (99, 112), 'WIRE TAP': (127, 127), 'LAST TRAIN': (102, 110), 'OPEN ROAD': (82, 100), 'GATED SKY': (124, 101), 'BIG FLOOR': (87, 104), 'PLUCK SIDE': (94, 114), 'ORGAN PARK': (119, 127), 'DISCO WIRE': (77, 110), 'FILTERLOOP': (87, 104), 'TWO STEP': (106, 118), 'GLASS STEP': (108, 118), 'ELECTRO 84': (112, 110), 'ROBO CHOIR': (75, 120), 'COPPERBASS': (126, 108), 'WHISTLER': (81, 106), 'BRICK LANE': (110, 115), 'HORN SECT': (85, 108), 'SLOW JAM': (84, 106), 'LIQUID': (92, 102), 'REESE': (87, 112), 'NIGHT TRAM': (127, 126), 'STEPPER': (127, 127), 'BLOCK ROCK': (48, 112), 'IRON WORKS': (53, 112), 'BODY MUSIC': (120, 114), 'SPEED CORE': (75, 96), 'HARD ACID': (71, 108), 'ACID RAIN': (102, 112), 'DUB CHORD': (118, 117), 'BARE ROOM': (127, 127), 'CLICK SHOP': (127, 127), 'GLASS SEA': (71, 112), 'SOLAR WIND': (64, 112), 'DEEP DIVE': (85, 108), 'SLOW BOWS': (64, 100), 'BRASS HALL': (74, 106), 'CLAV ALLEY': (127, 127), 'THUMB': (107, 118), 'WOBBLE': (57, 110), 'SYNC RIDER': (82, 104), 'RING TRIBE': (120, 127), 'END TITLES': (67, 108)})
KICK.update({'DEEP ROOM': 111, 'ICE BELLS': 89, 'GHOST LEAD': 97, 'SLOW JAM': 100, 'NIGHT TRAM': 99, 'HARD ACID': 115, 'BARE ROOM': 108})
BVOL.update({'NIGHT BUS': 108, 'DEEP ROOM': 123, 'DUSTY 88': 109, 'COLD KEYS': 126, 'ICE BELLS': 94, 'GHOST LEAD': 115, 'FROST PAD': 127, 'TUBE STAB': 121, 'WAVE DUEL': 114, 'HALF MOON': 114, 'OPEN ROAD': 104, 'GATED SKY': 90, 'BIG FLOOR': 95, 'PLUCK SIDE': 116, 'ORGAN PARK': 115, 'DISCO WIRE': 127, 'FILTERLOOP': 126, 'GLASS STEP': 97, 'ROBO CHOIR': 102, 'WHISTLER': 99, 'BRICK LANE': 113, 'HORN SECT': 98, 'SLOW JAM': 125, 'LIQUID': 107, 'IRON WORKS': 109, 'DUB CHORD': 103, 'CLICK SHOP': 109, 'GLASS SEA': 127, 'SOLAR WIND': 127, 'SLOW BOWS': 100, 'BRASS HALL': 92, 'SYNC RIDER': 123, 'RING TRIBE': 102, 'END TITLES': 118})
# The bass, for the patterns whose synth stays above it. In nine of 22 patterns of the instrument's own the bass is on a rhythm track, mostly one all to
# itself, 4 to 10 notes a bar and often with the bass drum; these do the same: the sound, the line. C1 = the sound as it is.
BSND = dict(pulse=0, sine=12, pick=24, slow=108, finger=109)
BASS = {
    'NIGHT BUS': ('sine', 'C1!:150 . . C1:80 . . Eb1:80 . . . C1:80 . Bb1!:150 . G1:80 .'),
    'DEEP ROOM': ('sine', 'F1!:90 . . F1:60 . . . F1:60 . . . Ab1:60 . . Eb1:120 .'),
    'DUSTY 88': ('pick', 'A1!:250 . . A1:250 . . . . E1!:180 . G1:250 . . . D1:90 .'),
    'COLD KEYS': ('finger', 'D1!:450 . . . . D1:300 . . . . A1:350 . . . C1:120 .'),
    'ICE BELLS': ('sine', 'C1!:550 . . . . . C1:380 . . . G1:280 . . Bb1:270 . .'),
    'GHOST LEAD': ('sine', 'G1!:650 . . . . . . G1:280 . . D1:280 . . F1:280 . .'),
    'FROST PAD': ('slow', 'A1!:780 . . . . . . . F1:780 . . . . . . .'),
    'TUBE STAB': ('pulse', 'D1!:70 . D1:50 . . D1:50 . . D1:70 . . C1:60 . . F1:50 .'),
    'WAVE DUEL': ('sine', 'E1!:200 . . E1:200 . . E1:200 . . . G1:180 . A1:180 . D1:180 .'),
    'HALF MOON': ('finger', 'F1!:800 . . . . . . . . . Eb1:380 . . . C1:180 .'),
    'OPEN ROAD': ('pulse', '. A1 A1! A1 . A1 A1! A1 . F1 F1! F1 . G1 G1! G1'),
    'GATED SKY': ('pulse', '. . A1!:130 . . . A1:130 . . . F1!:130 . . . G1:130 .'),
    'BIG FLOOR': ('pulse', '. . F1!:120 . . . F1:120 . . . F1!:120 . . . Ab1:120 .'),
    'PLUCK SIDE': ('pulse', 'G1!:60 . . G1:60 . . F1:60 . Bb1!:60 . . Bb1:60 . F1:60 . F1:60'),
    'ORGAN PARK': ('sine', '. C1:60 . . C1!:80 . . C1:60 . . Eb1:60 . G1!:80 . . Bb1:60'),
    'DISCO WIRE': ('pick', 'D1!:90 . . D1:60 . . D1:60 . F1!:90 . . F1:60 G1!:90 . C1:90 .'),
    'FILTERLOOP': ('pick', 'D1!:120 . . D1:60 . C1:80 . . F1!:120 . . F1:60 . A1:90 . C1:60'),
    'GLASS STEP': ('sine', 'G1!:200 . . . . . G1:90 . . Bb1:90 . . F1!:200 . . D1:60'),
    'ROBO CHOIR': ('pulse', 'C1!:60 . C1:50 C1:60 . . F1:80 . Bb1!:60 . Bb1:50 . G1!:60 . Bb1:60 .'),
    'WHISTLER': ('pulse', 'E1!:250 . . . . E1:60 G1:90 . A1!:150 . . B1:90 . . D1:80 .'),
    'BRICK LANE': ('pick', 'C1!:280 . . C1:200 . . . . . G1:60 G1!:180 . . . Bb1:120 .'),
    'HORN SECT': ('sine', 'D1!:650 . . . . . . D1:280 . . A1:380 . . . C1:180 .'),
    'SLOW JAM': ('finger', 'Eb1!:580 . . . . . G1:380 . . . C1!:380 . . . Bb1:180 .'),
    'LIQUID': ('sine', 'F1!:650 . . . . . . F1:280 . . Ab1!:380 . . . C1:180 .'),
    'IRON WORKS': ('pulse', '. . C1!:60 C1:40 . . C1!:60 C1:40 . . C1!:60 C1:40 . . C#1!:60 C#1:40'),
    'DUB CHORD': ('sine', 'F1!:350 . . . . . . F1:90 . . F1:200 . . . C1:120 .'),
    'CLICK SHOP': ('sine', 'D1!:70 . . D1:50 . . . . D1:70 . . D1:50 . . C1:60 .'),
    'GLASS SEA': ('slow', 'C1!:780 . . . . . . . G1:780 . . . . . . .'),
    'SOLAR WIND': ('slow', 'A1!:780 . . . . . . . E1:780 . . . . . . .'),
    'SLOW BOWS': ('finger', 'A1!:580 . . . . . A1:380 . . . C1!:580 . . . . .'),
    'BRASS HALL': ('pulse', 'G1!:250 . . G1:200 . . . C1!:300 . . . . F1:150 . D1:150 .'),
    'SYNC RIDER': ('pulse', 'E1!:60 . . E1:50 . . E1:50 . G1!:60 . . G1:50 . . D1:50 .'),
    'RING TRIBE': ('sine', '. . C1!:90 . . C1:50 . Eb1:70 . . C1!:90 . . Bb1:70 . .'),
    'END TITLES': ('finger', 'A1!:580 . . . . . A1:180 . F1!:380 . . . G1!:380 . . .'),
}
FIRST = 'saliHJbSqrRLVGZBnNv'                 # what stays where two of the other rhythm sounds meet: snares and claps, then what was on track 2
TO1 = {'RING TRIBE': 'Bb'}               # these go in between the bass drum's strokes
def tracks(name, rows, parts):           # the drums on two tracks, each stroke as loud as before (volume squared, velocity to the power of 1.5), so that the third is free
    def ev(t): row, _, vel = rows[t - 1].partition('|'); row = row.replace(' ', ''); vel = vel.replace(' ', ''); return {i: (c, (int(vel[i]) * 14 if vel and vel[i] != '.' else 112), t) for i, c in enumerate(row) if c != '.'}
    e = {1: ev(1), 2: ev(2)}
    for i, x in ev(3).items():
        t = 1 if x[0] in TO1.get(name, '') and i not in e[1] else 2
        if i not in e[t] or x[0] in FIRST or (e[t][i][2] == 3): e[t][i] = x
    for t in (1, 2):
        if not e[t]: continue
        a = {i: (parts[u]['vol'] / 127) ** 2 * (v / 127) ** 1.5 for i, (c, v, u) in e[t].items()}; m = max(a.values()); vol = parts[t]['vol'] if (parts[t]['vol'] / 127) ** 2 >= m else math.ceil(127 * m ** .5)
        e[t] = {i: (c, max(1, min(127, round(127 * (a[i] / (vol / 127) ** 2) ** (2 / 3))))) for i, (c, v, u) in e[t].items()}
        if t == 2 and parts[3].get('send'): parts[2]['send'] = max(parts[2].get('send', 0), round(.6 * parts[3]['send'])) if any(ev(2)) else parts[3]['send']
        parts[t]['vol'] = vol
    parts[3] = dict(vol=BVOL.get(name, 100)); return e
def pat(name, bpm, syn, mel, dr, sc2=None, fx=None, parts=None, feg=None, **g):
    assert len(name) <= 10, name
    syn = retime({**dict(AD=64, AR=36, FD=64, FR=85), **syn}); sc2 = retime(sc2) if sc2 else sc2
    if syn.get('W1') == 5 and not syn.get('SYNC'): syn = {**syn, 'W1': 0, 'E1': 0}   # VCO1's sine: the edge all the way down
    b = default(); b[4:14] = name.ljust(10)[:10].encode(); b[O['bpm']:O['bpm'] + 2] = int(bpm * 10).to_bytes(2, 'little')
    mtx = syn.pop('mtx', []); setp(b, syn)
    for i, (s, p, d) in enumerate(mtx): b[O['el'] + 0x44 + 3 * i:O['el'] + 0x47 + 3 * i] = bytes([s, p, d + 64])
    if name in LEVEL: b[O['part']], b[O['el'] + E['VOL']] = LEVEL[name]
    b[O['part']] = round(b[O['part']] * 10 ** (-SOFTER.get(name, 0) / 40))
    if fx: b[O['fxt']], b[O['fxv']] = FXT[fx[0]]; b[O['fxp']] = fx[1]; b[O['part'] + 2] = fx[2]
    for k, v in g.items():
        if k != '_': b[O[k]] = v
    parts = {t: {**dict(vol=(121, 86, 98)[t - 1]), **(parts or {}).get(t, {})} for t in (1, 2, 3)}
    if len(PATS) < 24: parts[1]['vol'] = min(123, parts[1]['vol'] + 6); parts[2]['vol'] = min(98, parts[2]['vol'] + 12); parts[3]['vol'] = min(110, parts[3]['vol'] + 10)
    parts[2]['vol'] = min(120, round(parts[2]['vol'] * 1.06)); parts[3]['vol'] = min(127, round(parts[3]['vol'] * 1.18))   # snares, claps and hats beside the kick as in recordings of the instrument
    parts[1]['vol'] = KICK.get(name, parts[1]['vol'])
    two = tracks(name, dr, parts) if name in BASS else {}
    for t, v in parts.items():
        for k, x in v.items(): b[O['part'] + 5 * t + dict(vol=0, pan=1, send=2, cut=3, res=4)[k]] = x + (64 if k in ('cut', 'res', 'pan') else 0)
    q = O['seq']
    for i, tok in enumerate(mel.split()):        # NOTE[!][~|:gate%]: ! accent, ~ tied to the next
        if tok == '.': continue
        m = re.match(r'([A-G][#b]?-?\d)(!?)(~?)(?::(\d+))?$', tok); gt = 1.12 if m[3] else int(m[4]) / 100 if m[4] else g.get('_', 0.62); v = int(gt * 64) - 1
        b[q + 6 + i] = note(m[1]); b[q + 0x16 + i] = 124 if m[2] else 92; b[q + 0x26 + i] = v & 127; b[q + 0x46 + i] = v >> 7; b[q + 0x56 + i] = 0
    for t, row in enumerate(dr, 1):              # a letter a sound; after |, velocities 1..9
        if two:
            q = O['seq'] + 102 * t
            for i, (c, v) in two.get(t, {}).items(): b[q + 6 + i] = D[c]; b[q + 0x56 + i] = 0; b[q + 0x16 + i] = v; b[q + 0x26 + i] = 63; b[q + 0x46 + i] = 1
            continue
        row, _, vel = row.partition('|'); q = O['seq'] + 102 * t; row = row.replace(' ', ''); vel = vel.replace(' ', '')
        for i, c in enumerate(row):
            if c != '.': b[q + 6 + i] = D[c]; b[q + 0x56 + i] = 0; b[q + 0x16 + i] = int(vel[i]) * 14 if vel and vel[i] != '.' else 112; b[q + 0x26 + i] = 127 & 191; b[q + 0x46 + i] = 1
    if two:
        q = O['seq'] + 102 * 3; snd = BSND[BASS[name][0]]
        for i, tok in enumerate(BASS[name][1].split()):
            if tok == '.': continue
            m = re.match(r'([A-G][#b]?-?\d)(!?)(?::(\d+))?$', tok); n = note(m[1]) - 36; v = round((int(m[3]) if m[3] else 50) * .64) - 1
            b[q + 6 + i], p = (snd + n % 12, n - n % 12) if snd < 36 else (snd, n)
            b[q + 0x16 + i] = 120 if m[2] else 104; b[q + 0x26 + i] = v & 127; b[q + 0x46 + i] = v >> 7; b[q + 0x36 + i] = p & 127; b[q + 0x56 + i] = 0
    scene(b, 0)
    if sc2: keep = bytes(b); setp(b, sc2); scene(b, 1); s1 = b[O['sc'] + 24:O['sc'] + 48]; b[:] = keep; b[O['sc'] + 24:O['sc'] + 48] = s1
    else: scene(b, 1)
    for i, (p, f) in enumerate(feg or []):
        b[O['fprm'] + i] = p; b[O['fon'] + i] = 1
        for k in range(192): b[O['feg'] + 192 * i + k] = max(0, min(255, int(f(k / 192))))
    PATS.append((name, b))
import math; sin = lambda x: math.sin(2 * math.pi * x)
acid = dict(W1=0, E1=127, LV2=0, FT=0, CUT=47, RES=74, FEGD=66, FA=0, FD=52, FS=0, FR=40, AA=0, AD=90, AS=70, AR=20, KEYMODE=2, PMODE=1, PORTA=34, FVEL=34, AVEL=20, VOL=112)
pat('ACID LOW', 124, dict(acid), 'C1! C1 C2~ C1 . Eb1! C1~ G1 C1! . C1 Bb1~ C2 C1 Eb1! F1~', ['K...K...K...K...', '..Y...Y...Y...Y.|..5...6...5...7.', '....L.......L..r'], dict(CUT=66, RES=88, FEGD=80, FD=66), ('delay3', 44, 46), {1: dict(vol=112), 2: dict(vol=78), 3: dict(vol=88)})
pat('NIGHT BUS', 122, dict(W1=4, PW1=100, PWMD1=-28, W2=0, C2=-12, LV2=92, E1=118, CUT=68, RES=22, FEGD=44, FD=62, FS=10, AD=78, AS=40, AR=52, KEYMODE=0, HPF=18, VOL=102, FVEL=20), 'C3!:140 . . G3:90 . . Bb3!:140 . . Eb3:90 . . D3!:140 . F3:90 .',
    ['K...K...K...K...', 'y.yYy.yYy.yYy.yY|5.375.375.375.37', '....L.......L...'], dict(CUT=88, RES=34, FEGD=20, AR=88), ('delay2', 48, 66), {1: dict(vol=114), 2: dict(vol=72), 3: dict(vol=90)}, swing=56)
pat('DEEP ROOM', 120, dict(W1=1, PW1=52, PWMD1=18, W2=1, PW2=70, C2=7, LV2=100, E1=110, E2=100, CUT=72, RES=16, FEGD=36, FD=56, FS=0, AD=66, AS=0, AR=54, HPF=20, VOL=106, L2S=28, svol=118), '. . F2!:90 . . F2:60 . . . . Ab2!:90 . . Eb2:60 . .',
    ['K...K...K...K..k', '..Y...Y...Y...Y.', '.r..L..r.r..L..R|.3..9..4.3..9..3'], dict(CUT=80, RES=30, AR=92), ('reverb', 62, 78), {1: dict(vol=112), 2: dict(vol=76, send=20), 3: dict(vol=84, send=46)}, swing=57)
pat('ORGANIC', 123, dict(W1=5, W2=5, C2=12, LV1=120, LV2=86, RING=30, CUT=100, RES=6, FEGD=20, FD=36, FS=0, AD=62, AS=30, AR=30, KEYMODE=1, FMD=22, FM2=0, SYNC=0, svol=127, VOL=127), 'F1! . . F1 . . Ab1! . . F1 . Eb1 . . C1! .',
    ['K...K...K...K...', '..Y..uY...Y..uY.', '....L..w....L.w.'], dict(FMD=34, CUT=110), ('chorus', 14, 40), {1: dict(vol=110), 2: dict(vol=74), 3: dict(vol=86)}, swing=60)
pat('DUSTY 88', 88, dict(W1=5, W2=4, C2=12, LV2=66, CUT=78, RES=0, FEGD=26, FD=70, FS=30, AA=6, AD=88, AS=60, AR=62, KEYMODE=0, VOL=110, L1S=88, PMD1=22, PMD2=22, L1D=60, FMD=9, FM2=0), 'A2!:180 . . C3:90 . . E3!:200 . . . G3:120 . E3:90 . D3:90 .',
    ['h..h....h.h.....|9..5....8.6.....', 'p.p.p.pPp.p.p.p.|6.4.6.476.4.6.4.', '....l.......l..l|....9.......9..3'], dict(CUT=84, FEGD=50, AR=96), ('reverb', 40, 52), {1: dict(vol=118), 2: dict(vol=62), 3: dict(vol=100, send=14)}, swing=62)
pat('VINYL BASS', 90, dict(W1=4, PW1=0, W2=5, C2=-12, LV1=70, LV2=127, E1=60, CUT=44, RES=4, FEGD=22, FD=50, FS=20, AD=92, AS=70, AR=26, KEYMODE=2, PORTA=30, VOL=118), 'E1!~ E1 . . G1:90 . . E1! . . B0:90 . D1~ D1 . .',
    ['h.....h..h......', 'p.p.p.p.p.p.pPp.', '....i.......i...'], dict(CUT=66, FEGD=44), ('delay1', 32, 0), {1: dict(vol=118), 2: dict(vol=60), 3: dict(vol=96, send=26)}, swing=64)
pat('COLD KEYS', 84, dict(W1=1, PW1=58, W2=5, C2=19, LV1=80, LV2=60, FMD=0, E1=70, CUT=66, RES=10, FEGD=30, FD=74, FS=0, AD=88, AS=0, AR=78, VOL=112, L1S=60, FMOD=6, KTRK=20, svol=122), 'D3!:150 . . F3:150 . . A3!:150 . . C4:150 . . E3!:150 . A3:90 .',
    ['h....h....h.....', 'c.c.c.c.c.cOc.c.|6.4.6.4.6.456.4.', '....l.......l...'], dict(CUT=96, FEGD=10, AR=100), ('delay2', 60, 72), {1: dict(vol=116), 2: dict(vol=62), 3: dict(vol=98, send=20)}, swing=60)
pat('SUB SLIDE', 140, dict(W1=5, W2=5, C2=0, LV1=0, LV2=127, CUT=70, RES=-6, FEGD=10, AD=106, AS=70, AR=44, KEYMODE=2, PMODE=1, PORTA=58, VOL=127, PEGDEP=12, PEGD=22, DSW=1, DWET=64, bal=0, svol=62), 'F0!:400 . . . . . F0:180 . . F1~ Eb1~ C1:200 . . Ab0:180 .',
    ['T.....T...T.....', 'cccccccccccccOcc|6343634363436353', '........L.......'], dict(CUT=110, DWET=64, NOISE=0), ('delay1', 40, 0), {1: dict(vol=104), 2: dict(vol=66), 3: dict(vol=100, send=30)}, drive=22, dlevel=80, dlpf=0x34)
pat('ICE BELLS', 142, dict(W1=5, W2=5, C1=0, C2=17, LV1=90, LV2=50, RING=60, FMD=13, FM2=0, CUT=104, RES=0, AD=84, AS=0, AR=84, VOL=112, FEGD=0, AVEL=30), 'C4! . Eb4 . G4! . . Bb3 C4! . D4 . Eb4! . . .',
    ['k.....k...k..k..', 'c.c.ccc.c.c.cccO|6.4.6356.4.63535', '........a.......'], dict(RING=100, FMD=22, AR=104), ('delay3', 52, 84), {1: dict(vol=120), 2: dict(vol=64), 3: dict(vol=102, send=36)})
pat('GHOST LEAD', 138, dict(W1=1, PW1=40, W2=0, F2=9, LV1=90, LV2=80, CUT=84, RES=26, FEGD=30, FD=66, FS=50, AA=20, AD=80, AS=90, AR=76, KEYMODE=2, PORTA=62, VOL=104, L1S=92, L1D=50, PMD1=34, PMD2=34), 'G3!~ G3:200 . . Bb3:180 . A3~ G3:200 . . . D3:180 . F3:180 . .',
    ['k......k..k.....', 'c.cccc.cc.cccOcc|6.5353.56.535453', '........a......a|........9......4'], dict(CUT=100, NOISE=40), ('reverb', 74, 88), {1: dict(vol=120), 2: dict(vol=62), 3: dict(vol=104, send=30)})
pat('IRON LINE', 132, dict(W1=0, SYNC=1, SPIT=7, SDEP=20, SSRC=2, E1=127, LV2=0, CUT=66, RES=48, FEGD=60, FD=46, FS=0, AD=60, AS=0, AR=24, KEYMODE=1, VOL=108, DSW=1, DWET=70, FVEL=30), 'D1! D1 . D1 D1! . D1 F1 D1! D1 . D1 C1! . D1 A0',
    ['t...t...t...t...', '..e...e...e...eE', '....q..R....q...'], dict(SPIT=26, CUT=86, RES=60), ('flanger2', 22, 30), {1: dict(vol=118), 2: dict(vol=72), 3: dict(vol=76)}, drive=46, amp=1, dlevel=62)
pat('MACHINE', 134, dict(W1=6, SYNC=1, SPIT=0, LV1=100, W2=1, C2=-12, PW2=30, LV2=100, CUT=62, RES=58, FEGD=52, FD=40, FS=0, AD=54, AS=0, AR=20, KEYMODE=1, svol=127, VOL=127), 'C1! . C1 . C1! C1 . C1 . C1! . C1 C1 . Db1! .',
    ['x...x...x...x...', 'e.eEe.eEe.eEe.eE|6.466.466.466.46', '....H.......H.Z.'], dict(SPIT=30, CUT=80), ('phaser2', 20, 60), {1: dict(vol=106), 2: dict(vol=64), 3: dict(vol=74, send=40)}, drive=30)
pat('RUST DRONE', 118, dict(W1=0, W2=0, F1=-7, F2=7, C2=-12, LV2=127, CUT=46, RES=40, FEGD=20, FA=60, FD=90, FS=40, AA=30, AD=100, AS=110, AR=90, KEYMODE=2, VOL=104, L1W=5, L1S=8, FMOD=22, FB=50, svol=84), 'C1!:800 . . . . . . . Db1:760 . . . . . . .',
    ['K..............K', '......r...R...r.', '....G.......V...|....4.......4...'], dict(CUT=62, RES=70, FB=84), ('reverb', 92, 96), {1: dict(vol=104, send=30), 2: dict(vol=70, send=60), 3: dict(vol=60, send=70)})
pat('FROST PAD', 100, dict(W1=4, PW1=127, PWMD1=-20, W2=1, PWMD2=30, LV1=110, LV2=60, CUT=80, RES=10, FEGD=20, FA=80, FD=100, FS=60, AA=74, AD=100, AS=120, AR=100, VOL=100, HPF=20, L2S=18, svol=92), 'A2:1500 . E3:1500 . B3:1500 . C4:1400 . F2:700 . C3:700 . G3:700 . A3:700 .',
    ['................', 'u.u.u.u.u.u.u.u.|4.2.4.2.4.2.4.2.', '................'], dict(CUT=96, RES=30), ('chorus', 10, 90), {2: dict(vol=88, send=60)})
pat('HOOVER 91', 136, dict(W1=0, W2=1, C2=-12, PWMD2=40, PWMS2=6, L2S=70, LV1=120, LV2=110, CUT=98, RES=8, FEGD=20, AD=90, AS=100, AR=40, KEYMODE=2, uni=1, det=22, PORTA=66, PEGDEP=-12, PEGD=52, VOL=100, svol=88), 'F2!:300 . . . Ab2:280 . . . . . C2!:200 . Eb2:200 . . .',
    ['D...D...D...D...', '..Y...Y...Y...Y.', '....S..S....S...'], dict(det=22, CUT=60, RES=40), ('flanger1', 12, 30), {1: dict(vol=104), 2: dict(vol=74), 3: dict(vol=80)})
pat('BROKEN 2', 130, dict(W1=0, W2=0, F2=14, LV2=120, CUT=56, RES=44, FEGD=48, FD=56, FS=16, AD=80, AS=80, AR=30, KEYMODE=2, PORTA=44, VOL=108, L1W=10, L1S=100, FMOD=14), 'G0!:180 . . G0 . Bb0!:120 . G0:180 . . F0! . . D1:120 . .',
    ['K.....K...K.....', 'c.cuc.cOc.cuc.c.', '....q..R.R..q..R|....9..4.3..9..4'], dict(CUT=66, FMOD=40, L1S=130), ('delay3', 28, 34), {1: dict(vol=116), 2: dict(vol=68), 3: dict(vol=88, send=24)}, swing=58)
pat('JUNGLE AIR', 168, dict(W1=5, W2=5, C2=-12, LV1=30, LV2=127, CUT=60, RES=0, FEGD=14, AD=100, AS=100, AR=40, KEYMODE=2, PORTA=40, VOL=127), 'A0!:300 . . . . . A0:150 . . . C1!:200 . . G0:160 . .',
    ['j.j.......jj....', 'p.p.p.pPp.p.p.pP', '....J..J.J..J..J|....9..4.5..9..5'], dict(CUT=90, NOISE=20), ('reverb', 50, 0), {1: dict(vol=112), 2: dict(vol=66, send=20), 3: dict(vol=98, send=30)})
pat('TUBE STAB', 125, dict(W1=0, W2=0, C1=0, C2=7, F2=4, LV2=120, CUT=80, RES=30, FEGD=40, FD=44, FS=0, AD=54, AS=0, AR=46, HPF=26, VOL=110, DSW=1, DWET=60, FVEL=20), '. . . D3!:70 . . D3:60 . . C3!:70 . . F3:70 . . A2:60',
    ['K...K...K...K...', '..Y...Y...Y...Yy', '....L.......L...'], dict(CUT=100, FEGD=60, AR=74), ('delay2', 46, 74), {1: dict(vol=114), 2: dict(vol=74), 3: dict(vol=88)}, drive=34, amp=3, dlpf=0x34, swing=54)
pat('FEG RIDER', 126, dict(W1=0, E1=127, W2=1, C2=-12, LV2=70, CUT=30, RES=62, FEGD=20, FD=50, FS=20, AD=90, AS=100, AR=20, KEYMODE=2, PORTA=20, VOL=108), 'A1 A1 A1! A1 A1 C2 A1! A1 A1 A1 G1! A1 A1 E1 A1! A1',
    ['K...K...K...K...', '..Y...Y...Y...Y.', '....L.......L...'], dict(CUT=80), ('delay1', 40, 40), {1: dict(vol=112), 2: dict(vol=74), 3: dict(vol=86)}, [(43, lambda x: 50 + 150 * (0.5 - 0.5 * math.cos(2 * math.pi * x))), (44, lambda x: 120 + 70 * sin(2 * x))], flen=7)
pat('WAVE DUEL', 118, dict(W1=2, PW1=64, PWMD1=50, W2=3, PWMD2=-40, F2=6, LV2=110, CUT=90, RES=18, FEGD=24, FD=60, FS=40, AD=76, AS=70, AR=50, VOL=100, L2S=40), 'E2! . E3 . B2! . D3 . E2! . G2 . A2! . D3 B2',
    ['K..K..K...K.K...', 'y.y.y.y.y.y.y.yY|6.4.6.4.6.4.6.46', '....q.......q..q'], dict(CUT=54, RES=60, FEGD=70), ('phaser1', 12, 70), {1: dict(vol=112), 2: dict(vol=66), 3: dict(vol=88)}, swing=55)
pat('HALF MOON', 76, dict(W1=5, W2=4, LV1=100, LV2=70, C2=12, CUT=82, RES=0, FEGD=20, FD=80, AA=10, AD=96, AS=70, AR=84, VOL=112, L1S=70, AMD=14, FMD=10, FM2=0), 'F2!:260 . . . C3:200 . . Ab2:200 . . G2!:260 . . Eb3:200 . .',
    ['h.........h.....', 'p...p...p...p..P|6...4...6...4..5', '....l.......l...'], dict(CUT=92, AR=108), ('reverb', 70, 84), {1: dict(vol=116), 2: dict(vol=60, send=30), 3: dict(vol=94, send=40)}, swing=58)
pat('NEON 12', 128, dict(W1=1, PW1=36, W2=0, C2=12, LV2=60, CUT=74, RES=36, FEGD=44, FD=48, FS=0, AD=60, AS=0, AR=34, VOL=112), 'C2! G2 C3 Eb2! Bb2 Eb3 Ab1! Eb2 Ab2 Bb1! F2 Bb2',
    ['K..K..K..K..', '..y..y..y..y', '...L.....L..'], dict(CUT=92, RES=60), ('delay3', 56, 64), {1: dict(vol=112), 2: dict(vol=72), 3: dict(vol=84)}, beat=12)
pat('WIRE TAP', 110, dict(W1=5, W2=5, FMD=38, FM1=2, FM2=2, LV2=0, CUT=106, RES=0, FEGD=0, FD=40, FS=0, AD=58, AS=0, AR=40, KEYMODE=1, svol=122, VOL=127), 'D2! . D2 F2 . D3! . D2 . C2! . D2 A2 . G2! .',
    ['g...g..g..g.g...', 'u.uuu.uuu.uuu.uu|6.346.346.346.34', '....v..N.n..v.N.'], dict(FMD=58, AR=80), ('delay2', 30, 56), {1: dict(vol=108), 2: dict(vol=62), 3: dict(vol=82, send=30)}, swing=57)
pat('LAST TRAIN', 121, dict(W1=0, W2=0, C2=-12, F1=5, F2=-5, LV2=110, CUT=62, RES=24, FEGD=38, FD=58, FS=24, AD=84, AS=70, AR=40, KEYMODE=2, PORTA=24, VOL=110, FB=20), 'D1! . D1 D2~ D1 . F1! . C1 . C1 C2~ C1 . A0! C1',
    ['K...K...K...K...', 'y.Y.y.Y.y.Y.y.Yy|5.7.5.7.5.7.5.74', '....L..R....L.R.|....9..4....9.4.'], dict(CUT=74, RES=48, FEGD=64), ('delay3', 48, 38), {1: dict(vol=114), 2: dict(vol=72), 3: dict(vol=84, send=16)}, swing=54)
H4 = 'K...K...K...K...'
pat('OPEN ROAD', 138, dict(W1=4, PW1=112, PWMD1=34, W2=0, C2=-12, F2=5, LV2=70, E1=127, CUT=86, RES=10, FEGD=24, FD=60, FS=30, AD=76, AS=50, AR=70, HPF=24, VOL=100), 'A2! A3 E3 A3 C4! A3 E3 A3 F2! F3 C3 F3 G2! G3 D3 B3',
    [H4, '..Y...Y...Y...Yy|5.8...8...8...85', 'w.wwL.wwwwwwL.ww|4.55..5545.5..56'], dict(CUT=118, AR=92, FEGD=0), ('delay3', 54, 62))
pat('GATED SKY', 140, dict(W1=4, PW1=127, PWMD1=30, W2=4, PWMD2=0, C2=7, LV1=120, LV2=60, CUT=94, RES=6, FEGD=10, AD=90, AS=110, AR=30, HPF=34, VOL=98, L2S=20), 'A2! A2 . A2 A2! . A2 A2 F2! F2 . F2 G2! . G2 G2',
    [H4, '..H...H...H...H.', '....L.......L..R|....8.......8..4'], dict(CUT=60, RES=40), ('reverb', 78, 80), _=.5)
pat('BIG FLOOR', 128, dict(W1=0, W2=0, C2=-12, F2=8, LV2=110, uni=1, det=9, CUT=70, RES=14, FEGD=54, FD=56, FS=20, AD=80, AS=60, AR=34, KEYMODE=1, VOL=104), 'F2! . F2 F2! . F2 Ab2! . F2! . F2 C3! . Bb2 Ab2 .',
    [H4, '..Y...Y...Y...Y.', '....S.......S...'], dict(CUT=102, FEGD=20, det=22), ('delay2', 30, 34))
pat('PLUCK SIDE', 126, dict(W1=1, PW1=38, W2=0, C2=12, LV2=70, E1=127, CUT=54, RES=30, FEGD=70, FD=42, FS=0, AD=56, AS=0, AR=44, HPF=22, VOL=114, FVEL=30), 'G2! . D3 G3 . F3! . D3 Bb2! . F3 Bb3 . A3! . F3',
    [H4, 'y.y.y.yYy.y.y.yY|6.8.6.876.8.6.87', '....L...r...L.r.|....9...4...9.4.'], dict(CUT=86, FD=58, AR=80), ('delay3', 60, 66), swing=54)
pat('ORGAN PARK', 122, dict(W1=5, W2=5, C1=0, C2=19, LV1=127, LV2=70, RING=26, FMD=6, FM2=0, CUT=110, AD=70, AS=50, AR=24, VOL=122, PEGDEP=6, PEGD=20, PEGSW=2), 'C3!:50 . . C3:50 . . Eb3!:50 . . C3:50 . . Bb2!:50 . G2:50 .',
    [H4, 'yyYyyyYyyyYyyyYy|4583458345834583', '....L..L....L...|....9..3....9...'], dict(RING=70, FMD=14), ('chorus', 24, 44), swing=60, _=.4)
pat('DISCO WIRE', 121, dict(W1=0, W2=1, PW2=40, C2=0, F2=6, LV2=100, CUT=64, RES=20, FEGD=52, FD=50, FS=10, AD=70, AS=40, AR=24, KEYMODE=1, VOL=110), 'D2! D3 D2 D3 D2! D3 D2 D3 F2! F3 F2 F3 G2! G3 C2 C3',
    [H4, 'y.J.y.J.y.J.y.J.|5.8.5.8.5.8.5.8.', '....L.......L..L|....9.......9..5'], dict(CUT=90, FD=64), ('phaser1', 10, 40), _=.45)
pat('FILTERLOOP', 124, dict(W1=0, W2=0, C2=7, F1=-4, F2=4, LV2=110, FT=2, CUT=60, RES=34, FEGD=0, AD=90, AS=110, AR=30, HPF=30, VOL=104, KEYMODE=0), 'D3!:90 . . D3:60 . C3!:90 . . F3!:90 . . F3:60 . E3!:90 . C3:60',
    [H4, '..Y...Y...Y...Y.', '....S.......S...'], dict(RES=62), ('phaser3', 16, 40), None, [(43, lambda x: 60 + 150 * (0.5 - 0.5 * math.cos(2 * math.pi * x)) ** 1.5)], flen=8, swing=53)
pat('TWO STEP', 132, dict(W1=1, PW1=60, W2=5, C2=-12, LV1=60, LV2=127, CUT=76, RES=4, FEGD=30, FD=52, FS=10, AD=74, AS=40, AR=34, KEYMODE=2, PORTA=20, VOL=118), 'G1! . . G1 . . Bb1! . . G1 . F1 . . D1! .',
    ['K.........K.....', 'y.yYy.y.y.yYy.yy|7.576.7.7.576.74', '....L.......L..r'], dict(CUT=100, LV1=110), ('delay1', 26, 20), swing=62)
pat('GLASS STEP', 134, dict(W1=5, W2=5, C2=24, FMD=26, FM2=0, LV2=10, CUT=118, AD=68, AS=0, AR=70, VOL=118, AVEL=30, AMD=0), 'Bb3! . . F4 . . D4! . . Bb3 . . C4! . A3 .',
    ['T.....T...T.....', 'y.y.y.yYy.y.y.yY|6.4.6.456.4.6.45', '....q..r....q.r.|....9..4....9.4.'], dict(FMD=44, AR=96), ('delay2', 56, 80), swing=61)
pat('ELECTRO 84', 118, dict(W1=1, PW1=64, W2=1, C2=-12, PW2=64, LV2=100, CUT=62, RES=44, FEGD=50, FD=44, FS=0, AD=62, AS=20, AR=20, KEYMODE=1, VOL=110), 'C2! . C2 C3! . C2 Bb1 . C2! . Eb2 C2! . G1 Bb1 .',
    ['K..K..K...K..K..', 'EeEeEeEeEeEeEeEe|7474747474747474', '....q.......q..q'], dict(CUT=88, RES=64), ('delay1', 24, 26))
pat('ROBO CHOIR', 116, dict(W1=0, W2=1, C2=0, PW2=20, F2=5, LV2=100, NOISE=16, FT=3, CUT=74, RES=66, FEGD=0, AD=90, AS=100, AR=50, KEYMODE=2, PORTA=44, VOL=120, L1W=17, L1S=150, FMOD=34), 'C3!:300 . . . Eb3:200 . F3:200 . Bb2!:300 . . . G2:200 . Bb2:180 .',
    ['K..K......K..K..', 'E.E.EeE.E.E.EeE.|7.5.747.7.5.747.', '....q.......q...'], dict(FMOD=60, CUT=88), ('chorus', 30, 60))
pat('COPPERBASS', 127, dict(W1=0, SYNC=1, SPIT=4, SDEP=26, SSRC=2, E1=127, LV2=60, W2=1, C2=-12, CUT=58, RES=30, FEGD=56, FD=48, FS=10, AD=72, AS=50, AR=22, KEYMODE=2, PORTA=18, VOL=108), 'E1! . E1 E2~ E1 . G1! . E1 E1 . D2~ E1! . B0 D1',
    ['K..K..K.K..K....', 'y.y.y.y.y.y.y.yY|7.5.7.5.7.5.7.58', '....q.......q.R.'], dict(SPIT=16, CUT=80), ('flanger1', 18, 26), drive=30)
pat('WHISTLER', 94, dict(W1=5, W2=5, C2=12, LV1=120, LV2=20, NOISE=0, CUT=110, AD=90, AS=120, AR=50, AA=16, KEYMODE=2, PMODE=0, PORTA=70, VOL=106, L1S=110, L1D=60, PMD1=22, PMD2=22), 'E4!:260 . . D4:180 . B3:180 . . E4!:260 . . G4:180 . E4:150 . D4',
    ['h.....h..h......', 'p.p.p.p.p.p.p.pP|7.5.7.5.7.5.7.57', '....i.......i...'], dict(LV2=70, PORTA=84), ('delay2', 40, 50), {1: dict(vol=118)}, swing=58)
pat('BRICK LANE', 91, dict(W1=5, W2=4, C2=12, LV1=110, LV2=50, FMD=12, FM2=0, CUT=74, FEGD=24, FD=66, FS=20, AD=86, AS=40, AR=60, VOL=114, L1S=80, AMD=10, AVEL=20), 'C3!:200 . . Eb3:120 . . G3!:200 . . . Bb3:120 . G3:90 . F3:90 .',
    ['h..h.....hh.....|9..6.....85.....', 'p.p.pPp.p.p.p.pp|7.4.757.7.4.7.45', '....l..l....l...|....9..3....9...'], dict(FMD=24, AR=90), ('reverb', 34, 40), {1: dict(vol=106), 3: dict(vol=110, send=18)}, swing=64)
pat('HORN SECT', 142, dict(W1=0, W2=0, C2=-12, F1=5, F2=-5, LV2=110, CUT=58, RES=4, FEGD=50, FA=26, FD=74, FS=50, AA=10, AD=90, AS=90, AR=40, VOL=108, PEGDEP=-3, PEGD=30), 'D3!:200 . . . . . D3:80 . F3!:160 . . E3:120 . . C3!:120 .',
    ['T......T..T.....', 'cccccccccOccccOc|7454745474547454', '........L.......'], dict(CUT=84, FEGD=60), ('reverb', 40, 34), {1: dict(vol=104), 3: dict(vol=110, send=30)})
pat('SLOW JAM', 72, dict(W1=1, PW1=50, PWMD1=20, W2=1, C2=12, PW2=64, LV2=70, L2S=20, CUT=78, RES=8, FEGD=26, FD=70, FS=20, AA=14, AD=96, AS=60, AR=76, VOL=106), 'Eb3!:240 . . . G3:200 . . Bb3!:240 . . . D4:200 . C4:120 .',
    ['k.....k...k.....', 'c.ccc.c.c.ccc.cO|7.547.5.7.547.57', '....a.......a..R'], dict(CUT=100, AR=100), ('chorus', 14, 60), {3: dict(vol=106, send=30)}, swing=56)
pat('LIQUID', 174, dict(W1=4, PW1=100, PWMD1=20, W2=5, C2=0, LV1=90, LV2=80, CUT=76, RES=6, FEGD=16, FA=50, FD=90, FS=50, AA=44, AD=100, AS=110, AR=90, HPF=20, VOL=102), 'F2:900 . . . Ab3:600 . . . Eb3:900 . . . C4:500 . . .',
    ['K.........K.....', 'y.y.y.y.y.y.y.yY|7.5.7.5.7.5.7.57', '....S..R.R..S...|....9..4.3..9...'], dict(CUT=100), ('reverb', 60, 60), {2: dict(send=16), 3: dict(send=14)})
pat('REESE', 174, dict(W1=0, W2=0, C1=0, C2=0, F1=-9, F2=9, LV2=127, CUT=62, RES=18, FEGD=0, AD=100, AS=127, AR=30, KEYMODE=2, PORTA=40, VOL=112, L1W=5, L1S=30, FMOD=26), 'D1!:500 . . . . . . D1:200 . . F1!:300 . . . C1:200 .',
    ['K.........K.....', 'yyyyyyyyyyyyyyyY|7364736473647365', '....S.......S..R|....9.......9..4'], dict(RES=50, CUT=84, FMOD=40), ('phaser2', 12, 30), drive=36)
pat('NIGHT TRAM', 116, dict(W1=0, W2=5, C2=-12, LV1=90, LV2=90, CUT=66, RES=24, FEGD=36, FD=56, FS=16, AD=78, AS=40, AR=50, KEYMODE=2, PORTA=26, VOL=114, HPF=0), 'E1! . . E2 . . D2! . E1 . G1! . . B1~ A1 .',
    ['K..k..K...K.....', 'e.eEe.e.e.eEe.e.|7.546.7.7.546.7.', '....l..R....l...|....9..3....9...'], dict(CUT=92, RES=50, AR=76), ('delay2', 44, 44), swing=56)
pat('STEPPER', 172, dict(W1=1, PW1=64, W2=5, C2=0, LV1=70, LV2=120, CUT=60, RES=30, FEGD=36, FD=46, FS=10, AD=72, AS=50, AR=24, KEYMODE=1, VOL=118), 'G1! . G1 . . Bb1! . G1 . . F1! . G1 . . D1',
    ['K..K......K.....', 'y.yyy.y.y.yyy.yY|7.547.5.7.547.57', '....S..S.S..S..S|....9..4.4..9..5'], dict(CUT=88, RES=52), ('delay1', 40, 24))
pat('BLOCK ROCK', 112, dict(W1=1, PW1=64, W2=0, C2=-12, LV2=110, CUT=78, RES=26, FEGD=30, FD=54, FS=30, AD=80, AS=80, AR=22, KEYMODE=1, VOL=112, DSW=1, DWET=90), 'A1! . A1 C2! . A1 D2! . Eb2 D2! . C2 A1! . G1 .',
    ['h..h..h...h..h..', 'p.p.P.p.p.p.P.p.|8.6.8.6.8.6.8.6.', '....i..i....i...|....9..4....9...'], dict(CUT=104, RES=50), ('amp2', 60, 40), {1: dict(vol=116), 3: dict(vol=112)}, drive=52, amp=2, dlevel=56)
pat('IRON WORKS', 126, dict(W1=6, SYNC=1, SPIT=10, SDEP=0, LV1=100, W2=0, C2=-24, LV2=127, RING=60, CUT=66, RES=30, FEGD=44, FD=42, FS=0, AD=60, AS=0, AR=20, KEYMODE=1, VOL=112, DSW=1, DWET=100), 'C2! . . C2 C2! . . C2 . C2! . . C2 . Db2! .',
    ['x...x...x...x...', 'g.G.g.G.g.G.g.GG|8.6.8.6.8.6.8.67', '....H..H....H..Z|....9..5....9..6'], dict(SPIT=34, RING=110), ('amp1', 70, 40), {1: dict(vol=92), 3: dict(vol=92)}, drive=60, amp=3, dlevel=54)
pat('BODY MUSIC', 120, dict(W1=0, W2=1, PW2=64, C2=-12, F2=4, LV2=110, CUT=56, RES=26, FEGD=58, FD=40, FS=0, AD=56, AS=10, AR=16, KEYMODE=1, VOL=114, FVEL=24), 'E1! E1 E2! E1 E1 E1 E2! E1 G1! G1 E2 E1 E1! E1 D2! B0',
    ['t...t...t...t...', '..E...E...E...E.', '....q.......q..q|....9.......9..5'], dict(CUT=78, RES=48), ('delay1', 22, 24), drive=34, _=.4)
pat('SPEED CORE', 178, dict(W1=0, W2=1, C2=-12, PWMD2=40, LV2=110, uni=1, det=26, CUT=92, RES=14, FEGD=30, AD=84, AS=90, AR=30, KEYMODE=1, VOL=96, PEGDEP=-9, PEGD=40, DSW=1, DWET=70), 'E2!:200 . . G2:150 . . B2!:150 . E2!:200 . . D2:150 . . Bb1!:150 .',
    ['x...x...x...x...', '..Y...Y...Y...Y.', '....H.......H.H.'], dict(CUT=70, RES=50), ('flanger2', 14, 26), {1: dict(vol=102)}, drive=44)
pat('HARD ACID', 144, dict(acid, W1=1, PW1=64, CUT=50, RES=86, FEGD=74, DSW=1, DWET=100, VOL=108), 'A1! A2~ A1 A1! C2 A1~ G1 A1! A1 E2~ D2 A1! A1 C2~ B1 A0!',
    ['t...t...t...t...', 'y.Y.y.Y.y.Y.y.YY|6.8.6.8.6.8.6.88', '....q..R....q.R.'], dict(CUT=80, RES=98, DWET=127), ('delay3', 36, 34), drive=58, amp=1, dlevel=56, dlpf=0x38)
pat('ACID RAIN', 127, dict(acid, CUT=60, RES=64, FEGD=40, FD=66, PORTA=44, VOL=112), 'F1! . F1 Ab1~ F1 Eb1! . F1 C2!~ Bb1 . F1 Ab1! F1~ F2 .',
    [H4, '..Y...Y...Y...Y.', 'u.uuL.uuu.uuL.uu|5.35..355.35..35'], dict(CUT=92, RES=80, FEGD=20), ('delay2', 50, 48), swing=55)
pat('DUB CHORD', 121, dict(W1=0, W2=0, C1=0, C2=3, LV2=127, RING=10, F2=4, CUT=62, RES=20, FEGD=44, FD=48, FS=0, AD=62, AS=0, AR=50, HPF=36, VOL=114, L1W=5, L1S=20, FMOD=10), '. . F2! . . . F2 . . . . F2! . . . .',
    [H4, 'u.Yuu.Yuu.Yuu.Yu|4.63464346434643', '............L...|............7...'], dict(CUT=86, RES=44, FD=60), ('delay3', 86, 100), {2: dict(send=10), 3: dict(send=40)})
pat('BARE ROOM', 126, dict(W1=5, W2=5, C2=0, LV1=127, LV2=0, FMD=30, FM1=2, FM2=2, CUT=96, AD=58, AS=0, AR=30, KEYMODE=1, VOL=120), 'A1! . . . . A1 . . C2! . . . . . E2 .',
    ['K...K...K...K.k.', '..C...C...C...Cc|..7...7...7...74', '.v...r.v..v..r..|.5...4.6..5..4..'], dict(FMD=52, AR=50), ('reverb', 30, 30), {3: dict(send=36)})
pat('CLICK SHOP', 125, dict(W1=1, PW1=20, W2=5, C2=12, LV1=100, LV2=60, CUT=70, RES=52, FEGD=48, FD=30, FS=0, AD=44, AS=0, AR=20, HPF=30, KEYMODE=1, VOL=120), '. D3! . . D3 . A3! . . . D3 . F3! . . C4',
    ['K...K...K...K...', 'u..u.u..u..u.uuu|6..4.5..6..4.543', 'B.....r.B...L..r|5.....6.4...8..4'], dict(CUT=96, FD=44), ('delay3', 64, 60), swing=58)
pat('GLASS SEA', 90, dict(W1=5, W2=5, C2=7, C1=12, FMD=18, FM2=0, LV1=110, LV2=30, RING=24, CUT=116, AD=100, AS=0, AR=104, AA=8, VOL=112, L1S=40, PMD1=8, PMD2=8), 'C3! . . . G3 . . . D4! . . . Bb3 . . .',
    ['................', '......u...u....u|......3...2....3', '................'], dict(FMD=34, RING=80), ('reverb', 98, 100), {2: dict(vol=90, send=70)})
pat('SOLAR WIND', 96, dict(W1=0, W2=0, F2=12, LV1=40, LV2=40, NOISE=100, FT=3, CUT=80, RES=78, FEGD=0, AA=60, AD=100, AS=127, AR=110, VOL=112, L1W=19, L1S=120, FMOD=46, KTRK=30), 'A2:1600 . . . . . . . E3:1600 . . . . . . .',
    ['................', 'z...............|3...............', '..V.........G...|..3.........3...'], dict(CUT=100, RES=88, NOISE=60), ('delay3', 80, 80), {2: dict(send=80), 3: dict(send=80)})
pat('DEEP DIVE', 108, dict(W1=5, W2=0, C2=-12, F2=6, LV1=100, LV2=80, CUT=64, RES=44, FEGD=30, FA=70, FD=100, FS=40, AA=20, AD=100, AS=100, AR=96, VOL=108, L1W=0, L1S=14, FMOD=30), 'D2:700 . . . . . A2:600 . . . F2:700 . . . C3:500 .',
    ['K.......K.......', '....u.......u..u|....5.......5..3', '..........a.....'], dict(RES=70, CUT=84), ('phaser1', 6, 100), {3: dict(vol=90, send=80)})
pat('SLOW BOWS', 104, dict(W1=1, PW1=64, PWMD1=34, W2=1, PW2=64, PWMD2=-34, F2=6, LV1=110, LV2=110, L2S=30, CUT=86, RES=0, FEGD=6, AA=60, AD=100, AS=120, AR=90, HPF=30, VOL=100), 'A2:800 . . . C3:800 . . . E3:800 . . . G3:800 . . .',
    ['K.....K...K.....', 'y.y.y.y.y.y.y.y.|5.3.5.3.5.3.5.3.', '....L.......L...'], dict(CUT=110, PWMD1=50), ('chorus', 10, 84), {3: dict(vol=98, send=40)})
pat('BRASS HALL', 108, dict(W1=0, W2=0, F1=-6, F2=6, LV2=127, CUT=46, RES=8, FEGD=64, FA=40, FD=84, FS=60, AA=20, AD=100, AS=110, AR=50, VOL=106, L1S=100, L1D=70, PMD1=10, PMD2=10, FVEL=30), 'G2!:320 . . . . Bb2:140 . C3!:320 . . . . F3:140 . D3:140 .',
    ['K..K....K..K....', 'y.y.y.y.y.y.y.y.|6.4.6.4.6.4.6.4.', '....S.......S...'], dict(CUT=66, FEGD=80), ('reverb', 56, 56))
pat('CLAV ALLEY', 105, dict(W1=1, PW1=24, W2=0, C2=12, LV2=50, E1=127, CUT=70, RES=22, FEGD=40, FD=40, FS=10, AD=66, AS=20, AR=16, HPF=44, VOL=122, FVEL=30, AVEL=30), 'E2! E2 G2 . E2! . D2 E2 A2! . G2 E2 . D2! B1 D2',
    ['h..h..h...h.....', 'p.ppP.p.p.ppP.p.|8.558.5.8.558.5.', '....i..i....i..i|....9..3....9..3'], dict(CUT=92, RES=40), ('phaser3', 30, 60), swing=57, _=.45)
pat('THUMB', 104, dict(W1=0, W2=1, PW2=30, C2=0, LV2=80, E1=127, CUT=50, RES=36, FEGD=66, FD=38, FS=8, AD=74, AS=40, AR=18, KEYMODE=1, VOL=118, FVEL=40), 'E1! . E2! . D2 E1 . G1! . E1 E2! . A1 . B1 D2',
    ['h.....h.h.......', 'p.p.P.p.p.p.P.pp|8.5.8.5.8.5.8.55', '....i..i.i..i...|....9..3.3..9...'], dict(CUT=74, FEGD=80), ('chorus', 20, 30), swing=59, _=.45)
pat('WOBBLE', 140, dict(W1=0, W2=1, C2=0, PW2=40, F2=7, LV2=120, CUT=60, RES=40, FEGD=0, AD=100, AS=127, AR=20, KEYMODE=2, PORTA=30, VOL=110, L1W=5, L1S=164, LRST=1, FMOD=56, DSW=1, DWET=60), 'F1!:700 . . . . . . . Ab1!:350 . . . Eb1:350 . . .',
    ['K.....K..K......', 'y.y.y.y.y.y.y.yY|6.4.6.4.6.4.6.47', '........S......R|........9......4'], dict(L1S=110, RES=60), ('delay1', 30, 10), {1: dict(vol=116), 3: dict(vol=112, send=20)}, drive=40)
pat('SYNC RIDER', 134, dict(W1=0, SYNC=1, SPIT=6, E1=127, LV2=0, CUT=104, RES=8, AD=90, AS=110, AR=30, KEYMODE=2, PORTA=16, HPF=20, VOL=104), 'E2!:90 E2:90 . E2:90 G2!:90 . E2:90 . B2!:90 A2:90 . G2:90 E2!:90 . D2:90 .',
    [H4, 'y.Y.y.Y.y.Y.y.Y.|6.8.6.8.6.8.6.8.', '....L.......L..L|....9.......9..4'], dict(CUT=70, RES=40), ('delay2', 40, 40), None, [(10, lambda x: 128 + 100 * abs(sin(x / 2)) ** 1.4)], flen=7)
pat('RING TRIBE', 128, dict(W1=5, W2=5, C1=0, C2=16, LV1=20, LV2=10, RING=127, CUT=116, AD=60, AS=0, AR=56, VOL=122, PEGDEP=8, PEGD=20, PEGSW=2, AVEL=40), 'C3! . C3 G3! . C3 . Eb3! C3 . C3 G3! . Bb2 C3 .',
    ['K...K...K...K...', 'n.NnF.n.fNn.F.nN|8.657.6.7568.657', 'B.b.L.b.B.bbL.b.|6.5.9.4.6.549.5.'], dict(C2=9, RING=127, AR=84), ('reverb', 44, 40), {2: dict(vol=106, send=20)}, swing=54)
pat('END TITLES', 100, dict(W1=0, W2=1, PW2=64, C2=12, PWMD2=24, LV2=80, L2S=26, CUT=72, RES=16, FEGD=36, FD=58, FS=10, AD=78, AS=20, AR=72, HPF=16, VOL=108), 'A2! E3 A3 B3 C4! B3 A3 E3 F2! C3 F3 A3 G2! D3 G3 B3',
    ['K.......K.......', 'y.y.y.y.y.y.y.yY|6.4.6.4.6.4.6.46', '....l.......l...'], dict(CUT=100, AR=96), ('delay3', 60, 70), {1: dict(vol=114), 3: dict(vol=110, send=50)})
SONGS = [                                # tempo; pattern, times, pitch, tracks muted
    (124, [('ACID LOW', 2, 0, '23'), ('ACID LOW', 2, 0, ''), ('NIGHT BUS', 4), ('ACID LOW', 2, 3), ('ACID LOW', 2, 0), ('LAST TRAIN', 4), ('LAST TRAIN', 2, 5), ('LAST TRAIN', 2, 0, '1'), ('ACID RAIN', 4, 0, ''), ('ACID LOW', 4)]),
    (138, [('GATED SKY', 2, 0, '123'), ('GATED SKY', 2, 0, '1'), ('OPEN ROAD', 4, 0, ''), ('OPEN ROAD', 2, -2), ('OPEN ROAD', 2, 3), ('BIG FLOOR', 4, 0), ('GATED SKY', 2, 0, '123'), ('OPEN ROAD', 4, 0, ''), ('OPEN ROAD', 2, 0, 'S')]),
    (90, [('GLASS SEA', 2), ('BRICK LANE', 2, 0, '3'), ('BRICK LANE', 4, 0, ''), ('DUSTY 88', 4), ('CLAV ALLEY', 2, 0, '1'), ('CLAV ALLEY', 2, 0, ''), ('BRICK LANE', 4), ('GLASS SEA', 2)])]
data = []; at = []
def steps(b, t):                         # a track: which steps play (16 bits), then each one's note, velocity, length; bit 7 of the note: both as before
    q = O['seq'] + 102 * t; on = [i for i in range(16) if not b[q + 0x56 + i]]; m = sum(1 << i for i in on); o = [m & 255, m >> 8]; was = None
    for i in on:
        vg = (b[q + 0x16 + i], b[q + 0x26 + i], b[q + 0x46 + i]); n = b[q + 6 + i]
        o += [n | 128] if vg == was else [n, vg[0] | (128 if vg[2] else 0), vg[1], *([vg[2]] if vg[2] else [])]; was = vg
    return o
def based(b):                            # the default with this pattern's steps, and its Scenes as its own voice has them: what the reader has by itself
    w = default(); w[O['seq']:O['feg']] = b[O['seq']:O['feg']]
    for t in range(4): q = O['seq'] + 102 * t + 0x36; w[q:q + 16] = bytes(16)
    e = bytearray(b); scene(e, 0); scene(e, 1); w[O['sc']:O['seq']] = e[O['sc']:O['seq']]; return w
def check(n):                            # as the firmware reads it
    b = default(); d = data[at[n]:]; k = 0; sc = 0
    for t in range(4):
        q = O['seq'] + 102 * t; m = d[k] | d[k + 1] << 8; k += 2
        for i in range(16):
            if not m >> i & 1: continue
            c = d[k]; k += 1
            if c < 128: v, l = d[k], d[k + 1]; k += 2; h = 0
            if c < 128 and v > 127: h = d[k]; k += 1
            b[q + 6 + i] = c & 127; b[q + 0x16 + i] = v & 127; b[q + 0x26 + i] = l; b[q + 0x46 + i] = h; b[q + 0x56 + i] = 0
    while True:
        a, m = d[k] | d[k + 1] << 8, d[k + 2]; k += 3
        if a >= O['sc'] and not sc: scene(b, 0); scene(b, 1); sc = 1
        if a == 0xFFFF: return b
        if m > 250: b[a:a + d[k]] = bytes([d[k + 1]]) * d[k]; k += 2
        else: b[a:a + m] = bytes(d[k:k + m]); k += m
for n, b in PATS:
    at.append(len(data)); i = 0; base = based(b); S = O['size']
    for t in range(4): data += steps(b, t)
    while i < S:
        if b[i] == base[i]: i += 1; continue
        j = i
        while j < S and any(b[k] != base[k] for k in range(j, min(j + 3, S))): j += 1
        while i < j:                     # pieces: runs of one value (255, how many, the value), the rest as it is
            r = 1
            while i + r < j and b[i + r] == b[i] and r < 250: r += 1
            if r > 5 or (r > 2 and i + r == j): data += [i & 255, i >> 8, 255, r, b[i]]; i += r; continue
            k = i
            while k < j and k - i < 250 and not (k + 8 < j and len(set(b[k:k + 9])) == 1): k += 1
            data += [i & 255, i >> 8, k - i, *b[i:k]]; i = k
    data += [255, 255, 0]
for n, (m, b) in enumerate(PATS): c = check(n); bad = [i for i in range(O['size']) if c[i] != b[i]]; assert not bad, (m, bad[:9])
for _, b in PATS:                        # the reader's last step: a step that is off waits with what plays before it
    for t in range(4):
        q = O['seq'] + 102 * t; on = [i for i in range(16) if not b[q + 0x56 + i]]
        for i in range(16):
            if on and i not in on: j = max([k for k in on if k < i] or on); [b.__setitem__(q + a + i, b[q + a + j]) for a in (6, 0x16, 0x26, 0x36, 0x46)]
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
with open(here + '/patterns.h', 'w') as f:
    f.write('/* made by tools/make_patterns.py. SPDX-License-Identifier: MPL-2.0 */\n#pragma once\n#include "dsp/engine.h"\n')
    for m, n in (('el', 'el'), ('sc', 'sc'), ('seq', 'seq'), ('feg', 'feg'), ('part', 'part'), ('fxt', 'fx_type'), ('eq', 'eq'), ('fprm', 'feg_prm'), ('bpm', 'bpm10')): f.write(f'_Static_assert(__builtin_offsetof(pat_t, {n}) == {O[m]}, "{n}");\n')
    f.write(f'_Static_assert(sizeof(pat_t) == {O["size"]}, "pat_t");\nstatic const uint16_t FACT[{len(at)}] = {{{",".join(map(str, at))}}};\nstatic const uint8_t FACT_DATA[{len(data)}] = {{\n')
    for k in range(0, len(data), 40): f.write(','.join(map(str, data[k:k + 40])) + ',\n')
    f.write('};\n/* the factory Songs: the tempo, then pattern, times, pitch (1..49, 0 none), mutes (128 + a bit a track, 0 none); 0 ends */\n')
    sd = []; sa = []
    for tempo, rows in SONGS:
        sa.append(len(sd)); sd.append(tempo)
        for name, times, *more in rows:
            pit = more[0] if more else None; mu = more[1] if len(more) > 1 else None
            sd += [[n for n, _ in PATS].index(name) + 1, times, 0 if pit is None else pit + 25, 0 if mu is None else 128 + sum(1 << 'S123'.index(c) for c in mu)]
        sd.append(0)
    f.write(f'static const uint16_t DEMO[{len(sa)}] = {{{",".join(map(str, sa))}}};\nstatic const uint8_t DEMO_DATA[{len(sd)}] = {{{",".join(map(str, sd))}}};\n')
assert len({n for n, _ in PATS}) == len(PATS), 'a name twice'
print(len(PATS), 'patterns', len(data), 'bytes')
