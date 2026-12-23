"""Modelling kit of the props of Haneul, for Blender.

A prop is a function that takes a Prop and builds itself out of simple parts,
in metres, y up, with its pivot where it is fixed: under it if it stands, at
its back if it hangs. It runs once per level of detail, with p.detail at 0, 1
and 2, and leaves out what would not be seen from there.

The GLB carries positions in the game's units (2.1 to the metre), weighted
normals, a first pair of texture coordinates in those same units, so that the
grain of a material is the same on everything, and a second pair that says
which material of materials.py it is and how much it shines. Vertex colours
hold the tint and, in alpha, the occlusion between its own parts.
"""
import json
import math
import random
import struct
from pathlib import Path

import bpy
import bmesh
import bake
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

ROOT = Path(__file__).resolve().parents[2]
UNIT = 2.1
_known = json.loads((ROOT/'art'/'haneul'/'mat'/'materials.json').read_text())
MATERIAL = {m['name']: i for i, m in enumerate(_known['materials'])}
MATERIAL.update(tower=60, slab_tower=61, scan=59)
_pictures = json.loads((ROOT/'art'/'haneul'/'mat'/'pictures.json').read_text())
MATERIAL.update({s['name']: 100+i for i, s in enumerate(_pictures['sheets'])})
REGIONS = _pictures['regions']        # sheet, and its corners there
X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
IDENT = Matrix.Identity(3)


def turn(x=0, y=0, z=0):
    """Degrees about each axis: first z, then x, then y."""
    r = math.radians
    return Matrix.Rotation(r(y), 3, 'Y') @ Matrix.Rotation(r(x), 3, 'X') @ Matrix.Rotation(r(z), 3, 'Z')


def facing(axis):
    """A frame with its y along the axis."""
    axis = Vector(axis).normalized()
    side = (Z if abs(axis.z) < .9 else X).cross(axis).normalized()
    return Matrix((side, axis, side.cross(axis))).transposed()


class Prop:
    def __init__(self, name, detail=0, seed=0):
        self.name, self.detail = name, detail
        self.random = random.Random(f'{name}{seed}')
        self.groups = {}        # bevel: vertices, faces, slot of each face
        self.slots = []         # material, tint, glow, kind of mapping, frame, origin, shift
        self.marks = []         # what maps.py draws: see there
        self.fine = False       # True while making what is too thin for a map of its own
        self.size = 1024        # of that map
        self.lamps = []         # lights it gives in the game

    # -- the parts ----------------------------------------------------------
    def _slot(self, mat, tint, glow, frame, at, kind='box', uv=None, start=0, normals=None, fine=False, soft=None):
        shift = (self.random.uniform(0, 9), self.random.uniform(0, 9))
        self.slots.append((MATERIAL[mat], tint, glow, kind, frame.copy(), Vector(at), shift, uv, start, normals, self.fine or fine, soft))
        return len(self.slots)-1

    def shape(self, verts, faces, mat, tint='ffffff', bevel=0, glow=0, frame=IDENT, at=(0, 0, 0), kind='box', uv=None, normals=None, soft=None):
        """`soft`: how its edges are smoothed: None by their angle, 'all', 'pipe' (all but the ends) or an axis (those along it)."""
        long_, second = sorted((max(q[i] for q in verts)-min(q[i] for q in verts) for i in range(3)), reverse=True)[:2]
        # What would not be seen from further away.
        if long_ < (0, .026, .10)[self.detail] or second < (0, .0035, .012)[self.detail]:
            return
        if self.detail == 2 or bevel < .001:
            bevel = 0
        v, f, s = self.groups.setdefault(round(bevel, 4), ([], [], []))
        start = len(v)
        slot = self._slot(mat, tint, glow, frame, at, kind, uv, start, normals, second < .009, soft)
        v.extend(Vector(p) for p in verts)
        for face in faces:
            f.append([start+i for i in face])
            s.append(slot)

    def box(self, at, size, mat, tint='ffffff', bevel=.006, rot=IDENT, glow=0, along=None):
        """`along`: 'x', 'y' or 'z' for the grain of the material."""
        h, at = Vector(size)/2, Vector(at)
        pts = [at+rot @ Vector((x*h.x, y*h.y, z*h.z)) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
        faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
        spin = {'y': turn(z=90), 'z': turn(y=90)}.get(along, IDENT)
        self.shape(pts, faces, mat, tint, min(bevel, min(size)*.35), glow, rot @ spin, at)

    def beam(self, a, b, w, d, mat, tint='ffffff', bevel=.004, roll=0):
        a, b = Vector(a), Vector(b)
        frame = facing(b-a) @ turn(y=roll)
        self.box((a+b)/2, (w, (b-a).length, d), mat, tint, bevel, frame, along='y')

    def around(self, r, sides=0):
        """Sides enough for a radius to look round, by the level of detail."""
        sides = max(sides if r > .012 else 0, min(48, int(7+r*240)))
        return max(5, sides if self.detail == 0 else max(7, sides//2) if self.detail == 1 else sides//4)

    def lathe(self, at, axis, profile, mat, tint='ffffff', sides=24, bevel=0, glow=0, caps=True, closed=False, exact=False):
        """Pairs of height along the axis and radius. `exact`: a nut or the like, with as many sides as said."""
        if not exact:
            sides = self.around(max(r for _, r in profile), sides)
        frame, at = facing(axis), Vector(at)
        v = [at+frame @ Vector((math.cos(i*2*math.pi/sides)*r, h, math.sin(i*2*math.pi/sides)*r)) for h, r in profile for i in range(sides)]
        f, rows = [], len(profile)
        for j in range(rows if closed else rows-1):
            for i in range(sides):
                a, b = j*sides+i, j*sides+(i+1) % sides
                f.append((a, (a+sides) % len(v), (b+sides) % len(v), b))
        if caps and not closed:
            f += [tuple(range(sides)), tuple(reversed(range(len(v)-sides, len(v))))]
        self.shape(v, f, mat, tint, bevel, glow, frame, at, 'cyl', soft=None if exact else frame @ Y)

    def cyl(self, at, axis, r, length, mat, tint='ffffff', sides=20, bevel=.004, glow=0):
        self.lathe(at, axis, [(-length/2, r), (length/2, r)], mat, tint, sides, min(bevel, length*.35, r*.35), glow)

    def ring(self, at, axis, r, w, mat, tint='ffffff', sides=24, section=8):
        section = section if self.detail == 0 else 4
        self.lathe(at, axis, [(w*math.sin(i*2*math.pi/section), r+w*math.cos(i*2*math.pi/section)) for i in range(section)], mat, tint, sides, closed=True)

    def pipe(self, points, r, mat, tint='ffffff', sides=12, bend=None, square=None, caps=True, thin=1.):
        """Follows the points, rounding the corners. `square`: width and height of a
        duct. `thin`: what is left of its width at the end."""
        pts, bend = [Vector(p) for p in points], bend or r*2.2
        path, steps = [pts[0]], [5 if r > .012 else 3, 2, 1][self.detail]
        for i in range(1, len(pts)-1):
            if bend < 0:            # already smooth
                path.append(pts[i])
                continue
            a, b = (pts[i-1]-pts[i]), (pts[i+1]-pts[i])
            m = min(bend, a.length*.49, b.length*.49)
            a, b = pts[i]+a.normalized()*m, pts[i]+b.normalized()*m
            for k in range(steps+1):
                t = k/steps
                path.append(a*(1-t)**2+pts[i]*2*t*(1-t)+b*t**2)
        path.append(pts[-1])
        if square:
            w, h = square[0]/2, square[1]/2
            section = [(-w, -h), (w, -h), (w, h), (-w, h)]
        else:
            sides = self.around(r, 0 if sides == 12 else min(sides, int(10+r*140)))
            section = [(math.cos(i*2*math.pi/sides)*r, math.sin(i*2*math.pi/sides)*r) for i in range(sides)]
        n = len(section)
        ahead = (path[1]-path[0]).normalized()
        up = Y if abs(ahead.y) < .9 else Z
        side = ahead.cross(up).normalized()
        v, f, long = [], [], 0
        for i, p in enumerate(path):
            d = (path[min(i+1, len(path)-1)]-path[max(i-1, 0)]).normalized()
            side = (side-d*side.dot(d)).normalized()
            lift = side.cross(d)
            w = 1+(thin-1)*i/(len(path)-1)
            v += [p+(side*x+lift*y)*w for x, y in section]
            if i:
                q = (i-1)*n
                f += [(q+k, q+(k+1) % n, q+n+(k+1) % n, q+n+k) for k in range(n)]
        if caps:
            f += [tuple(reversed(range(n))), tuple(range(len(v)-n, len(v)))]
        self.shape(v, f, mat, tint, .004 if square else 0, 0, IDENT, (0, 0, 0), 'box', soft=None if square else 'pipe')

    def plate(self, corners, mat, tint='ffffff', glow=0, uv=((0, 1), (1, 1), (1, 0), (0, 0)), double=False):
        """A flat piece with its own picture: corners from below left, turning left.
        The picture starts above on the left."""
        self.shape(corners, [(0, 1, 2, 3)], mat, tint, 0, glow, kind='own', uv=uv)
        if double:
            c = [corners[i] for i in (1, 0, 3, 2)]
            self.shape(c, [(0, 1, 2, 3)], mat, tint, 0, glow, kind='own', uv=[uv[i] for i in (1, 0, 3, 2)])

    def picture(self, name, at, size, rot=IDENT, glow=0, tint='ffffff', double=False):
        """A part of the sheets of pictures.py, upright in the plane x, y of `rot`."""
        sheet, u0, v0, u1, v1 = REGIONS[name]
        at, x, y = Vector(at), rot @ X*(size[0]/2), rot @ Y*(size[1]/2)
        self.plate([at-x-y, at+x-y, at+x+y, at-x+y], _pictures['sheets'][sheet]['name'], tint, glow, ((u0, v1), (u1, v1), (u1, v0), (u0, v0)), double)

    def leaves(self, spots, name, count, tint='ffffff', bend=0.):
        """Many leaves at once: (where its stem is, along it, across it, length,
        which way its light comes from) and the regions name0, name1... of them."""
        v, f, uv, n = [], [], [], []
        sheet = REGIONS[name+'0'][0]
        for at, along, across, size, normal in spots:
            _, u0, v0, u1, v1 = REGIONS[f'{name}{self.random.randrange(count)}']
            w = size*(u1-u0)/(v1-v0)/2
            k = len(v)
            tip = along*size+normal*(bend*size)
            v += [at-across*w, at+across*w, at+across*w+tip, at-across*w+tip]
            uv += [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
            n += [normal]*4
            f.append((k, k+1, k+2, k+3))
        self.shape(v, f, _pictures['sheets'][sheet]['name'], tint, 0, -1, kind='own', uv=uv, normals=n)

    def outline(self, points, thick, at, rot, mat, tint='ffffff', bevel=.004, glow=0):
        """A flat shape in x, y pushed out along z."""
        at, n = Vector(at), len(points)
        v = [at+rot @ Vector((x, y, z)) for z in (-thick/2, thick/2) for x, y in points]
        f = [tuple(reversed(range(n))), tuple(range(n, 2*n))]+[(i, (i+1) % n, n+(i+1) % n, n+i) for i in range(n)]
        self.shape(v, f, mat, tint, bevel, glow, rot, at)

    def bolts(self, spots, axis, r=.012, mat='galvanised', tint='b8bcc0'):
        if self.detail == 0:
            for p in spots:
                n = Vector(axis).normalized()
                self.lathe(Vector(p)-n*r*.35, axis, [(0, r*1.45), (r*.22, r*1.45), (r*.22, r)], mat, tint, 12, caps=False)
                self.lathe(Vector(p)-n*r*.13, axis, [(0, r), (r*.75, r), (r*.95, r*.7)], mat, tint, 6, exact=True)

    # -- to the game --------------------------------------------------------
    def _uv(self, slot, p, n):
        _, _, _, kind, frame, at, shift = self.slots[slot][:7]
        back = frame.transposed()
        q, m = back @ (p-at), back @ n
        if kind == 'cyl' and abs(m.y) < .7:
            r = math.hypot(q.x, q.z)
            return [math.atan2(q.z, q.x)*r+shift[0], q.y+shift[1]]
        a = [abs(m.x), abs(m.y), abs(m.z)]
        k = a.index(max(a))
        u, v = ((q.z, q.y), (q.x, q.z), (q.x, q.y))[k]
        return [u+shift[0], v+shift[1]]

    def mesh(self, collection=None, ground=True, reach=.55, scale=UNIT):
        """All of it as one table of vertices and the triangles over it."""
        corners = []
        for bevel, (vs, faces, slots) in sorted(self.groups.items()):
            data = bpy.data.meshes.new(self.name)
            data.from_pydata([(p.x, -p.z, p.y) for p in vs], [], faces)
            for i, _ in enumerate(self.slots):
                data.materials.append(None)
            for face, slot in zip(data.polygons, slots):
                face.material_index = slot
            bm = bmesh.new()
            bm.from_mesh(data)
            bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if self.slots[f.material_index][3] not in ('own', 'open')])
            for edge in bm.edges:
                a, near = edge.calc_face_angle(0), edge.link_faces
                edge.smooth = a < .62
                if a >= .62 and len(near) == 2 and near[0].material_index == near[1].material_index:
                    soft = self.slots[near[0].material_index][11]
                    if soft == 'all' or soft == 'pipe' and max(len(q.verts) for q in near) < 5:
                        edge.smooth = a < 1.45
                    elif isinstance(soft, Vector):
                        d = (edge.verts[1].co-edge.verts[0].co).normalized()
                        edge.smooth = a < 1.45 and abs(Vector((d.x, d.z, -d.y)).dot(soft)) > .5
            for face in bm.faces:
                face.smooth = True
            bm.to_mesh(data)
            bm.free()
            obj = bpy.data.objects.new(f'{self.name}_{self.detail}_{int(bevel*1000)}', data)
            (collection or bpy.context.scene.collection).objects.link(obj)
            if bevel > 0:
                m = obj.modifiers.new('Bevel', 'BEVEL')
                m.width, m.segments, m.limit_method, m.angle_limit = bevel, 2 if self.detail == 0 and bevel >= .008 else 1, 'ANGLE', .62
                m.harden_normals = False
                # Seen twice: with the faces of the bevels marked, and without.
                data.materials.append(None)
                m.material = len(self.slots)
                seen = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
                faces_ = seen.to_mesh().polygons
                worn = [p.material_index == len(self.slots) for p in faces_]
                seen.to_mesh_clear()
                m.material = -1
            else:
                worn = None
            m = obj.modifiers.new('Weighted', 'WEIGHTED_NORMAL')
            m.keep_sharp, m.weight = True, 60
            done = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
            result = done.to_mesh()
            result.calc_loop_triangles()
            for tri in result.loop_triangles:
                slot = self.slots[tri.material_index]
                flat = Vector((tri.normal.x, tri.normal.z, -tri.normal.y))
                three, polar = [], []
                rim = bool(worn and worn[tri.polygon_index])
                for i in tri.loops:
                    loop = result.loops[i]
                    c, n = result.vertices[loop.vertex_index].co, loop.normal
                    p, n = Vector((c.x, c.z, -c.y)), Vector((n.x, n.z, -n.y))
                    if slot[3] == 'own':
                        k = loop.vertex_index-slot[8]          # nothing is bevelled here: still in their order
                        uv = list(slot[7][k])
                        if slot[9]:
                            n = slot[9][k]
                    else:
                        uv = [w*scale for w in self._uv(tri.material_index, p, flat)]
                    polar.append(uv)
                    three.append((p, n, uv, slot, rim))
                if slot[3] == 'cyl':    # the seam at the back
                    r = max(math.hypot(*(slot[4].transposed() @ (t[0]-slot[5])).xz) for t in three)*2*math.pi*scale
                    top = max(u[0] for u in polar)
                    for u in polar:
                        if top-u[0] > r*.5 > 0:
                            u[0] += r
                corners += three
            done.to_mesh_clear()
            if collection is None:
                bpy.data.objects.remove(obj)
        return corners

    def table(self, ground=True, reach=.5, scale=UNIT, collection=None, occlusion=True):
        corners = self.mesh(collection, scale=scale)
        rows, triangles = {}, []
        for p, n, uv, slot, rim in corners:
            key = (round(p.x, 5), round(p.y, 5), round(p.z, 5), round(n.x, 2), round(n.y, 2), round(n.z, 2), round(uv[0], 4), round(uv[1], 4),
                   slot[0], slot[1], slot[2])
            triangles.append(rows.setdefault(key, len(rows)))
        keys = list(rows)
        shade = np.ones(len(keys))
        self.keep = np.array([c[3][3] != 'own' and not c[3][10] and c[3][2] == 0 for c in corners[::3]])
        self.rims = np.array([c[4] for c in corners[::3]], 'f4')
        if occlusion:
            pts = [Vector(k[:3]) for k in keys]
            tree = BVHTree.FromPolygons(pts, [triangles[i:i+3] for i in range(0, len(triangles), 3)])
            floor = min(p.y for p in pts)
            count = (36, 20, 12)[self.detail]
            rays = []
            for i in range(count):
                h, a = math.sqrt((i+.5)/count), i*2.39996
                rays.append((math.cos(a)*math.sqrt(1-h*h), h, math.sin(a)*math.sqrt(1-h*h)))
            seen = {}
            for i, k in enumerate(keys):
                n = Vector(k[3:6]).normalized()
                same = k[:3]+tuple(round(c, 1) for c in n)
                if same not in seen:
                    frame, from_, dark = facing(n), pts[i]+n*.003, 0
                    for r in rays:
                        d = frame @ Vector(r)
                        hit = tree.ray_cast(from_, d, reach)[3]
                        if ground and d.y < -.01:
                            down = (from_.y-floor)/-d.y
                            hit = min(hit if hit is not None else 1e9, down)
                        if hit is not None and hit < reach:
                            dark += 1-(max(hit, 0)/reach)**.7
                    seen[same] = 1-dark/count
                shade[i] = max(.06, seen[same])
        v = np.zeros(len(keys), dtype=[('p', '<f4', 3), ('n', '<f4', 3), ('uv', '<f4', 2), ('m', '<f4', 2), ('c', 'u1', 4)])
        for i, k in enumerate(keys):
            n = Vector(k[3:6]).normalized()
            tint = bytes.fromhex(k[9])
            v[i] = (tuple(c*scale for c in k[:3]), tuple(n), (k[6], k[7]), (k[8], k[10]), (*tint, int(shade[i]*255)))
        return v, np.array(triangles, dtype='<u4')

    def finish(self, ground=True, reach=.5):
        """The table with the unwrap and the occlusion, and the raw pictures on disk."""
        v, t = self.table(ground, occlusion=False, scale=1)
        show = bake.seen(v, t)
        t = t.reshape(-1, 3)[show].reshape(-1)
        self.keep, self.rims, self.buried = self.keep[show], self.rims[show], int((~show).sum())
        size = [self.size, self.size//2, 0][self.detail]
        v, t, own = bake.unwrap(v, t, self.keep if size else self.keep & False, size or 1024)
        shade = bake.look(self.name, self.detail, v, t, own, size, self.marks, self.rims, ground, reach)
        if self.detail == 2:
            shade = .45+.55*shade
        v['c'][:, 3] = (np.maximum(shade, .06)*255).astype('u1')
        v['p'] *= UNIT
        v['uv'][np.isin(v['m'][:, 0], [i for i in range(100)])] *= UNIT
        self.mapped = size if (own[:, 2] > 0).any() else 0
        return v, t, own

    def lamp(self, at, toward=(0, -1, 0), colour=(4, 3.7, 3.2), reach=6., cone=.05):
        """A light of its own: metres, and the cosine of the edge of its cone (-2: all round)."""
        self.lamps.append(dict(at=[round(c*UNIT, 3) for c in at], toward=list(toward), colour=list(colour), range=round(reach*UNIT, 2), cone=cone))

    # -- marks: only drawn, never modelled ----------------------------------
    def seam(self, a, b, width=.004, depth=.0015):
        self.marks.append(['seam', list(a), list(b), width, depth])

    def weld(self, a, b, width=.005):
        self.marks.append(['weld', list(a), list(b), width])

    def dent(self, at, radius, depth=.002):
        self.marks.append(['dent', list(at), radius, depth])

    def screw(self, at, axis, radius=.004):
        self.marks.append(['screw', list(at), list(axis), radius])

    def drip(self, at, width=.04, length=.4, much=1., rust=0.):
        self.marks.append(['drip', list(at), width, length, much, rust])

    def grime(self, at, radius=.1, much=.6):
        self.marks.append(['grime', list(at), radius, much])

    def rusty(self, at, radius=.03, much=.8):
        self.marks.append(['rust', list(at), radius, much])

    def wrinkle(self, at, radius, depth=.004, u=(1, 0, 0), v=(0, 1, 0), count=7):
        self.marks.append(['wrinkle', list(at), radius, depth, list(u), list(v), count])


def write_glb(path, v, triangles, own=None):
    """Meshes of 16-bit indices, as many as it takes, everything apart."""
    assert np.isfinite(v['p']).all() and np.isfinite(v['uv']).all(), path
    data, views, access, primitives = bytearray(), [], [], []

    def add(a, kind, scalar, target=34962, **more):
        raw = np.ascontiguousarray(a).tobytes()
        views.append(dict(buffer=0, byteOffset=len(data), byteLength=len(raw), target=target))
        access.append(dict(bufferView=len(views)-1, componentType=scalar, type=kind, count=len(a), **more))
        data.extend(raw+bytes(-len(raw) % 4))
        return len(access)-1
    rest = triangles
    while len(rest):
        some = len(rest)
        while len(np.unique(rest[:some])) > 65535:
            some = some*3//4//3*3
        used, index = np.unique(rest[:some], return_inverse=True)
        w, rest = v[used], rest[some:]
        more = {}
        if own is not None:
            more['TANGENT'] = add(np.column_stack([own[used], np.ones(len(used))]).astype('<f4'), 'VEC4', 5126)
        at = dict(POSITION=add(w['p'], 'VEC3', 5126, min=w['p'].min(0).tolist(), max=w['p'].max(0).tolist()), NORMAL=add(w['n'], 'VEC3', 5126),
                  TEXCOORD_0=add(w['uv'], 'VEC2', 5126), TEXCOORD_1=add(w['m'], 'VEC2', 5126), COLOR_0=add(w['c'], 'VEC4', 5121, normalized=True), **more)
        primitives.append(dict(attributes=at, indices=add(index.astype('<u2'), 'SCALAR', 5123, 34963)))
    text = json.dumps(dict(asset=dict(version='2.0', generator='LastBullet Haneul kit'), scene=0, scenes=[dict(nodes=[0])],
                           nodes=[dict(name=Path(path).stem, mesh=0)], meshes=[dict(primitives=primitives)],
                           accessors=access, bufferViews=views, buffers=[dict(byteLength=len(data))]), separators=(',', ':')).encode()
    text += b' '*(-len(text) % 4)
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    Path(path).write_bytes(struct.pack('<4sIII4s', b'glTF', 2, 28+len(text)+len(data), len(text), b'JSON')+text +
                           struct.pack('<I4s', len(data), b'BIN\0')+bytes(data))


def PROPS_MATERIAL(i):
    return next(k for k, v in MATERIAL.items() if v == i)
