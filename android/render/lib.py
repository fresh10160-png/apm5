# SPDX-License-Identifier: MPL-2.0
"""APM-5's knobs, keys and lamps as solid things: modelled here, lit by one wide lamp above and a dim room, seen straight from above. 1 unit = 10 of the app's."""
import bpy, math, sys, os
import numpy as np
PX=float(os.environ.get('PX','4')); SPP=int(os.environ.get('SPP','256')); OUT=os.environ.get('OUT',os.path.join(os.path.dirname(os.path.abspath(__file__)),'out',''))
def reset(w,h,shadow=True,key=1.0):
    bpy.ops.wm.read_factory_settings(use_empty=True); s=bpy.context.scene; s.render.engine='CYCLES'; c=s.cycles; c.samples=SPP; c.use_denoising=True; c.denoiser='OPENIMAGEDENOISE'; c.max_bounces=6; c.use_adaptive_sampling=False; c.sample_clamp_indirect=4
    s.render.film_transparent=True; s.render.resolution_x=round(w*10*PX); s.render.resolution_y=round(h*10*PX); s.render.resolution_percentage=100; s.render.image_settings.file_format='PNG'; s.render.image_settings.color_mode='RGBA'; s.render.image_settings.color_depth='16'
    s.view_settings.view_transform='Standard'; s.view_settings.look='None'; s.render.threads_mode='AUTO'
    cam=bpy.data.cameras.new('c'); cam.type='ORTHO'; cam.ortho_scale=max(w,h); o=bpy.data.objects.new('c',cam); o.location=(0,0,30); s.collection.objects.link(o); s.camera=o; cam.clip_end=100
    W=bpy.data.worlds.new('w'); s.world=W; W.use_nodes=True; n=W.node_tree.nodes; l=W.node_tree.links; bg=n['Background'] if 'Background' in n else n.new('ShaderNodeBackground'); tc=n.new('ShaderNodeTexCoord'); sx=n.new('ShaderNodeSeparateXYZ'); mr=n.new('ShaderNodeValToRGB'); l.new(tc.outputs['Generated'],sx.inputs[0])
    m=n.new('ShaderNodeMapRange'); m.inputs[1].default_value=-1; m.inputs[2].default_value=1; l.new(sx.outputs['Y'],m.inputs[0]); l.new(m.outputs[0],mr.inputs[0]); e=mr.color_ramp.elements; e[0].position=.15; e[0].color=(.05,.055,.065,1); e[1].position=1; e[1].color=(.62,.65,.70,1); l.new(mr.outputs[0],bg.inputs[0]); bg.inputs[1].default_value=.55
    a=bpy.data.lights.new('k','AREA'); a.shape='RECTANGLE'; a.size=26; a.size_y=10; a.energy=6200*key; a.color=(1,.985,.96); o=bpy.data.objects.new('k',a); o.location=(-3,17,22); d=np.array([0,0,0])-np.array(o.location); o.rotation_euler=(math.atan2(math.hypot(d[0],d[1]),-d[2]),0,math.atan2(d[1],d[0])-math.pi/2); s.collection.objects.link(o)
    if shadow:
        bpy.ops.mesh.primitive_plane_add(size=200); p=bpy.context.object; p.is_shadow_catcher=True; p.data.materials.append(mat('pl',(.6,.63,.68),.8))
    return s
def mat(name,col,rough,metal=0,spec=.5,bump=0,scale=60,emit=None,trans=0,coat=0,ior=1.45,hot=None):
    m=bpy.data.materials.new(name); m.use_nodes=True; t=m.node_tree; b=t.nodes['Principled BSDF']; b.inputs['Base Color'].default_value=(*col,1); b.inputs['Roughness'].default_value=rough; b.inputs['Metallic'].default_value=metal; b.inputs['Specular IOR Level'].default_value=spec; b.inputs['IOR'].default_value=ior
    if trans: b.inputs['Transmission Weight'].default_value=trans
    if coat: b.inputs['Coat Weight'].default_value=coat; b.inputs['Coat Roughness'].default_value=.08
    if emit: b.inputs['Emission Color'].default_value=(*emit[0],1); b.inputs['Emission Strength'].default_value=emit[1]
    if hot:                               # a lamp behind it: brighter in the middle
        c=t.nodes.new('ShaderNodeTexCoord'); g=t.nodes.new('ShaderNodeMapping'); g.inputs['Scale'].default_value=(1/hot[0],.8/hot[1],0); l=t.nodes.new('ShaderNodeVectorMath'); l.operation='LENGTH'; q=t.nodes.new('ShaderNodeMapRange'); q.interpolation_type='SMOOTHSTEP'; q.inputs[1].default_value=0; q.inputs[2].default_value=.62; q.inputs[3].default_value=emit[1]*1.35; q.inputs[4].default_value=emit[1]*.72
        t.links.new(c.outputs['Object'],g.inputs[0]); t.links.new(g.outputs[0],l.inputs[0]); t.links.new(l.outputs['Value'],q.inputs[0]); t.links.new(q.outputs[0],b.inputs['Emission Strength'])
    if bump:
        n=t.nodes.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value=scale; n.inputs['Detail'].default_value=2; k=t.nodes.new('ShaderNodeBump'); k.inputs['Strength'].default_value=bump; k.inputs['Distance'].default_value=.02; c=t.nodes.new('ShaderNodeTexCoord'); t.links.new(c.outputs['Object'],n.inputs['Vector']); t.links.new(n.outputs['Fac'] if 'Fac' in n.outputs else n.outputs[0],k.inputs['Height']); t.links.new(k.outputs['Normal'],b.inputs['Normal'])
    return m
def mesh(name,V,F,m,smooth=True):
    me=bpy.data.meshes.new(name); me.from_pydata([tuple(v) for v in V],[],F); me.update(); o=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(o); me.materials.append(m)
    if smooth: me.polygons.foreach_set('use_smooth',[True]*len(me.polygons))
    return o
def lathe(name,prof,m,K=256,f=None):      # prof: (r,z) from the middle out; f(theta,i,r,z) moves a point
    V=[];F=[]; n=len(prof)
    for i,(r,z) in enumerate(prof):
        for k in range(K):
            a=2*math.pi*k/K; q=(r,z) if f is None else f(a,i,r,z); V.append((q[0]*math.cos(a),q[0]*math.sin(a),q[1]))
    for i in range(n-1):
        for k in range(K): F.append((i*K+k,(i+1)*K+k,(i+1)*K+(k+1)%K,i*K+(k+1)%K))
    return mesh(name,V,F,m)
def smoothprof(P,n=120):                  # a rounded line through corners: Catmull-free, chamfers by averaging
    P=np.array(P,float); d=np.r_[0,np.cumsum(np.hypot(*np.diff(P,axis=0).T))]; t=np.linspace(0,d[-1],n*4); X=np.stack([np.interp(t,d,P[:,0]),np.interp(t,d,P[:,1])],1); return X,d[-1]
def rounded(P,rad,n=140):
    X,L=smoothprof(P,n); w=max(1,int(rad/L*len(X))); k=np.hanning(2*w+3)[1:-1]; k/=k.sum(); Y=np.stack([np.convolve(np.r_[[X[0,j]]*(w) if j else 2*X[0,j]-X[w:0:-1,j],X[:,j],2*X[-1,j]-X[-2:-w-2:-1,j]],k,'valid') for j in (0,1)],1); Y[0,0]=0 if P[0][0]==0 else Y[0,0]; return Y[::4]
def shot(n):
    s=bpy.context.scene; s.render.filepath=OUT+n+'.png'; bpy.ops.render.render(write_still=True)
