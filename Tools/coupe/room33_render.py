"""blender -b -P room.py -- <list file: glb|out dir|metal 0/1 a line> : 24 pictures of each piece turning, 576 px, clear background (trophy room, v0.33)"""
import bpy,sys,math,os
from mathutils import Vector
def one(glb,out,metal):
    if os.path.exists(out+'/23.png'): return
    os.makedirs(out,exist_ok=True); bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=glb); S=bpy.context.scene
    ms=[o for o in bpy.data.objects if o.type=='MESH']; P=[o.matrix_world@v.co for o in ms for v in o.data.vertices]; lo=Vector([min(p[i] for p in P) for i in range(3)]); hi=Vector([max(p[i] for p in P) for i in range(3)]); mid=(lo+hi)/2
    for m in bpy.data.materials: m.use_backface_culling=False
    r=max(math.hypot(p.x-mid.x,p.y-mid.y) for p in P); flat=hi.z-lo.z<r*.9; T=math.radians(34 if flat else 13); size=max(2*r,(hi.z-lo.z)*math.cos(T)+2*r*math.sin(T))*1.05
    S.render.engine='BLENDER_EEVEE'; S.eevee.taa_render_samples=8; S.render.film_transparent=True; S.view_settings.view_transform='Standard'; S.render.resolution_x=S.render.resolution_y=576
    W=bpy.data.worlds.new('w'); S.world=W; W.use_nodes=True; N=W.node_tree.nodes; L=W.node_tree.links; N.clear(); o=N.new('ShaderNodeOutputWorld'); b=N.new('ShaderNodeBackground'); tc=N.new('ShaderNodeTexCoord'); sp=N.new('ShaderNodeSeparateXYZ'); rp=N.new('ShaderNodeValToRGB'); mp=N.new('ShaderNodeMapRange'); mp.inputs[1].default_value=-1; mp.inputs[2].default_value=1
    L.new(tc.outputs['Generated'],sp.inputs[0]); L.new(sp.outputs['Z'],mp.inputs[0]); L.new(mp.outputs[0],rp.inputs[0]); L.new(rp.outputs[0],b.inputs[0]); L.new(b.outputs[0],o.inputs[0]); e=rp.color_ramp.elements   # a dark floor, a bright band at eye height, a dim room: what gold needs to look like gold
    e[0].position=.0; e[0].color=(.10,.09,.12,1); e[1].position=1; e[1].color=(.5,.6,.8,1)
    for p,c in ((.44,(.16,.14,.16,1)),(.52,(1.6,1.5,1.35,1)),(.62,(.35,.4,.55,1)),(.8,(.9,.95,1.1,1))): q=e.new(p); q.color=c
    b.inputs[1].default_value=.9 if metal else .75
    piv=bpy.data.objects.new('p',None); S.collection.objects.link(piv); piv.location=mid; c=bpy.data.cameras.new('c'); c.type='ORTHO'; c.ortho_scale=size; c.clip_end=200; co=bpy.data.objects.new('c',c); S.collection.objects.link(co); S.camera=co; co.parent=piv; co.location=(0,-30*math.cos(T),30*math.sin(T)); co.rotation_euler=(math.pi/2-T,0,0)
    for en,rot,col in ((2.8,(48,0,-38),(1,.96,.88)),(.8,(65,0,60),(.7,.82,1)),(1.4,(-62,0,20),(1,1,1))):
        l=bpy.data.lights.new('l','SUN'); l.energy=en; l.color=col; x=bpy.data.objects.new('l',l); S.collection.objects.link(x); x.rotation_euler=[math.radians(v) for v in rot]; x.parent=piv
    for i in range(24): piv.rotation_euler=(0,0,2*math.pi*i/24); S.render.filepath='%s/%02d.png'%(out,i); bpy.ops.render.render(write_still=True)
    print('DONE',out,flush=True)
for l in open(sys.argv[-1]).read().split('\n'):
    if l.strip(): g,o,m=l.strip().split('|'); one(g,o,int(m))
