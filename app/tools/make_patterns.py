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
        b[O['part'] + 5 * t:O['part'] + 5 * t + 5] = bytes([100, 64, 0, 64, 64]); q = O['seq'] + 102 * t; b[q] = 7; b[q + 1] = 16
        for i in range(16): b[q + 6 + i] = (60, 36, 73, 63)[t]; b[q + 0x16 + i] = 100; b[q + 0x26 + i] = 0x3C; b[q + 0x56 + i] = 1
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
def pat(name, bpm, syn, mel, dr, sc2=None, fx=None, parts=None, feg=None, **g):
    syn = retime({**dict(AD=64, AR=36, FD=64, FR=85), **syn}); sc2 = retime(sc2) if sc2 else sc2
    if syn.get('W1') == 5 and not syn.get('SYNC'): syn = {**syn, 'W1': 0, 'E1': 0}   # VCO1's sine: the edge all the way down
    b = default(); b[4:14] = name.ljust(10)[:10].encode(); b[O['bpm']:O['bpm'] + 2] = int(bpm * 10).to_bytes(2, 'little')
    mtx = syn.pop('mtx', []); setp(b, syn)
    for i, (s, p, d) in enumerate(mtx): b[O['el'] + 0x44 + 3 * i:O['el'] + 0x47 + 3 * i] = bytes([s, p, d + 64])
    if fx: b[O['fxt']], b[O['fxv']] = FXT[fx[0]]; b[O['fxp']] = fx[1]; b[O['part'] + 2] = fx[2]
    for k, v in g.items(): b[O[k]] = v
    for t, v in (parts or {}).items():
        for k, x in v.items(): b[O['part'] + 5 * t + dict(vol=0, pan=1, send=2, cut=3, res=4)[k]] = x + (64 if k in ('cut', 'res', 'pan') else 0)
    q = O['seq']
    for i, tok in enumerate(mel.split()):        # NOTE[!][~|:gate%]: ! accent, ~ tied to the next
        if tok == '.': continue
        m = re.match(r'([A-G][#b]?-?\d)(!?)(~?)(?::(\d+))?$', tok); gt = 1.12 if m[3] else int(m[4]) / 100 if m[4] else g.get('_', 0.62); v = int(gt * 64) - 1
        b[q + 6 + i] = note(m[1]); b[q + 0x16 + i] = 124 if m[2] else 92; b[q + 0x26 + i] = v & 127; b[q + 0x46 + i] = v >> 7; b[q + 0x56 + i] = 0
    for t, row in enumerate(dr, 1):              # a letter a sound; after |, velocities 1..9
        row, _, vel = row.partition('|'); q = O['seq'] + 102 * t; row = row.replace(' ', ''); vel = vel.replace(' ', '')
        for i, c in enumerate(row):
            if c != '.': b[q + 6 + i] = D[c]; b[q + 0x56 + i] = 0; b[q + 0x16 + i] = int(vel[i]) * 14 if vel and vel[i] != '.' else 112; b[q + 0x26 + i] = 127 & 191; b[q + 0x46 + i] = 1
    scene(b, 0)
    if sc2: keep = bytes(b); setp(b, sc2); scene(b, 1); s1 = b[O['sc'] + 24:O['sc'] + 48]; b[:] = keep; b[O['sc'] + 24:O['sc'] + 48] = s1
    else: scene(b, 1)
    for i, (p, f) in enumerate(feg or []):
        b[O['fprm'] + i] = p; b[O['fon'] + i] = 1
        for k in range(192): b[O['feg'] + 192 * i + k] = max(0, min(255, int(f(k / 192))))
    PATS.append((name, b))
import math; sin = lambda x: math.sin(2 * math.pi * x)
acid = dict(W1=0, E1=127, LV2=0, FT=0, CUT=38, RES=74, FEGD=54, FA=0, FD=52, FS=0, FR=40, AA=0, AD=90, AS=70, AR=20, KEYMODE=2, PMODE=1, PORTA=34, FVEL=34, AVEL=20, VOL=112)
pat('ACID LOW', 124, dict(acid), 'C1! C1 C2~ C1 . Eb1! C1~ G1 C1! . C1 Bb1~ C2 C1 Eb1! F1~', ['K...K...K...K...', '..Y...Y...Y...Y.|..5...6...5...7.', '....L.......L..r'], dict(CUT=66, RES=88, FEGD=80, FD=66), ('delay3', 44, 46), {1: dict(vol=112), 2: dict(vol=78), 3: dict(vol=88)})
pat('NIGHT BUS', 122, dict(W1=4, PW1=100, PWMD1=-28, W2=0, C2=-12, LV2=92, E1=118, CUT=52, RES=22, FEGD=44, FD=62, FS=10, AD=78, AS=40, AR=52, KEYMODE=0, HPF=18, VOL=102, FVEL=20), 'C3!:140 . . G3:90 . . Bb3!:140 . . Eb3:90 . . D3!:140 . F3:90 .',
    ['K...K...K...K...', 'y.yYy.yYy.yYy.yY|5.375.375.375.37', '....L.......L...'], dict(CUT=88, RES=34, FEGD=20, AR=88), ('delay2', 48, 66), {1: dict(vol=114), 2: dict(vol=72), 3: dict(vol=90)}, swing=56)
pat('DEEP ROOM', 120, dict(W1=1, PW1=52, PWMD1=18, W2=1, PW2=70, C2=7, LV2=100, E1=96, E2=100, CUT=56, RES=16, FEGD=36, FD=56, FS=0, AD=66, AS=0, AR=54, HPF=20, VOL=106, L2S=28, svol=118), '. . F2!:90 . . F2:60 . . . . Ab2!:90 . . Eb2:60 . .',
    ['K...K...K...K..k', '..Y...Y...Y...Y.', '.r..L..r.r..L..R|.3..9..4.3..9..3'], dict(CUT=80, RES=30, AR=92), ('reverb', 62, 78), {1: dict(vol=112), 2: dict(vol=76, send=20), 3: dict(vol=84, send=46)}, swing=57)
pat('ORGANIC', 123, dict(W1=5, W2=5, C2=12, LV1=120, LV2=86, RING=30, CUT=86, RES=6, FEGD=20, FD=36, FS=0, AD=62, AS=30, AR=30, KEYMODE=1, FMD=14, FM2=0, SYNC=0, svol=127, VOL=127), 'F1! . . F1 . . Ab1! . . F1 . Eb1 . . C1! .',
    ['K...K...K...K...', '..Y..uY...Y..uY.', '....L..w....L.w.'], dict(FMD=34, CUT=110), ('chorus', 14, 40), {1: dict(vol=110), 2: dict(vol=74), 3: dict(vol=86)}, swing=60)
pat('DUSTY 88', 88, dict(W1=5, W2=4, C2=12, LV2=66, CUT=60, RES=0, FEGD=26, FD=70, FS=30, AA=6, AD=88, AS=60, AR=62, KEYMODE=0, VOL=110, L1S=88, PMD1=22, PMD2=22, L1D=60), 'A2!:180 . . C3:90 . . E3!:200 . . . G3:120 . E3:90 . D3:90 .',
    ['h..h....h.h.....|9..5....8.6.....', 'p.p.p.pPp.p.p.p.|6.4.6.476.4.6.4.', '....l.......l..l|....9.......9..3'], dict(CUT=84, FEGD=50, AR=96), ('reverb', 40, 52), {1: dict(vol=118), 2: dict(vol=62), 3: dict(vol=100, send=14)}, swing=62)
pat('VINYL BASS', 90, dict(W1=4, PW1=0, W2=5, C2=-12, LV1=70, LV2=127, E1=60, CUT=44, RES=4, FEGD=22, FD=50, FS=20, AD=92, AS=70, AR=26, KEYMODE=2, PORTA=30, VOL=118), 'E1!~ E1 . . G1:90 . . E1! . . B0:90 . D1~ D1 . .',
    ['h.....h..h......', 'p.p.p.p.p.p.pPp.', '....i.......i...'], dict(CUT=66, FEGD=44), ('delay1', 32, 0), {1: dict(vol=118), 2: dict(vol=60), 3: dict(vol=96, send=26)}, swing=64)
pat('COLD KEYS', 84, dict(W1=1, PW1=58, W2=5, C2=19, LV1=80, LV2=60, FMD=0, E1=70, CUT=66, RES=10, FEGD=30, FD=74, FS=0, AD=88, AS=0, AR=78, VOL=112, L1S=60, FMOD=6, KTRK=20, svol=122), 'D3!:150 . . F3:150 . . A3!:150 . . C4:150 . . E3!:150 . A3:90 .',
    ['h....h....h.....', 'c.c.c.c.c.cOc.c.|6.4.6.4.6.456.4.', '....l.......l...'], dict(CUT=96, FEGD=10, AR=100), ('delay2', 60, 72), {1: dict(vol=116), 2: dict(vol=62), 3: dict(vol=98, send=20)}, swing=60)
pat('SUB SLIDE', 140, dict(W1=5, W2=5, C2=0, LV1=0, LV2=127, CUT=70, RES=-6, FEGD=10, AD=106, AS=70, AR=44, KEYMODE=2, PMODE=1, PORTA=58, VOL=127, PEGDEP=12, PEGD=22, DSW=1, DWET=64, bal=0, svol=62), 'F0!:400 . . . . . F0:180 . . F1~ Eb1~ C1:200 . . Ab0:180 .',
    ['T.....T...T.....', 'cccccccccccccOcc|6343634363436353', '........L.......'], dict(CUT=110, DWET=64, NOISE=0), ('delay1', 40, 0), {1: dict(vol=104), 2: dict(vol=66), 3: dict(vol=100, send=30)}, drive=22, dlevel=80, dlpf=0x34)
pat('ICE BELLS', 142, dict(W1=5, W2=5, C1=0, C2=17, LV1=90, LV2=50, RING=60, FMD=13, FM2=0, CUT=104, RES=0, AD=84, AS=0, AR=84, VOL=112, FEGD=0, AVEL=30), 'C4! . Eb4 . G4! . . Bb3 C4! . D4 . Eb4! . . .',
    ['k.....k...k..k..', 'c.c.ccc.c.c.cccO|6.4.6356.4.63535', '........a.......'], dict(RING=100, FMD=22, AR=104), ('delay3', 52, 84), {1: dict(vol=120), 2: dict(vol=64), 3: dict(vol=102, send=36)})
pat('GHOST LEAD', 138, dict(W1=1, PW1=40, W2=0, F2=9, LV1=90, LV2=80, CUT=70, RES=26, FEGD=30, FD=66, FS=50, AA=20, AD=80, AS=90, AR=76, KEYMODE=2, PORTA=62, VOL=104, L1S=92, L1D=50, PMD1=34, PMD2=34), 'G3!~ G3:200 . . Bb3:180 . A3~ G3:200 . . . D3:180 . F3:180 . .',
    ['k......k..k.....', 'c.cccc.cc.cccOcc|6.5353.56.535453', '........a......a|........9......4'], dict(CUT=100, NOISE=40), ('reverb', 74, 88), {1: dict(vol=120), 2: dict(vol=62), 3: dict(vol=104, send=30)})
pat('IRON LINE', 132, dict(W1=0, SYNC=1, SPIT=7, SDEP=20, SSRC=2, E1=127, LV2=0, CUT=58, RES=48, FEGD=60, FD=46, FS=0, AD=60, AS=0, AR=24, KEYMODE=1, VOL=108, DSW=1, DWET=70, FVEL=30), 'D1! D1 . D1 D1! . D1 F1 D1! D1 . D1 C1! . D1 A0',
    ['t...t...t...t...', '..e...e...e...eE', '....q..R....q...'], dict(SPIT=26, CUT=86, RES=60), ('flanger2', 22, 30), {1: dict(vol=118), 2: dict(vol=72), 3: dict(vol=76)}, drive=46, amp=1, dlevel=62)
pat('MACHINE', 134, dict(W1=6, SYNC=1, SPIT=0, LV1=100, W2=1, C2=-12, PW2=30, LV2=100, CUT=50, RES=58, FEGD=52, FD=40, FS=0, AD=54, AS=0, AR=20, KEYMODE=1, svol=127, VOL=127), 'C1! . C1 . C1! C1 . C1 . C1! . C1 C1 . Db1! .',
    ['x...x...x...x...', 'e.eEe.eEe.eEe.eE|6.466.466.466.46', '....H.......H.Z.'], dict(SPIT=30, CUT=80), ('phaser2', 20, 60), {1: dict(vol=106), 2: dict(vol=64), 3: dict(vol=74, send=40)}, drive=30)
pat('RUST DRONE', 118, dict(W1=0, W2=0, F1=-7, F2=7, C2=-12, LV2=127, CUT=34, RES=40, FEGD=20, FA=60, FD=90, FS=40, AA=30, AD=100, AS=110, AR=90, KEYMODE=2, VOL=104, L1W=5, L1S=8, FMOD=22, FB=50, svol=84), 'C1!:800 . . . . . . . Db1:760 . . . . . . .',
    ['K..............K', '......r...R...r.', '....G.......V...|....4.......4...'], dict(CUT=62, RES=70, FB=84), ('reverb', 92, 96), {1: dict(vol=104, send=30), 2: dict(vol=70, send=60), 3: dict(vol=60, send=70)})
pat('FROST PAD', 100, dict(W1=4, PW1=127, PWMD1=-20, W2=1, PWMD2=30, LV1=110, LV2=60, CUT=62, RES=10, FEGD=20, FA=80, FD=100, FS=60, AA=74, AD=100, AS=120, AR=100, VOL=100, HPF=20, L2S=18, svol=92), 'A2:1500 . E3:1500 . B3:1500 . C4:1400 . F2:700 . C3:700 . G3:700 . A3:700 .',
    ['................', 'u.u.u.u.u.u.u.u.|4.2.4.2.4.2.4.2.', '................'], dict(CUT=96, RES=30), ('chorus', 10, 90), {2: dict(vol=88, send=60)})
pat('HOOVER 91', 136, dict(W1=0, W2=1, C2=-12, PWMD2=40, PWMS2=6, L2S=70, LV1=120, LV2=110, CUT=92, RES=8, FEGD=20, AD=90, AS=100, AR=40, KEYMODE=2, uni=1, det=22, PORTA=66, PEGDEP=-12, PEGD=52, VOL=100, svol=88), 'F2!:300 . . . Ab2:280 . . . . . C2!:200 . Eb2:200 . . .',
    ['D...D...D...D...', '..Y...Y...Y...Y.', '....S..S....S...'], dict(det=22, CUT=60, RES=40), ('flanger1', 12, 30), {1: dict(vol=104), 2: dict(vol=74), 3: dict(vol=80)})
pat('BROKEN 2', 130, dict(W1=0, W2=0, F2=14, LV2=120, CUT=40, RES=44, FEGD=48, FD=56, FS=16, AD=80, AS=80, AR=30, KEYMODE=2, PORTA=44, VOL=108, L1W=10, L1S=100, FMOD=14), 'G0!:180 . . G0 . Bb0!:120 . G0:180 . . F0! . . D1:120 . .',
    ['K.....K...K.....', 'c.cuc.cOc.cuc.c.', '....q..R.R..q..R|....9..4.3..9..4'], dict(CUT=66, FMOD=40, L1S=130), ('delay3', 28, 34), {1: dict(vol=116), 2: dict(vol=68), 3: dict(vol=88, send=24)}, swing=58)
pat('JUNGLE AIR', 168, dict(W1=5, W2=5, C2=-12, LV1=30, LV2=127, CUT=60, RES=0, FEGD=14, AD=100, AS=100, AR=40, KEYMODE=2, PORTA=40, VOL=127), 'A0!:300 . . . . . A0:150 . . . C1!:200 . . G0:160 . .',
    ['j.j.......jj....', 'p.p.p.pPp.p.p.pP', '....J..J.J..J..J|....9..4.5..9..5'], dict(CUT=90, NOISE=20), ('reverb', 50, 0), {1: dict(vol=112), 2: dict(vol=66, send=20), 3: dict(vol=98, send=30)})
pat('TUBE STAB', 125, dict(W1=0, W2=0, C1=0, C2=7, F2=4, LV2=120, CUT=72, RES=30, FEGD=40, FD=44, FS=0, AD=54, AS=0, AR=46, HPF=26, VOL=110, DSW=1, DWET=60, FVEL=20), '. . . D3!:70 . . D3:60 . . C3!:70 . . F3:70 . . A2:60',
    ['K...K...K...K...', '..Y...Y...Y...Yy', '....L.......L...'], dict(CUT=100, FEGD=60, AR=74), ('delay2', 46, 74), {1: dict(vol=114), 2: dict(vol=74), 3: dict(vol=88)}, drive=34, amp=3, dlpf=0x34, swing=54)
pat('FEG RIDER', 126, dict(W1=0, E1=127, W2=1, C2=-12, LV2=70, CUT=30, RES=62, FEGD=20, FD=50, FS=20, AD=90, AS=100, AR=20, KEYMODE=2, PORTA=20, VOL=108), 'A1 A1 A1! A1 A1 C2 A1! A1 A1 A1 G1! A1 A1 E1 A1! A1',
    ['K...K...K...K...', '..Y...Y...Y...Y.', '....L.......L...'], dict(CUT=80), ('delay1', 40, 40), {1: dict(vol=112), 2: dict(vol=74), 3: dict(vol=86)}, [(43, lambda x: 50 + 150 * (0.5 - 0.5 * math.cos(2 * math.pi * x))), (44, lambda x: 120 + 70 * sin(2 * x))], flen=7)
pat('WAVE DUEL', 118, dict(W1=2, PW1=64, PWMD1=50, W2=3, PWMD2=-40, F2=6, LV2=110, CUT=78, RES=18, FEGD=24, FD=60, FS=40, AD=76, AS=70, AR=50, VOL=100, L2S=40), 'E2! . E3 . B2! . D3 . E2! . G2 . A2! . D3 B2',
    ['K..K..K...K.K...', 'y.y.y.y.y.y.y.yY|6.4.6.4.6.4.6.46', '....q.......q..q'], dict(CUT=54, RES=60, FEGD=70), ('phaser1', 12, 70), {1: dict(vol=112), 2: dict(vol=66), 3: dict(vol=88)}, swing=55)
pat('HALF MOON', 76, dict(W1=5, W2=4, LV1=100, LV2=70, C2=12, CUT=64, RES=0, FEGD=20, FD=80, AA=10, AD=96, AS=70, AR=84, VOL=112, L1S=70, AMD=14), 'F2!:260 . . . C3:200 . . Ab2:200 . . G2!:260 . . Eb3:200 . .',
    ['h.........h.....', 'p...p...p...p..P|6...4...6...4..5', '....l.......l...'], dict(CUT=92, AR=108), ('reverb', 70, 84), {1: dict(vol=116), 2: dict(vol=60, send=30), 3: dict(vol=94, send=40)}, swing=58)
pat('NEON TWELVE', 128, dict(W1=1, PW1=36, W2=0, C2=12, LV2=60, CUT=60, RES=36, FEGD=44, FD=48, FS=0, AD=60, AS=0, AR=34, VOL=112), 'C2! G2 C3 Eb2! Bb2 Eb3 Ab1! Eb2 Ab2 Bb1! F2 Bb2',
    ['K..K..K..K..', '..y..y..y..y', '...L.....L..'], dict(CUT=92, RES=60), ('delay3', 56, 64), {1: dict(vol=112), 2: dict(vol=72), 3: dict(vol=84)}, beat=12)
pat('WIRE TAP', 110, dict(W1=5, W2=5, FMD=38, FM1=2, FM2=2, LV2=0, CUT=106, RES=0, FEGD=0, FD=40, FS=0, AD=58, AS=0, AR=40, KEYMODE=1, svol=122, VOL=127), 'D2! . D2 F2 . D3! . D2 . C2! . D2 A2 . G2! .',
    ['g...g..g..g.g...', 'u.uuu.uuu.uuu.uu|6.346.346.346.34', '....v..N.n..v.N.'], dict(FMD=58, AR=80), ('delay2', 30, 56), {1: dict(vol=108), 2: dict(vol=62), 3: dict(vol=82, send=30)}, swing=57)
pat('LAST TRAIN', 121, dict(W1=0, W2=0, C2=-12, F1=5, F2=-5, LV2=110, CUT=46, RES=24, FEGD=38, FD=58, FS=24, AD=84, AS=70, AR=40, KEYMODE=2, PORTA=24, VOL=110, FB=20), 'D1! . D1 D2~ D1 . F1! . C1 . C1 C2~ C1 . A0! C1',
    ['K...K...K...K...', 'y.Y.y.Y.y.Y.y.Yy|5.7.5.7.5.7.5.74', '....L..R....L.R.|....9..4....9.4.'], dict(CUT=74, RES=48, FEGD=64), ('delay3', 48, 38), {1: dict(vol=114), 2: dict(vol=72), 3: dict(vol=84, send=16)}, swing=54)
base = default(); data = []; at = []
for n, b in PATS:
    at.append(len(data)); i = 0
    while i < O['size']:
        if b[i] == base[i]: i += 1; continue
        j = i
        while j < O['size'] and j - i < 250 and (b[j] != base[j] or b[min(j + 1, O['size'] - 1)] != base[min(j + 1, O['size'] - 1)] or b[min(j + 2, O['size'] - 1)] != base[min(j + 2, O['size'] - 1)]): j += 1
        data += [i & 255, i >> 8, j - i, *b[i:j]]; i = j
    data += [255, 255]
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
with open(here + '/patterns.h', 'w') as f:
    f.write('/* made by tools/make_patterns.py. SPDX-License-Identifier: MPL-2.0 */\n#pragma once\n#include "dsp/engine.h"\n')
    for m, n in (('el', 'el'), ('sc', 'sc'), ('seq', 'seq'), ('feg', 'feg'), ('part', 'part'), ('fxt', 'fx_type'), ('eq', 'eq'), ('fprm', 'feg_prm'), ('bpm', 'bpm10')): f.write(f'_Static_assert(__builtin_offsetof(pat_t, {n}) == {O[m]}, "{n}");\n')
    f.write(f'_Static_assert(sizeof(pat_t) == {O["size"]}, "pat_t");\nstatic const uint16_t FACT[{len(at)}] = {{{",".join(map(str, at))}}};\nstatic const uint8_t FACT_DATA[{len(data)}] = {{\n')
    for k in range(0, len(data), 40): f.write(','.join(map(str, data[k:k + 40])) + ',\n')
    f.write('};\n')
print(len(PATS), 'patterns', len(data), 'bytes')
