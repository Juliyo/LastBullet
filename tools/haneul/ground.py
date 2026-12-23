"""What never falls in Haneul: the decks, the shafts, the zip lines and the city.

blender -b --factory-startup --python-exit-code 1 --python tools/haneul/ground.py -- FOLDER

The outlines come from tools/azoteas_layout.py, the same that the collisions
are made of; here they only get their floors, their edges and their walls.
Everything is in the game's units.
"""
import math
import random
import sys
from pathlib import Path
import bpy
from mathutils.geometry import delaunay_2d_cdt
sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1])]
import kit
from kit import Prop, Vector, X, Y, turn, facing
from materials import LOOKS
import azoteas_layout as layout
from azoteas_layout import rect, inside

OUT = Path(sys.argv[-1])
layout.SCALE = .25
STREET = -62.
# Accent of each zone: north, west, east, clinic, south, works.
NORTH, WEST, EAST, CLINIC, SOUTH, WORKS = '1c9fb2', 'b4543c', 'd8a312', '1560a0', 'd4552a', 'dcae12'


def octagon(x, y, r, n=16):
    return [(x+math.cos(i*2*math.pi/n)*r, y+math.sin(i*2*math.pi/n)*r) for i in range(n)]


def inset(poly, d):
    """The same outline, d units further in (outwards if negative)."""
    n, out = len(poly), []
    area = sum(p[0]*q[1]-q[0]*p[1] for p, q in zip(poly, poly[1:]+poly[:1]))
    s = 1 if area > 0 else -1
    for i in range(n):
        a, b, c = poly[i-1], poly[i], poly[(i+1) % n]
        u, v = [((q[0]-p[0])/math.dist(p, q), (q[1]-p[1])/math.dist(p, q)) for p, q in ((a, b), (b, c))]
        m, k = (-u[1]-v[1], u[0]+v[0]), 1+u[0]*v[0]+u[1]*v[1]
        out.append((b[0]+m[0]*d*s/max(k, .3), b[1]+m[1]*d*s/max(k, .3)))
    return out


def tidy(poly):
    out = []
    for p in poly:
        if not out or math.dist(out[-1], p) > .01:
            out.append(tuple(p))
    while math.dist(out[0], out[-1]) < .01:
        out.pop()
    return out


def floor(p, outline, areas, height):
    """Fills an outline with areas, the last one on top, without overlaps."""
    outline = tidy(outline)
    points, edges = [], []
    for poly in [outline]+[tidy(a[0]) for a in areas]:
        n = len(points)
        points += [Vector(q) for q in poly]
        edges += [(n+i, n+(i+1) % len(poly)) for i in range(len(poly))]
    points = [Vector((q[0], q[1])) for q in points]
    v, _, f, *_ = delaunay_2d_cdt(points, edges, [], 0, 1e-3)
    sorts = {}
    for face in f:
        x, y = sum(v[i].x for i in face)/3, sum(v[i].y for i in face)/3
        if not inside(outline, x, y):
            continue
        for poly, mat, tint in reversed([(outline, *BASE_)]+areas):
            if inside(poly, x, y):
                a, b, c = (v[i] for i in face)
                if (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x) > 0:      # y of the plan is z: turned over
                    face = [face[0], face[2], face[1]]
                sorts.setdefault((mat, tint), []).append(tuple(face))
                break
    for (mat, tint), faces in sorts.items():
        used = sorted({i for t in faces for i in t})
        at = {k: i for i, k in enumerate(used)}
        p.shape([(layout.X(v[k].x), height, layout.Z(v[k].y)) for k in used], [tuple(at[i] for i in t) for t in faces], mat, tint, kind='open')


BASE_ = ('granite', '9d9b95')


def strips(poly, mat, tint, edge=5, band=12):
    """A border along the edges of a deck."""
    return [(inset(poly, edge), mat, tint), (inset(poly, edge+band), *BASE_)]


def wall(p, a, b, low, high, mat, tint, along=0., glow=0):
    """Upright, seen from the left of a towards b in the plan's x, y."""
    (x0, z0), (x1, z1) = [(layout.X(q[0]), layout.Z(q[1])) for q in (a, b)]
    l = math.hypot(x1-x0, z1-z0)
    p.plate([(x0, low, z0), (x1, low, z1), (x1, high, z1), (x0, high, z0)], mat, tint, glow, ((along, low), (along+l, low), (along+l, high), (along, high)))
    return along+l


def around(poly):
    """Its edges with the outside on the right hand, as wall() wants them."""
    area = sum(p[0]*q[1]-q[0]*p[1] for p, q in zip(poly, poly[1:]+poly[:1]))
    poly = poly if area < 0 else poly[::-1]
    return list(zip(poly, poly[1:]+poly[:1]))


def edge(p, poly, others, tint, top=0., deep=-3.25):
    """The curb, the fascia under it, and the soffit."""
    for a, b in around(poly):
        l = math.dist(a, b)
        d = (b[0]-a[0])/l, (b[1]-a[1])/l
        out = d[1], -d[0]                       # to the outside
        n = max(1, round(l/2))
        free = [not any(inside(inset(o, -1.2), a[0]+d[0]*l*(i+.5)/n+out[0]*.6, a[1]+d[1]*l*(i+.5)/n+out[1]*.6) for o in others) for i in range(n)]
        i = 0
        while i < n:
            j = i
            while j < n and free[j] == free[i]:
                j += 1
            if free[i]:
                q0, q1 = [Vector((layout.X(a[0]+d[0]*l*k/n), top, layout.Z(a[1]+d[1]*l*k/n))) for k in (i, j)]
                along, o = (q1-q0).normalized(), Vector((out[0], 0, out[1]))
                size, frame = (q1-q0).length, kit.Matrix((along, Y, -o if along.cross(Y).dot(o) < 0 else o)).transposed()
                if frame.determinant() < 0:
                    frame = kit.Matrix((-along, Y, o)).transposed()
                pieces = max(1, round(size/8.4))
                for k in range(pieces):
                    c = q0+along*size*(k+.5)/pieces
                    p.box(c-o*.36+Y*.03, (size/pieces-.03, .10, .92), 'aluminium', 'b9bfc1', .02, frame)
                    p.box(c+o*.09-Y*.22, (size/pieces-.03, .50, .05), 'aluminium', 'b9bfc1', 0, frame)
            i = j
    t = 0.
    for a, b in around(poly):
        wall(p, a, b, top+deep+.42, top, 'cast', 'c6c8c4', t)
        t = wall(p, a, b, top+deep, top+deep+.42, 'lacquer', tint, t)
    low = inset(poly, 0)
    pts = [Vector((q[0], q[1])) for q in tidy(low)]
    v, _, f, *_ = delaunay_2d_cdt(pts, [(i, (i+1) % len(pts)) for i in range(len(pts))], [], 1, 1e-3)
    faces = []
    for face in f:
        a, b, c = (v[i] for i in face)
        if (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x) < 0:
            face = [face[0], face[2], face[1]]
        faces.append(tuple(face))
    p.shape([(layout.X(q.x), top+deep, layout.Z(q.y)) for q in v], faces, 'board', '9a978f', kind='open')


def body(p, poly, high, kind, tint, low=STREET, fins=0, fin='lacquer', shade='3d464c'):
    """The walls of what a deck stands on."""
    t = 0.
    for a, b in around(poly):
        start, t = t, wall(p, a, b, low, high, kind, tint, t)
        if fins:
            (x0, z0), (x1, z1) = [(layout.X(q[0]), layout.Z(q[1])) for q in (a, b)]
            l = t-start
            d = Vector((x1-x0, 0, z1-z0))/l
            o = d.cross(Y)
            k = math.ceil(start/fins)
            while k*fins < t:
                q = Vector((x0, 0, z0))+d*(k*fins-start)
                p.box((q.x+o.x*.06, (low+high)/2, q.z+o.z*.06), (.16, high-low, .3), fin, shade, 0, kit.Matrix((d, Y, d.cross(Y))).transposed())
                k += 1


def decks(p):
    for c, size in layout.BLOCKS:
        p.box(c, size, 'chequer', '9aa0a3', .04)
        p.box((c[0]-size[0]/2+.12, c[1]+size[1]/2+.012, c[2]), (.2, .02, size[2]-.2), 'lacquer', WORKS, 0)
    decks_ = [(kind, tidy(poly), bottom, top) for kind, poly, bottom, top in layout.art]
    # The ground floors: whatever stands on the decks paints its own.
    look = {id(b): LOOKS[name] for b, name in layout.WORN}
    rooms = []
    for b in layout.buildings:
        finishes = look.get(id(b), LOOKS['hanok'])['finishes']
        for v in b.volumes:
            if v['levels'][0] == 0:
                rooms.append((v['poly'], *finishes[4]))
    line = ('coating', 'e6e4dc')
    zones = [
        # The galleries: pale granite, dark bands on the axes of the frame.
        (NORTH, ('granite', 'a5a39c'), ('granite', '74797a'),
         [(rect(x-1.5, 236, x+1.5, 677), 'granite', '8b8f8e') for x in (466, 604, 705, 799, 893, 986)] +
         [(rect(415, z-1.5, 1020, z+1.5), 'granite', '8b8f8e') for z in (254, 366, 450, 534, 662)] +
         [(rect(712, 330, 944, 582), 'paving', 'b5aca2'), (rect(748, 366, 908, 546), 'terrazzo', 'c9c6bd')] +
         [(rect(996, 330, 1014, 582), 'deck', 'a08a70')]),
        # The court: old paving, a ring around its tree, granite across.
        (WEST, ('paving', 'b9988a'), ('granite', '8a8680'),
         [(rect(155, 834, 342, 842), 'granite', '9c9890'), (rect(155, 936, 342, 944), 'granite', '9c9890'), (rect(204, 760, 212, 1023), 'granite', '9c9890'),
          (octagon(282, 834, 34, 24), 'granite', '9c9890'), (octagon(282, 834, 29, 24), 'paving', 'b08c7c'), (octagon(282, 834, 15, 24), 'grass', 'a9b98c'),
          (rect(158, 763, 198, 800), 'grass', '9fb083'), (rect(158, 975, 198, 1020), 'grass', '9fb083'), (rect(300, 960, 339, 1020), 'grass', '9fb083'),
          (rect(560, 727, 640, 1034), 'paving', 'b39f94')]),
        # The park: poured concrete, the yard of the chillers with its lines.
        (EAST, ('cast', '96999a'), ('cast', '868b8c'),
         [(rect(1132, 806, 1345, 1000), 'coating', '7f9098'), (rect(1132, 806, 1345, 808.5), 'coating', EAST), (rect(1132, 997.5, 1345, 1000), 'coating', EAST),
          (rect(1132, 806, 1134.5, 1000), 'coating', EAST), (rect(1342.5, 806, 1345, 1000), 'coating', EAST),
          (rect(1200, 440, 1366, 442), *line), (rect(1200, 618, 1366, 620), *line)] +
         [(rect(x, 442, x+2, 470), *line) for x in range(1210, 1366, 26)]),
        # The clinic: its garden towards the works, tiles to the door.
        (CLINIC, ('granite', 'a9aead'), ('granite', '7d868a'),
         [(rect(690, 1122, 726, 1178), 'tiles', 'b9ccd0'), (rect(588, 1262, 613, 1290), 'grass', '9fb083'), (rect(1030, 1130, 1140, 1212), 'coating', '7fa6ad'),
          (rect(1030, 1130, 1140, 1132), *line), (rect(1030, 1210, 1140, 1212), *line), (rect(1030, 1130, 1032, 1212), *line), (rect(1138, 1130, 1140, 1212), *line)]),
        # The workshop.
        (SOUTH, ('concrete', '9c9890'), ('cast', '8b8a85'), []),
        (SOUTH, ('cast', '97958f'), ('cast', '8b8a85'),
         [(rect(749, 1404, 753, 1652), 'coating', SOUTH)]+[(rect(690, z, 812, z+1.6), 'cast', '7e7d79') for z in range(1434, 1652, 32)]),
        (WEST, ('chequer', '9aa0a3'), None, []), (EAST, ('chequer', '9aa0a3'), None, []), (EAST, ('chequer', '9aa0a3'), None, []),
        (NORTH, ('deck', 'a08a70'), None, []), (NORTH, ('deck', 'a08a70'), None, []), (NORTH, ('deck', 'a08a70'), None, [])]
    global BASE_
    flat = [d for d in decks_ if d[0] == 'deck']
    for (tint, base, border, areas), (_, poly, bottom, top) in zip(zones, flat):
        BASE_ = base
        height = layout.H(top)
        mine = [(poly, *base)]+areas
        if border:
            mine = [(poly, *border), (inset(poly, 10), *base)]+areas
        else:
            mine += [(poly, 'coating', tint), (inset(poly, 2.2), *base)] if len(poly) == 4 and base[0] == 'chequer' else []
        here = [r for r in rooms if top == 0 and any(inside(poly, *q) for q in inset(r[0], 3))]
        floor(p, poly, mine+here, height)
        others = [o[1] for o in decks_ if o[0] != 'shaft' and o[1] is not poly and abs(o[3]-top) < 1]
        edge(p, poly, others, tint, height, layout.H(bottom-top))
    bodies = [('slab_tower', 'c9c6be'), ('slab_tower', 'bfa893'), ('tower', '9aa3a8'), ('slab_tower', 'cfd5d6'), ('slab_tower', 'a9a39a')]
    for (kind, tint), (_, poly, bottom, top) in zip(bodies, flat):
        body(p, inset(poly, 7), layout.H(-13), kind, tint)
    # Piers under the wide bridge, and the lattice under the others.
    for (tint, *_), (_, poly, bottom, top) in zip(zones[5:], flat[5:]):
        xs, zs = [q[0] for q in poly], [q[1] for q in poly]
        x0, x1, z0, z1 = layout.X(min(xs)), layout.X(max(xs)), layout.Z(min(zs)), layout.Z(max(zs))
        y = layout.H(bottom)
        long = 'z' if z1-z0 > x1-x0 else 'x'
        a0, a1, b0, b1 = (z0, z1, x0, x1) if long == 'z' else (x0, x1, z0, z1)
        put = (lambda a, h, b: (b, h, a)) if long == 'z' else (lambda a, h, b: (a, h, b))
        n = max(2, round((a1-a0)/6.5))
        for b in (b0+.7, b1-.7):
            p.beam(put(a0, y-2.6, b), put(a1, y-2.6, b), .35, .35, 'lacquer', '3b4449', 0)
            for i in range(n+1):
                a = a0+(a1-a0)*i/n
                p.beam(put(a, y, b), put(a, y-2.6, b), .25, .25, 'lacquer', '3b4449', 0)
                if i < n:
                    s = (a1-a0)/n
                    p.beam(put(a+(s if i % 2 else 0), y-2.6, b), put(a+(0 if i % 2 else s), y, b), .22, .22, 'lacquer', '3b4449', 0)
        for i in range(n+1):
            a = a0+(a1-a0)*i/n
            p.beam(put(a, y-2.6, b0+.7), put(a, y-2.6, b1-.7), .22, .22, 'lacquer', '3b4449', 0)


def shaft(p):
    """The stalled tower: curtain wall up to the last storeys, then nothing."""
    outer = [tidy(d[1]) for d in layout.art if d[0] == 'shaft']
    whole = [(646, 686), (1010, 686), (1010, 881), (1094, 881), (1094, 1096), (879, 1096), (879, 1011), (646, 1011)]
    top = layout.H(layout.BASE)
    raw = top-19
    global BASE_
    BASE_ = LOOKS['obra']['finishes'][4]
    body(p, whole, raw, 'tower', '7e8c94', fins=6.4)
    t = 0.
    for a, b in around(whole):                       # the storeys still without their glass
        u = t
        for y in (raw, raw+9.5):
            t = wall(p, a, b, y, y+1.1, 'board', 'b0ada5', u)
            wall(p, a, b, y+1.1, y+9.5, 'cast', '8d8b85', u)
        (x0, z0), (x1, z1) = [(layout.X(q[0]), layout.Z(q[1])) for q in (a, b)]
        d = Vector((x1-x0, 0, z1-z0)).normalized()
        o, l = d.cross(Y), math.hypot(x1-x0, z1-z0)
        frame = kit.Matrix((d, Y, o)).transposed()
        for k in range(1, max(2, round(l/9))):
            q = Vector((x0, 0, z0))+d*l*k/max(2, round(l/9))
            for y in (raw+5.3, raw+14.8):
                p.box((q.x+o.x*.02, y, q.z+o.z*.02), (.9, 8.4, .12), 'board', 'aaa79f', .02, frame)
        p.box((x0+d.x*l/2+o.x*.05, raw+.05, z0+d.z*l/2+o.z*.05), (l, .5, .2), 'lacquer', WORKS, .02, frame)
    for poly in outer:
        floor(p, poly, [(poly, *BASE_)], top)
    # The well in the middle: its storeys go down until nothing is seen (`pit` in shaders_day.hpp).
    for a, b in around(layout.WELL):
        a, b, u = b, a, 0.
        (x0, z0), (x1, z1) = [(layout.X(q[0]), layout.Z(q[1])) for q in (a, b)]
        d, l = Vector((x1-x0, 0, z1-z0)).normalized(), math.hypot(x1-x0, z1-z0)
        frame = kit.Matrix((d, Y, d.cross(Y))).transposed()
        p.box(((x0+x1)/2, top-.45, (z0+z1)/2), (l, .3, .12), 'lacquer', WORKS, .02, frame)
        for k in range(5):
            y = top-9.5*k
            wall(p, a, b, y-1.1, y, 'board', 'b0ada5', u)
            wall(p, a, b, y-9.5, y-1.1, 'cast', '8d8b85', u)
            p.box(((x0+x1)/2, y-1.1, (z0+z1)/2), (l, .16, .3), 'cast', '77756f', .02, frame)
        wall(p, a, b, -16, top-47.5, 'cast', '1a1a1a', u)
    x0, z0, x1, z1 = [f(layout.WELL[i][k] for i in range(len(layout.WELL))) for f in (min, max) for k in (0, 1)]
    x0, x1, z0, z1 = layout.X(x0), layout.X(x1), layout.Z(z0), layout.Z(z1)
    p.plate([(x0, -16, z1), (x1, -16, z1), (x1, -16, z0), (x0, -16, z0)], 'rubber', '000000', uv=((0, 0), (1, 0), (1, 1), (0, 1)))


def lines(p, number):
    """One zip line or one pad."""
    a, b, radius, _, *line = layout.transits[number]
    q, r = (Vector(layout.nodes[i][0]) for i in (a, b))
    ahead = Vector((r.x-q.x, 0, r.z-q.z)).normalized()
    side = ahead.cross(Y)
    if line and line[0] == 'rope':
        # From an arm over the edge of the roof, straight down to its foot.
        top = Vector((q.x, r.y+4.2, q.z))
        for k in (-1, 1):
            post = r+side*k*.75+ahead*.4
            p.box(post+Y*.06, (.7, .12, .7), 'galvanised', 'aab1b4', .02, facing(Y))
            p.beam(post, post+Y*4.2, .18, .18, 'lacquer', '3b4449', .02)
            p.beam(post+Y*4.2, top+side*k*.12, .16, .2, 'lacquer', WORKS, .02)
            p.beam(post+Y*2.2, post.lerp(top, .45)+Y*2.4, .10, .10, 'lacquer', '3b4449', 0)
        p.pipe([top, q+Y*.5], .07, 'lacquer', 'ffd21f', 8)
        p.box(q+Y*.25, (.5, .5, .5), 'rubber', '2b2f31', .06)
    elif line:
        for at, back in ((q, -1), (r, 1)):
            foot = at+ahead*back*1.15
            top = at+Y*5.2+ahead*back*.75
            for k in (-1, 1):
                p.beam(foot+side*k*1.15, top+side*k*.18, .2, .2, 'lacquer', '3b4449', .02)
                p.box(foot+side*k*1.15+Y*.05, (.7, .1, .7), 'galvanised', 'aab1b4', .02, facing(Y))
                p.bolts([foot+side*(k*1.15+i)+ahead*j+Y*.11 for i in (-.22, .22) for j in (-.22, .22)], Y, .045)
            for h in (.35, .68):
                m = foot.lerp(top, h)
                w = 1.15*(1-h)+.18*h
                p.beam(m-side*w, m+side*w, .12, .12, 'lacquer', '3b4449', .01)
            p.beam(top-side*.45, top+side*.45, .26, .26, 'lacquer', WORKS, .03)
            p.cyl(top-Y*.1, side, .24, .16, 'steel', 'b9bdc0', 20)
            p.beam(top, foot+ahead*back*3.2+Y*.05, .05, .05, 'galvanised', 'b4babd', 0)
            p.box(foot+ahead*back*3.2+Y*.09, (.5, .18, .5), 'concrete', 'a5a29a', .03)
        p.pipe([q+Y*5.15, (q+r)/2+Y*5.15, r+Y*5.15], .07, 'lacquer', 'ffd21f', 8)
    else:
        p.cyl(q+Y*.07, Y, 2.2, .14, 'chequer', '9aa0a3', 40, .04)
        p.ring(q+Y*.12, Y, 2.12, .09, 'lacquer', WORKS, 48, 8)
        p.cyl(q+Y*.16, Y, 1.5, .06, 'rubber', '2b2f31', 36, .02)
        for i in range(3):
            for s in (-1, 1):
                w = facing(ahead) @ turn(y=0)
                c = q+Y*.21+ahead*(i*.7-.5)
                p.beam(c+side*s*.02+ahead*.22, c+side*s*.8-ahead*.28, .2, .03, 'glow', '5fdcff', 0)
                p.slots[-1] = (*p.slots[-1][:2], 2.2, *p.slots[-1][3:])
    p.ring(q+Y*.05, Y, radius, .045, 'glow', '72e6ff', 40, 6)
    p.slots[-1] = (*p.slots[-1][:2], 1.6, *p.slots[-1][3:])


def city(p):
    """Streets sixty units below, and what stands on them, lower near the map."""
    rng = random.Random(11)
    kept = [layout.rect(X_-26, Y_-26, X__+26, Y__+26) for X_, Y_, X__, Y__ in
            [(min(q[0] for q in d[1]), min(q[1] for q in d[1]), max(q[0] for q in d[1]), max(q[1] for q in d[1])) for d in layout.art]]
    p.plate([(-1150, STREET, 1150), (1150, STREET, 1150), (1150, STREET, -1150), (-1150, STREET, -1150)], 'screed', '45484b', uv=((0, 0), (2300, 0), (2300, 2300), (0, 2300)))
    step = (104, 84)
    paints = ['c9c4b8', 'b8b2a6', 'd4d0c6', 'a8a298', 'bda791', 'c5b5a2', '9fa7ab', 'b7c0c2', 'a58d7c', 'd9d6ce']
    roofs = [('coating', '8fb5a0')]*4+[('screed', 'a8aaa6')]*3+[('gravel', 'a5a29a')]*2+[('coating', '6f97ab'), ('coating', 'b0705c')]

    def slab(x, z, w, d, low, high, kind, tint, roof):
        c = [(x-w/2, z+d/2), (x+w/2, z+d/2), (x+w/2, z-d/2), (x-w/2, z-d/2)]
        t = rng.uniform(0, 60)//6.4*6.4
        for a, b in zip(c, c[1:]+c[:1]):
            l = math.dist(a, b)
            p.plate([(a[0], low, a[1]), (b[0], low, b[1]), (b[0], high, b[1]), (a[0], high, a[1])], kind, tint, 0, ((t, 0), (t+l, 0), (t+l, high-low), (t, high-low)))
            t += l
        p.plate([(c[0][0], high-.9, c[0][1]), (c[1][0], high-.9, c[1][1]), (c[2][0], high-.9, c[2][1]), (c[3][0], high-.9, c[3][1])], *roof, uv=((0, 0), (w, 0), (w, d), (0, d)))
        for a, b in zip(c, c[1:]+c[:1]):              # the parapet, from inside
            l = math.dist(a, b)
            p.plate([(b[0], high-.9, b[1]), (a[0], high-.9, a[1]), (a[0], high, a[1]), (b[0], high, b[1])], 'cast', tint, uv=((0, 0), (l, 0), (l, .9), (0, .9)))
    for i in range(-11, 12):
        for j in range(-13, 14):
            cx, cz = i*step[0], j*step[1]+20
            far = math.hypot(cx, cz)
            if far > 1120:
                continue
            w, d = step[0]-22, step[1]-20
            p.box((cx, STREET+.15, cz), (w+5, .3, d+5), 'paving', 'a9a69f', 0)
            cuts = rng.choice(((1, 1), (2, 1), (2, 2), (3, 2), (2, 2))) if far < 640 else rng.choice(((1, 1), (2, 1)))
            for a in range(cuts[0]):
                for b in range(cuts[1]):
                    lw, ld = w/cuts[0]-3, d/cuts[1]-3
                    x, z = cx-w/2+(a+.5)*w/cuts[0], cz-d/2+(b+.5)*d/cuts[1]
                    lw, ld = lw*rng.uniform(.75, 1), ld*rng.uniform(.75, 1)
                    u, v = x/.25+780, z/.25+1080
                    m, n = lw/.5, ld/.5
                    if any(o[0][0] < u+m and u-m < o[1][0] and o[0][1] < v+n and v-n < o[2][1] for o in kept):
                        continue
                    # Outside a box around the map: the further, the higher they may be.
                    out = max(abs(x)-lw/2-196, abs(z)-ld/2-232)
                    if out < 0:
                        high = STREET+rng.uniform(9, 26)
                    elif out < 60:
                        high = rng.uniform(-44, -12)
                    elif out < 150:
                        high = rng.uniform(-36, 12)
                    else:
                        high = rng.choice((rng.uniform(-30, 20), rng.uniform(-10, 60), rng.uniform(30, 90+min(110, (out-150)*.35))))
                    glassy = high > 24 and rng.random() < .62
                    kind, tint = ('tower', rng.choice(['8fa3ad', '7d929c', 'a9b8bd', '6f8590', 'b8bfc0'])) if glassy else ('slab_tower', rng.choice(paints))
                    if high > 30:
                        lw, ld = min(lw, rng.uniform(26, 44)), min(ld, rng.uniform(26, 40))
                    roof = rng.choice(roofs)
                    if high > 48 and rng.random() < .55:
                        mid = high*rng.uniform(.45, .8)
                        slab(x, z, lw, ld, STREET, mid, kind, tint, roof)
                        x, z = x+rng.uniform(-1, 1)*lw*.1, z+rng.uniform(-1, 1)*ld*.1
                        lw, ld = lw*.72, ld*.72
                        slab(x, z, lw, ld, mid-.9, high, kind, tint, roof)
                    else:
                        slab(x, z, lw, ld, STREET, high, kind, tint, roof)
                    if out < 420:                     # what every roof there has
                        q, r = x+rng.uniform(-.2, .2)*lw, z+rng.uniform(-.2, .2)*ld
                        p.box((q, high+.8, r), (lw*.26, 3.6, ld*.24), 'cast', rng.choice(paints), 0)
                        for _ in range(rng.randint(1, 4) if out < 240 else 0):
                            q, r = x+rng.uniform(-.38, .38)*lw, z+rng.uniform(-.38, .38)*ld
                            if rng.random() < .3:
                                p.lathe((q, high-.9, r), Y, [(0, 1.5), (3.2, 1.5), (3.9, .5)], 'plastic', rng.choice(('d9a92b', '3f78a8')), 14)
                            else:
                                p.box((q, high-.1, r), (rng.uniform(1.6, 4), 1.8, rng.uniform(1.6, 3)), 'galvanised', 'b4babd', 0)
                    if high > 80 and rng.random() < .6:
                        p.beam((x, high, z), (x, high+rng.uniform(10, 24), z), .8, .8, 'lacquer', 'd8d8d2', 0)
    # Lanes of the avenues around the map.
    for i in range(-5, 6):
        x = (i+.5)*step[0]
        p.plate([(x-.2, STREET+.05, 700), (x+.2, STREET+.05, 700), (x+.2, STREET+.05, -700), (x-.2, STREET+.05, -700)], 'coating', 'd9b54a', uv=((0, 0), (.4, 0), (.4, 1400), (0, 1400)))
    for j in range(-7, 8):
        z = (j+.5)*step[1]+20
        p.plate([(-700, STREET+.05, z+.2), (700, STREET+.05, z+.2), (700, STREET+.05, z-.2), (-700, STREET+.05, z-.2)], 'coating', 'd9b54a', uv=((0, 0), (1400, 0), (1400, .4), (0, .4)))


def out(name, *makes):
    p = Prop(name)
    for m in makes:
        m(p)
    v, t = p.table(scale=1, occlusion=False)
    count = {}
    for m in v['m'][:, 0]:
        count[kit.PROPS_MATERIAL(int(m))] = count.get(kit.PROPS_MATERIAL(int(m)), 0)+1
    print(count)
    kit.write_glb(OUT/f'{name}.glb', v, t)
    print(name, len(v), 'vertices', len(t)//3, 'triangles', flush=True)


bpy.ops.wm.read_factory_settings(use_empty=True)
out('Ground0', decks, shaft)
out('Skyline', city)
for number in range(len(layout.transits)):
    out(f'Cable{number}', lambda p: lines(p, number))
