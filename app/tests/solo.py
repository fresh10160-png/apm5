"""each pattern's synth and rhythm on their own, at full MASTER: how loud, so the factory patterns sit together"""
import subprocess, wave, numpy as np, os, sys
H=os.path.join(os.path.dirname(os.path.abspath(__file__)),'../build/host/apm-5_host'); os.makedirs('/tmp/pw',exist_ok=True)
names=[l.split("'")[1] for l in open(os.path.dirname(__file__)+'/../tools/make_patterns.py') if l.startswith("pat('")]
def cap(n,ms,mute=(),name='x',scene=0):
    BK=[1,3,5,8,10,13,15,17]
    t=f'wait 500\nmaster 4096\nturn PRESET {n}\nwait 60\ntap SEQ\n'+''.join(f'key {BK[4+m]} down\nwait 30\nkey {BK[4+m]} up\nwait 30\n' for m in mute)+(f'turn ALGO {scene}\nwait 40\n' if scene else '')+f'tap PLAY\nwav {name}.wav\nwait {ms}\nwavstop\n'
    open('/tmp/pp.txt','w').write(t); subprocess.run([H,'/tmp/pp.txt','/tmp/pw'],capture_output=True)
    w=wave.open(f'/tmp/pw/{name}.wav'); return np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,w.getnchannels())/32768
def lev(x): return round(float(np.abs(x).max()),2), round(float(20*np.log10(np.sqrt((x**2).mean())+1e-9)),1)
if __name__=='__main__':
    for n in range(len(names)):
        print(f'{n+1:2} {names[n]:12}','synth',lev(cap(n,3900,(1,2,3))),'scene 2',lev(cap(n,3900,(1,2,3),scene=40)),'rhythm',lev(cap(n,3900,(0,))),'all',lev(cap(n,3900)))
