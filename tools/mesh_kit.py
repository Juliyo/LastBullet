"""Blender modeling helpers, game materials and deterministic GLB writer."""
from pathlib import Path
from math import sin, cos, pi
import struct
import json

import bpy
import bmesh
from mathutils import Vector, Matrix

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'art' / 'landing'
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)

# The RGB value is the surface tint. The last byte identifies the finish for
# the OpenGL material shader. All GLBs are opaque, including the display lens.
def finish(hex_color, style=1):
    return (*bytes.fromhex(hex_color), 255 - style)


ARMOUR = finish('ccd8e1', 13)
LENS = finish('122332', 14)
STATUS = finish('e2f5ff', 15)
WHITE = finish('d5dbe0')
CERAMIC = finish('a4b1b9')
TEAL = finish('186375')
BLUE = finish('2d526e')
YELLOW = finish('f5b528')
ORANGE = finish('ef5520')
RED = finish('c4322a')
DARK = finish('2b3846')
GUNMETAL = finish('586777', 2)
BRIGHT = finish('b3c0c6', 2)
BLACK = finish('171d27', 3)
STONE = finish('abb0b0', 4)
STRIPE = finish('ffb627', 5)
ICE = finish('72e6ff', 6)
GLOW = finish('fee4a7', 6)
HOT = finish('ff5816', 6)
PANEL = finish('ffffff', 7)
LABEL = finish('ffffff', 8)
RUST = finish('a15735', 9)
TREAD = finish('191c22', 10)
RUBBER = finish('303438', 3)
PAD = finish('52cdef', 11)
LIGHT = finish('e2f6ff', 12)

X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
ident = Matrix.Identity(3)
groups = {}
mats = {}
gallery = 0


def material(c):
    if c not in mats:
        m = bpy.data.materials.new(f'{255-c[3]:02d}_{"%02x%02x%02x" % c[:3]}')
        m.diffuse_color = [*((v / 255) ** 2.2 for v in c[:3]), 1]
        m.metallic = .72 if 255-c[3] in (2, 14) else .08
        m.roughness = .28 if 255-c[3] in (2, 7, 14) else .54
        mats[c] = m
    return mats[c]


def shape(verts, faces, color, bevel=0, projection=None):
    verts = list(verts)
    if bevel not in groups:
        groups[bevel] = ([], [], [])
    v, f, info = groups[bevel]
    start = len(v)
    # From Y-up to Blender's right-handed Z-up.
    v.extend((p[0], -p[2], p[1]) for p in verts)
    for face in faces:
        f.append([start + i for i in face])
        info.append((color, projection))


def box(p, size, color, bevel=.016, rot=ident):
    extent = Vector(size) / 2
    pts = [Vector(p) + rot @ Vector((x * extent.x, y * extent.y, z * extent.z))
           for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
    faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1),
             (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    shape(pts, faces, color, min(bevel, min(size) * .38))


def beam(a, b, w, d, color, bevel=.012):
    a, b = Vector(a), Vector(b)
    rot = Y.rotation_difference((b-a).normalized()).to_matrix()
    box((a+b)*.5, (w, (b-a).length, d), color, bevel, rot)


def rings(p, direction, profile, color, sides=32, bevel=0, closed=False):
    axis = Vector(direction).normalized()
    right = (Z if abs(axis.z) < .99 else X).cross(axis).normalized()
    forward = right.cross(axis)
    v = [Vector(p) + h*axis + r*(cos(i*2*pi/sides)*right + sin(i*2*pi/sides)*forward)
         for h, r in profile for i in range(sides)]
    f = []
    for j in range(len(profile) if closed else len(profile)-1):
        for i in range(sides):
            a = j*sides + i
            b = j*sides + (i+1) % sides
            f.append((a, b, (b+sides) % len(v), (a+sides) % len(v)))
    if not closed:
        f += [list(range(sides)), list(range(len(v)-sides, len(v)))]
    shape(v, f, color, bevel)


def cyl(p, axis, radius, length, color, bevel=.01, n=24):
    rings(p, axis, [(-length/2, radius), (length/2, radius)], color, n, min(length*.38, bevel))


def tube(a, b, radius, color, n=20):
    a, b = Vector(a), Vector(b)
    cyl((a+b)*.5, b-a, radius, (a-b).length, color, 0, n)


def loop(p, axis, r, w, color, n=32):
    rings(p, axis, [(w*sin(i*pi/4), r+w*cos(i*pi/4)) for i in range(8)], color, n, closed=True)


def elbow(p, a, b, radius, bore, color):
    center = Vector(p)
    side = a.cross(b)
    v, f = [], []
    for j in range(13):
        arc = cos(pi*j/24)*a + sin(pi*j/24)*b
        for i in range(20):
            t = i*pi/10
            v.append(center + arc*(radius+bore*cos(t)) + side*bore*sin(t))
            if j:
                k = (j-1)*20+i
                l = (j-1)*20+(i+1)%20
                f.append([k, l, l+20, k+20])
    shape(v, f, color)


def decal(p, x, y, color, uv=(0, 0, 1, 1)):
    # The optional rectangle samples one of the original artists' labels.
    p, x, y = Vector(p), Vector(x)/2, Vector(y)/2
    shape([p-x-y, p+x-y, p+x+y, p-x+y], [(0, 1, 2, 3)], color, 0, (p, x, y, uv))


def project(pt, rect):
    if rect is None:
        return (0., 0.)
    p, x, y, (u, v, r, b) = rect
    dx = (pt-p).dot(x) / x.length_squared
    dy = (pt-p).dot(y) / y.length_squared
    return (u + (r-u)*(.5+.5*dx), v + (b-v)*(.5-.5*dy))


def prism_x(x, width, contour, color, bevel):
    n = len(contour)
    v = [(x+s*width/2, h, z) for s in (-1, 1) for h, z in contour]
    f = [list(range(n)), list(range(n, 2*n))]
    f += [(i, (i+1)%n, (i+1)%n+n, i+n) for i in range(n)]
    shape(v, f, color, bevel)


def bolt(p, axis, r=.035):
    cyl(p, axis, r, r*.52, BRIGHT, 0, 6)
    cyl(Vector(p)+axis*(r*.29), axis, r*.46, r*.1, BLACK, 0, 6)


def original_bounds(name):
    src = ROOT / 'assets' / ('items/platform.obj' if name == 'platform' else f'props/{name}.obj')
    with src.open(encoding='ascii', errors='replace') as f:
        points = [list(map(float, s.split()[1:4])) for s in f if s.startswith('v ')]
    return [Vector(f(v) for v in zip(*points)) for f in (min, max)]

def write_glb(name, vertices, indices):
    """One indexed primitive per prop, with a single draw and no embedded images."""
    assert len(vertices) < 65535, (name, len(vertices))
    views, accessors, data = [], [], bytearray()

    def attr(values, fmt, typ, scalar, target=34962):
        start = len(data)
        pack = struct.Struct('<'+fmt).pack
        for row in values:
            data.extend(pack(*row))
        views.append(dict(buffer=0, byteOffset=start, byteLength=len(data)-start, target=target))
        accessors.append(dict(bufferView=len(views)-1, componentType=scalar, type=typ, count=len(values)))
        data.extend(bytes(-len(data) % 4))
        return len(accessors)-1

    pts, normals, uv, color = zip(*vertices)
    at = {'POSITION': attr(pts, '3f', 'VEC3', 5126)}
    accessors[-1].update(min=list(map(min, zip(*pts))), max=list(map(max, zip(*pts))))
    at['NORMAL'] = attr(normals, '3f', 'VEC3', 5126)
    at['TEXCOORD_0'] = attr(uv, '2f', 'VEC2', 5126)
    at['COLOR_0'] = attr(color, '4B', 'VEC4', 5121)
    accessors[-1]['normalized'] = True
    index = attr([(i,) for i in indices], 'H', 'SCALAR', 5123, 34963)
    desc = dict(asset=dict(version='2.0', generator='LastBullet / Blender 4.5'), scene=0,
                scenes=[dict(nodes=[0])], nodes=[dict(name=name, mesh=0)],
                meshes=[dict(primitives=[dict(attributes=at, indices=index)])],
                accessors=accessors, bufferViews=views, buffers=[dict(byteLength=len(data))])
    header = json.dumps(desc, separators=(',', ':')).encode()
    header += b' '*(-len(header) % 4)
    output = struct.pack('<4sIII4s', b'glTF', 2, 28+len(header)+len(data), len(header), b'JSON')
    output += header + struct.pack('<I4s', len(data), b'BIN\0') + data
    (OUT / f'{name}.glb').write_bytes(output)
    print(f'{name:16} {len(vertices):5} vertices  {len(indices)//3:5} triangles  {len(output)//1024:4} KiB')


def export(name, fit=True, assembled=False):
    global gallery
    verts, index, lookup = [], [], {}
    collection = bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(collection)
    all_points = [(x, y, -z) for vs, _, _ in groups.values() for x, z, y in vs]
    mn, mx = [Vector(f(v) for v in zip(*all_points)) for f in (min, max)]
    low, high = original_bounds(name) if fit else (mn, mx)
    scale = Vector((high[i]-low[i])/(mx[i]-mn[i]) for i in range(3))
    # Centre each editable assembly in its own display cell. Runtime units
    # are unrelated (world, CM and original OBJ coordinates) so the contact
    # sheet scale is intentionally independent of the exported pivot.
    midpoint = (mn+mx)*.5
    gallery_scale = min(3.75, 9.0/max(mx-mn))
    pivot = bpy.data.objects.new(name, None)
    collection.objects.link(pivot)
    pivot.empty_display_type = 'PLAIN_AXES'
    pivot.empty_display_size = .41
    pivot['bounds_min'] = list(low)
    pivot['bounds_max'] = list(high)
    pivot['game_scale'] = list(scale)
    for bevel, (vs, faces, info) in groups.items():
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(vs, [], faces)
        slots = []
        for face, entry in zip(mesh.polygons, info):
            if entry not in slots:
                slots.append(entry)
                mesh.materials.append(material(entry[0]))
            face.material_index = slots.index(entry)
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        for edge in bm.edges:
            edge.smooth = bevel < 0 or edge.calc_face_angle(0) < .68
        for face in bm.faces:
            face.smooth = True
        bm.to_mesh(mesh)
        bm.free()
        mesh.update()
        # Store UVs for the original atlas patches on the editable geometry
        # as well as on the evaluated GLB triangles below.
        if any(rect is not None for _, rect in slots):
            layer = mesh.uv_layers.new(name='Atlas')
            for face in mesh.polygons:
                rect = slots[face.material_index][1]
                for i in face.loop_indices:
                    x, z, y = mesh.vertices[mesh.loops[i].vertex_index].co
                    u, v = project(Vector((x, y, -z)), rect)
                    layer.data[i].uv = (u, 1.-v)
        obj = bpy.data.objects.new(f'{name}_r{bevel:.3f}', mesh)
        collection.objects.link(obj)
        if bevel > 0:
            mod = obj.modifiers.new('Machined edges', 'BEVEL')
            mod.width = bevel
            mod.segments = 3 if bevel >= .048 else 2
            mod.limit_method = 'ANGLE'
            mod.angle_limit = .68
            mod.harden_normals = True
        if bevel >= 0:
            normal = obj.modifiers.new('Panel normals', 'WEIGHTED_NORMAL')
            normal.keep_sharp = True
            normal.weight = 55
        evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        result = evaluated.to_mesh()
        result.calc_loop_triangles()
        for tri in result.loop_triangles:
            tint, rect = slots[tri.material_index]
            for i in tri.loops:
                loop_info = result.loops[i]
                x, z, y = result.vertices[loop_info.vertex_index].co
                nx, nz, ny = loop_info.normal
                pos = Vector((x, y, -z))
                point = low + (pos-mn)*scale
                norm = Vector((nx/scale.x, ny/scale.y, -nz/scale.z)).normalized()
                assert norm.length > .99, (name, tuple(pos))
                vertex = tuple(point), tuple(norm), project(pos, rect), tint
                if vertex not in lookup:
                    lookup[vertex] = len(verts)
                    verts.append(vertex)
                index.append(lookup[vertex])
        evaluated.to_mesh_clear()
        obj.parent = pivot
        if not assembled:
            obj.scale = (gallery_scale,) * 3
            obj.location = -Vector((midpoint.x, -midpoint.z, mn.y))*gallery_scale
    if not assembled:
        pivot.location = ((gallery % 6 - 2.5) * 12, (gallery//6 - 1.5) * 14, 0)
        gallery += 1
    write_glb(name, verts, index)
    groups.clear()
