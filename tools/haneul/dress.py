"""Puts every prop of Haneul in its place.

python tools/haneul/dress.py FOLDER     writes FOLDER/haneul.json and props.json

The building comes from tools/azoteas_layout.py and does not change: this adds
to it hidden slabs, one for each prop that can be stood behind or on, so that
they are covered, broken and sent over the network like everything else.

Nothing is put down blindly. A place has to be clear of walls, doors, stairs,
landings and starts, and stand on something; what hangs needs a wall or a
ceiling behind it, which is found with a ray.
"""
import json
import math
import random
import zlib
import sys
from pathlib import Path
import numpy as np
sys.path[:0] = [str(Path(__file__).resolve().parents[1])]
import azoteas_layout as layout
import routes
from azoteas_layout import X, Z, H, inside, rect

ROOT = Path(__file__).resolve().parents[2]
UNIT = 2.1
WOOD, STEEL, CONCRETE = layout.WOOD, layout.STEEL, layout.CONCRETE
INFO = {p.stem: json.loads(p.read_text()) for p in (ROOT/'art'/'haneul'/'props'/'list').glob('*.json')}
# The room each took before it was remade: what stops a pilot, and what was measured, stays as it was.
ROOM = {'antenna': (-1.28, 0, -1.57, 1.46, 6.2, 0.98), 'bakery': (-1, 0, -0.28, 1, 0.9, 0.28), 'barrow': (-1.06, -0, -0.32, 0.81, 0.6, 0.32), 
         'bed': (-0.85, 0, -0.57, 0.83, 0.67, 0.57), 'bench': (-0.9, 0, -0.3, 0.9, 0.8, 0.27), 'blower': (-1.05, 0, -0.75, 1.05, 2.02, 0.75), 
         'bridge_crane': (-8.52, -1.95, -0.95, 8.52, 1.19, 0.95), 'buckets': (-0.34, 0, -0.4, 0.32, 0.3, 0.26), 'cabinet': (-0.44, 0, -0.29, 0.44, 2.07, 0.26), 
         'cafe_bar': (-1.28, 0, -0.21, 1.28, 1.36, 0.36), 'cafe_set': (-0.75, -0, -0.34, 0.75, 0.89, 0.34), 'ceiling_duct': (-1.5, -0.63, -0.21, 1.5, 0, 0.24), 
         'cement': (-0.61, 0, -0.43, 0.61, 0.73, 0.42), 'chair': (-0.2, -0, -0.21, 0.2, 0.8, 0.2), 'chiller': (-2.35, 0, -1.09, 2.39, 2.26, 1.09), 
         'condenser': (-0.5, 0, -0.5, 0.64, 0.88, 0.23), 'condenser2': (-0.52, 0, -0.5, 0.64, 1.5, 0.23), 'cone': (-0.19, 0, -0.19, 0.19, 0.68, 0.19), 
         'crane': (-10.53, 0, -1.7, 30.03, 36.03, 1.86), 'crate': (-0.62, 0, -0.62, 0.62, 1.24, 0.62), 'debris_net': (-1.35, 0, -0.15, 1.35, 1.12, 0.15), 
         'dish': (-0.55, 0, -0.25, 0.55, 1.54, 0.64), 'drill': (-0.21, 0, -0.43, 0.21, 1.72, 0.36), 'drip': (-0.25, 0, -0.27, 0.3, 1.93, 0.27), 
         'drum_cable': (-0.55, 0, -0.4, 0.55, 1.1, 0.4), 'duct_elbow': (-0.61, -0.93, -0.43, 0.92, 0.73, 0.43), 'duct_leg': (-0.1, 0, -0.56, 0.1, 0.65, 0.56), 
         'duct_mouth': (-0.4, -0.02, -0.55, 0.62, 1.04, 0.55), 'extinguisher': (-0.25, 0.32, -0, 0.25, 1.57, 0.23), 'fence': (-0.97, 0, -0.28, 0.97, 1.1, 0.28), 
         'fence_wood': (-0.94, 0, -0.07, 0.94, 1.13, 0.07), 'flood': (-0.48, -0, -0.56, 0.5, 2.11, 0.3), 'floor_table': (-0.89, 0, -0.59, 0.89, 0.56, 0.59), 
         'folding': (-0.94, 0.01, -0.11, 0.94, 1.68, 0.11), 'formwork': (-1.27, 0, -0.68, 1.26, 0.52, 0.66), 'generator': (-0.97, 0.02, -0.46, 0.97, 1.34, 0.46), 
         'grasses': (-0.65, -0.05, -0.57, 0.66, 0.92, 0.77), 'handrail': (-1.2, 0.87, 0, 1.2, 0.97, 0.1), 'hatch': (-0.65, 0, -0.65, 0.65, 0.57, 0.65), 
         'jars': (-0.95, 0, -0.45, 0.95, 0.87, 0.45), 'kitchen': (-0.71, 0, -0.34, 0.71, 1.08, 0.36), 'lamp_post': (-0.16, 0, -0.16, 1.11, 4.08, 0.16), 
         'lantern': (-0.19, -0.64, -0.19, 0.19, 0, 0.19), 'lathe_machine': (-1.1, 0, -0.62, 1.1, 1.6, 0.78), 'led_safe': (-0.65, -0.18, 0.01, 0.65, 0.18, 0.08), 
         'led_server': (-0.65, -0.18, 0.01, 0.65, 0.18, 0.08), 'lockers': (-0.6, 0, -0.23, 0.6, 1.8, 0.25), 'meadow': (-0.62, -0.01, -0.65, 0.63, 0.26, 0.61), 
         'medicine': (-0.72, 0, -0.25, 0.72, 1.14, 0.25), 'mixer': (-0.57, -0.01, -0.44, 0.65, 1.32, 0.48), 'pipes_bend': (-0.6, 0.13, -0.47, 0.92, 1.27, 0.49), 
         'planter': (-1.37, 0, -0.67, 1.35, 1.21, 0.53), 'planter_box': (-0.72, 0.01, -0.49, 0.74, 1.34, 0.42), 'planter_low': (-1.27, 0, -0.59, 1.29, 0.87, 0.53), 
         'pot': (-0.65, 0, -0.75, 0.7, 1.39, 0.71), 'pots': (-0.61, 0, -0.38, 0.67, 0.77, 0.31), 'queue': (-0.95, -0.4, 0.01, 0.95, 0.4, 0.08), 
         'rail': (-0.68, 0.01, -0.24, 0.68, 1.44, 0.24), 'rebar': (-0.33, -0.05, -0.33, 0.33, 1.25, 0.31), 'reception': (-1.05, 0, -0.17, 1.05, 1.4, 0.17), 
         'scaffold': (-1.27, 0, -0.57, 1.27, 2.03, 0.57), 'screen': (-1.26, 0, -0.64, 1.26, 2, 0.12), 'shelf_low': (-1, 0, -0.28, 1, 1.18, 0.28), 
         'shop_books': (-0.78, -0.24, 0.01, 0.78, 0.24, 0.12), 'shop_bread': (-0.78, -0.24, 0.01, 0.78, 0.24, 0.12), 'shop_flowers': (-0.78, -0.24, 0.01, 0.78, 0.24, 0.12), 
         'shop_glasses': (-0.78, -0.24, 0.01, 0.78, 0.24, 0.12), 'shop_paper': (-0.78, -0.24, 0.01, 0.78, 0.24, 0.12), 'shrub': (-0.61, -0.07, -0.64, 0.6, 0.89, 0.59), 
         'shrub_low': (-0.48, -0.06, -0.46, 0.47, 0.54, 0.48), 'sideboard': (-0.71, 0, -0.21, 0.71, 0.99, 0.25), 'sign_cafe': (-2.35, -0.43, -0, 2.35, 0.58, 0.2), 
         'sign_clinic': (-3.25, -0.58, -0, 3.25, 0.73, 0.2), 'sign_court': (-2.55, -0.47, -0, 2.55, 0.61, 0.2), 'sign_data': (-3.25, -0.58, -0, 3.25, 0.73, 0.2), 
         'sign_gallery': (-3.25, -0.58, -0, 3.25, 0.73, 0.2), 'sign_stand': (-0.31, -0, -0.2, 0.31, 0.9, 0.2), 'sign_works': (-3.25, -0.58, -0, 3.25, 0.73, 0.2), 
         'site_hut': (-2.41, 0, -1.16, 2.41, 2.51, 1.25), 'sofa': (-1.1, 0, -0.47, 1.1, 0.81, 0.47), 'solar': (-1.04, 0, -0.8, 1.04, 1, 0.83), 
         'steel_shelf': (-1.28, 0, -0.23, 1.28, 1.71, 0.23), 'strut': (-0.09, 0, -0.09, 0.1, 2.95, 0.09), 'switchboard': (-0.25, -0.36, 0.01, 0.25, 0.96, 0.16), 
         'tank': (-0.88, 0, -0.82, 1.35, 2.45, 0.82), 'tree_old': (-4.21, -0.1, -3.61, 4.2, 9.22, 3.5), 'tree_young': (-2, -0.11, -1.9, 1.81, 5.28, 1.93), 
         'tubes': (-1.53, 0, -0.55, 1.54, 0.71, 0.55), 'ups': (-0.53, 0, -0.54, 0.53, 0.58, 0.54), 'valve': (-0.18, 0.07, -0.48, 0.2, 0.61, 0.06), 
         'vending': (-0.55, 0, -0.36, 0.55, 1.93, 0.41), 'vitrine': (-1.28, 0, -0.25, 1.28, 1.11, 0.21), 'workbench': (-1, 0, -0.38, 1, 1.75, 0.56)}
for n, r in ROOM.items():
    INFO[n]['low'], INFO[n]['high'] = list(r[:3]), list(r[3:])
rng = random.Random(2026)
models, copies, count = {}, [], {}
taken = []             # x, z, radius, y, height of what already has its place
kept = []              # x, z, radius, y: to be left clear

# What stops a pilot when it is not the whole of what is seen: metres, w h d.
CORE = {'tree_old': (.7, 3., .7), 'tree_young': (.35, 2.4, .35), 'lamp_post': (.32, 4., .32), 'antenna': (.6, 1.2, .6), 'dish': (.6, 1.4, .5),
        'shrub': None, 'shrub_low': None, 'grasses': None, 'meadow': None, 'cone': None, 'crane': (3.4, 32., 3.4), 'rebar': (.7, .9, .7),
        'extinguisher': None, 'buckets': None, 'pots': (.9, .5, .4), 'drip': None, 'tray': None, 'pot': (.5, 1., .5), 'bollard': (.14, .9, .14),
        'folding': (1.8, 1.6, .2), 'barrow': (1., .6, .6), 'flood': (.4, 1.9, .4), 'strut': (.2, 2.9, .2), 'chair': (.42, .8, .42),
        'rug': None, 'rug2': None, 'mat': None}


class World:
    """The slabs and what never falls, to ask them things."""

    def __init__(self):
        rows = []
        for s in layout.slabs:
            u, v = np.array(s[3], float), np.array(s[4], float)
            rows.append((*s[2], *u, *v, *np.cross(u, v), *s[5], s[6] == layout.GLASS))
        for kind, c, size, turn in layout.boxes:
            a = turn[1]
            u, v, n = np.array((math.cos(a), 0, -math.sin(a))), np.array((0, 1, 0)), np.array((math.sin(a), 0, math.cos(a)))
            low = np.array(c)-u*size[0]/2-v*size[1]/2-n*size[2]/2
            rows.append((*low, *u, *v, *n, *size, False))
        self.real = len(layout.slabs)
        self.cut = np.array([[*s[12+k], 1.] if len(s) > 12+k else [0, 0, 0, 0] for s in layout.slabs for k in (0, 1)], float).reshape(-1, 2, 4)
        self.site = [s[0] for s in layout.slabs]+[None]*len(layout.boxes)
        self.first = len(rows)          # what is added later is nobody's floor
        self.cut = np.vstack([self.cut, np.zeros((len(rows)-self.real, 2, 4))])
        self.keep(np.array(rows, float))

    def keep(self, a):
        self.a = a
        self.c, self.f, self.size, self.glass = a[:, :3], a[:, 3:12].reshape(-1, 3, 3), a[:, 12:15], a[:, 15] > 0
        corners = np.stack([self.c+sum(self.f[:, k]*(self.size[:, k:k+1] if i >> k & 1 else 0) for k in range(3)) for i in range(8)])
        self.low, self.high = corners.min(0), corners.max(0)

    def add(self, s):
        self.site.append(s[0])
        u, v = np.array(s[3], float), np.array(s[4], float)
        self.cut = np.vstack([self.cut, np.zeros((1, 2, 4))])
        self.keep(np.vstack([self.a, [(*s[2], *u, *v, *np.cross(u, v), *s[5], False)]]))

    def ray(self, o, d, far=40., glass=True):
        """How far the first thing is, and which. d of length one."""
        o, d = np.array(o, float), np.array(d, float)
        end = o+d*far
        near = np.nonzero(((self.low <= np.maximum(o, end)+.01) & (self.high >= np.minimum(o, end)-.01)).all(1) & (glass | ~self.glass))[0]
        if not len(near):
            return far, -1
        p, q = np.einsum('ijk,ik->ij', self.f[near], o-self.c[near]), self.f[near] @ d
        with np.errstate(divide='ignore', invalid='ignore'):
            t = np.stack([-p/q, (self.size[near]-p)/q])
        flat = np.abs(q) < 1e-9
        out = flat & ((p < 0) | (p > self.size[near]))
        t0, t1 = np.where(flat, -1e9, t.min(0)).max(1), np.where(flat, 1e9, t.max(0)).min(1)
        ok = (t1 >= t0) & (t1 > 0) & ~out.any(1)
        at = p+q*np.maximum(t0, 0)[:, None]
        ok &= self.within(np.where(np.isfinite(at), at, 0)[None], near)[0]
        t0 = np.where(ok, np.maximum(t0, 0), far)
        k = int(t0.argmin())
        return (float(t0[k]), int(near[k])) if t0[k] < far else (far, -1)

    def solid(self, pts):
        """Is any of the points inside anything?"""
        pts = np.array(pts, float)
        near = np.nonzero(((self.low <= pts.max(0)) & (self.high >= pts.min(0))).all(1))[0]
        if not len(near):
            return False
        q = np.einsum('ijk,pik->pij', self.f[near], pts[:, None]-self.c[near][None])
        return bool((((q > 0) & (q < self.size[near])).all(2) & self.within(q, near)).any())

    def within(self, q, ids):
        """What is left of a floor whose corners were cut off. q: point, slab, axis."""
        ok = np.ones(q.shape[:2], bool)
        for k in (0, 1):
            cut = self.cut[ids, k]
            ok &= q[..., 0]*cut[:, 0]+q[..., 1]*cut[:, 1] <= cut[:, 2]+.01
        return ok


world = None


def bounds(name, scale=1.):
    i = INFO[name]
    return [v*UNIT*scale for v in i['low']], [v*UNIT*scale for v in i['high']]


def turned(yaw):
    """Of the prop's own x and z, in the world."""
    return (math.cos(yaw), -math.sin(yaw)), (math.sin(yaw), math.cos(yaw))


# Sisters of the same size: which one, says the place.
SISTERS = {'pot': ('pot', 'pot_sword', 'pot_fig'), 'lamp_pendant': ('lamp_pendant', 'lamp_pendant2', 'lamp_pendant3'), 'lamp_bay': ('lamp_bay', 'lamp_bay2', 'lamp_bay3'),
           'rack': ('rack', 'rack2', 'rack3'), 'crate': ('crate', 'crate2', 'crate3'), 'drum': ('drum', 'drum2', 'drum3'), 'sofa': ('sofa', 'sofa2', 'sofa3'), 'cafe_set': ('cafe_set', 'cafe_set2', 'cafe_set3'),
           'condenser': ('condenser', 'condenser_b', 'condenser_c'), 'condenser2': ('condenser2', 'condenser2_b', 'condenser2_c'), 'planter': ('planter', 'planter_b', 'planter_c'),
           'rug': ('rug', 'rug2', 'rug'), 'tree_young': ('tree_young', 'tree_young2', 'tree_young3'), 'shrub': ('shrub', 'shrub_b', 'shrub_c')}
TOGETHER = {'lamp_pendant': 24., 'lamp_bay': 400., 'condenser': 30., 'condenser2': 30.}      # alike within so many units: a room buys them at once


def put(name, x, y, z, yaw=0., scale=1., hold=None, pitch=0., roll=0.):
    if name not in INFO:
        raise KeyError(name)
    if name in SISTERS:
        room = TOGETHER.get(name, .7)
        name = SISTERS[name][zlib.crc32(f'{math.floor(x/room)} {math.floor(y/4)} {math.floor(z/room)}'.encode()) % 3]
    k = models.setdefault(name, len(models))
    copies.append([k, [x, y, z], yaw, pitch, roll, scale]+([hold] if hold is not None else []))
    count[name] = count.get(name, 0)+1


def box_of(name, scale=1.):
    """Its middle on the floor, half sizes and height, as it stands unturned."""
    low, high = bounds(name, scale)
    if name in CORE:
        if CORE[name] is None:
            return None
        w, h, d = (v*UNIT*scale for v in CORE[name])
        return 0., 0., w/2, d/2, h
    return (low[0]+high[0])/2, (low[2]+high[2])/2, (high[0]-low[0])/2, (high[2]-low[2])/2, high[1]


def clear(x, y, z, yaw, w, d, h, gap=0., floor=True, solid=True):
    """Room for a box there, and something under it."""
    (ax, az), (bx, bz) = turned(yaw)
    at = lambda i, j, k: (x+ax*i+bx*j, y+k, z+az*i+bz*j)
    if solid:
        if len(kept) != len(clear.kept):
            clear.kept = np.array(kept, float).reshape(-1, 4)
        k = clear.kept[np.abs(clear.kept[:, 3]-y) < 4]
        i, j = (k[:, 0]-x)*ax+(k[:, 1]-z)*az, (k[:, 0]-x)*bx+(k[:, 1]-z)*bz
        if (np.hypot(np.maximum(0, np.abs(i)-w), np.maximum(0, np.abs(j)-d)) < k[:, 2]).any():
            return False
    if world.solid([at(0, 0, .6), at(0, 0, h*.6)]):          # most of those that do not fit
        return False
    g = gap
    n, m, o = (max(2, math.ceil(2*(s+g)/1.1)+1) for s in (w, d, h/2))
    pts = [at((i/(n-1)*2-1)*(w+g), (j/(m-1)*2-1)*(d+g), .12+(h-.16)*k/(o-1)) for i in range(n) for j in range(m) for k in range(o)]
    if world.solid(pts):
        return False
    if floor and not all(world.solid([at(i*w*.92, j*d*.92, -.12)]) for i in (-1, 0, 1) for j in (-1, 0, 1)):
        return False
    return True


clear.kept = np.zeros((0, 4))


def stand(name, x, y, z, yaw=0., scale=1., stuff=STEEL, gap=0., site=None, force=False):
    """Puts it on a floor with a hidden slab behind it. Says whether it could."""
    b = box_of(name, scale)
    if b is None:
        if not force and not world.solid([(x, y-.12, z)]):
            return False
        put(name, x, y, z, yaw, scale, [x, y-.1, z] if y > .5 else None)
        return True
    cx, cz, w, d, h = b
    (ax, az), (bx, bz) = turned(yaw)
    mx, mz = x+ax*cx+bx*cz, z+az*cx+bz*cz
    if not force and not clear(mx, y, mz, yaw, w, d, h, gap):
        return False
    at = y
    if site is None:
        far, under = world.ray((mx, y+.3, mz), (0, -1, 0), 3.2)
        for a, c in ((.8, .8), (-.8, .8), (.8, -.8), (-.8, -.8)):          # what is under it may have a hole there
            far, under = (far, under) if under >= 0 else world.ray((mx+ax*w*a+bx*d*c, y+.3, mz+az*w*a+bz*d*c), (0, -1, 0), 3.2)
        site = world.site[under] if under >= 0 else None
        site = street() if site is None else site
        if under >= 0 and far > .5:          # on legs: held by the floor all the same
            y, h = y-(far-.3), h+far-.3
    s = [site, 0, (mx-ax*w-bx*d, y+.02, mz-az*w-bz*d), (ax, 0., az), (0., 1., 0.), [2*w, h-.02, 2*d], stuff, layout.CRATE, layout.CRATE, layout.CRATE, 20., 2]
    put(name, x, at, z, yaw, scale, len(layout.slabs))
    layout.slabs.append(s)
    world.add(s)
    return True


def street():
    """The site of what stands on the decks."""
    if 'own' not in street.__dict__:
        street.own = len(layout.sites)
        layout.sites.append(0.)
    return street.own


def around(x, z, reach=14., step=1.):
    yield x, z
    r = step
    while r <= reach:
        for k in range(max(6, int(6.3*r/step/1.6))):
            a = k*2*math.pi/max(6, int(6.3*r/step/1.6))+r
            yield x+math.cos(a)*r, z+math.sin(a)*r
        r += step


def group(parts, u, v, y, yaw=0., reach=14., gap=.5, stuff=STEEL, turns=True, quiet=False, indoors=False):
    """Several that belong together: (name, x, z, yaw in degrees, up) in metres
    from the middle. The whole of it goes where there is room, near u, v."""
    yaw0 = math.radians(yaw)
    boxes = []
    for part in parts:
        name, px, pz, a, up, *rest = (*part, 0) if len(part) == 4 else part
        b = box_of(name)
        if b:
            boxes.append((px*UNIT, pz*UNIT, math.radians(a), b, up*UNIT, rest))
    for quarter in (range(4) if turns else (0,)):
        yaw = yaw0+quarter*math.pi/2
        (ax, az), (bx, bz) = turned(yaw)
        for x, z in around(X(u), Z(v), reach if quarter == 0 else reach*.6):
            ok = True
            for px, pz, a, (cx, cz, w, d, h), up, rest in boxes:
                (ex, ez), (fx, fz) = turned(a)
                qx, qz = px+ex*cx+fx*cz, pz+ez*cx+fz*cz
                if indoors and world.ray((x+ax*qx+bx*qz, y+4, z+az*qx+bz*qz), (0, 1, 0), 16.)[1] < 0 or not clear(x+ax*qx+bx*qz, y, z+az*qx+bz*qz, yaw+a, w, d, h+up, gap):
                    ok = False
                    break
            if not ok:
                continue
            for part in parts:
                name, px, pz, a, up = ((*part, 0) if len(part) == 4 else part)[:5]
                qx, qz = px*UNIT, pz*UNIT
                stand(name, x+ax*qx+bx*qz, y+up*UNIT, z+az*qx+bz*qz, yaw+math.radians(a), 1., stuff, force=True)
            return True
    if not quiet:
        print('   no room for', parts[0][0], 'near', round(u), round(v), 'at', round(y, 1))
    return False


def on_wall(name, x, y, z, way, back=0., glass=False, far=30., tries=((0, 0),), tight=True, limit=None):
    """Casts a ray (way in the plan) and hangs it flat on what it finds."""
    l = math.hypot(*way)
    dx, dz = way[0]/l, way[1]/l
    low, high = bounds(name)
    for shift, lift in tries:
        o = np.array((x-dz*shift, y+lift, z+dx*shift))
        t, k = world.ray(o, (dx, 0, dz), far, True)
        if k < 0 or world.glass[k] and not glass or t < .2:
            continue
        n = world.f[k][int(np.abs(world.f[k] @ (dx, 0, dz)).argmax())]
        if abs(n[1]) > .01:
            continue
        n = n*(-1 if n @ (dx, 0, dz) > 0 else 1)
        if n @ (dx, 0, dz) > -.6:
            continue
        side = np.array((n[2], 0, -n[0]))
        p = o+np.array((dx, 0, dz))*t
        flat = True
        for i in ((low[0], 0, high[0]) if tight else (0,)):       # is the wall as large as it is?
            for j in ((low[1]+.05, high[1]-.05) if tight else (0,)):
                q = p+side*i*.96+np.array((0, j, 0))
                s, m = world.ray(q+n*1.0, -n, 1.3, True)
                flat &= m >= 0 and abs(s-1.0) < .06 and (glass or not world.glass[m])
        pts = [p+side*i*.96+np.array((0, j, 0))+n*(.15+e) for i in (low[0], 0, high[0]) for j in (low[1]+.05, high[1]-.05) for e in (0, max(0, high[2]-.2))]
        if not flat or world.solid(pts) or any(math.dist(p, q[0]) < q[1]+high[0] for q in hung):
            continue
        yaw = math.atan2(n[0], n[2])
        put(name, *(p+n*(.01+back)), yaw, 1., list(p-n*.1))
        hung.append((tuple(p), high[0]))
        return True
    return False


hung = []


def under(name, x, y, z, yaw=0., drop=0., room=None):
    """From the ceiling over that point, if there is height enough."""
    t, k = world.ray((x, y, z), (0, 1, 0), 30.)
    if k < 0 or world.glass[k]:
        return False
    low, high = bounds(name)
    (ax, az), (bx, bz) = turned(yaw)
    for i in (low[0]*.95, 0, high[0]*.95):
        for j in (low[2]*.9, high[2]*.9):
            s, m = world.ray((x+ax*i+bx*j, y, z+az*i+bz*j), (0, 1, 0), 30.)
            if abs(s-t) > .1:
                return False
    pts = [(x+ax*i+bx*j, y+t+e, z+az*i+bz*j) for i in np.linspace(low[0], high[0], 7) for j in (low[2], 0, high[2]) for e in (low[1]*.5, low[1])]
    if world.solid(pts) or any(math.dist((x, y+t, z), q[0]) < min(q[1], 2.)+min(high[0], 2.) and q[0][1] > y+t-.1 for q in hung):
        return False
    put(name, x, y+t-.005-drop, z, yaw, 1., [x, y+t+.1, z])
    hung.append(((x, y+t, z), high[0]))
    return True


# ---------------------------------------------------------------- what is there --
def keep_clear():
    for p, _ in layout.nodes:
        kept.append((p[0], p[2], 5.2, p[1]))
    for x, y, z in layout.ways:
        kept.append((x, z, 3.6, y))
    for b in layout.buildings:
        for level in sorted({k for v in b.volumes for k in (*v['levels'], v['top'])}):
            for p, q, r, s in layout.busy(b, level):
                n, m = max(1, round((r-p)/14)), max(1, round((s-q)/14))
                for i in range(n+1):
                    for j in range(m+1):
                        kept.append((X(p+(r-p)*i/n), Z(q+(s-q)*j/m), 1.6, H(level)))


    for low, axis, s, e, at in ((284, 'y', 834, 891, 831.5), (322, 'y', 803, 870, 890), (284, 'x', 708, 758, 897.5), (322, 'x', 758, 708, 911.5)):
        way = 1 if e > s else -1          # and those of the works, with both sides of their top
        for t, y in ((s-way*9, low), (e+way*9, low+38), (e-way*2, low+38)):
            for o in (-20, -10, 0, 10, 20):
                kept.append((*((X(t), Z(at+o)) if axis == 'x' else (X(at+o), Z(t))), 2., H(y)))
    for b in layout.buildings:          # all around the walls of the stairs
        for level in sorted({k for v in b.volumes for k in v['levels']}):
            for p, q, r, s in b.shafts(level):
                for i in range(21):
                    f = i/20
                    for u, v in ((p-7+(r-p+14)*f, q-7), (p-7+(r-p+14)*f, s+7), (p-7, q-7+(s-q+14)*f), (r+7, q-7+(s-q+14)*f)):
                        kept.append((X(u), Z(v), 1.1, H(level)))


# The models for each block of furniture, by what the building is.
ROOMS = {'galerias': ('vitrine', 'shelf_low', 'table_goods'), 'cafe': ('cafe_bar', 'bakery', 'cafe_set'), 'invernadero': ('sofa', 'planter_box', 'planter_low'),
         'datos': ('console', 'ups', 'cabinet_low'), 'clinica_': ('seats', 'planter_box', 'reception'), 'clinica': ('bed', 'medicine', 'desk'),
         'viviendas': ('floor_table', 'sideboard', 'kitchen'), 'taller': ('lathe_machine', 'crate', 'steel_shelf'), 'anexo': ('crate', 'pallet_goods', 'crate')}
WORN = {id(b): name for b, name in layout.WORN}


def furnish():
    for index, b, kind, x, y, z, along in layout.furniture:
        look = WORN[id(b)]
        name = ROOMS['clinica_' if b is layout.heart else look][kind]
        layout.slabs[index][11] = 2
        yaw = 0. if along else math.pi/2
        # Its front to the side with more room.
        (_, _), (fx, fz) = turned(yaw)
        if world.ray((x, y+1.2, z), (fx, 0, fz), 60.)[0] < 0:
            pass
        ahead = [world.ray((x+fx*s*2.6, y+3.2, z+fz*s*2.6), (fx*s, 0, fz*s), 60.)[0] for s in (1, -1)]
        if ahead[1] > ahead[0]:
            yaw += math.pi
        put(name, x, y, z, yaw, 1., index)


# ------------------------------------------------------------------- the roofs --
def cooling(n=1):
    out = [('chiller', i*5.0, 0, 0) for i in range(n)]
    return out+[('pipes', -4.05, .0, 0), ('valve', -4.05, 0, 0), ('cabinet', (n-1)*5.0+3.3, 0, 90)]


def ducts(n):
    """On legs, from where it comes out of the roof to its mouth."""
    l, up = 2.4, .645
    out = [('duct', (i-(n-1)/2)*l, 0, 0, up) for i in range(n)]
    out += [('duct_leg', (i-n/2)*l, 0, 0) for i in range(n+1)]
    out += [('duct_elbow', -(n*l/2+.6), 0, 180, up), ('duct_mouth', n*l/2+.37, 0, 0, up-.02)]
    return out


def condensers(n, twin=False):
    name = 'condenser2' if twin else 'condenser'
    out = [(name, (i-(n-1)/2)*1.35, 0, 0) for i in range(n)]
    return out+[('pipes', (i-(max(1, round(n*1.35/3))-1)/2)*3., -.95, 0) for i in range(max(1, round(n*1.35/3)))]


def tanks(n):
    return [('tank', i*2.3, 0, 0) for i in range(n)]


def turbines(n):
    return [('turbine', i*2.2, 0, 0) for i in range(n)]


def panels(rows, columns):
    return [('solar', i*2.25, j*2.3, 0) for i in range(columns) for j in range(rows)]


def masts():
    return [('antenna', 0, 0, 0), ('dish', 2.0, .4, 25), ('dish', 3.2, -.3, 60), ('cabinet', -1.6, 0, 0)]


def screened(n):
    return [('screen', (i-(n-1)/2)*2.4, 1.3, 180) for i in range(n)]+[('condenser2', (i-(n-1)/2)*1.5, 0, 0) for i in range(max(1, int(n*1.5)))]


def roofs():
    t = lambda h: H(h)
    plan = [
        # The galleries: a long duct that leads to the zip line, machines behind.
        (ducts(6), 540, 440, 114, 90), (condensers(4, True), 540, 610, 114, 90), (ducts(3), 485, 480, 114, 90), (cooling(1), 610, 400, 123, 90), (turbines(3), 660, 560, 123, 90),
        (tanks(2), 650, 320, 123, 0), (masts(), 600, 590, 123, 0), (screened(3), 545, 285, 114, 0), (panels(2, 3), 630, 470, 123, 0), (turbines(2), 480, 395, 114, 0),
        (ducts(3), 780, 300, 136, 0), (condensers(3), 940, 300, 136, 0), (turbines(3), 760, 615, 136, 0), (ducts(3), 930, 615, 136, 0),
        # The homes: water, aerials, and what neighbours leave up there.
        (tanks(2), 370, 860, 114, 90), (masts(), 540, 800, 114, 90), (condensers(3), 480, 745, 114, 0), (turbines(2), 440, 925, 114, 0), (panels(1, 3), 500, 975, 76, 0),
        (condensers(3), 420, 975, 76, 0), (condensers(2), 450, 1040, 38, 0), (tanks(1), 330, 1040, 38, 0),
        # The servers: all of it is cooling.
        (cooling(1), 1400, 740, 120, 0), (cooling(1), 1400, 825, 120, 0), (ducts(4), 1290, 700, 76, 0), (condensers(4, True), 1440, 890, 76, 0), (ducts(3), 1350, 960, 38, 90),
        (masts(), 1236, 720, 114, 0), (condensers(3, True), 1175, 700, 38, 90), (turbines(2), 1400, 640, 38, 0), (ducts(3), 1400, 940, 76, 90), (condensers(3), 1300, 780, 38, 0),
        (condensers(2), 1135, 440, 35, 90), (turbines(2), 1210, 400, 26, 0), (tanks(1), 1396, 400, 32, 0), (panels(3, 1), 1445, 520, 19, 0), (condensers(3), 1445, 430, 19, 90),
        # The clinic.
        (ducts(5), 700, 1240, 114, 0), (condensers(4, True), 770, 1200, 114, 0), (tanks(2), 775, 1255, 139, 0), (panels(2, 3), 690, 1300, 114, 0), (ducts(4), 900, 1290, 114, 0),
        (cooling(1), 960, 1310, 114, 90), (turbines(3), 880, 1140, 114, 0), (masts(), 825, 1365, 138, 0), (condensers(2), 1000, 1365, 138, 0), (condensers(4), 920, 1370, 114, 0),
        (screened(2), 1050, 1320, 76, 0), (turbines(1), 1100, 1245, 100, 0), (condensers(2), 1115, 1335, 76, 90),
        # The workshop: it breathes hard.
        (ducts(6), 860, 1800, 114, 0), (ducts(4), 700, 1740, 114, 0), (condensers(4, True), 930, 1690, 114, 90), (turbines(4), 860, 1850, 114, 0), (cooling(1), 940, 1880, 114, 90),
        (tanks(2), 640, 1730, 114, 0), (panels(2, 3), 780, 1700, 114, 0), (turbines(2), 990, 1740, 76, 0), (condensers(2), 990, 1680, 38, 0),
        (tanks(2), 700, 1800, 152, 0), (masts(), 600, 1900, 152, 0), (condensers(3), 700, 1910, 152, 0), (panels(1, 3), 650, 1850, 152, 0), (turbines(1), 797, 1895, 138, 0)]
    done = sum(group(parts, u, v, t(h), yaw, 13., .45) for parts, u, v, h, yaw in plan)
    for u, v, h in ((470, 560, 114), (420, 860, 114), (1460, 640, 38), (640, 1200, 114), (930, 1240, 114), (610, 1700, 114), (1340, 720, 76)):
        group([('blower', 0, 0, 0), ('cabinet', 1.9, 0, 0)], u, v, t(h), 0, 13., .5)
    for u, v, h in ((520, 640, 114), (540, 930, 114), (1000, 1290, 114), (745, 1785, 152), (1220, 650, 76), (950, 1780, 114)):
        group([('hatch', 0, 0, 0)], u, v, t(h), 0, 13., .6)
    print('roofs:', done, 'of', len(plan))
    # Loose lines of cable from one machine to the next, flat on the roof.
    for u, v, h, yaw, n in ((526, 350, 114, 90, 4), (690, 1215, 114, 0, 4), (830, 1760, 114, 0, 5), (1300, 660, 76, 0, 3), (360, 800, 114, 90, 3), (860, 1330, 114, 0, 3)):
        (ax, az), _ = turned(math.radians(yaw))
        for i in range(n):
            x, z, y = X(u)+ax*i*3*UNIT, Z(v)+az*i*3*UNIT, t(h)
            if clear(x, y, z, math.radians(yaw), 1.45*UNIT, .3, .4, 0, True, False):
                put('tray', x, y, z, math.radians(yaw), 1., [x, y-.1, z])


# ------------------------------------------------------------------ the plazas --
def row(name, a, b, n, yaw, y=0., stuff=STEEL, jitter=0., scale=.0, reach=0):
    """The same thing along a line, in units of the plan."""
    for i in range(n):
        u, v = a[0]+(b[0]-a[0])*(i/(n-1) if n > 1 else .5), a[1]+(b[1]-a[1])*(i/(n-1) if n > 1 else .5)
        for x, z in around(X(u), Z(v), reach):
            if stand(name, x, y, z, math.radians(yaw+rng.uniform(-jitter, jitter)), 1+rng.uniform(-scale, scale), stuff):
                break


def scatter(name, poly, n, y=0., scale=.05, room=.6):
    us, vs = [p[0] for p in poly], [p[1] for p in poly]
    tries = 0
    while n and tries < 600:
        tries += 1
        u, v = rng.uniform(min(us), max(us)), rng.uniform(min(vs), max(vs))
        x, z = X(u), Z(v)
        if inside(poly, u, v) and not world.solid([(x, y+.3, z), (x+room, y+.3, z), (x-room, y+.3, z), (x, y+.3, z+room), (x, y+.3, z-room)]) and \
                all(math.hypot(x-a, z-b) > c-1 for a, b, c, l in kept if abs(l-y) < 4) and stand(name, x, y, z, rng.uniform(0, 6.28), 1+rng.uniform(-scale, scale)*2):
            n -= 1


def ground(name, u, v, yaw=0., y=0.):
    put(name, X(u), y+.01, Z(v), math.radians(yaw), 1.)


def plazas():
    # North. Trees and seats at the corner; benches and lamps along the edge.
    for u, v in ((440, 318), (478, 306), (450, 350), (500, 256)):
        stand('tree_young', X(u), 0, Z(v), rng.uniform(0, 6), rng.uniform(.95, 1.1), WOOD)
    row('planter', (424, 420), (424, 620), 5, 90, stuff=CONCRETE, reach=3)
    row('bench', (446, 440), (446, 520), 3, -90, stuff=WOOD, reach=3)
    row('lamp_post', (421, 390), (421, 650), 4, 0, reach=3)
    row('lamp_post', (560, 242), (960, 242), 5, -90, reach=3)
    row('planter', (600, 243), (920, 243), 4, 0, stuff=CONCRETE, reach=3)
    row('bench_long', (466, 336), (466, 336), 1, 20, stuff=CONCRETE, reach=4)
    row('planter', (1012, 320), (1012, 600), 5, 90, stuff=CONCRETE, reach=3)
    row('bench', (640, 668), (900, 668), 4, 180, stuff=WOOD, reach=3)
    row('bin', (450, 545), (1004, 300), 2, 90, reach=4)
    stand('sign_stand', X(610), 0, Z(258), .3)
    group([('vending', 0, 0, 0), ('vending', 1.15, 0, 0), ('bin', 2.1, 0, 0)], 700, 660, 0, 180, 8, .1)
    # Inside the glass: a garden to walk through.
    for u, v in ((768, 390), (892, 390), (768, 522), (892, 522)):
        group([('tree_young', 0, 0, 0), ('planter_low', 1.6, 0, 90), ('planter_low', -1.6, 0, 90)], u, v, 0, 0, 8, .3, CONCRETE)
    row('bench_long', (800, 420), (860, 492), 2, 0, stuff=CONCRETE, reach=5)
    row('planter', (730, 350), (730, 560), 3, 90, stuff=CONCRETE, reach=4)
    scatter('pot', rect(716, 334, 940, 578), 7)
    # West: the tree, its beds, jars by the kitchen, seats under the eaves.
    stand('tree_old', X(282), 0, Z(834), .4, 1.06, WOOD)
    scatter('meadow', [(282+math.cos(i*.39)*13, 834+math.sin(i*.39)*13) for i in range(16)], 8, scale=.1, room=.1)
    for bed in (rect(160, 765, 196, 798), rect(160, 978, 196, 1018), rect(302, 962, 337, 1018)):
        scatter('meadow', bed, 7, room=.1)
        scatter('shrub', bed, 4, room=.4)
        scatter('shrub_low', bed, 4, room=.3)
    for u, v in ((178, 782), (178, 1000), (320, 990)):
        stand('tree_young', X(u), 0, Z(v), rng.uniform(0, 6), 1.05, WOOD)
    for a in range(5):
        r = 37
        stand('bench', X(282+math.cos(a*1.257+.6)*r), 0, Z(834+math.sin(a*1.257+.6)*r), math.pi/2-(a*1.257+.6), 1., WOOD)
    row('jars', (240, 772), (240, 772), 1, 0, stuff=CONCRETE, reach=6)
    row('jars', (328, 910), (328, 910), 1, 90, stuff=CONCRETE, reach=8)
    row('fence_wood', (205, 1016), (260, 1016), 3, 0, stuff=WOOD, reach=3)
    row('fence_wood', (108, 840), (108, 880), 2, 90, stuff=WOOD, reach=3)
    row('bench', (78, 840), (78, 1000), 3, 90, stuff=WOOD, reach=3)
    row('bench', (180, 734), (300, 734), 3, 0, stuff=WOOD, reach=3)
    scatter('pots', rect(330, 700, 420, 727), 4)
    row('planter', (420, 684), (600, 684), 3, 0, stuff=CONCRETE, reach=4)
    row('planter', (580, 790), (580, 980), 4, 90, stuff=CONCRETE, reach=5)
    row('lamp_post', (630, 740), (630, 1000), 3, 180, reach=4)
    # The inner court of the homes.
    group([('planter_box', 0, 0, 0), ('bench', 0, 1.3, 0), ('pot', 1.7, 0, 0)], 440, 800, 0, 0, 8, .4, CONCRETE, True, True)
    group([('floor_table', 0, 0, 0), ('jars', 2.0, 0, 0)], 505, 775, 0, 0, 10, .4, WOOD, True, True)
    group([('planter', 0, 0, 0), ('bench', 0, 1.3, 0)], 505, 850, 0, 90, 10, .4, CONCRETE, True, True)
    row('lamp_post', (212, 800), (212, 980), 2, 0, reach=5)
    scatter('pot', rect(560, 700, 640, 1030), 5)
    # East: chillers in their yard, one line of pipes to the wall.
    group([('chiller', 0, 0, 0), ('chiller', 5.3, 0, 0), ('pipes', -4.05, 0, 0), ('valve', -4.05, 0, 0)], 1190, 850, 0, 0, 8, .4)
    group([('chiller', 0, 0, 0), ('chiller', 5.3, 0, 0), ('cabinet', 8.6, 0, 0)], 1200, 960, 0, 0, 8, .4)
    group([('generator', 0, 0, 0), ('cabinet', 1.9, 0, 0), ('cabinet', 2.8, 0, 0)], 1290, 830, 0, 0, 10, .3)
    group([('drum_cable', 0, 0, 0), ('drum_cable', 1.1, 1.0, 70), ('pallet_goods', -2.2, .3, 0)], 1300, 980, 0, 0, 10, .4, WOOD)
    group([('crate', 0, 0, 0), ('crate', 1.35, .2, 0), ('pallet_goods', -1.9, 0, 0), ('drum', 2.5, .1, 0), ('drum', 2.5, -.6, 0)], 1230, 455, 0, 0, 12, .3, WOOD)
    group([('crate', 0, 0, 0), ('tubes', 0, 2.0, 0)], 1330, 590, 0, 0, 12, .3, WOOD)
    group([('site_hut', 0, 0, 0), ('drum', 3.0, .3, 0)], 1330, 455, 0, 0, 14, .5)
    group([('steel_shelf', 0, 0, 0), ('crate', 2.1, .1, 4), ('pallet_goods', -2.4, .1, 0)], 1230, 580, 0, 0, 12, .4)
    group([('pallet_goods', 0, 0, 0), ('pallet', 1.7, .1, 8), ('drum_cable', -1.7, 0, 0)], 1290, 500, 0, 90, 12, .5, WOOD)
    row('bollard', (1168, 446), (1168, 610), 6, 0, reach=2)
    row('lamp_post', (1130, 700), (1130, 960), 3, 0, reach=4)
    row('lamp_post', (1366, 460), (1366, 600), 2, 180, reach=4)
    row('planter', (1126, 660), (1126, 660), 1, 90, stuff=CONCRETE, reach=6)
    scatter('cone', rect(1190, 440, 1370, 620), 6)
    # The clinic: planters to the door, seats facing the void.
    row('planter', (650, 1130), (650, 1160), 1, 0, stuff=CONCRETE, reach=5)
    row('planter', (760, 1132), (780, 1160), 2, 0, stuff=CONCRETE, reach=5)
    row('planter', (960, 1132), (1200, 1132), 4, 0, stuff=CONCRETE, reach=5)
    row('hedge', (590, 1284), (590, 1284), 1, 90, stuff=WOOD, reach=5)
    scatter('shrub', rect(590, 1264, 611, 1288), 4, room=.3)
    scatter('meadow', rect(590, 1264, 611, 1288), 5, room=.1)
    row('bench', (960, 1150), (960, 1230), 2, -90, stuff=WOOD, reach=4)
    row('bench', (1180, 1210), (1080, 1210), 2, 180, stuff=WOOD, reach=5)
    for u, v in ((1220, 1160), (1190, 1240), (560, 1230), (1160, 1290)):
        for x, z in around(X(u), Z(v), 6):
            if stand('tree_young', x, 0, z, rng.uniform(0, 6), rng.uniform(.95, 1.1), WOOD, .4):
                break
    row('lamp_post', (600, 1160), (1250, 1140), 5, 90, reach=5)
    row('bin', (945, 1170), (700, 1140), 2, 0, reach=6)
    # South: the wide bridge and the café's terrace.
    row('planter', (698, 1430), (698, 1630), 4, 90, stuff=CONCRETE, reach=3)
    row('planter', (804, 1450), (804, 1610), 3, 90, stuff=CONCRETE, reach=3)
    row('lamp_post', (697, 1455), (697, 1600), 3, 0, reach=3)
    row('bench', (802, 1480), (802, 1580), 2, -90, stuff=WOOD, reach=3)
    group([('cafe_set', 0, 0, 0), ('cafe_set', 0, 2.2, 0), ('cafe_set', 2.4, 1.1, 90)], 980, 1880, 0, 0, 10, .3, WOOD)
    row('planter', (1008, 1820), (1008, 1880), 2, 90, stuff=CONCRETE, reach=4)
    scatter('pot', rect(966, 1800, 1016, 1890), 3)
    # Paint: where the ways go.
    for name, u, v, yaw in (('paint_arrow', 751, 1500, 90), ('paint_arrow', 751, 1580, -90), ('paint_works', 751, 1625, 0), ('paint_stairs', 1000, 660, 90), ('paint_ring', 1160, 520, 0),
                            ('paint_hazard', 1106, 655, 90), ('paint_exit', 1140, 660, 90), ('paint_info', 730, 1148, 0), ('paint_cross', 1085, 1171, 0), ('paint_hazard', 1243, 1052, 0),
                            ('paint_hazard', 614, 1028, 0)):
        ground(name, u, v, yaw)


# ------------------------------------------------------------------- the works --
def works():
    y0, y1, y2 = H(layout.BASE), H(322), H(360)
    # What is left of each column, with its bars out.
    for s in list(layout.slabs[:world.real]):
        if s[0] == layout.summit.site and abs(s[5][0]-2) < .01 and abs(s[5][2]-2) < .01:
            x, y, z = s[2][0]+1, s[2][1]+s[5][1], s[2][2]+1
            if world.ray((x, y+.05, z), (0, 1, 0), 12.)[1] < 0 and y > y0+5:
                put('rebar', x, y, z, rng.choice((0, 1.571)), 1., [x, y-.3, z])
    placed = False
    for u, v in ((800, 850), (720, 820), (780, 870), (1050, 1050), (930, 1050), (700, 960), (960, 720)):
        for x, z in around(X(u), Z(v), 12):
            if not placed and clear(x, y0, z, 0, 3.8, 3.8, 90, .3):
                # On its own foundation: it does not fall.
                _, _, w, d, h = box_of('crane')
                put('crane', x, y0, z)
                layout.boxes.append(['wall', (x, y0+h/2, z), (2*w, h, 2*d), (0, 0, 0)])
                world.add([None, 0, (x-w, y0, z-d), (1, 0, 0), (0, 1, 0), (2*w, h, 2*d), STEEL])
                placed = True
    print('crane:', placed)
    G = group
    G([('site_hut', 0, 0, 0)], 990, 1050, y0, 0, 20, .8)
    G([('generator', 0, 0, 0), ('drum', 1.6, .1, 0), ('drum', 1.6, -.6, 0)], 1050, 920, y0, 0, 16, .4)
    G([('mixer', 0, 0, 20), ('cement', 1.9, .2, 0), ('barrow', .4, 1.7, 30), ('buckets', -1.1, .6, 0)], 700, 980, y0, 0, 16, .4)
    G([('formwork', 0, 0, 0), ('tubes', 0, 2.1, 0)], 780, 720, y0, 0, 16, .4, WOOD)
    G([('cement', 0, 0, 0), ('cement', 1.6, .1, 6), ('pallet', 3.2, 0, 0)], 960, 830, y0, 0, 16, .4)
    G([('formwork', 0, 0, 0), ('crate', 2.3, .2, 0)], 820, 960, y0, 90, 16, .4, WOOD)
    G([('drum_cable', 0, 0, 0), ('drum_cable', 1.0, 1.2, 40)], 1060, 1000, y0, 0, 16, .4, WOOD)
    G([('scaffold', -1.25, 0, 0), ('scaffold', 1.25, 0, 0)], 760, 960, y0, 0, 16, .4)
    G([('scaffold', -1.25, 0, 0), ('scaffold', 1.25, 0, 0)], 980, 790, y0, 90, 16, .4)
    G([('flood', 0, 0, 0)], 860, 990, y0, 0, 12, .4)
    G([('flood', 0, 0, 0)], 700, 710, y0, 40, 12, .4)
    G([('cement', 0, 0, 0), ('barrow', 1.9, .3, 0)], 780, 960, y1, 0, 16, .4)
    G([('formwork', 0, 0, 0)], 1040, 930, y1, 90, 16, .4, WOOD)
    G([('tubes', 0, 0, 0)], 930, 1040, y1, 0, 16, .4)
    G([('scaffold', 0, 0, 0)], 1050, 1060, y1, 0, 16, .4)
    G([('drum_cable', 0, 0, 0), ('buckets', 1.2, .2, 0)], 960, 710, y1, 0, 16, .4, WOOD)
    G([('cement', 0, 0, 0), ('mixer', 2.0, 0, 0)], 830, 980, y2, 0, 16, .4)
    G([('flood', 0, 0, 0)], 680, 930, y2, 120, 14, .4)
    G([('scaffold', -1.25, 0, 0), ('scaffold', 1.25, 0, 0), ('buckets', 0, 1.1, 0)], 800, 1000, y2, 90, 20, .4)
    G([('tubes', 0, 0, 0), ('crate', 0, 1.6, 0)], 760, 940, y2, 90, 20, .4)
    G([('cement', 0, 0, 0), ('drum_cable', 1.7, 0, 0), ('barrow', .5, 1.6, 40)], 860, 1040, y2, 0, 20, .4, WOOD)
    G([('generator', 0, 0, 0), ('formwork', 0, 1.6, 0)], 1040, 1000, y1, 0, 18, .4)
    G([('scaffold', 0, 0, 0), ('cement', 0, 1.6, 0)], 700, 880, y1, 0, 18, .4)
    G([('formwork', 0, 0, 0)], 700, 980, y2, 0, 16, .4, WOOD)
    scenes = ([('cement', 0, 0, 0), ('buckets', 1.4, .2, 0), ('barrow', .3, 1.6, 25)], [('formwork', 0, 0, 0), ('crate', 2.3, .2, 0), ('cone', 1.3, 1.3, 0)], [('tubes', 0, 0, 0), ('pallet', 0, 1.5, 4)],
              [('drum_cable', 0, 0, 0), ('drum', 1.4, .1, 0), ('drum', 1.4, -.6, 0)], [('scaffold', 0, 0, 0), ('cement', 0, 1.6, 0)], [('flood', 0, 0, 0), ('mixer', 1.5, .2, 20), ('cement', 3.1, 0, 0)],
              [('pallet_goods', 0, 0, 0), ('crate', 1.7, .1, 6)], [('flood', 0, 0, 0), ('workbench', 1.6, 0, 0), ('buckets', 1.6, 1.1, 0)])
    n = seen = 0
    for y in (y0, y1):
        for u in range(690, 1090, 62):
            for v in range(720, 1090, 62):
                seen += 1
                if sum(1 for c in copies if abs(c[1][1]-y) < .5 and math.hypot(c[1][0]-X(u), c[1][2]-Z(v)) < 6.5) > 1 or world.ray((X(u), y+1, Z(v)), (0, 1, 0), 20.)[1] < 0:
                    continue
                n += any(G(scenes[(seen*5+k) % len(scenes)], u, v, y, 90*(seen % 2), 6., .6, STEEL, True, True) for k in range(3))
    print('scenes of the works:', n, 'of', seen)
    # Struts under the slabs, in twos and threes beside the beams.
    n = 0
    for y, h in ((y0, 9.5), (y1, 9.5)):
        for _ in range(500):
            u, v = rng.uniform(650, 1090), rng.uniform(690, 1092)
            x, z = X(u), Z(v)
            t, k = world.ray((x, y+1, z), (0, 1, 0), 20.)
            if k < 0 or not 4.5 < t+1 < 9.2 or n > 44:
                continue
            s = (t+1)/(2.95*UNIT)
            if .8 < s < 1.5 and stand('strut', x, y, z, rng.uniform(0, 6), s, STEEL, .6):
                n += 1
    # Working lights under the slabs.
    n = 0
    for y in (y0, y1):
        for u in range(672, 1090, 58):
            for v in range(706, 1090, 52):
                n += any(under('lamp_line' if (u+v) % 3 else 'lamp_bay', X(u)+e, y+3.6, Z(v)+f, (u//58 % 2)*math.pi/2) for e, f in ((0, 0), (3, 0), (0, 3), (-3, -3)))
    print('lights of the works:', n)
    # Barriers at the edges that lead nowhere.
    for y, polys in ((y0, [layout.footprint]), (y1, [layout.pairs(p) for p in layout.FLOORS[322]]), (y2, [layout.pairs(p) for p in layout.FLOORS[360]])):
        for poly in polys:
            for p, q in zip(poly, poly[1:]+poly[:1]):
                l = math.dist(p, q)
                d = (q[0]-p[0])/l, (q[1]-p[1])/l
                n_ = (-d[1], d[0])
                if not inside(poly, (p[0]+q[0])/2+n_[0]*5, (p[1]+q[1])/2+n_[1]*5):
                    n_ = (-n_[0], -n_[1])
                k = int(l/21)
                for i in range(k):
                    if (i*7+int(p[0]+p[1])) % 9 in (0, 1, 2, 5):
                        u, v = p[0]+d[0]*(i+.5)*l/k+n_[0]*3, p[1]+d[1]*(i+.5)*l/k+n_[1]*3
                        if y == y0 or world.ray((X(u), y+1, Z(v)), (0, -1, 0), 2.)[1] >= 0:
                            stand('debris_net' if (i+k) % 3 == 0 else 'fence', X(u), y, Z(v), -math.atan2(d[1], d[0]), 1., STEEL)
    scatter('cone', layout.footprint, 8, y0)
    for u, v, yaw in ((840, 780, 0), (900, 1040, 90), (670, 900, 0)):
        put('paint_hazard', X(u), y0+.01, Z(v), math.radians(yaw), 1.)


# -------------------------------------------------------- the fronts, the rooms --
def fronts():
    """Names on the outer walls, with the light of a shop over a door."""
    slide = [(s, l) for l in (0, 1., -1., 2.) for k in range(24) for s in ((k*1.5, -k*1.5) if k else (0,))]
    for name, u, v, h, way in (('sign_gallery', 440, 460, 60, (1, 0)), ('sign_gallery', 590, 250, 100, (0, 1)), ('sign_court', 560, 700, 62, (0, 1)), ('sign_court', 330, 850, 98, (1, 0)),
                               ('sign_data', 1230, 610, 66, (0, 1)), ('sign_clinic', 700, 1160, 62, (0, 1)), ('sign_clinic', 860, 1410, 100, (0, -1)),
                               ('sign_works', 780, 1640, 62, (0, 1)), ('sign_works', 1000, 1840, 66, (-1, 0)), ('sign_cafe', 560, 1850, 100, (1, 0))):
        if not on_wall(name, X(u), H(h), Z(v), way, tries=slide):
            print('   no wall for', name, u, v)
    for name, u, v, way in (('shop_books', 440, 420, (1, 0)), ('shop_bread', 440, 520, (1, 0)), ('shop_glasses', 640, 250, (0, 1)), ('shop_paper', 560, 250, (0, 1)), ('shop_flowers', 600, 660, (0, -1))):
        on_wall(name, X(u), 6.6, Z(v), way, tries=slide)
    for name, u, v, way in (('poster_a', 440, 400, (1, 0)), ('poster_b', 440, 560, (1, 0)), ('poster_c', 620, 250, (0, 1)), ('poster_a', 700, 1160, (0, 1)), ('poster_c', 680, 1640, (0, 1)),
                            ('poster_b', 560, 700, (0, 1)), ('label_keep', 1140, 700, (1, 0)), ('label_volt', 1140, 780, (1, 0)), ('switchboard', 1300, 820, (0, -1)), ('switchboard', 1140, 760, (1, 0))):
        on_wall(name, X(u), 3.4, Z(v), way, tries=slide[:60])


# What each kind of place hangs on its walls (height in units), and from its
# ceilings; how many of a hundred spots get one.
WALLS = {'galerias': (('poster_a', 3.6), ('poster_c', 3.6), ('extinguisher', .1), ('poster_b', 3.6), ('clock', 6.)), 'cafe': (('poster_b', 3.8), ('notices', 4.), ('clock', 6.), ('extinguisher', .1)),
         'invernadero': (('poster_c', 3.6), ('extinguisher', .1), ('poster_a', 3.6)), 'datos': (('switchboard', 3.4), ('label_volt', 4.), ('extinguisher', .1), ('label_keep', 4.2)),
         'clinica': (('poster_b', 3.8), ('notices', 4.), ('handrail', .0), ('poster_c', 3.6), ('extinguisher', .1), ('clock', 6.2), ('handrail', .0)), 'viviendas': (('clock', 6.), ('notices', 4.), ('poster_b', 3.8), ('extinguisher', .1)),
         'hanok': (('poster_c', 3.8), ('notices', 4.), ('clock', 6.), ('extinguisher', .1), ('poster_b', 3.8)),
         'taller': (('notices', 4.), ('switchboard', 3.4), ('extinguisher', .1), ('label_safety', 5.6), ('clock', 6.2)), 'anexo': (('label_safety', 5.4), ('extinguisher', .1), ('switchboard', 3.4))}
CEILINGS = {'galerias': (('hang_exit', 'hang_info', 'hang_stairs', 'hang_rest'), 14), 'cafe': (('lamp_pendant',), 90), 'invernadero': (('hang_info', 'hang_exit'), 20), 'datos': (('tray_', 'lamp_line', 'tray_', 'ceiling_duct'), 90),
            'clinica': (('hang_wait', 'hang_exit', 'hang_info', 'hang_rest'), 16), 'viviendas': (('lamp_pendant',), 60), 'hanok': (('lantern',), 80), 'taller': (('lamp_bay', 'ceiling_duct', 'sprinklers', 'lamp_bay'), 95),
            'anexo': (('ceiling_duct', 'lamp_line', 'sprinklers'), 90)}
# What stands against the walls, with its back to them.
SIDES = {'galerias': (('rail', 1.), ('vending', 1.), ('pot', 1.), ('sideboard', 1.), ('bin', .9), ('shelf_low', 1.)), 'cafe': (('pot', .9), ('sideboard', 1.), ('chair', .8), ('bin', .9)),
         'invernadero': (('pot', .9), ('planter_box', 1.), ('bench_long', 1.)), 'hanok': (('sideboard', 1.), ('pots', .9), ('pot', 1.), ('jars', .8)), 'datos': (('rack', 1.), ('rack', 1.), ('cabinet', .8)),
         'clinica': (('lockers', .8), ('pot', .8), ('folding', .9), ('seats', 1.), ('drip', .7), ('medicine', 1.), ('bin', .9)), 'viviendas': (('pot', .9), ('sideboard', 1.), ('chair', .7), ('kitchen', 1.), ('lockers', .8)), 'taller': (('workbench', 1.), ('drill', .9), ('lockers', .8), ('drum', .8)),
         'anexo': (('drum', .8), ('pallet_goods', 1.), ('drum_cable', 1.))}


def against(name, x, y, z, way, stuff=STEEL):
    """Back to the wall that is that way, if it fits there."""
    dx, dz = way
    t, k = world.ray((x, y+1.2, z), (dx, 0, dz), 26.)
    if k < 0 or world.glass[k]:
        return False
    low, high = bounds(name)
    b = box_of(name)
    back = -(b[1]-b[3]) if b else -low[2]
    x, z = x+dx*(t-back-.12), z+dz*(t-back-.12)
    if world.ray((x, y+4, z), (0, 1, 0), 16.)[1] < 0:          # through a door to the open
        return False
    return stand(name, x, y, z, math.atan2(-dx, -dz), 1., stuff, .06)


def rooms():
    done = dict(walls=0, ceilings=0, sides=0)
    for b, look in layout.WORN:
        if look not in WALLS:
            continue
        for level in sorted({k for v in b.volumes for k in v['levels'] if not v['open'] and not v['solid']}):
            y = H(level)
            polys = [v['poly'] for v in b.volumes if level in v['levels'] and not v['open'] and not v['solid']]
            xs, zs = b.lines()
            # The middle of every bay, and of what is left at the sides.
            spots = [((p+q)/2, (r+s)/2) for p, q in zip(xs, xs[1:]) for r, s in zip(zs, zs[1:]) if any(inside(o, (p+q)/2, (r+s)/2) for o in polys)]
            for n, (u, v) in enumerate(spots):
                x, z = X(u), Z(v)
                if world.ray((x, y+1, z), (0, -1, 0), 2.)[1] < 0:
                    continue          # over a double height
                k = n+int(level)//38*3+b.site
                things, often = CEILINGS[look]
                for i, j in ((-.22, -.2), (.22, .2), (-.22, .2), (.22, -.2)) if often > 40 else ((0, 0),):
                    if rng.random()*100 > often:
                        continue
                    k += 1
                    name = things[k % len(things)]
                    if name == 'tray_':       # hung a little below the ceiling
                        t, m = world.ray((x+i*20, y+4, z+j*20), (0, 1, 0), 12.)
                        if m >= 0 and not world.glass[m] and t > 3 and not world.solid([(x+i*20+e, y+4+t-.8, z+j*20) for e in (-3, -1.5, 0, 1.5, 3)]):
                            put('tray', x+i*20, y+4+t-.8, z+j*20, 0., 1., [x+i*20, y+4+t+.1, z+j*20])
                            done['ceilings'] += 1
                        continue
                    if any(under(name, x+i*20+e, y+4, z+j*20+f, 0. if k % 2 or often > 40 else math.pi/2) for e, f in ((0, 0), (1.5, 0), (0, 1.5), (-1.5, 0), (0, -1.5))):
                        done['ceilings'] += 1
                for q, way in enumerate(((1, 0), (0, 1), (-1, 0), (0, -1))):
                    name, h = WALLS[look][(k+q*2) % len(WALLS[look])]
                    if (k+q) % 3 != 1 and on_wall(name, x+rng.uniform(-2, 2), y+h+(1.3 if name in ('extinguisher', 'handrail') else 0), z+rng.uniform(-2, 2), way, far=26.,
                                                  tries=[(e, 0) for e in (0, 2, -2, 4, -4, 6, -6, 8, -8)]):
                        if name in ('extinguisher', 'handrail'):
                            copies[-1][1][1] -= 1.3
                        done['walls'] += 1
                    thing, chance = SIDES[look][(k+q) % len(SIDES[look])]
                    if rng.random() > chance*.92:
                        continue
                    e = rng.uniform(-6, 6)
                    sx, sz = x+way[1]*e, z+way[0]*e
                    repeat = 6 if thing == 'rack' else 2 if thing in ('drum', 'workbench') else 1
                    for i in range(repeat):
                        step = i*(.6 if thing == 'rack' else .75 if thing == 'drum' else 2.2)*UNIT
                        done['sides'] += against(thing, sx+way[1]*step, y, sz+way[0]*step, way, WOOD if thing in ('rail', 'pot', 'workbench', 'chair', 'sideboard', 'shelf_low') else STEEL)
    print('rooms:', done)
    # The clinic's board and the directories of the galleries.
    on_wall('queue', X(870), 6.4, Z(1330), (0, -1), tries=[(e, 0) for e in range(-16, 17, 2)])
    for u, v in ((585, 290), (720, 300), (850, 300)):
        group([('directory', 0, 0, 0)], u, v, 0, 0, 8, .6)
    # The crane of the workshop, over its three storeys.
    x, z = X(855), Z(1800)
    t, k = world.ray((x, 20, z), (0, 1, 0), 20.)
    print('hall of the works, ceiling at', round(20+t, 1))
    for y in (H(114)-6.6, H(114)-7.2):
        if not world.solid([(x+e, y+f, z+g) for e in np.linspace(-17, 17, 24) for f in (0, 1.2) for g in (-1.5, 1.5)]):
            put('bridge_crane', x, y, z, 0., .98, [x, H(114)-.3, z])
            print('bridge crane at', y)
            break
    on_wall('led_safe', x, 15, z, (1, 0), tries=[(e, f) for f in (0, 4, -4) for e in range(-14, 15, 2)])
    on_wall('led_server', X(1400), 6.8, Z(700), (0, -1), tries=[(e, 0) for e in range(-14, 15, 2)])


# What fills the middle of a bay that has nothing yet, by turns. Nothing here
# reaches the eyes of a pilot: the rooms have to feel wide. What is tall stands
# against the walls.
LOW = 1.25
MIDDLES = {
    'galerias': ([('table_goods', 0, 0, 0), ('table_goods', 2.4, 0, 0), ('rail', 1.2, 1.5, 0)], [('rug', 0, .9, 0), ('sofa', 0, 0, 0), ('floor_table', 0, 1.35, 0), ('pot', 1.7, 0, 0)],
                 [('shelf_low', 0, 0, 0), ('shelf_low', 0, 1.7, 180), ('pot', 1.7, 0, 0)], [('vitrine', 0, 0, 0), ('vitrine', 2.6, 0, 0)], [('table_goods', 0, 0, 0), ('pot', 1.6, 0, 0)], [('vitrine', 0, 0, 0)]),
    'invernadero': ([('rug', 0, .9, 0), ('sofa', 0, 0, 0), ('floor_table', 0, 1.35, 0), ('pot', 1.7, 0, 0)], [('planter_low', 0, 0, 0), ('bench_long', 0, 1.3, 0), ('pot', 1.8, .4, 0)], [('sofa', 0, 0, 0), ('pot', 1.7, 0, 0)]),
    'cafe': ([('cafe_set', 0, 0, 0), ('cafe_set', 2.3, .3, 90), ('pot', 1.1, 1.6, 0)], [('cafe_set', 0, 0, 0), ('cafe_set', 0, 2.3, 90)], [('rug', 0, .7, 0), ('sofa', 0, 0, 0), ('floor_table', 0, 1.35, 0)], [('cafe_set', 0, 0, 0), ('pot', 1.6, 0, 0)],
             [('sideboard', 0, 0, 0), ('pot', 1.5, 0, 0)]),
    'hanok': ([('rug', 0, 0, 0), ('floor_table', 0, 0, 0), ('pot', 1.7, .6, 0)], [('floor_table', 0, 0, 0), ('pots', 1.7, 0, 0)], [('floor_table', 0, 0, 0)]),
    'viviendas': ([('rug', 0, .9, 0), ('sofa', 0, 0, 0), ('floor_table', 0, 1.35, 0), ('pot', 1.7, 0, 0)], [('rug', 0, 0, 90), ('bed', 0, 0, 0), ('sideboard', 2.0, 0, 0)], [('rug', 0, 0, 0), ('floor_table', 0, 0, 0), ('pot', 1.6, 0, 0)],
                  [('desk', 0, 0, 0), ('chair', 0, 1.1, 180), ('pot', 1.4, 0, 0)], [('floor_table', 0, 0, 0)]),
    'datos': ([('ups', 0, 0, 0), ('ups', 1.6, 0, 0)], [('console', 0, 0, 0), ('bin', 1.9, .1, 0)], [('cabinet_low', 0, 0, 0), ('cabinet_low', 0, .5, 180)], [('desk', 0, 0, 0), ('chair', 0, 1.1, 180), ('desk', 1.9, 0, 0), ('chair', 1.9, 1.1, 165)]),
    'clinica': ([('seats', 0, 0, 0), ('seats', 0, -1.1, 180), ('pot', 1.9, -.5, 0)], [('bed', 0, 0, 0), ('drip', .9, -.6, 0), ('medicine', 1.9, 0, 0)], [('desk', 0, 0, 0), ('chair', 0, 1.1, 180), ('pot', 1.5, 0, 0)],
                [('bed', 0, 0, 0), ('drip', .9, -.6, 0), ('bed', 2.2, 0, 0), ('drip', 3.1, -.6, 0)], [('medicine', 0, 0, 0)]),
    'taller': ([('pallet_goods', 0, 0, 0), ('drum', 1.6, 0, 0), ('drum', 1.6, .75, 0), ('buckets', -1.5, .3, 0)], [('crate', 0, 0, 0), ('crate', 1.4, .1, 5), ('pallet', .6, 1.6, 0)], [('pallet_goods', 0, 0, 0), ('barrow', .5, 1.8, 30)],
               [('drum_cable', 0, 0, 0), ('crate', 1.6, 0, 8)]),
    'anexo': ([('crate', 0, 0, 0), ('drum', 1.4, 0, 0), ('buckets', -1.3, .2, 0)], [('pallet_goods', 0, 0, 0), ('drum_cable', 1.7, 0, 0)], [('crate', 0, 0, 0), ('drum', 0, 1.4, 0)])}
assert all(p[0] in ('drip', 'pot', 'rail') or INFO[p[0]]['high'][1] < LOW for kinds in MIDDLES.values() for k in kinds for p in k)


def middles():
    done = seen = 0
    for b, look in layout.WORN:
        if look not in MIDDLES:
            continue
        for level in sorted({k for v in b.volumes for k in v['levels'] if not v['open'] and not v['solid']}):
            y = H(level)
            polys = [v['poly'] for v in b.volumes if level in v['levels'] and not v['open'] and not v['solid']]
            xs, zs = b.lines()
            for p, q in zip(xs, xs[1:]):
                for r, s in zip(zs, zs[1:]):
                    u, v = (p+q)/2, (r+s)/2
                    if q-p < 26 or s-r < 26 or not any(inside(o, u, v) for o in polys) or world.ray((X(u), y+1, Z(v)), (0, -1, 0), 2.)[1] < 0 or \
                            world.ray((X(u), y+4, Z(v)), (0, 1, 0), 16.)[1] < 0:          # no floor, or no roof
                        continue
                    near = sum(1 for c in copies if abs(c[1][1]-y) < .5 and math.hypot(c[1][0]-X(u), c[1][2]-Z(v)) < 7.5)
                    seen += 1
                    if near > 2:
                        continue
                    kinds = MIDDLES[look]
                    for k in range(len(kinds)):
                        if group(kinds[(seen+k) % len(kinds)], u, v, y, 0 if (q-p) >= (s-r) else 90, 6., .5, WOOD if look in ('galerias', 'cafe', 'viviendas', 'hanok') else STEEL, True, True, True):
                            done += 1
                            break
    print('middles:', done, 'of', seen, 'bays')
    # The walls around the stairs are in every view: they get the most.
    n = 0
    for b, look in layout.WORN:
        if look not in WALLS:
            continue
        for level in sorted({k for v in b.volumes for k in v['levels'] if not v['open'] and not v['solid']}):
            for p, q, r, s in b.shafts(level):
                for u, v, way, wide in (((p+r)/2, q-16, (0, 1), r-p), ((p+r)/2, s+16, (0, -1), r-p), (p-16, (q+s)/2, (1, 0), s-q), (r+16, (q+s)/2, (-1, 0), s-q)):
                    if world.ray((X(u), H(level)+4, Z(v)), (0, 1, 0), 16.)[1] < 0:
                        continue
                    for part in (-.28, .28) if wide > 40 else (0,):
                        name, h = WALLS[look][n % len(WALLS[look])]
                        n += 1
                        if name not in ('extinguisher', 'handrail', 'clock'):
                            on_wall(name, X(u+part*wide*abs(way[1])), H(level)+h, Z(v+part*wide*abs(way[0])), way, far=6., tries=[(e, 0) for e in (0, 1.5, -1.5, 3, -3)])


def mats():
    """Inside every way in from the open: where a line along the outer walls finds a gap."""
    n = 0
    for b, look in layout.WORN:
        if look in ('obra', 'casetas'):
            continue
        for v in b.volumes:
            if 0 not in v['levels'] or v['open'] or v['solid']:
                continue
            for p, q in zip(v['poly'], v['poly'][1:]+v['poly'][:1]):
                a, c = (X(p[0]), Z(p[1])), (X(q[0]), Z(q[1]))
                l = math.dist(a, c)
                if l < 4:
                    continue
                dx, dz = (c[0]-a[0])/l, (c[1]-a[1])/l
                nx, nz = -dz, dx
                if not inside(v['poly'], (p[0]+q[0])/2+nx*3, (p[1]+q[1])/2+nz*3):
                    nx, nz = -nx, -nz
                gap = None
                for k in range(int(l/.4)+1):
                    x, z = a[0]+dx*k*.4, a[1]+dz*k*.4
                    free = k < int(l/.4) and all(world.ray((x+nx*2.2, y, z+nz*2.2), (-nx, 0, -nz), 5.)[1] < 0 for y in (.6, 3.))
                    if free and gap is None:
                        gap = k
                    if not free and gap is not None:
                        wide, m = (k-gap)*.4, (k+gap-1)*.2
                        gap = None
                        x, z = a[0]+dx*m+nx*2.1, a[1]+dz*m+nz*2.1
                        if 2.4 < wide < 9 and world.solid([(x, -.12, z)]) and world.ray((x, 3, z), (0, 1, 0), 16.)[1] >= 0:
                            put('mat', x, .012, z, math.atan2(nx, nz), 1., [x, -.1, z])
                            n += 1
    print('mats:', n)


def eaves():
    """Lanterns under the galleries of the court, and nets of light on the bridge."""
    n = 0
    for b in layout.buildings:
        if b.tone != layout.HANOK:
            continue
        for v in b.volumes:
            us, vs = [p[0] for p in v['poly']], [p[1] for p in v['poly']]
            u = min(us)+14
            while u < max(us):
                w = min(vs)+14
                while w < max(vs):
                    if inside(v['poly'], u, w):
                        n += under('lantern', X(u), 4, Z(w))
                    w += 34
                u += 34
    print('lanterns:', n)


def dress():
    global world
    world = World()
    keep_clear()
    routes.starts(world, sys.modules[__name__])
    routes.machines(world, sys.modules[__name__])
    furnish()
    roofs()
    works()
    plazas()
    fronts()
    rooms()
    middles()
    mats()
    eaves()
    routes.places(world, sys.modules[__name__])


if __name__ == '__main__':
    out = Path(sys.argv[1])
    sys.modules['dress'] = sys.modules[__name__]
    layout.bake(out, dress, lambda: routes.bake(world, sys.modules[__name__]))
    names = sorted(models, key=models.get)
    clean = lambda o: [clean(v) for v in o] if isinstance(o, (list, tuple)) else round(float(o), 4) if isinstance(o, (float, np.floating)) else o
    flat = {'meadow', 'mat', 'rug', 'rug2'} | {n for n in names if n.startswith('paint_')}
    (out/'props.json').write_text(json.dumps(dict(models=[dict(name=n, levels=len(INFO[n]['triangles']), shade=n not in flat) for n in names]), separators=(',', ':'))[:-1] +
                                  ',\n"copies":[\n'+',\n'.join(json.dumps(clean(c), separators=(',', ':')) for c in copies)+'\n]}\n')
    print(len(copies), 'props of', len(names), 'kinds;', len(layout.slabs), 'slabs')
    print(', '.join(f'{k} {v}' for k, v in sorted(count.items(), key=lambda e: -e[1])))
