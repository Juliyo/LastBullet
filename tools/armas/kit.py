"""Pieces to build weapons with, inside Blender. Metres; +Z down the barrel,
+X left, +Y up: the axes of the game, not Blender's.

    g = Gun('Carbine')
    a = g.slab('receiver', side, -.02, .02, stuff='paint')   a side view, cut out
    g.minus(a, g.box(...))
    g.save()

Every piece has a stuff (what it is made of) and a part (what it moves with).
Edges are rounded twice: a real bevel, and a finer one that is only seen by
the light, baked where pieces were cut.
"""
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

STUFF = ('paint', 'accent', 'alloy', 'steel', 'polymer', 'rubber', 'glass', 'brass', 'squad', 'black', 'light', 'copper')
PARTS = ('Frame', 'Magazine', 'Bolt', 'Slide', 'Lever', 'Hammer', 'Rocket', 'Shell', 'Vent', 'Handle', 'Trigger', 'Selector', 'Release', 'Cover', 'Belt', 'Pin')
OUT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'build', 'fp'))


def round_corners(points, default=0., steps=3):
    """[(z, y), (z, y, radius)...] with its corners rounded; a negative
    radius cuts them straight."""
    out, n = [], len(points)
    for i, p in enumerate(points):
        r = p[2] if len(p) > 2 else default
        a, b, c = (np.array(points[j % n][:2], float) for j in (i-1, i, i+1))
        if not r:
            out.append(tuple(b))
            continue
        u, v = a-b, c-b
        lu, lv = np.linalg.norm(u), np.linalg.norm(v)
        u, v = u/lu, v/lv
        half = math.acos(np.clip(u @ v, -1, 1))/2
        if half > 1.5:
            out.append(tuple(b))
            continue
        if r < 0:
            d = min(-r, lu*.49, lv*.49)
            out += [tuple(b+u*d), tuple(b+v*d)]
            continue
        d = min(r/math.tan(half), lu*.49, lv*.49)
        r = d*math.tan(half)
        m = b+(u+v)/np.linalg.norm(u+v)*(r/math.sin(half))
        a0, a1 = (math.atan2(*(q-m)[::-1]) for q in (b+u*d, b+v*d))
        turn = (a1-a0+math.pi) % (2*math.pi)-math.pi
        k = max(1, int(round(steps*abs(turn)/(math.pi/2))))
        out += [tuple(m+r*np.array((math.cos(a0+turn*j/k), math.sin(a0+turn*j/k)))) for j in range(k+1)]
    return out


class Gun:
    def __init__(self, name):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.name = name
        self.pieces = []
        self.marks = []      # what is printed or scratched on it

    # -- shapes ------------------------------------------------------------
    def _add(self, name, bm, stuff, part, bevel, segments, smooth=35.):
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        me = bpy.data.meshes.new(name)
        bm.to_mesh(me)
        bm.free()
        o = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(o)
        o['stuff'], o['part'], o['bevel'], o['segments'], o['smooth'] = stuff, part, bevel, segments, smooth
        self.pieces.append(o)
        return o

    def slab(self, name, side, x0, x1, stuff='paint', part='Frame', bevel=.0008, segments=2, corner=0., steps=3, taper=None):
        """A side view (z, y[, radius]) between two x. taper(z, y) -> how wide, 0..1."""
        ring = round_corners(side, corner, steps)
        bm = bmesh.new()
        mid, half = (x0+x1)/2, (x1-x0)/2
        rows = []
        for s in (-1, 1):
            rows.append([bm.verts.new((mid+s*half*(taper(z, y) if taper else 1), y, z)) for z, y in ring])
        bm.faces.new(rows[0])
        bm.faces.new(rows[1][::-1])
        n = len(ring)
        for i in range(n):
            j = (i+1) % n
            bm.faces.new((rows[0][i], rows[1][i], rows[1][j], rows[0][j]))
        return self._add(name, bm, stuff, part, bevel, segments)

    def loft(self, name, sections, stuff='paint', part='Frame', bevel=.0008, segments=2, axis='z', caps=True, steps=3):
        """Closed cross-sections of as many points: [(where, [(a, b), ...]), ...].
        Along z the points are (x, y); along y, (x, z); along x, (z, y)."""
        bm = bmesh.new()
        rows = []
        for w, ring in sections:
            row = []
            for a, b in ring:
                row.append(bm.verts.new({'z': (a, b, w), 'y': (a, w, b), 'x': (w, b, a)}[axis]))
            rows.append(row)
        n = len(rows[0])
        for a, b in zip(rows, rows[1:]):
            for i in range(n):
                j = (i+1) % n
                bm.faces.new((a[i], a[j], b[j], b[i]))
        if caps:
            bm.faces.new(rows[0])
            bm.faces.new(rows[-1][::-1])
        return self._add(name, bm, stuff, part, bevel, segments)

    def box(self, name, low, high, stuff='paint', part='Frame', bevel=.0008, segments=2, turn=None, about=None):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1)
        low, high = Vector(low), Vector(high)
        for v in bm.verts:
            v.co = Vector((low[i]+(v.co[i]+.5)*(high[i]-low[i]) for i in range(3)))
        o = self._add(name, bm, stuff, part, bevel, segments)
        if turn:
            self.turn(o, turn, about or (low+high)/2)
        return o

    def turned(self, name, profile, at=(0, 0, 0), axis='z', stuff='steel', part='Frame', sides=24, bevel=.0005, segments=1, open_=False):
        """Turned on a lathe: [(where, radius), ...] along an axis."""
        bm = bmesh.new()
        rows = []
        for w, r in profile:
            row = []
            for i in range(sides):
                a = 2*math.pi*(i+.5)/sides
                c, s = r*math.cos(a), r*math.sin(a)
                row.append(bm.verts.new({'z': (c, s, w), 'y': (s, w, c), 'x': (w, c, s)}[axis]))
            rows.append(row)
        for a, b in zip(rows, rows[1:]):
            for i in range(sides):
                j = (i+1) % sides
                bm.faces.new((a[i], a[j], b[j], b[i]))
        if open_:
            for i in range(sides):
                j = (i+1) % sides
                bm.faces.new((rows[-1][i], rows[-1][j], rows[0][j], rows[0][i]))
        else:
            bm.faces.new(rows[0])
            bm.faces.new(rows[-1][::-1])
        o = self._add(name, bm, stuff, part, bevel, segments, 50.)
        o.data.transform(Matrix.Translation(at))
        return o

    def screw(self, at, axis='x', r=.0032, side=1, head=.0011, stuff='steel', kind='hex', part='Frame'):
        """The head of a screw that looks out along the axis."""
        z = 0 if side > 0 else 0
        p = [(-.0004, r), (head*.75, r), (head, r*.86)]
        inner = r*.50
        o = self.turned('screw', [(w*side, q) for w, q in p]+[(head*side, inner), ((head-.0011)*side, inner)], at, axis, stuff, part, 14 if kind == 'hex' else 12, 0)
        return o

    def rail(self, z0, z1, y, width=.0212, stuff='alloy', part='Frame', below=False, lift=.0030):
        """Top rail with its slots: the base and a tooth each 10 mm."""
        s = -1 if below else 1
        base = self.loft('rail', [(z, [(-.0080, y), (.0080, y), (.0080, y+s*lift*1.05), (-.0080, y+s*lift*1.05)]) for z in (z0, z1)], stuff, part, .0003, 1)
        k = int((z1-z0)/.0100)
        out = [base]
        for i in range(k):
            c = z0+(i+.5)*(z1-z0)/k
            h = width/2
            ring = [(-.0080, y+s*lift), (-h, y+s*(lift+.0023)), (-h, y+s*(lift+.0032)), (-h+.0025, y+s*(lift+.0056)), (h-.0025, y+s*(lift+.0056)), (h, y+s*(lift+.0032)), (h, y+s*(lift+.0023)), (.0080, y+s*lift)]
            out.append(self.loft('tooth', [(c-.0025, ring), (c+.0025, ring)], stuff, part, .0004, 1))
        return out

    def tube(self, name, points, r, stuff='rubber', part='Frame', sides=10, per=6):
        """A cable through some points."""
        p = np.array(points, float)
        path = []
        for i in range(len(p)-1):
            a, b, c, d = p[max(i-1, 0)], p[i], p[i+1], p[min(i+2, len(p)-1)]
            for k in range(per):
                t = k/per
                path.append(.5*((2*b)+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3))
        path.append(p[-1])
        bm, rows, up = bmesh.new(), [], None
        for i, q in enumerate(path):
            z = path[min(i+1, len(path)-1)]-path[max(i-1, 0)]
            z = z/np.linalg.norm(z)
            up = np.array((0, 1., .01)) if up is None else up
            up = up-z*(up @ z)
            up /= np.linalg.norm(up)
            x = np.cross(up, z)
            rows.append([bm.verts.new(q+r*(math.cos(a)*x+math.sin(a)*up)) for a in (2*math.pi*j/sides for j in range(sides))])
        for a, b in zip(rows, rows[1:]):
            for i in range(sides):
                bm.faces.new((a[i], a[(i+1) % sides], b[(i+1) % sides], b[i]))
        bm.faces.new(rows[0])
        bm.faces.new(rows[-1][::-1])
        return self._add(name, bm, stuff, part, 0, 1, 60.)

    # -- changes -----------------------------------------------------------
    def turn(self, o, degrees, about):
        """Degrees about x, y, z of the game, in that order, around a point."""
        m = Matrix.Identity(4)
        for a, axis in zip(degrees, 'XYZ'):
            m = Matrix.Rotation(math.radians(a), 4, axis) @ m
        o.data.transform(Matrix.Translation(about) @ m @ Matrix.Translation(-Vector(about)))
        return o

    def move(self, o, by):
        o.data.transform(Matrix.Translation(by))
        return o

    def copy(self, o, by=(0, 0, 0), mirror=False):
        n = o.copy()
        n.data = o.data.copy()
        bpy.context.scene.collection.objects.link(n)
        self.pieces.append(n)
        if mirror:
            n.data.transform(Matrix.Scale(-1, 4, (1, 0, 0)))
            n.data.flip_normals()
        n.data.transform(Matrix.Translation(by))
        return n

    def both(self, o):
        """The same on the other side."""
        return o, self.copy(o, mirror=True)

    def _bool(self, a, b, how):
        for c in b if isinstance(b, (list, tuple)) else [b]:
            m = a.modifiers.new('cut', 'BOOLEAN')
            m.operation, m.object, m.solver = how, c, 'EXACT'
            m.use_self = False
            bpy.context.view_layer.objects.active = a
            bpy.ops.object.modifier_apply(modifier=m.name)
            self.pieces.remove(c)
            bpy.data.objects.remove(c)
        return a

    def minus(self, a, b):
        self._round(a)
        return self._bool(a, b, 'DIFFERENCE')

    def plus(self, a, b):
        return self._bool(a, b, 'UNION')

    def _round(self, o):
        """The real bevel, before anything is cut into it."""
        w = o['bevel']
        if w <= 0:
            return
        m = o.modifiers.new('bevel', 'BEVEL')
        m.width, m.segments, m.limit_method, m.angle_limit = w, o['segments'], 'ANGLE', math.radians(28)
        m.use_clamp_overlap = True
        m.miter_outer = 'MITER_ARC'
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.modifier_apply(modifier=m.name)
        o['bevel'] = 0.

    def text(self, words, at, height, side=1, colour='pale', turn=0, up=False):
        """Printed on a side (side=1 looks towards +X) or on top."""
        self.marks.append(dict(kind='text', words=words, at=at, height=height, side=side, colour=colour, turn=turn, up=up))

    def stripe(self, low, high, colour='accent'):
        self.marks.append(dict(kind='stripe', low=low, high=high, colour=colour))

    # -- out ---------------------------------------------------------------
    def save(self, bevel=.0009):
        import horno
        for o in self.pieces:
            self._round(o)
        horno.bake(self, bevel)
