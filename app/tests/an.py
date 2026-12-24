import subprocess, numpy as np
A=dict(KEYMODE=0,PEG_DEC=3,PEG_DEPTH=4,PORTA=7,LFO1_WAVE=9,LFO1=0xA,SYNC=0xF,SYNCP=0x10,FMD=0x14,FM1=0x15,FM2=0x16,W1=0x17,C1=0x18,F1=0x19,E1=0x1A,PW1=0x1B,PWMD1=0x1C,PWMS1=0x1D,PMD1=0x1E,W2=0x20,C2=0x21,F2=0x22,E2=0x23,PW2=0x24,PWMD2=0x25,LV1=0x29,LV2=0x2A,RING=0x2B,NOISE=0x2C,FA=0x2D,FD=0x2E,FS=0x2F,FR=0x30,HPF=0x31,FT=0x32,CUT=0x33,RES=0x34,FEGD=0x35,AA=0x3A,AD=0x3B,AS=0x3C,AR=0x3D,FB=0x3E,VOL=0x3F,DW=0x42,DS=0x43,ALGO=0x79,OCT=0x75)
def run(s):
    r=subprocess.run(['/tmp/render'],input=s.encode(),capture_output=True)
    if r.returncode: print(r.stderr.decode())
    return np.frombuffer(r.stdout,np.float32).reshape(-1,2)
def sets(**k): return ' '.join((f"set2 {A[a]} {v}" if a in('LFO1','PMD1','FEGD') else f"set {A[a]} {v}") for a,v in k.items())+' '
def spec(x,n=32768):
    x=x[-n:,0]*np.blackman(n); X=np.abs(np.fft.rfft(x))/n*2/0.42; return X
def db(v): return 20*np.log10(np.maximum(v,1e-9))
def alias(x,f0):    # loudest non-harmonic line below 16 kHz, dB under the fundamental
    X=spec(x); f=np.fft.rfftfreq(32768,1/44100); fr=(f/f0)%1; off=np.minimum(fr,1-fr)*f0
    m=(off>12)&(f>30)&(f<16000); h=X[(f>f0*.97)&(f<f0*1.03)].max(); i=np.argmax(np.where(m,X,0)); return db(X[i]/h),f[i]
