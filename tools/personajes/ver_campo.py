"""Quick look at a field: python ver_campo.py module:function OUT x0,y0,z0 x1,y1,z1 voxel"""
import importlib,sys,os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bpy,numpy as np,mathutils,openvdb
from sdf import sample
a=sys.argv[sys.argv.index('--')+1:]
mod,fn=a[0].split(':'); f=getattr(importlib.import_module(mod),fn)
g,low=sample(f,eval(a[2]),eval(a[3]),float(a[4]))
grid=openvdb.FloatGrid(background=1.); grid.copyFromArray(g)
pts,quads=grid.convertToQuads(0.)
pts=pts*float(a[4])+low
bpy.ops.wm.read_factory_settings(use_empty=True); s=bpy.context.scene
me=bpy.data.meshes.new('m'); me.from_pydata(pts,[],quads[:, ::-1]); me.polygons.foreach_set('use_smooth',np.ones(len(quads),bool))
o=bpy.data.objects.new('m',me); s.collection.objects.link(o); print('QUADS',len(quads))
s.render.engine='BLENDER_WORKBENCH'; s.display.shading.light='MATCAP'; s.display.shading.studio_light='basic_side.exr'; s.display.shading.show_cavity=True
cam=bpy.data.objects.new('c',bpy.data.cameras.new('c')); s.collection.objects.link(cam); s.camera=cam; cam.data.type='ORTHO'
lo,hi=pts.min(0),pts.max(0); c=mathutils.Vector(((lo+hi)/2).tolist()); cam.data.ortho_scale=float(np.linalg.norm(hi-lo))*float(a[5] if len(a)>5 else 1)
s.render.resolution_x,s.render.resolution_y=1000,700
for i,d in enumerate(((0,1,.001),(0,-1,.001),(-1,.35,.3),(1,.3,.3))):
    v=mathutils.Vector(d).normalized(); cam.location=c+v*3; cam.rotation_euler=(-v).to_track_quat('-Z','X' if abs(d[1])>.9 else 'Y').to_euler(); s.render.filepath=os.path.abspath(f'{a[1]}{i}.png'); bpy.ops.render.render(write_still=True)
