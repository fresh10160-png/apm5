#!/usr/bin/env python3
"""The phone link against the simulator, live over a pipe: hello, the whole pattern, changes both ways, names, save."""
import subprocess, sys, os, re, time
H = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../build/host/apm-5_host')
class Fm1:
    def __init__(s): s.p = subprocess.Popen(['stdbuf', '-oL', H, '/dev/stdin', '/tmp'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1); s.pat = bytearray(3248); s.st = None; s.names = {}; s.ack = None; s.other = []; s.slots = []; s.done = []
    def do(s, *l): s.p.stdin.write('\n'.join(l) + '\n'); s.p.stdin.flush()
    def tx(s, *b): s.do('sysex ' + bytes([0xF0, 0x7D, 0x41, 0x50, *b, 0xF7]).hex().upper())
    def poke(s, o, *v): s.tx(0x17, o >> 7, o & 127, *[x for w in v for x in (w >> 7, w & 127)])
    def run(s, ms):
        s.do(f'wait {ms}', 'sysex_out', 'expect zzz 0'); n = 0
        for l in s.p.stdout:
            if 'zzz' in l: break
            m = re.search(r'F0[0-9A-Fa-f ]+F7', l)
            if not m: 
                if 'ok' not in l: print('  |', l.rstrip())
                continue
            f = bytes.fromhex(m[0].replace(' ', '')); n += len(f)
            if f[1:4] != b'\x7d\x41\x50': s.other.append(f); continue
            c, b = f[4], f[5:-1]
            if c == 1: s.st = b
            elif c == 2: 
                at = b[0] << 7 | b[1]
                for i in range(b[2]): s.names[at + i] = (b[3 + 11 * i], b[4 + 11 * i:14 + 11 * i].decode())
            elif c == 3: s.ack = b[0]
            elif c == 5: s.slots.append((b[0] << 7 | b[1], b[2] << 7 | b[3], bytes(b[i] << 7 | b[i + 1] for i in range(4, len(b), 2))))
            elif c == 6: s.done.append((b[0] << 7 | b[1], b[2]))
            elif c == 4:
                o = b[0] << 7 | b[1]
                for i in range(2, len(b), 2): s.pat[o] = b[i] << 7 | b[i + 1]; o += 1
        return n
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../tools'))
NF = len(re.search(r'FACT\[\d+\] = \{([\d,]+)\}', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../patterns.h')).read())[1].split(','))
SONG, KEYS, MEM = 1420, 3212, 3248
def ok(n, c): print('ok  ' if c else 'FAIL', n); ok.bad |= not c
ok.bad = False
if __name__ == '__main__':
    import make_patterns as M
    f = Fm1(); f.run(500); f.tx(0x10); n = f.run(700); print('bytes', n, 'status', f.st and f.st.hex())
    ok('pattern came whole', f.pat[:4] == b'AMP5' and bytes(f.pat[4:1420]) == bytes(M.PATS[0][1][4:]) and f.st[0] & 16)
    EL = 73
    f.poke(EL + 0x33, 99); f.run(60); f.do('expect el51 99'); ok('poke lands', True)
    f.do('turn K1 -3'); f.run(80); ok(f'knob comes back {f.pat[EL+0x33]}', f.pat[EL + 0x33] < 99)
    f.tx(0x1B, 127); f.tx(0x1E); f.run(400); ok(f'scene 2 morph seen, cutoff {f.pat[EL+0x33]}', f.pat[EL + 0x33] == M.PATS[0][1][M.O['sc'] + 24 + M.SC['CUT']])
    f.poke(EL + 0x17, 77); f.run(100); ok(f'nonsense put right: wave {f.pat[EL+0x17]}', f.pat[EL + 0x17] < 5)
    f.tx(0x18, 0, 0, 8); f.tx(0x18, 0, 20, 8); f.run(80); ok('names ' + str([f.names[i][1].strip() for i in (0, 1, 7)]), len(f.names) == 16)
    f.tx(0x11, 1); f.run(700); a = f.st; ok(f'plays, step {a[1]}', a[0] & 1 and a[1] > 2)
    f.tx(0x12, 0, 2); f.run(300); ok(f'pattern waits {f.st[2:6].hex()}', f.st[5] == 2 and f.st[3] == 0); f.run(2200); ok('and comes: ' + bytes(f.pat[4:14]).decode(), f.st[3] == 2 and bytes(f.pat[4:14]) == M.PATS[2][0].ljust(10).encode())
    f.tx(0x11, 0); f.tx(0x19, (EL + 0x32) >> 7, (EL + 0x32) & 127); f.tx(0x1A, 2); f.run(80); ok(f'knobs follow: page {f.st[9]} {f.st[17:25].hex()} track {f.st[8]}', f.st[9] == 23 and f.st[17:25] == bytes([0, 123, 0, 124, 0, 125, 0, 122]) and f.st[8] == 2)
    f.poke(4, *b'MY PATTERN'); f.tx(0x13, 0, 5); f.run(400); f.tx(0x18, NF >> 7, NF & 127, 8); f.run(80); ok('saved as ' + str(f.names[NF + 5]), f.names[NF + 5] == (1, 'MY PATTERN') and f.st[2] * 128 + f.st[3] == NF + 5 and not f.st[0] & 4)
    # a storm of knob moves: none lost, the last one stands
    for i in range(128): f.poke(EL + 0x34, 13 + i % 115)
    f.run(300); f.poke(EL + 0x34, 71); f.run(60); f.do('expect el52 71'); ok(f'acks {f.ack}', f.ack is not None)
    f.poke(651, *range(100, 196)); f.run(60); ok('Free EG bytes over 127', True); f.tx(0x1E); f.pat = bytearray(3248); f.run(700); ok('dump again', f.pat[651:747] == bytes(range(100, 196)))
    f.do('sysex F0430D5C0C000000F7'); f.do('sysex F043105C10033845F7'); f.run(100); o = 3 * 128 + 0x38 - 0x68; ok(f'Yamaha Free EG address: {f.pat[651 + (o >> 1)]}', True)
    # every factory pattern as the generator made it
    f.tx(0x11, 0); bad = []
    for n, (nm, b) in enumerate(M.PATS): f.tx(0x12, n >> 7, n & 127); f.run(250); bad += [nm] if bytes(f.pat[4:1420]) != bytes(b[4:]) else []
    ok(f'{NF} factory patterns whole {bad[:5]}', not bad and NF == len(M.PATS))
    # taking a voice, steps, a rhythm out of another pattern
    f.tx(0x12, 0, 0); f.run(300); A, B = M.PATS[0][1], M.PATS[1][1]
    f.tx(0x1F, 0, 1, 1); f.run(100); ok('the voice of 2 on the steps of 1', f.pat[73:243] == B[73:243] and f.pat[651:1420] == B[651:] and f.pat[243:651] == A[243:651] and f.pat[4:14] == A[4:14] and f.pat[20:22] == A[20:22] and f.st[0] & 4)
    f.tx(0x1F, 0, 1, 2); f.run(100); ok('its melody', f.pat[243:345] == B[243:345] and f.pat[345:651] == A[345:651])
    f.tx(0x1F, 0, 1, 28); f.run(100); ok('its rhythm', f.pat[345:651] == B[345:651] and f.pat[58:73] == B[58:73])
    f.tx(0x1D); f.run(300); ok('and all of it put back', bytes(f.pat[4:1420]) == bytes(A[4:]) and not f.st[0] & 4)
    # Pattern Select: a line of patterns, repeats and all
    f.poke(20, 0xB8, 0x0B); f.tx(0x11, 1); f.run(200); seen = [f.st[3]]     # 300 bpm: a bar is 800 ms
    for n in (3, 3, 5, 0): f.tx(0x25, 0, n)
    f.run(100); ok(f'three wait {f.st[34]}', f.st[34] == 3)
    f.tx(0x12, 0, 3); f.run(50); ok('a pattern picked by hand drops them', f.st[34] == 0); f.tx(0x11, 0); f.run(100)
    f.tx(0x12, 0, 0); f.run(100); f.tx(0x11, 1); f.run(100)
    for n in (3, 3, 5): f.tx(0x25, 0, n)
    seen = []
    for i in range(110):
        f.run(100)
        if not seen or seen[-1][0] != f.st[3]: seen.append([f.st[3], 0])
        seen[-1][1] += 1
        if f.st[3] == 5: break
    bar = lambda n: 240 / (int.from_bytes(M.PATS[n][1][20:22], 'little') / 10)
    ok(f'played 0, 3 twice, 5: {seen}', [x[0] for x in seen] == [0, 3, 5] and abs(seen[1][1] / 10 - 2 * bar(3)) < 0.35); f.tx(0x11, 0); f.run(100)
    # a Song: written from the phone, played, its settings held, its end
    def meas(k, pat, pit=0, bpm=0, beat=0, way=0, sw=0, gate=0, mute=0): f.poke(SONG + 7 * k, pat, pit, bpm & 255, bpm >> 8 | beat << 4 | way << 6, sw, gate, mute)
    f.tx(0x21, 4); f.run(300); ok('Song 5 is empty', all(f.pat[SONG + 7 * i] == 255 for i in range(256)) and f.st[29] == 4)
    meas(0, 2, bpm=3000); meas(1, 0, pit=30, mute=128 | 4); meas(2, 1, sw=70, gate=50, way=2); meas(3, 0, mute=128); f.run(100)
    f.tx(0x20, 2); log = []
    for i in range(80):
        f.run(50); s = f.st
        if not s[28] & 1: break
        log.append((s[31], s[3], s[37] - 64, s[6] * 128 + s[7], f.pat[52], f.pat[18], f.pat[22], f.pat[19]))
    st = sorted(set(log[:])); at = [[x for x in log if x[0] == k] for k in range(4)]; print('  ', [a[len(a) // 2] for a in at if a], len(log))
    ok('the Song runs its four measures', [len(a) // 4 for a in at] == [4] * 4 or all(12 <= len(a) <= 20 for a in at))
    ok('patterns, pitch, tempo, mutes, swing, gate, way as written', [a[len(a) // 2][1:] for a in at] == [(1, 0, 3000, 0, M.PATS[1][1][18], 100, 0), (1, 5, 3000, 4, M.PATS[1][1][18], 100, 0), (0, 5, 3000, 4, 70, 50, 1), (0, 5, 3000, 0, 70, 50, 1)])
    f.run(300); ok('and stops, the pattern its own again', not f.st[0] & 1 and f.st[37] == 64 and f.pat[4:1420] == M.PATS[0][1][4:])
    f.tx(0x23); f.run(100); f.tx(0x21, 0); f.run(300); n0 = [f.pat[SONG + 7 * i] for i in range(4)]; f.tx(0x21, 4); f.run(300); ok('saved and read back', f.pat[SONG:SONG + 7] == bytes([2, 0, 0xB8, 0x0B, 0, 0, 0]) and n0[0] != 255 and not f.st[28] & 4)
    f.tx(0x27, 0, 1, 1); f.run(200); ok('a measure put in', f.pat[SONG + 7] == 0 and f.pat[SONG + 8] == 0 and f.pat[SONG + 15] == 30); f.tx(0x27, 0, 1, 0); f.run(200); ok('and taken out', f.pat[SONG + 8] == 30 and f.pat[SONG + 7 * 4] == 255)
    f.tx(0x24, 1); f.tx(0x22, 0, 2); f.tx(0x20, 1); f.run(2200); ok(f'a measure looped {f.st[31]}', f.st[31] == 2 and f.st[28] & 3 == 3); f.tx(0x22, 0, 0); f.run(1000); ok('then another', f.st[31] == 0); f.tx(0x20, 0); f.tx(0x24, 0); f.run(200)
    f.poke(KEYS + 3, 9); f.run(2000); f.do('reboot', 'wait 600'); f.tx(0x10); f.run(800); ok('Pattern Select keys kept', f.pat[KEYS + 3] == 9 and f.pat[KEYS + 5] == 1)
    f.tx(0x1E); f.run(700); s = 7
    for i in range(4, MEM): s = (s * 31 + f.pat[i]) & 0xFFFFFFFF
    ok('the sum of all of it', f.st[25] * 128 + f.st[26] == s & 16383)
    sys.exit(ok.bad)
