"""One mesh, one unwrap, and what Cycles sees on it, for armas_textura.py."""
import json
import math
import os
import time

import bmesh
import bpy
import numpy as np

SIZE = int(os.environ.get('ARMAS_SIZE', 2048))


def bake(gun, radius):
    import kit
    t0 = time.time()
    scene = bpy.context.scene
    points, tris, normals, stuff, part = [], [], [], [], []
    base = 0
    deps = bpy.context.evaluated_depsgraph_get()
    for o in gun.pieces:
        me = o.data
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=2e-6)
        bmesh.ops.dissolve_degenerate(bm, dist=2e-6, edges=bm.edges)
        bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(.4), verts=bm.verts, edges=bm.edges)
        bmesh.ops.triangulate(bm, faces=bm.faces)
        bm.to_mesh(me)
        bm.free()
        me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool))
        me.update()
        # Hard where it bends much; otherwise the big faces give the normal.
        me.set_sharp_from_angle(angle=math.radians(o['smooth']))
        m = o.modifiers.new('n', 'WEIGHTED_NORMAL')
        m.keep_sharp, m.weight = True, 100
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.modifier_apply(modifier='n')
        me = o.data
        v = np.zeros(len(me.vertices)*3, 'f4')
        me.vertices.foreach_get('co', v)
        v = v.reshape(-1, 3)
        c = np.zeros(len(me.loops), 'i4')
        me.loops.foreach_get('vertex_index', c)
        n = np.array([k.vector for k in me.corner_normals], 'f4')
        c, n = c.reshape(-1, 3), n.reshape(-1, 3, 3)
        points.append(v)
        tris.append(c+base)
        normals.append(n)
        stuff.append(np.full(len(c), kit.STUFF.index(o['stuff'])))
        part.append(np.full(len(c), kit.PARTS.index(o['part'])))
        base += len(v)
    points, tris, normals, stuff, part = (np.concatenate(a) for a in (points, tris, normals, stuff, part))
    good = np.linalg.norm(np.cross(points[tris[:, 1]]-points[tris[:, 0]], points[tris[:, 2]]-points[tris[:, 0]]), axis=1) > 1e-11
    tris, normals, stuff, part = tris[good], normals[good], stuff[good], part[good]
    # What nobody can ever see takes no room: faces shut in by their own part.
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    keep = np.ones(len(tris), bool)
    way = np.random.default_rng(5).normal(size=(72, 3))
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    for k in np.unique(part):
        some = np.flatnonzero(part == k)
        tree_ = BVHTree.FromPolygons(points.tolist(), tris[some].tolist())
        for i in some:
            a, b, c = points[tris[i]]
            n = np.cross(b-a, c-a)
            n /= np.linalg.norm(n)
            seen_ = False
            for spot in ((a+b+c)/3, a*.8+b*.1+c*.1, a*.1+b*.8+c*.1, a*.1+b*.1+c*.8):
                start = Vector((spot+n*2e-5).tolist())
                for w in way:
                    w = w if w @ n > 0 else -w
                    if tree_.ray_cast(start, Vector(w.tolist()))[0] is None:
                        seen_ = True
                        break
                if seen_:
                    break
            keep[i] = seen_
    print('HIDDEN', int((~keep).sum()), 'of', len(keep), round(time.time()-t0, 1))
    tris, normals, stuff, part = tris[keep], normals[keep], stuff[keep], part[keep]
    for o in list(scene.objects):
        o.hide_render = True
    me = bpy.data.meshes.new('all')
    me.from_pydata(points.tolist(), [], tris.tolist())
    me.polygons.foreach_set('use_smooth', np.ones(len(tris), bool))
    me.normals_split_custom_set(normals.reshape(-1, 3).tolist())
    o = bpy.data.objects.new('all', me)
    scene.collection.objects.link(o)
    for other in scene.objects:
        other.select_set(False)
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    me.uv_layers.new(name='uv')
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(50), island_margin=0, area_weight=.3, correct_aspect=False, scale_to_bounds=False)
    bpy.ops.uv.select_all(action='SELECT')
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(rotate=True, margin_method='FRACTION', margin=2.5/2048, shape_method='CONCAVE' if len(tris) < 60000 else 'AABB')
    bpy.ops.object.mode_set(mode='OBJECT')
    corner = np.zeros(len(me.loops), 'i4')
    me.loops.foreach_get('vertex_index', corner)
    uv = np.zeros(len(me.loops)*2, 'f4')
    me.uv_layers['uv'].data.foreach_get('uv', uv)
    uv = uv.reshape(-1, 3, 2)
    q = uv
    area = float(np.abs((q[:, 1, 0]-q[:, 0, 0])*(q[:, 2, 1]-q[:, 0, 1])-(q[:, 2, 0]-q[:, 0, 0])*(q[:, 1, 1]-q[:, 0, 1])).sum()/2)
    metres = float(np.linalg.norm(np.cross(points[tris[:, 1]]-points[tris[:, 0]], points[tris[:, 2]]-points[tris[:, 0]]), axis=1).sum()/2)
    print('MESH', gun.name, len(tris), 'triangles; picture used', round(area, 3), 'texels per mm', round(2048*math.sqrt(area/metres)/1000, 2), round(time.time()-t0, 1))
    # -- Cycles
    scene.render.engine = 'CYCLES'
    prefs = bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type = 'OPTIX'
    prefs.get_devices()
    for d in prefs.devices:
        d.use = d.type == 'OPTIX'
    scene.cycles.device = 'GPU'
    scene.cycles.use_denoising = False
    scene.render.bake.margin = 0
    scene.render.bake.use_clear = True
    # The magazine and its like are apart from the rest: they do not shade it.
    m = bpy.data.materials.new('see')
    m.use_nodes = True
    tree = m.node_tree
    tree.nodes.clear()
    out, light = tree.nodes.new('ShaderNodeOutputMaterial'), tree.nodes.new('ShaderNodeEmission')
    tree.links.new(light.outputs[0], out.inputs[0])
    picture = tree.nodes.new('ShaderNodeTexImage')
    tree.nodes.active = picture
    me.materials.append(m)
    result = {}

    def see(name, socket, samples, size):
        im = bpy.data.images.new(name, size, size, float_buffer=True, alpha=False)
        im.colorspace_settings.name = 'Non-Color'
        picture.image = im
        tree.nodes.active = picture
        tree.links.new(socket, light.inputs[0])
        scene.cycles.samples = samples
        bpy.ops.object.bake(type='EMIT')
        a = np.zeros(size*size*4, 'f4')
        im.pixels.foreach_get(a)
        result[name] = a.reshape(size, size, 4)[..., :3].astype('f4')

    def shifted(socket, scale, plus):
        v = tree.nodes.new('ShaderNodeVectorMath')
        v.operation = 'MULTIPLY_ADD'
        v.inputs[1].default_value, v.inputs[2].default_value = (scale,)*3, (plus,)*3
        tree.links.new(socket, v.inputs[0])
        return v.outputs[0]
    b = tree.nodes.new('ShaderNodeBevel')
    b.samples, b.inputs['Radius'].default_value = 12, radius
    see('normal', shifted(b.outputs[0], .5, .5), 48, SIZE)
    # The same, wider: where that differs from the face there is an edge.
    wide = tree.nodes.new('ShaderNodeBevel')
    wide.samples, wide.inputs['Radius'].default_value = 8, radius*2.2
    see('wide', shifted(wide.outputs[0], .5, .5), 24, SIZE)
    join = tree.nodes.new('ShaderNodeCombineColor')
    for i, (far, inside) in enumerate(((.035, False), (.006, False), (.004, True))):
        a = tree.nodes.new('ShaderNodeAmbientOcclusion')
        a.samples, a.inside = 16, inside
        a.inputs['Distance'].default_value = far
        tree.links.new(a.outputs['AO'], join.inputs[i])
    see('open', join.outputs[0], 24, SIZE)
    np.savez(os.path.join(kit.OUT, f'gun_{gun.name}.npz'), p=points, t=tris, n=normals, uv=uv, stuff=stuff, part=part, **{k: np.clip(v*65535, 0, 65535).astype('u2') for k, v in result.items()})
    json.dump(gun.marks, open(os.path.join(kit.OUT, f'gun_{gun.name}.json'), 'w'))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'blend', f'{gun.name}.blend'), compress=True)
    print('BAKED', gun.name, round(time.time()-t0, 1))
