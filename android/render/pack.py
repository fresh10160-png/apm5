# SPDX-License-Identifier: MPL-2.0
"""Clean the renders' edges and write them where the app wants them."""
import numpy as np, os, sys
from PIL import Image
H=os.path.dirname(os.path.abspath(__file__)); R=H+'/out/'; D=H+'/../app/src/main/res/drawable-nodpi/'; os.makedirs(D,exist_ok=True)
def load16(n): return np.asarray(Image.open(R+n+'.png').convert('RGBA')).astype(float)/255
def clean(a,k=6):
    h,w=a.shape[:2]; al=a[...,3].copy(); y,x=np.mgrid[:h,:w]; e=np.minimum(np.minimum(x,w-1-x),np.minimum(y,h-1-y)); b=np.median(np.r_[al[0],al[-1],al[:,0],al[:,-1]]); al=np.clip((al-b)/(1-b),0,1); al*=np.clip(e/k,0,1); a[...,3]=al; return a
T=0
def put(n,a,q=92):
    global T
    im=Image.fromarray((np.clip(a,0,1)*255+.5).astype(np.uint8),'RGBA'); f=D+n+'.webp'; im.save(f,quality=q,method=6,exact=False,alpha_quality=100); T+=os.path.getsize(f); return im.size
if __name__=='__main__':
    for f in os.listdir(D):
        if f.startswith('r_'): os.remove(D+f)
    # the knob: twelve pictures of its grooves in one strip, 4 by 3
    k=[clean(load16(f'knob_{i:02d}'),10) for i in range(12)]; s=k[0].shape[0]; A=np.zeros((3*s,4*s,4))
    for i,a in enumerate(k): A[i//4*s:i//4*s+s,i%4*s:i%4*s+s]=a
    print('knob',put('r_knob',A))
    for n in ('ptr','ptrd'):
        a=load16(n); m=s//2; print(n,put('r_'+n,a[:m+8,m-36:m+36]))
    for f in sorted(os.listdir(R)):
        n=f[:-4]
        if n.startswith('knob') or n in ('ptr','ptrd'): continue
        a=load16(n); a=clean(a) if n[:3] in ('key','pad','fad','slo') else a; print(n,put('r_'+n.lower(),a),end=' ')
    g=np.random.default_rng(3).normal(0,1,(192,192)); g=(g+np.roll(g,1,0)*.5+np.roll(g,1,1)*.5); g/=np.abs(g).max(); a=np.zeros((192,192,4)); a[...,:3]=(g>0)[...,None]; a[...,3]=np.abs(g)**1.2*.20; put('r_grain',a,100)
    h=np.zeros((96,96,4)); y,x=np.mgrid[:96,:96]; r=np.hypot(x-47.5,y-47.5)/47.5; h[...,:3]=(1,.10,.08); h[...,3]=np.clip(1-r,0,1)**2.2*.75; put('r_glow',h,95)
    # and small, for the FM-1's own screen
    a=load16('knob_00'); c=a[...,:3]*a[...,3:]+np.array([206,212,224])/255*(1-a[...,3:]); W=31*4*47.2/29.4; o=Image.fromarray((c*255).astype(np.uint8)).crop((int(128-W/2),int(128-W/2),int(128+W/2),int(128+W/2))).resize((31,31),Image.LANCZOS)
    q=np.clip((np.asarray(o).astype(float)-128)*1.06+130,0,255).astype(int); v=(q[...,0]>>3)<<11|(q[...,1]>>2)<<5|q[...,2]>>3
    open(H+'/../../app/knob.h','w').write("/* the knob on the screen: 31 by 31, out of the same render as the app's (android/render), over the panel's silver. SPDX-License-Identifier: MPL-2.0 */\n#pragma once\n#include <stdint.h>\nstatic const uint16_t KNOB[961] = {\n"+''.join('    '+', '.join('0x%04X'%x for x in v.ravel()[k:k+16])+',\n' for k in range(0,961,16))+'};\n')
    print('\n%.0f KB'%(T/1024))
