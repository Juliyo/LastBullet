"""Vértice. Gameplay layout in metres, Y up. Shared by Blender and Bullet.

Run this file without Blender to regenerate the server map. Use build_vertice.py
for a complete build of the level, including the render meshes.
"""
from pathlib import Path
import math
import json

OUT = Path(__file__).resolve().parents[1] / 'art' / 'vertice'
OUT.mkdir(exist_ok=True)
SIDES = (-1, 1)
boxes, nodes, spawns, items, transits, lights = [], [], [], [], [], []
decks, ramps, covers, rails = [], [], [], []
links = []
by_point = {}


def collider(kind, centre, size, angles=(0, 0, 0)):
    boxes.append([kind, centre, size, angles])


def deck(x, y, z, w, d, h=1.6):
    decks.append((x, y, z, w, d, h))
    collider('deck', (x, y-h/2, z), (w, h, d))


def ramp(a, b, width):
    dx, dy, dz = (t-s for s, t in zip(a, b))
    yaw = math.atan2(dx, dz)
    pitch = -math.atan2(dy, math.hypot(dx, dz))
    length = math.dist(a, b)
    up = math.sin(yaw)*math.sin(pitch), math.cos(pitch), math.cos(yaw)*math.sin(pitch)
    centre = tuple((s+t-u)*.5 for s, t, u in zip(a, b, up))
    ramps.append((centre, length, width, yaw, pitch))
    collider('ramp', centre, (width, 1., length), (math.degrees(pitch), math.degrees(yaw), 0))
    # Sample gentle gradients for the bots. They can walk the entire way.
    path = [tuple(s+(t-s)*i/4 for s, t in zip(a, b)) for i in range(5)]
    for p, q in zip(path, path[1:]):
        link(p, q)


def cover(x, y, z, w, h, d, kind='shield'):
    covers.append((x, y, z, w, h, d, kind))
    collider(kind, (x, y+h*.5, z), (w, h, d))


def rail(x, y, z, length, along_x):
    rails.append((x, y, z, length, along_x))
    collider('rail', (x, y+.78, z), (length, 1.56, .42) if along_x else (.42, 1.56, length))


def node(p):
    p = tuple(p)
    if p not in by_point:
        by_point[p] = len(nodes)
        nodes.append([p, []])
    return by_point[p]


def link(a, b, both=True):
    links.append((node(a), node(b)))
    if both:
        links.append((node(b), node(a)))


def transit(a, b, flight):
    transits.append((node(a), node(b), 2.05 if flight else 1.95, flight))
    if not flight:
        for s in SIDES:
            collider('arch', (a[0]+s*2.52, a[1]+2.25, a[2]), (.51, 4.5, .82))
        collider('arch', (a[0], a[1]+5.31, a[2]), (4.32, .56, .82))


def item(tag, p):
    items.append((tag, node(p)))


def light(p, colour, direction=(0, -1, 0)):
    lights.append((p, direction, colour))


# The equator, exchange and final observation deck share a reactor axis.
deck(0, 0, 0, 78, 78, 3.2)
deck(0, 16, 0, 20, 20)
deck(0, 32, 0, 20, 18)
for h, top, radius in ((0, 14.4, 4.65), (16, 30.4, 3.35)):
    # Four overlapping boxes follow the cylindrical envelope.
    for angle in (0, 45, 90, 135):
        collider('reactor', (0, (top+h)/2, 0), (radius*1.92, top-h, radius*.77), (0, angle, 0))
    for sign in SIDES:
        light((sign*(radius+1.6), h+6.6, 0), (.18, .65, .95))

# Arrival kiosks on the lower ring, switchbacks on levels 2 and 3, open
# crossfire at the top. Colour and signage in Blender follow floor number.
for s in SIDES:
    deck(30*s, 8, 0, 20, 24)
    deck(0, 16, 30*s, 24, 20)
    deck(0, 16, 15*s, 10, 10)
    deck(31*s, 24, 0, 18, 20)
    ramp((10*s, 16, 0), (22*s, 24, 0), 10)
    rail(38.65*s, 0, 0, 77, False)
    rail(0, 0, 38.65*s, 76.8, True)
    rail(39.66*s, 8, 0, 23.8, False)
    rail(39.66*s, 24, 0, 19.8, False)
    rail(0, 16, 39.66*s, 23.8, True)
    cover(36*s, 0, 0, 4, 22.4, 6, 'lift')
    cover(0, 0, 35*s, 5, 14.4, 4, 'lift')
    cover(0, 0, 19*s, 8, 3.8, 1.6)
    cover(0, 16, 32*s, 2.8, 4.2, 5.2, 'relay')
    cover(33*s, 24, 0, 2.8, 3.5, 6.4)
    cover(5.4*s, 32, 1.5*s, 2.3, 2.6, 4)
    light((28*s, 6.1, 0), (.82, .64, .48))
    light((28*s, 20, 0), (.31, .66, .99))
    light((0, 13.6, 25*s), (.53, .59, .83))
    transit((0, 16, 24*s), (0, 32, 4.7*s), 1.55)
    # The exit of each gate doubles as the approach to its reverse trip.
    # After the half-turn the player looks into the arena, clear of the arch.
    transit((17*s, 0, 32*s), (-6*s, 16, 29*s), 0)
    transit((-6*s, 16, 36*s), (17*s, 0, 25*s), 0)
    link((0, 32, 8*s), (0, 16, 15*s), False)
    item('LifeObject', (0, 0, 27*s))
    item('AsaltoDrop', (25*s, 8, 0))
    item('SniperDrop', (6*s, 16, 34*s))
    item('LifeObject', (37*s, 24, 0))
    spawns.extend([node((-23*s, 0, 29*s)), node((32*s, 8, -8*s)),
                   node((7*s, 16, 28*s)), node((36*s, 24, 7*s))])
    for t in SIDES:
        ramp((32*s, 0, 30*t), (32*s, 8, 12*t), 8)
        ramp((24*s, 8, 12*t), (12*s, 16, 24*t), 7.6)
        transit((11.6*s, 0, 13.8*t), (28*s, 24, 5.4*t), 2.1)
        cover(13*s, 0, 5*t, 2.2, 3.1, 6)
        cover(23*s, 0, 19*t, 4.6, 4.6, 4.6, 'relay')
        cover(21.3*s, 8, 5*t, 1.7, 2.7, 4.4)
        cover(8*s, 16, 21.3*t, 3.8, 2.35, 1.7)
        light((24*s, 6.1, 8*t), (.26, .57, .81))
        light((11.6*s, 4.2, 13.8*t), (.14, .78, .77))
        # Patrol lanes on every floor including access to the four ramps.
        for x, z in ((7, 7), (0, 11), (8, 0), (17, 0), (21, 10), (27, 4), (32, 7),
                     (18, 22), (9, 23), (8, 32), (25, 34), (32, 34), (3, 15)):
            node((x*s, 0, z*t))
        for x, z in ((25, 8), (31, 0), (32, 8), (36, 8)):
            node((x*s, 8, z*t))
        for x, z in ((6.5, 6.5), (7, 0), (0, 8), (0, 20), (4, 26), (9, 26),
                     (7, 31), (6, 36)):
            node((x*s, 16, z*t))
        for x, z in ((24, 5), (36, 6.5), (27, 0)):
            node((x*s, 24, z*t))
        node((6*s, 32, 6*t))

item('RocketLauncherDrop', (0, 32, 0))
item('RocketLauncherDrop', (22, 0, 0))
item('AsaltoDrop', (-22, 0, 0))


# An explosion or a dodge can put a bot in the narrow service lane between
# a ramp and the outer railing. Give both ends a way back to the main floor.
for s in SIDES:
    for t in SIDES:
        for z in (8, 18, 25.5, 33):
            node((37.26*s, 0, z*t))

# The deck above has a capsule-wide lane between the lift and the railing.
# Join it at both ends so a pilot dropping off the rail can walk back out.
for s in SIDES:
    for t in SIDES:
        node((38.72*s, 8, 4.7*t))


def clear_path(a, b):
    """Support underfoot and room for a full capsule. Ramps link explicitly."""
    d = math.dist(a, b)
    if a[1] != b[1] or d > 16:
        return False
    # The portals have posts along X. Require a frontal approach from the
    # centre of the deck. A line to the trigger from its side hits the post.
    for source, _, _, flight in transits:
        if not flight and nodes[source][0] == b:
            if abs(a[0]-b[0]) > 1.6 or abs(a[2]) > abs(b[2])-3.5:
                return False
    n = math.ceil(d / .6)
    y = a[1]
    for i in range(n+1):
        x = a[0]+(b[0]-a[0])*i/n
        z = a[2]+(b[2]-a[2])*i/n
        if not any(h == y and abs(x-cx) <= w*.5+.01 and abs(z-cz) <= dep*.5+.01
                   for cx, h, cz, w, dep, _ in decks):
            return False
        for cx, h, cz, w, height, dep, kind in covers:
            if h <= y < h+height and abs(x-cx) < w*.5+.75 and abs(z-cz) < dep*.5+.75:
                return False
        if (y == 0 and math.hypot(x, z) < 6.85) or (y == 16 and math.hypot(x, z) < 5.2):
            return False
        if y == 0 and 27 < abs(x) < 37 and 17 < abs(z) < 30:
            return False
        for source, _, radius, _ in transits:
            p = nodes[source][0]
            if p != b and p[1] == y and math.hypot(x-p[0], z-p[2]) < (radius+1.12 if radius>2 else 3.62):
                return False
    return True


def bake():
    entrances = {a: b for a, b, _, _ in transits}
    for i, (p, exits) in enumerate(nodes):
        if i not in entrances:
            exits[:] = sorted({b for a, b in links if a == i} |
                              {j for j, (q, _) in enumerate(nodes) if i != j and clear_path(p, q)})

    def visit(reverse):
        all_edges = [(i, n) for i, (_, route) in enumerate(nodes) for n in route] + list(entrances.items())
        if reverse:
            all_edges = [(b, a) for a, b in all_edges]
        visited = {0}
        while True:
            new = visited | {b for a, b in all_edges if a in visited}
            if new == visited:
                break
            visited = new
        unreachable = [p for i, (p, _) in enumerate(nodes) if i not in visited]
        assert not unreachable, ('from' if reverse else 'to', unreachable)
    visit(False)
    visit(True)

    def clean(o):
        if isinstance(o, (list, tuple)):
            return [clean(v) for v in o]
        if isinstance(o, float):
            return round(o, 5)
        return o

    sections = dict(boxes=boxes, nodes=nodes, spawns=spawns, items=items, transits=transits, lights=lights)
    print('Vertice', ', '.join(f'{len(v)} {k}' for k, v in sections.items()))
    parts = ['"format": "vertice-1"']
    for name, entries in sections.items():
        lines = ',\n    '.join(json.dumps(clean(v)) for v in entries)
        parts.append(f'"{name}": [\n    {lines}\n  ]')
    (OUT/'vertice.json').write_text('{\n  ' + ',\n  '.join(parts)+'\n}\n', encoding='utf-8', newline='\n')


if __name__ == '__main__':
    bake()
