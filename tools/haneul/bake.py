"""What a prop has of its own: a second unwrap, without overlaps, and what
Cycles sees on it. maps.py turns that into the pictures that the game reads.

    v, t, own = unwrap(v, t, keep)      own: u, v and 1 where there is a map
    look(name, level, v, t, own, size, marks, ground)
"""
import json
import math
from pathlib import Path

import bpy
import numpy as np

RAW = Path(__file__).resolve().parents[2]/'build'/'bake'
_ready = False


def cycles():
    global _ready
    scene = bpy.context.scene
    if _ready:
        return scene
    scene.render.engine = 'CYCLES'
    prefs = bpy.context.preferences.addons['cycles'].preferences
    for kind in ('OPTIX', 'CUDA', 'HIP', 'ONEAPI'):
        try:
            prefs.compute_device_type = kind
        except TypeError:
            continue
        prefs.get_devices()
        if any(d.type == kind for d in prefs.devices):
            for d in prefs.devices:
                d.use = d.type == kind
            scene.cycles.device = 'GPU'
            break
    scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 0
    scene.render.bake.margin = 6
    scene.render.bake.margin_type = 'EXTEND'
    scene.render.bake.use_clear = True
    _ready = True
    return scene


def _object(name, points, triangles, normals=None):
    data = bpy.data.meshes.new(name)
    data.from_pydata([tuple(p) for p in points], [], [tuple(t) for t in triangles])
    data.polygons.foreach_set('use_smooth', np.ones(len(triangles), bool))
    if normals is not None:
        data.normals_split_custom_set([tuple(n) for n in normals])
    o = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(o)
    return o


def _alone(o):
    for other in bpy.context.selected_objects:
        other.select_set(False)
    o.select_set(True)
    bpy.context.view_layer.objects.active = o


def unwrap(v, t, keep, size):
    """`keep`: the triangles that get a part of the map. In metres."""
    t = t.reshape(-1, 3)
    own = np.zeros((len(t), 3, 3), '<f4')
    own[:, :, :2] = -1
    if keep.any():
        some = t[keep]
        spots, index = np.unique(np.round(v['p'][some].reshape(-1, 3), 5), axis=0, return_inverse=True)
        index = index.reshape(-1, 3)
        good = (index[:, 0] != index[:, 1]) & (index[:, 1] != index[:, 2]) & (index[:, 0] != index[:, 2])
        o = _object('unwrap', spots, index[good])
        o.data.polygons.foreach_set('use_smooth', np.zeros(good.sum(), bool))
        o.data.uv_layers.new(name='own')
        _alone(o)
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0, area_weight=.4, correct_aspect=False, scale_to_bounds=False)
        bpy.ops.uv.select_all(action='SELECT')
        bpy.ops.uv.average_islands_scale()
        bpy.ops.uv.pack_islands(rotate=True, margin_method='FRACTION', margin=3.5/size, shape_method='AABB')
        bpy.ops.object.mode_set(mode='OBJECT')
        uv = np.zeros(len(o.data.loops)*2, 'f4')
        o.data.uv_layers['own'].data.foreach_get('uv', uv)
        # from_pydata may turn a triangle, but its corners say which they are
        corner = np.zeros(len(o.data.loops), 'i4')
        o.data.loops.foreach_get('vertex_index', corner)
        uv, corner = uv.reshape(-1, 3, 2), corner.reshape(-1, 3)
        rows = np.flatnonzero(keep)[good]
        for k in range(3):
            at = (corner == index[good][:, k:k+1]).argmax(1)
            own[rows, k, :2] = uv[np.arange(len(uv)), at]
        own[rows, :, 2] = 1
        bpy.data.objects.remove(o)
    # One row of the table for each corner that differs in this too.
    flat = own.reshape(-1, 3)
    keys = np.column_stack([t.reshape(-1), np.round(flat*65536).astype('i8')])
    _, first, index = np.unique(keys, axis=0, return_index=True, return_inverse=True)
    return v[t.reshape(-1)[first]], index.reshape(-1).astype('<u4'), flat[first]


def _emission(o, build, image=None):
    m = bpy.data.materials.new('see')
    m.use_nodes = True
    tree = m.node_tree
    tree.nodes.clear()
    out, light = tree.nodes.new('ShaderNodeOutputMaterial'), tree.nodes.new('ShaderNodeEmission')
    tree.links.new(light.outputs[0], out.inputs[0])
    tree.links.new(build(tree), light.inputs[0])
    if image:
        node = tree.nodes.new('ShaderNodeTexImage')
        node.image = image
        tree.nodes.active = node
    o.data.materials.clear()
    o.data.materials.append(m)
    return m


def _seen(reach, near):
    def build(tree):
        join = tree.nodes.new('ShaderNodeCombineColor')
        for i, distance in enumerate((reach, near)):
            a = tree.nodes.new('ShaderNodeAmbientOcclusion')
            a.samples = 32
            a.inputs['Distance'].default_value = distance
            tree.links.new(a.outputs['AO'], join.inputs[i])
        edge = tree.nodes.new('ShaderNodeVertexColor')
        edge.layer_name = 'edge'
        tree.links.new(edge.outputs[0], join.inputs[2])
        return join.outputs[0]
    return build


def _geometry(which):
    def build(tree):
        g = tree.nodes.new('ShaderNodeNewGeometry')
        half = tree.nodes.new('ShaderNodeVectorMath')
        half.operation = 'MULTIPLY_ADD'
        half.inputs[1].default_value = half.inputs[2].default_value = (.5, .5, .5)
        if which == 'Position':     # as it is: the picture keeps floats
            half.inputs[1].default_value, half.inputs[2].default_value = (1, 1, 1), (100, 100, 100)
        tree.links.new(g.outputs[which], half.inputs[0])
        return half.outputs[0]
    return build


def level_name(name, level):
    """Not NAME2: that is the name of a variant."""
    return f'{name}_{level}' if level else name


def look(name, level, v, t, own, size, marks, edges, ground=True, reach=.5):
    """The occlusion of every vertex; and, on disk, the pictures of the unwrap."""
    scene = cycles()
    tri = t.reshape(-1, 3)
    # y up here, z up there: nothing falls in this scene, so it is left as it is.
    o = _object(name, v['p'], tri, None)
    corner = np.zeros(len(o.data.loops), 'i4')
    o.data.loops.foreach_get('vertex_index', corner)
    o.data.normals_split_custom_set([tuple(n) for n in v['n'][corner]])
    layer = o.data.uv_layers.new(name='own')
    layer.data.foreach_set('uv', own[corner][:, :2].astype('f4').ravel())
    paint = o.data.color_attributes.new('edge', 'FLOAT_COLOR', 'CORNER')
    c = np.ones((len(corner), 4), 'f4')
    c[:, :3] = np.repeat(edges, 3)[:, None]
    paint.data.foreach_set('color', c.ravel())
    floor = None
    if ground:
        y, r = float(v['p'][:, 1].min())-.0005, 30
        floor = _object('floor', [(-r, y, -r), (r, y, -r), (r, y, r), (-r, y, r)], [(0, 1, 2), (0, 2, 3)])
    _alone(o)
    # Vertices first, for what has no map and for the far levels.
    shade = o.data.color_attributes.new('shade', 'FLOAT_COLOR', 'CORNER')
    o.data.color_attributes.active_color = shade
    o.data.color_attributes.render_color_index = 0
    scene.cycles.samples = 4
    _emission(o, _seen(reach, .03))
    bpy.ops.object.bake(type='EMIT', target='VERTEX_COLORS')
    got = np.zeros(len(corner)*4, 'f4')
    o.data.color_attributes['shade'].data.foreach_get('color', got)
    total, times = np.zeros(len(v)), np.zeros(len(v))
    np.add.at(total, corner, got.reshape(-1, 4)[:, 0])
    np.add.at(times, corner, 1)
    if size and (own[:, 2] > 0).any():
        out = {}
        for what, samples, build in (('seen', 4, _seen(reach, .03)), ('at', 1, _geometry('Position')), ('normal', 1, _geometry('Normal'))):
            image = bpy.data.images.new(what, size, size, float_buffer=True, alpha=True)
            image.colorspace_settings.name = 'Non-Color'
            image.generated_color = (0, 0, 0, 0)
            scene.cycles.samples = samples
            _emission(o, build, image)
            bpy.ops.object.bake(type='EMIT', target='IMAGE_TEXTURES', uv_layer='own')
            a = np.zeros(size*size*4, 'f4')
            image.pixels.foreach_get(a)
            out[what] = a.reshape(size, size, 4)[:, :, :3]
            bpy.data.images.remove(image)
        RAW.mkdir(parents=True, exist_ok=True)
        np.savez(RAW/f'{level_name(name, level)}.npz', seen=out['seen'].astype('f2'), at=(out['at']-100).astype('f4'), normal=(out['normal']*2-1).astype('f2'),
                 marks=json.dumps(marks))
    for thing in (o, floor):
        if thing:
            bpy.data.objects.remove(thing)
    for m in list(bpy.data.materials):
        bpy.data.materials.remove(m)
    return (total/np.maximum(times, 1)).clip(0, 1)


def seen(v, t):
    """Which triangles can be seen at all: many are buried in another part."""
    scene = cycles()
    tri = v['p'][t.reshape(-1, 3)].astype('f8')
    cross = np.cross(tri[:, 1]-tri[:, 0], tri[:, 2]-tri[:, 0])
    size = np.linalg.norm(cross, axis=1)
    count = np.clip((size/2/.02**2).astype(int), 12, 60)
    which = np.repeat(np.arange(len(tri)), count)
    dice = np.random.default_rng(1)
    a, b = dice.random(len(which)), dice.random(len(which))
    over = a+b > 1
    a, b = np.where(over, 1-a, a)*.98+.007, np.where(over, 1-b, b)*.98+.007
    # Six of each always near its corners and sides: a label must not take away the wall it only half covers.
    turn = np.arange(len(which))-np.repeat(np.cumsum(count)-count, count)
    for k, (p, q) in enumerate(((.03, .03), (.94, .03), (.03, .94), (.485, .03), (.03, .485), (.485, .485))):
        a, b = np.where(turn == k, p, a), np.where(turn == k, q, b)
    normal = cross/np.maximum(size, 1e-12)[:, None]
    # The winding of a leaf or a sheet may be either: its corners say which side it shows.
    shown = v['n'][t.reshape(-1, 3)].sum(1)
    normal *= np.where((normal*shown).sum(1) < 0, -1, 1)[:, None]
    n = normal[which]
    at = tri[which, 0]*(1-a-b)[:, None]+tri[which, 1]*a[:, None]+tri[which, 2]*b[:, None]+n*.0004
    u = np.cross(n, np.where(np.abs(n[:, 1:2]) < .9, [[0, 1, 0]], [[1, 0, 0]]))
    w = np.cross(n, u)
    points = np.stack([at+u*5e-5, at+w*5e-5, at-(u+w)*5e-5], 1).reshape(-1, 3)
    o = _object('solid', v['p'], t.reshape(-1, 3))
    probe = _object('probe', points, np.arange(len(points)).reshape(-1, 3), np.repeat(n, 3, 0))
    probe.visible_diffuse = probe.visible_glossy = probe.visible_shadow = probe.visible_camera = False
    layer = probe.data.color_attributes.new('edge', 'FLOAT_COLOR', 'CORNER')
    layer = probe.data.color_attributes.new('shade', 'FLOAT_COLOR', 'CORNER')
    probe.data.color_attributes.active_color = layer
    _alone(probe)
    scene.cycles.samples = 4
    _emission(o, _seen(1.5, .03))
    _emission(probe, _seen(1.5, .03))
    bpy.ops.object.bake(type='EMIT', target='VERTEX_COLORS')
    got = np.zeros(len(points)*4, 'f4')
    probe.data.color_attributes['shade'].data.foreach_get('color', got)
    got = got.reshape(-1, 3, 4)[:, :, 0].max(1)
    best = np.zeros(len(tri))
    np.maximum.at(best, which, got)
    for thing in (o, probe):
        bpy.data.objects.remove(thing)
    for m in list(bpy.data.materials):
        bpy.data.materials.remove(m)
    return best > .004
