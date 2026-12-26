#!/usr/bin/env python3
"""What the AN200's manual has and 0.3 took over: a voice by itself, Roll, Top, Protect, channels, controllers, the notes a pattern plays, a backup."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import phone
from phone import *
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../tools'))
import make_patterns as M
EL = 73
A, B, C = (M.PATS[i][1] for i in (0, 1, 2))
v = lambda f: f.st[41] << 7 | f.st[42]
f = Fm1(); f.run(500); f.tx(0x10); f.run(900)
# the synth's voice by itself, from the FM-1's own keys: HOME held, PRESETS turned
f.do('press HOME', 'turn PRESET 1'); f.run(200); ok(f'the next voice {v(f)}', v(f) == 1 and f.pat[EL:243] == B[EL:243] and f.pat[243:651] == A[243:651])
f.do('turn PRESET 1'); f.run(200); ok('and the next', v(f) == 2 and f.pat[EL:243] == C[EL:243]); f.do('shot v1.png')
f.do('turn PRESET -2', 'release HOME'); f.run(200); ok('back to its own', v(f) == 0x3FFF and bytes(f.pat[4:1420]) == bytes(A[4:]))
f.do('turn PRESET 1'); f.run(400); ok('PRESETS alone: the whole pattern', f.st[3] == 1 and v(f) == 0x3FFF); f.do('turn PRESET -1'); f.run(400)
f.tx(0x1F, 0, 9, 1); f.run(200); ok('from the phone', v(f) == 9); f.tx(0x12, 0, 0); f.run(400); ok('gone with the pattern', v(f) == 0x3FFF)
# Retrigger & Roll and Top as on the AN200
f.do('tap PLAY'); f.run(300); f.do('press SEL', 'press PLAY'); f.run(100); ok(f'roll {f.st[12]}', f.st[12] == 1 and f.st[0] & 1)
f.do('turn PRESET 1'); f.run(60); ok('Mid', f.st[12] == 2); f.do('turn PRESET 1'); f.run(60); ok('Hi', f.st[12] == 4); f.do('shot v2.png'); f.do('release PLAY', 'release SEL'); f.run(100); ok('let go', f.st[12] == 0 and f.st[0] & 1 and f.st[43] == 2)
f.poke(17, 12); f.run(60); f.tx(0x14, 2); f.run(60); ok('Mid is three steps when a bar has twelve', f.st[12] == 3); f.tx(0x14, 0); f.poke(17, 16); f.run(1100)
f.do('press SEL', 'tap REC', 'release SEL'); f.run(60); ok(f'Top: step {f.st[1]}', f.st[1] <= 1 and f.st[0] & 1 and f.st[10] == 0); f.do('tap PLAY'); f.run(100)
# Memory Protect
f.tx(0x2E, 5, 1); f.run(60); f.tx(0x13, 0, 3); f.run(200); f.tx(0x18, NF >> 7, NF & 127, 8); f.run(80); ok('protected', f.st[44] == 1 and not f.names[NF + 3][0]); f.tx(0x2E, 5, 0); f.tx(0x13, 0, 3); f.run(300); f.tx(0x18, NF >> 7, NF & 127, 8); f.run(80); ok('and not', f.names[NF + 3][0] == 1)
# controllers as in the manual's table; ALL opens the rest; another channel for the synth
f.do('midi USB B0 4A 21', 'midi USB B0 52 63'); f.run(100); ok('cutoff yes, FEG attack no', f.pat[EL + 0x33] == 0x21 and f.pat[EL + 0x2D] != 0x63)
f.tx(0x2E, 8, 1); f.run(60); f.do('midi USB B0 52 63', 'midi USB B0 23 50', 'midi USB B0 03 7F'); f.run(150); ok('ALL: Scene, FEG attack, FM depth', f.pat[47] == 127)
f.do('midi USB B0 52 63', 'midi USB B0 32 7F', 'midi USB B2 07 11'); f.run(150); ok(f'nonsense put right {f.pat[EL + 0x17]}', f.pat[EL + 0x2D] == 0x63 and f.pat[EL + 0x17] < 7 and f.pat[53 + 10] == 0x11)
f.tx(0x2E, 10, 7); f.run(14000); f.do('midi USB 90 3C 64'); f.run(50); a = f.st[11]; f.do('midi USB 96 3C 64'); f.run(50); ok('the synth on channel 7', a == 0 and f.st[11] != 0); f.do('midi USB 86 3C 00'); f.tx(0x2E, 10, 1); f.tx(0x2E, 8, 0); f.run(100)
ok('settings in the status ' + f.st[43:53].hex(), f.st[43:54] == bytes([2, 0, 0, 0, 0, 0, 1, 2, 3, 4, 0]))
# everything saved, out and back in again
def slot(n, len_):
    out = bytearray(); f.other = []; f.tx(0x2B, n >> 7, n & 127); got = []
    for _ in range(40):
        f.run(20)
        if f.slots and (len(f.slots[-1][2]) == 0 or f.slots[-1][1] + len(f.slots[-1][2]) >= len_): break
    for _, at, b in f.slots: out[at:at + len(b)] = b
    f.slots = []; return bytes(out)
f.slots = []; p3 = slot(3, 1420); ok(f'a pattern read {len(p3)}', len(p3) == 1420 and p3[:4] == b'AMP5' and p3[4:14] == M.PATS[0][0].ljust(10).encode()); ok('an empty one', slot(4, 1420) == b''); f.tx(0x23); f.run(300); sg = slot(128, 1796); ok(f'a Song {len(sg)}', len(sg) == 1796 and sg[:4] == b'SNG5')
def put(n, d):
    for i in range(0, len(d), 80): f.tx(0x2C, i >> 7, i & 127, *[x for w in d[i:i + 80] for x in (w >> 7, w & 127)]); f.run(10)
    f.tx(0x2D, n >> 7, n & 127); f.run(300)
q = bytearray(p3); q[4:14] = b'FROM FILE '; q[EL + 0x17] = 99; put(27, q); f.tx(0x18, (NF + 27) >> 7, (NF + 27) & 127, 1); f.run(80); b = slot(27, 1420); ok('a pattern written, put right', f.done[-1] == (27, 1) and f.names[NF + 27][1] == 'FROM FILE ' and b[EL + 0x17] < 7 and b[243:651] == p3[243:651])
g = bytearray(sg); g[4] = 9; put(137, g); f.tx(0x21, 9); f.run(400); ok('a Song written', f.done[-1] == (137, 1) and f.pat[1420] == 9)
f.tx(0x2E, 5, 1); f.run(50); put(28, q); ok('not when protected', f.done[-1] == (28, 0)); f.tx(0x2E, 5, 0); f.run(50)
sys.exit(ok.bad)
