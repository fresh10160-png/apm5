# SPDX-License-Identifier: MPL-2.0
"""A sound of our own with the measured outline of another: modes (frequency, level, fall) as sines, the rest as metal or noise led in third-octave bands.
Nothing of the measured recording's samples goes into the result: only its band levels over time and its modes' numbers."""
import numpy as np, scipy.signal as S
SR=44100
F0=np.array([60*2**(k/3) for k in range(26)])                      # 60 Hz .. 19 kHz
def bands(x,n=None):
    n=n or len(x); m=1<<int(np.ceil(np.log2(n+4096))); X=np.fft.rfft(x,m); f=np.maximum(np.fft.rfftfreq(m,1/SR),1); l=np.log2(f/60)*3; o=[]
    for k in range(len(F0)):
        w=np.clip(1-abs(l-k),0,1); 
        if k==0: w=np.where(l<0,1,w)
        if k==len(F0)-1: w=np.where(l>k,1,w)
        o.append(np.fft.irfft(X*np.sin(np.pi/2*w)**1,m)[:n])
    return np.array(o)
def env(b,k):                                                        # its level: short windows for high bands
    t=max(.0012,min(.012,2.2/F0[k])); w=np.hanning(int(t*SR)*2+1); w/=w.sum(); return np.sqrt(np.maximum(np.convolve(b**2,w,'same'),0))+1e-9
def modes(x,K=0,fmin=60,fmax=6000,over=9):
    """the strongest partials that ring: f, amplitude, phase-free, time to 1/e"""
    if not K: return []
    n=len(x); m=1<<17; a=int(.004*SR); w=np.hanning(min(n-a,int(.12*SR))*2)[min(n-a,int(.12*SR)):]; X=abs(np.fft.rfft(x[a:a+len(w)]*w,m)); f=np.fft.rfftfreq(m,1/SR); med=S.medfilt(X[::8],301).repeat(8)[:len(X)]; pk,_=S.find_peaks(X,distance=int(30/(SR/m)))
    pk=[p for p in pk if fmin<f[p]<fmax and X[p]>med[p]*10**(over/20)]; pk=sorted(pk,key=lambda p:-X[p])[:K]; o=[]
    for p in pk:
        fr=f[p]; t=np.arange(n)/SR; z=x*np.exp(-2j*np.pi*fr*t); L=int(min(.02,max(.005,4/fr))*SR); e=abs(S.fftconvolve(z,np.hanning(L)/np.hanning(L).sum(),'same'))*2; i=np.argmax(e[:int(.03*SR)]); j=i+np.argmax(e[i:]<e[i]*.12) if (e[i:]<e[i]*.12).any() else n-1; j=max(j,i+50); q=np.polyfit(t[i:j],np.log(e[i:j]+1e-9),1); d=-1/min(q[0],-.5); o.append((fr,float(np.exp(q[1]+q[0]*t[i])),d,i/SR))
    return o
def sines(o,n,rng,bend=None):
    t=np.arange(n)/SR; y=np.zeros(n)
    for f,a,d,i in o:
        ph=2*np.pi*f*t if bend is None else 2*np.pi*f*(t+(bend[0]-1)*bend[1]*(1-np.exp(-t/bend[1]))); y+=a*np.sin(ph)*np.exp(-np.maximum(t-i,0)/d)*np.minimum(1,t/.0006)
    return y
def metal(n,rng,lo=250,hi=20500,step=34,spread=.45,fm=0):
    """a sheet of metal: modes as evenly dense as a plate's, none a multiple of another"""
    t=np.arange(n)/SR; y=np.zeros(n); f=lo
    while f<hi:
        a=rng.rayleigh(1)*(.35 if rng.random()<.6 else 1.6)
        y+=a*np.sin(2*np.pi*f*t+rng.uniform(0,6.283)); f+=step*np.exp(rng.normal(0,spread))
    return y
def squares(n,fs=(205.3,304.4,369.6,522.7,540.,800.),det=1.0,os=8):  # the six oscillators of an analogue rhythm box
    m=n*os; t=np.arange(m)/(SR*os); y=sum(S.square(2*np.pi*f*det*t+i) for i,f in enumerate(fs)); return S.resample_poly(y,1,os)[:n]
def peaky(x):                                                        # how much of it stands in lines: 0 noise ..
    n=min(len(x),16384); X=abs(np.fft.rfft(x[:n]*np.hanning(n),32768))**2; f=np.fft.rfftfreq(32768,1/SR); o=[]
    for a in (1500,3000,6000,10000):
        q=X[(f>a)&(f<a*1.6)]; o.append(10*np.log10(q.mean()/np.exp(np.log(q+1e-20).mean())))
    return np.mean(o)
def lead(exc,ref,n=None,it=3,floor=-62):
    """exc shaped to ref's outline"""
    n=n or len(ref); ref=np.r_[ref,np.zeros(max(0,n-len(ref)))][:n]; R=bands(ref); E=[env(b,k) for k,b in enumerate(R)]; top=max(e.max() for e in E); y=exc[:n].copy()
    for _ in range(it):
        B=bands(y); y=np.zeros(n)
        for k,b in enumerate(B):
            g=np.where(E[k]<top*10**(floor/20),0,E[k])/env(b,k); g=np.minimum(g,g.max()); y+=b*g
    return y
def err(y,ref):
    n=min(len(y),len(ref)); a=[env(b,k) for k,b in enumerate(bands(y[:n]))]; r=[env(b,k) for k,b in enumerate(bands(ref[:n]))]; top=max(e.max() for e in r); d=[]
    for p,q in zip(a,r): m=q>top*10**(-40/20); d+=list(20*np.log10(p[m][::64]/q[m][::64]))
    return np.sqrt(np.mean(np.square(d)))
def fadeout(x,ms=12): n=min(len(x),int(ms*44.1)); x=x.copy(); x[-n:]*=np.linspace(1,0,n)**2; return x
def trim(x,db=-54): e=np.sqrt(np.convolve(x**2,np.ones(441)/441,'same')); return fadeout(x[:np.where(e>e.max()*10**(db/20))[0][-1]+1])
def norm(x): return x/abs(x).max()
def cymbal(ref,seed=1,step=34,fm=None,mix=None,sec=None):
    rng=np.random.default_rng(seed); n=len(ref); M=metal(n,rng,step=step) if fm is None else fm; N=rng.standard_normal(n); M/=M.std(); want=peaky(ref); best=None
    for m in (0,.15,.3,.45,.6,.75,.9,1.) if mix is None else (mix,):
        y=lead(np.sqrt(m)*M+np.sqrt(1-m)*N,ref); e=abs(peaky(y)-want)
        if best is None or e<best[0]: best=(e,m,y)
    return best[2],best[1]
def clone(ref,K=0,kind='noise',seed=1,sec=None,step=34,mix=None,over=9,fmax=6000,bend=None):
    """K modes as sines, what is left of the outline as noise / metal / squares"""
    ref=trim(ref[:int((sec or 2.0)*SR)]); ref=np.r_[ref,np.zeros(max(0,4096-len(ref)))]; n=len(ref); rng=np.random.default_rng(seed); o=modes(ref,K,over=over,fmax=fmax); y=np.zeros(n)
    if o:
        s=sines(o,n,rng,bend); # the sines only where the recording has that much: per band
        R=bands(ref); B=bands(s)
        for k in range(len(F0)): y+=B[k]*np.minimum(1,env(R[k],k)/env(B[k],k)*1.0)
        left=[]; Y=bands(y)
        res=np.zeros(n); E=rng.standard_normal(n)
        D=bands(E)
        for k in range(len(F0)): r=np.maximum(env(R[k],k)**2-env(Y[k],k)**2,(env(R[k],k)*.12)**2); res+=D[k]*np.sqrt(r)/env(D[k],k)
        return y+res*.95
    if kind=='noise': return lead(rng.standard_normal(n),ref)
    if kind=='bell2': return lead(squares(n,(540.,800.))+rng.standard_normal(n)*.003,ref)
    if kind=='squares': m=squares(n,det=np.exp(rng.normal(0,.01))); m=S.lfilter([1,-1],[1,-.75],m); y,_=cymbal(ref,seed,fm=m,mix=mix); return y
    return cymbal(ref,seed,step=step,mix=mix)[0]
import scipy.linalg as LA
def track(x,lo=50,hi=1600):
    """the body that glides: its pitch and level over time, as smooth curves; and the part of x it accounts for"""
    n=len(x); m=1<<16; w=np.hanning(2*min(n,int(.09*SR)))[min(n,int(.09*SR)):]; X=abs(np.fft.rfft(x[:len(w)]*w,m)); f=np.fft.rfftfreq(m,1/SR); q=(f>lo)&(f<hi); p=f[q][np.argmax(X[q])]
    P=np.fft.fft(np.r_[np.zeros(2048),x,np.zeros(2048)]); F=np.fft.fftfreq(len(P),1/SR); r=np.log2(np.maximum(F,1)/p); W=np.where(F>0,np.exp(-.5*(np.maximum(abs(r)-.28,0)/.13)**2),0); z=np.fft.ifft(P*W*2)[2048:2048+n]
    a=abs(z); L=int(max(1.2/p,.0015)*SR)|1; k=np.hanning(L+2); k/=k.sum(); df=np.angle(z[1:]*np.conj(z[:-1]))*SR/2/np.pi; g=np.convolve(df*a[1:]**2,k,'same')/(np.convolve(a[1:]**2,k,'same')+1e-15); g=np.clip(np.r_[g[:1],g],p*.55,p*2.2); return p,g,a,z.real
def espr(x,K,fs):
    """what rings: f, 1/decay, complex amplitude (Kung, total least squares)"""
    n=len(x); L=n//2; H=LA.hankel(x[:L],x[L-1:]); 
    U=np.linalg.svd(H@H.T,hermitian=True)[0][:,:2*K]; Z=np.linalg.lstsq(U[:-1],U[1:],rcond=None)[0]; z=np.linalg.eigvals(Z); z=z[(z.imag>0)&(abs(z)<1.0002)]; f=np.angle(z)*fs/2/np.pi; d=-np.log(np.minimum(abs(z),.99995))*fs; q=(f>40)&(f<.46*fs)&(d<400); return f[q],d[q]
def ring(x,K,top=5000):
    n=len(x); q=4 if top<=5000 else 2; fs=SR/q; y=S.resample_poly(x,1,q); i=int(.004*fs); N=min(len(y)-i,900); 
    if N<4*K+20: return [],np.zeros(n)
    f,d=espr(y[i:i+N],K,fs)
    if not len(f): return [],np.zeros(n)
    t=np.arange(n)/SR; B=np.exp(-np.outer(t,d)); A=np.concatenate([B*np.sin(2*np.pi*np.outer(t,f)),B*np.cos(2*np.pi*np.outer(t,f))],1); j=int(.003*SR); m=min(n,int(.25*SR)); c=np.linalg.lstsq(A[j:m],x[j:m],rcond=1e-3)[0]; a=np.hypot(c[:len(f)],c[len(f):]); g=a<4*abs(x).max(); return [(f[k],a[k],1/d[k],0) for k in np.where(g)[0]],(A[:,np.r_[g,g]]@c[np.r_[g,g]])
def clone2(ref,K=0,body=True,kind='noise',seed=1,top=5000,step=34):
    n0=len(ref); ref=np.r_[ref,np.zeros(max(0,4096-n0))]; n=len(ref); rng=np.random.default_rng(seed); y=np.zeros(n); left=ref.copy(); t=np.arange(n)/SR
    if body: p,g,a,z=track(ref); y+=a*np.sin(2*np.pi*np.cumsum(g)/SR); left-=z
    if K:
        o,z=ring(left,K,top); on=np.minimum(1,t/.0008)
        for f,a,d,_ in o: y+=a*np.sin(2*np.pi*f*t+rng.uniform(-.6,.6))*np.exp(-t/d)*on
        z=z*on; left=left-z
    N=rng.standard_normal(n); res=lead(N,left) if kind=='noise' else cymbal(left,seed,step=step)[0]
    return (y+res)[:n0]
