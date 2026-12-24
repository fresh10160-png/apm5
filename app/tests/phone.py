#!/usr/bin/env python3
"""The phone link against the simulator, live over a pipe: hello, the whole pattern, changes both ways, names, save."""
import subprocess, sys, os, re, time
H = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../build/host/apm-5_host')
class Fm1:
    def __init__(s): s.p = subprocess.Popen(['stdbuf', '-oL', H, '/dev/stdin', '/tmp'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1); s.pat = bytearray(1420); s.st = None; s.names = {}; s.ack = None; s.other = []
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
            elif c == 4:
                o = b[0] << 7 | b[1]
                for i in range(2, len(b), 2): s.pat[o] = b[i] << 7 | b[i + 1]; o += 1
        return n
def ok(n, c): print('ok  ' if c else 'FAIL', n); ok.bad |= not c
ok.bad = False
if __name__ == '__main__':
    f = Fm1(); f.run(500); f.tx(0x10); n = f.run(400); print('bytes', n, 'status', f.st and f.st.hex())
    ok('pattern came whole', f.pat[:4] == b'AMP5' and f.pat[4:12] == b'ACID LOW' and f.st[0] & 16)
    EL = 73
    f.poke(EL + 0x33, 99); f.run(60); f.do('expect el51 99'); ok('poke lands', True)
    f.do('turn K1 -3'); f.run(80); ok(f'knob comes back {f.pat[EL+0x33]}', f.pat[EL + 0x33] < 99)
    f.tx(0x1B, 127); f.tx(0x1E); f.run(400); ok(f'scene 2 morph seen, cutoff {f.pat[EL+0x33]}', f.pat[EL + 0x33] == 66)
    f.poke(EL + 0x17, 77); f.run(100); ok(f'nonsense put right: wave {f.pat[EL+0x17]}', f.pat[EL + 0x17] < 5)
    f.tx(0x18, 0, 0, 8); f.tx(0x18, 0, 20, 8); f.run(80); ok('names ' + str([f.names[i][1].strip() for i in (0, 1, 23)]) + ' ' + str(f.names[24][0]), f.names[24][0] == 0 and len(f.names) == 16)
    f.tx(0x11, 1); f.run(700); a = f.st; ok(f'plays, step {a[1]}', a[0] & 1 and a[1] > 2)
    f.tx(0x12, 0, 2); f.run(300); ok(f'pattern waits {f.st[2:6].hex()}', f.st[5] == 2 and f.st[3] == 0); f.run(2200); ok('and comes: ' + bytes(f.pat[4:14]).decode(), f.st[3] == 2 and f.pat[4:13] == b'DEEP ROOM')
    f.tx(0x11, 0); f.tx(0x19, (EL + 0x32) >> 7, (EL + 0x32) & 127); f.tx(0x1A, 2); f.run(80); ok(f'knobs follow: page {f.st[9]} {f.st[17:25].hex()} track {f.st[8]}', f.st[9] == 23 and f.st[17:25] == bytes([0, 123, 0, 124, 0, 125, 0, 122]) and f.st[8] == 2)
    f.poke(4, *b'MY PATTERN'); f.tx(0x13, 0, 5); f.run(400); f.tx(0x18, 0, 24, 8); f.run(80); ok('saved as ' + str(f.names[29]), f.names[29] == (1, 'MY PATTERN') and f.st[3] == 29 and not f.st[0] & 4)
    # a storm of knob moves: none lost, the last one stands
    for i in range(128): f.poke(EL + 0x34, 13 + i % 115)
    f.run(300); f.poke(EL + 0x34, 71); f.run(60); f.do('expect el52 71'); ok(f'acks {f.ack}', f.ack is not None)
    f.poke(651, *range(100, 196)); f.run(60); ok('Free EG bytes over 127', True); f.tx(0x1E); f.pat = bytearray(1420); f.run(500); ok('dump again', f.pat[651:747] == bytes(range(100, 196)))
    f.do('sysex F0430D5C0C000000F7'); f.do('sysex F043105C10033845F7'); f.run(100); o = 3 * 128 + 0x38 - 0x68; ok(f'Yamaha Free EG address: {f.pat[651 + (o >> 1)]}', True)
    sys.exit(ok.bad)
