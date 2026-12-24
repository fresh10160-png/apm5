# SPDX-License-Identifier: MPL-2.0
"""The knob: a rubber body with sixteen grooves, twelve pictures from one groove to the next; its silver collar; the pointer, white, and red while it is held."""
from lib import *
RUB=(.040,.044,.045)
def body(phase=0,N=16,mt=None):
    P=rounded([(0,1.24),(.8,1.20),(1.36,1.08),(1.56,.95),(1.86,.14),(1.90,.08),(1.90,0)],.22,150); m=mt or mat('rubber',RUB,.40,spec=.5,bump=.16,scale=30)
    def f(a,i,r,z):
        g=0
        d=((a-phase)*N/(2*math.pi)+.5)%1-.5; w=math.exp(-(abs(d)/.13)**2.4)                       # a groove
        t=min(1,max(0,(r-1.16)/.44)); t=t*t*(3-2*t); e=1-min(1,max(0,(r-1.80)/.1)); g=.135*w*t*e
        q=min(1,max(0,(r-1.3)/.3)); n=(.35+.58*q,.93-.56*q)
        return r-g*n[0],z-g*n[1]
    return lathe('body',P,m,K=640,f=f)
def collar():
    lathe('ring',rounded([(1.90,.0),(1.99,.10),(2.05,.24),(2.17,.28),(2.29,.20),(2.36,0)],.05,90),mat('silver',(.80,.83,.88),.30,metal=.35,spec=.6))
    lathe('gap',[(0,.01),(2.0,.01)],mat('dark',(.012,.013,.015),.8))
def pointer(red=False):
    # tapered: narrow at the rim, broad and round towards the middle; lying on the top
    out=[]; a0=.155; a1=.245; y1=1.47; y0=.50
    for k in range(25): t=math.pi*k/24; out.append((a0*math.cos(t),y1-.10+a0*.7*math.sin(t)))
    for k in range(25): t=math.pi+math.pi*k/24; out.append((a1*math.cos(t),y0+a1*.8+a1*.8*math.sin(t)))
    V=[];F=[]; n=len(out); C=np.mean(out,0)
    for s,z in ((1,0),(1,.045),(.90,.075),(.55,.085)): V+=[(C[0]+(x-C[0])*s,C[1]+(y-C[1])*(1-(1-s)*.45),1.215-.034*y*y*(1.0)+z) for x,y in out]
    for r in range(3): F+=[(r*n+k,r*n+(k+1)%n,(r+1)*n+(k+1)%n,(r+1)*n+k) for k in range(n)]
    F.append(tuple(3*n+k for k in range(n))); return mesh('ptr',V,F,mat('white',(.95,.95,.95) if not red else (.85,.02,.016),.34,spec=.45,emit=((1,1,1),.12) if not red else ((1,.03,.02),.5)))
if __name__=='__main__':
    w='all'
    if w=='all':
        for k in range(12): reset(6.4,6.4); body(math.pi/2+2*math.pi/16*k/12); collar(); shot(f'knob_{k:02d}')
        for n,rd in (('ptr',0),('ptrd',1)): reset(6.4,6.4,shadow=False); pointer(rd); shot(n)
