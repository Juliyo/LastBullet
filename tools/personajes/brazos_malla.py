"""The mesh of the arms of one class: blender -b --python brazos_malla.py -- Medium

From the field of guante.py: even quads that follow the shape, seams where a
glove has them, and the weights of each bone. brazos_textura.py goes on.
"""
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import bmesh
import numpy as np
import openvdb

import guante
import mano
from sdf import chunks, gradient, sample

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'build', 'fp')
kind = sys.argv[sys.argv.index('--')+1]
VOXEL, QUADS, BIG = .0014, 6000, 20.


def field(p):
    return guante.arm(p, kind)


t0 = time.time()
grid, low = sample(field, (-.105, -.085, -.345), (.085, .075, .225), VOXEL)
vdb = openvdb.FloatGrid(background=1.)
vdb.copyFromArray(grid)
pts, quads = vdb.convertToQuads(0.)
pts = pts*VOXEL+low
bpy.ops.wm.read_factory_settings(use_empty=True)
me = bpy.data.meshes.new('arm')
me.from_pydata(pts, [], quads[:, ::-1])
o = bpy.data.objects.new('arm', me)
bpy.context.scene.collection.objects.link(o)
bpy.context.view_layer.objects.active = o
o.select_set(True)
# Its parts that touch nothing are crumbs of the field.
bm = bmesh.new()
bm.from_mesh(me)
seen, best = set(), []
for v in bm.verts:
    if v in seen:
        continue
    island, stack = [], [v]
    seen.add(v)
    while stack:
        a = stack.pop()
        island.append(a)
        for e in a.link_edges:
            b = e.other_vert(a)
            if b not in seen:
                seen.add(b)
                stack.append(b)
    if len(island) > len(best):
        best = island
keep = set(best)
bmesh.ops.delete(bm, geom=[v for v in bm.verts if v not in keep], context='VERTS')
bm.to_mesh(me)
bm.free()
print('FIELD', len(me.polygons), round(time.time()-t0, 1))
# QuadriFlow wants faces that agree, and nothing too small.
# The sleeve is squeezed meanwhile, so that the fingers get most of the quads.
HEM = guante.LOOK[kind]['cuff']-.012


def squeeze(q, back=False):
    q = q.copy()
    z = q[:, 2]
    deep = np.maximum(HEM-(np.where(z < HEM, HEM+(z-HEM)/.45, z) if back else z), 0)
    thin = 1-.42*np.clip(deep/.06, 0, 1)
    q[:, :2] *= (1/thin if back else thin)[:, None]
    q[:, 2] = np.where(z < HEM, HEM+(z-HEM)*(1/.45 if back else .45), z)
    return q


co = np.zeros(len(me.vertices)*3, 'f4')
me.vertices.foreach_get('co', co)
me.vertices.foreach_set('co', (squeeze(co.reshape(-1, 3))*BIG).ravel())
dense = me.copy()
for size in (1.15, 1.3, 1.2, 1.4, 1.5, 1.6, 1.75, 1.9, 2.05):     # some grids leave an edge shared by four faces
    o.data = me = dense.copy()
    me.remesh_voxel_size = VOXEL*BIG*size
    bpy.ops.object.voxel_remesh()
    if 'FINISHED' in bpy.ops.object.quadriflow_remesh(mode='FACES', target_faces=QUADS, seed=3):
        break
me = o.data
assert len(me.polygons) < 2*QUADS
print('QUADS', len(me.polygons), size, round(time.time()-t0, 1))
# Back on the exact surface.
v = np.zeros(len(me.vertices)*3, 'f4')
me.vertices.foreach_get('co', v)
v = squeeze(v.reshape(-1, 3)/BIG, True)
for _ in range(4):
    d = field(v)
    v = v-gradient(field, v, 6e-4)*np.clip(d, -.002, .002)[:, None]*.8
me.vertices.foreach_set('co', v.ravel())
bm = bmesh.new()
bm.from_mesh(me)
bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.calc_center_median().z < -.332], context='FACES')
bmesh.ops.dissolve_degenerate(bm, dist=1e-5, edges=bm.edges)
bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
# Seams: back and palm along the sides of the hand, the wrist, and under the sleeve.
bm.faces.ensure_lookup_table()
centre = np.array([f.calc_center_median() for f in bm.faces], 'f4')
who, s, fx, fy = mano.which(centre)
thumb = who == 0
top = np.where(who >= 0, fy > -.1*np.abs(fx), centre[:, 1] > -.002)
hem = guante.LOOK[kind]['cuff']
piece = np.where(centre[:, 2] < hem, 2, np.where(top, 0, 1))
turn = np.arctan2(centre[:, 0], centre[:, 1])
for e in bm.edges:
    if len(e.link_faces) == 2:
        a, b = (f.index for f in e.link_faces)
        e.seam = bool(piece[a] != piece[b] or (piece[a] == 2 and abs(turn[a]-turn[b]) > 3))
bm.to_mesh(me)
bm.free()
me.uv_layers.new(name='uv')
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.unwrap(method='MINIMUM_STRETCH', iterations=60, fill_holes=True, margin=0)
bpy.ops.uv.select_all(action='SELECT')
bpy.ops.uv.average_islands_scale()
bpy.ops.uv.pack_islands(rotate=True, margin_method='FRACTION', margin=.004, shape_method='CONCAVE')
bpy.ops.object.mode_set(mode='OBJECT')
me.calc_loop_triangles()
tri = np.zeros(len(me.loop_triangles)*3, 'i4')
me.loop_triangles.foreach_get('loops', tri)
corner = np.zeros(len(me.loops), 'i4')
me.loops.foreach_get('vertex_index', corner)
uv = np.zeros(len(me.loops)*2, 'f4')
me.uv_layers['uv'].data.foreach_get('uv', uv)
v = np.zeros(len(me.vertices)*3, 'f4')
me.vertices.foreach_get('co', v)
v, uv = v.reshape(-1, 3), uv.reshape(-1, 2)
n = gradient(field, v, 1.6e-3)
bone, weight = mano.weights(v)
# One vertex for each place in the picture.
keys = np.column_stack([corner, np.round(uv*65536).astype('i4')])
_, first, index = np.unique(keys, axis=0, return_index=True, return_inverse=True)
at = corner[first]
np.savez(os.path.join(OUT, f'arm_{kind}.npz'), p=v[at], n=n[at], uv=uv[first], bone=bone[at], weight=weight[at], t=index.reshape(-1)[tri].reshape(-1, 3))
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'blend', f'Arms{kind}.blend'), compress=True)
used = np.zeros((512, 512), bool)
print('TRIANGLES', len(tri)//3, 'VERTICES', len(first), 'islands area', round(float(np.abs(np.cross(np.append(uv[tri.reshape(-1, 3)][:, 1]-uv[tri.reshape(-1, 3)][:, 0], np.zeros((len(tri)//3, 1)), 1), np.append(uv[tri.reshape(-1, 3)][:, 2]-uv[tri.reshape(-1, 3)][:, 0], np.zeros((len(tri)//3, 1)), 1))[:, 2]).sum()/2), 3), round(time.time()-t0, 1))
