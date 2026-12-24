# SPDX-License-Identifier: MPL-2.0
"""The black buttons, lamps, slider, windows and the sixteen keys."""
from lib import *
def rr(x,y,w,h,r):                        # how deep inside a rounded rectangle, negative outside
    qx=np.abs(x)-w/2+r; qy=np.abs(y)-h/2+r; return -(np.hypot(np.maximum(qx,0),np.maximum(qy,0))+np.minimum(np.maximum(qx,qy),0)-r)
def cap(name,w,h,r,H,rb,m,cx=0.,cy=0.,z0=0.,at=(0,0),tilt=0.,dish=0.,hole=None,res=.012):
    """a key's cap: corner r, height H, edge rounded over rb, arched by cx, cy; hole: (x,y,w,h,r,depth,rb) a recess"""
    def ax(L): n=int(L/2/res); return np.r_[np.linspace(-L/2,L/2,2*n//1+1)]
    X=ax(w); Y=ax(h)
    if len(X)>420: # finer at the ends only
        e=np.linspace(0,1.2,100); X=np.r_[-w/2+e,np.linspace(-w/2+1.2,w/2-1.2,60)[1:-1],w/2-e[::-1]]
    x,y=np.meshgrid(X,Y); d=rr(x,y,w,h,r); t=np.clip(d/rb,0,1); z=H*np.sqrt(np.maximum(1-(1-t)**2,0))-(cx*(2*x/w)**2+cy*(2*y/h)**2)*t+tilt*y
    if hole: hx,hy,hw,hh,hr,dp,hb=hole; k=np.clip(rr(x-hx,y-hy,hw,hh,hr)/hb,0,1); k=k*k*(3-2*k); z=z-dp*k
    z=np.where(d<=0,-.02,z)+z0; ny,nx=x.shape; V=np.stack([x+at[0],y+at[1],z],-1).reshape(-1,3); i=np.arange(ny*nx).reshape(ny,nx); F=np.stack([i[:-1,:-1],i[:-1,1:],i[1:,1:],i[1:,:-1]],-1).reshape(-1,4); F=F[(d.ravel()[F]>0).any(1)]
    me=bpy.data.meshes.new(name); me.vertices.add(len(V)); me.vertices.foreach_set('co',V.ravel()); me.loops.add(F.size); me.loops.foreach_set('vertex_index',F.ravel()); me.polygons.add(len(F)); me.polygons.foreach_set('loop_start',np.arange(0,F.size,4)); me.polygons.foreach_set('loop_total',np.full(len(F),4)); me.update(calc_edges=True); me.polygons.foreach_set('use_smooth',[True]*len(F)); o=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(o); me.materials.append(m); return o
def frame(w,h,r,g=.07,lip=.09,col=(.30,.33,.38),dark=(.006,.007,.008),rise=.05):   # the opening the key sits in: a dark gap, a lip that catches light
    cap('lip',w+2*(g+lip),h+2*(g+lip),r+g+lip,rise,.05,mat('lip',col,.35,metal=.6),hole=(0,0,w+2*g,h+2*g,r+g,rise-.004,.02)); cap('gap',w+2*g,h+2*g,r+g,.006,.01,mat('gap',dark,.9))
BLK=(.030,.033,.035)
def button(w,h,down):
    reset(w+1.2,h+1.2); frame(w,h,.26); m=mat('key',BLK,.46,spec=.55)
    if not down: cap('key',w,h,.26,.56,.22,m,cy=.27,cx=.0)
    else: cap('key',w,h,.26,.17,.14,mat('key',(.020,.022,.024),.42,spec=.45),cy=.12)
def bar(on):                              # the lamp's window in a black key's top edge
    reset(3.4,1.2,shadow=False); w,h=2.6,.36
    cap('bar',w,h,.10,.10,.09,mat('r',(.85,.012,.008) if on else (.11,.006,.007),.22,spec=.6,coat=.5,emit=((1,.012,.007),1.15) if on else None),cy=.03)
def led(on):
    reset(1.2,1.2,shadow=False); lathe('bez',rounded([(.24,.0),(.25,.05),(.30,.06),(.345,0)],.02,60),mat('bz',(.05,.055,.06),.4,metal=.3)); lathe('dome',rounded([(0,.24),(.12,.21),(.20,.12),(.24,0)],.03,60),mat('d',(.85,.02,.015) if on else (.16,.012,.014),.16,spec=.7,coat=1,emit=((1,.014,.008),1.2) if on else None))
CAP=(.93,.955,1.0)
def pad(w,h,state,down,dark):
    reset(w+1.0,h+1.0); frame(w,h,.30,g=.07,lip=.08,col=(.55,.59,.65),rise=.04); H=.40 if not down else .14; ly=-.42 if not dark else -.02; lh=1.50 if not dark else 2.86; lw=w-.92; dz=0 if not down else -.0
    m=mat('rub',CAP,.42,spec=.45); cap('cap',w,h,.30,H,.17,m,cy=.05,cx=.02,hole=(0,ly,lw+.12,lh+.12,.17,.13,.07))
    em={'off':None,'on':((1,.016,.010),1.15),'white':((1,.60,.52),.62),'dark':None}[state]; col={'off':(.50,.55,.63),'on':(.80,.014,.010),'white':(.95,.72,.68),'dark':(.012,.013,.015)}[state]
    cap('lens',lw,lh,.13,.10,.07,mat('lens',col,.20 if state!='off' else .30,spec=.5,coat=.5,emit=em,hot=(lw,lh) if em else None),cy=.02,z0=H-.16,at=(0,ly))
    if em: # its light on the rubber round it
        a=bpy.data.lights.new('g','AREA'); a.shape='RECTANGLE'; a.size=lw; a.size_y=lh; a.energy=11 if state=='on' else 7; a.color=(1,.07,.045) if state=='on' else (1,.7,.62); o=bpy.data.objects.new('g',a); o.location=(0,ly,H+.55); o.visible_camera=False; bpy.context.scene.collection.objects.link(o)
def slot(w):
    reset(w+.8,1.5); frame(w,.56,.28,g=.0,lip=.10,col=(.42,.46,.52),rise=.05); cap('in',w,.56,.28,.012,.01,mat('s',(.010,.011,.013),.5))
def fader(down):
    reset(2.6,3.9); m=mat('f',(.030,.032,.034),.38,spec=.5); w,h=1.6,2.9; o=cap('f',w,h,.20,.95,.26,m,cy=-.10,cx=.05)
    me=o.data; n=len(me.vertices); c=np.empty(n*3); me.vertices.foreach_get('co',c); c=c.reshape(-1,3); y=c[:,1]
    for g in (-1.12,-.84,-.56,.56,.84,1.12): c[:,2]-=np.where((c[:,2]>.3),.09*np.exp(-((y-g)/.055)**2),0)
    me.vertices.foreach_set('co',c.ravel()); me.update(); cap('line',.17,2.36,.06,.05,.05,mat('w',(.95,.95,.95) if not down else (.9,.02,.015),.35,emit=((1,1,1),.15) if not down else ((1,.03,.02),.6)),z0=.93,cy=.0)
def well(w,h):                            # a window: dark glass behind a bevelled edge
    reset(w+.6,h+.6,shadow=False); cap('rim',w,h,.36,.16,.10,mat('rim',(.60,.64,.70),.32,metal=.45),hole=(0,0,w-.36,h-.36,.22,.30,.10)); cap('glass',w-.36,h-.36,.22,.01,.01,mat('gl',(.0035,.0038,.0045),.12,spec=.35),z0=-.12)
S={'key':(lambda:button(8,4,False)),'keyd':(lambda:button(8,4,True)),'bar0':(lambda:bar(0)),'bar1':(lambda:bar(1)),'led0':(lambda:led(0)),'led1':(lambda:led(1)),'slot':(lambda:slot(8)),'fad':(lambda:fader(0)),'fadd':(lambda:fader(1)),'well':(lambda:well(9,5))}
for st,dk in (('off',0),('on',0),('white',0),('dark',1),('on',1),('white',1)):
    for dn in (0,1): S[f'pad_{st}{"k" if dk else ""}{"_d" if dn else ""}']=(lambda st=st,dk=dk,dn=dn:pad(4.6,4.1,st,dn,dk))
if __name__=='__main__':
    for n in (sys.argv[1:] or S): S[n](); shot(n)
