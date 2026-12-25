# SPDX-License-Identifier: MPL-2.0
"""a sample on a logarithmic scale: eight bits (38 dB over its own noise at every level), or six (27 dB, that noise led under the sound's own spectrum)"""
import numpy as np, numba as nb
from scipy import signal
def white(y,M=10,g=.92):              # the filter that flattens y, drawn in a little
    r=np.correlate(y,y,'full')[len(y)-1:len(y)+M]; r[0]*=1.0005; r[0]+=1e-9; a=np.zeros(M); e=r[0]
    for i in range(M):
        k=-(r[i+1]+(a[:i]*r[i:0:-1]).sum())/e; b=a.copy(); b[i]=k
        for j in range(i): b[j]=a[j]+k*a[i-1-j]
        a=b; e*=1-k*k
    return a*g**np.arange(1,M+1)
def table(b): m=(1<<(b-1))-1; mu=255. if b==8 else 100.; return ((1+mu)**(np.arange(m+1)/m)-1)/mu
@nb.njit(cache=True)
def shape(x,T,A,sg):
    n=len(x); M=len(A); H=np.zeros(M); c=np.zeros(n,np.uint8); o=np.zeros(n); m=len(T)
    for t in range(n):
        w=x[t]
        for z in range(M): w+=A[z]*H[z]
        a=abs(w); lo=0; hi=m-1
        while hi-lo>1:
            k=(lo+hi)//2
            if T[k]<=a: lo=k
            else: hi=k
        k=hi if a-T[lo]>T[hi]-a else lo; v=T[k] if w>=0 else -T[k]; e=w-v
        for z in range(M-1,0,-1): H[z]=H[z-1]
        H[0]=min(.05,max(-.05,e)); c[t]=k+(sg if w<0 else 0); o[t]=v
    return c,o
def bandq(x,e):                       # how far the noise lies under the sound, octave by octave; what is itself near silence does not count
    k=min(1024,len(x)); f,P=signal.welch(x,1.,nperseg=k); f,Q=signal.welch(e,1.,nperseg=k); ed=[.5*2.**-z for z in range(6,-1,-1)]; p=np.array([P[(f>=a)&(f<b)].sum() for a,b in zip(ed[:-1],ed[1:])]); q=np.array([Q[(f>=a)&(f<b)].sum() for a,b in zip(ed[:-1],ed[1:])])+1e-20
    d=10*np.log10(p/q+1e-9); w=np.clip((10*np.log10(p/p.max()+1e-9)+45)/45,0,1); return d,w
def enc(x,b):
    x=np.asarray(x,float); T=table(b); best=None
    for M,g in ((1,0),(4,.35),(4,.6),(4,.8),(8,.5),(8,.65),(8,.8)) if b==6 else ((1,0),):
        A=np.zeros(1) if not g else -white(x*32000,M,g); c,o=shape(x,T,A,1<<(b-1)); d,w=bandq(x,o-x); s=(w*np.minimum(d,34)).sum()/w.sum()+.5*np.where(w>.35,np.minimum(d,30),30).min()
        if best is None or s>best[0]: best=(s,c,o,(M,g))
    _,c,o,_=best; return (c if b==8 else pack6(c)).astype(np.uint8),o,10*np.log10((x**2).sum()/((o-x)**2).sum())
def pack6(c): c=np.r_[c,np.zeros(-len(c)%4,np.uint8)].reshape(-1,4).astype(np.uint32); w=c[:,0]|c[:,1]<<6|c[:,2]<<12|c[:,3]<<18; return np.stack([w&255,w>>8&255,w>>16&255],1).ravel()
