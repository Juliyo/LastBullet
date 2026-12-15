"""Distrito. Gameplay layout in metres, Y up. Shared by Blender and Bullet.

One sector is authored and repeated every 120 degrees, so the three squads
always play the same arena. Plain Python: run it to regenerate the server map.
build_distrito.py makes a complete build, including the render meshes.
"""
from pathlib import Path
import math
import json

OUT = Path(__file__).resolve().parents[1] / 'art' / 'distrito'
OUT.mkdir(exist_ok=True)
RADIUS = 72.                      # of the hexagonal street level
EDGE = RADIUS * math.sqrt(3) / 2  # distance from the centre to each side
PANEL = (6., 7., .5)              # every breakable wall has the same size
DOOR = 5.2
boxes, nodes, spawns, items, transits, lights = [], [], [], [], [], []
vaults, stations, cores = [], [], []
decks, ramps, solids, panels = [], [], [], []
links = []
by_point = {}
frame = 0.  # rotation of the sector being written, degrees


def place(p, angle=None):
    a = math.radians(frame if angle is None else angle)
    x, y, z = p
    return (round(x*math.cos(a)+z*math.sin(a), 4), round(y, 4), round(z*math.cos(a)-x*math.sin(a), 4))


def collider(kind, centre, size, angles=(0, 0, 0)):
    boxes.append([kind, centre, size, angles])


def deck(x, y, z, w, d, h=1., turn=0., style='block'):
    a = (frame+turn) % 360
    c = place((x, y, z))
    decks.append((c, w, d, h, a, style))
    collider('deck', (c[0], y-h/2, c[2]), (w, h, d), (0, a, 0))


def solid(kind, x, y, z, w, h, d, turn=0.):
    a = (frame+turn) % 360
    c = place((x, y, z))
    solids.append((kind, c, w, h, d, a))
    collider(kind, (c[0], y+h/2, c[2]), (w, h, d), (0, a, 0))


def panel(x, y, z, turn=0.):
    a = (frame+turn) % 360
    c = place((x, y, z))
    panels.append((c, a))
    collider('panel', (c[0], y+PANEL[1]/2, c[2]), PANEL, (0, a, 0))


def wall(a, b, y, spans, height=7., depth=.6):
    """Wall between two points. spans: (length, 'wall' | 'door' | 'panel')."""
    dx, dz = b[0]-a[0], b[1]-a[1]
    length = math.hypot(dx, dz)
    assert abs(sum(s for s, _ in spans)-length) < .001, (a, b, sum(s for s, _ in spans), length)
    turn = math.degrees(math.atan2(-dz, dx))
    at = 0
    for size, kind in spans:
        k = (at+size/2)/length
        x, z = a[0]+dx*k, a[1]+dz*k
        if kind == 'wall':
            solid('wall', x, y, z, size, height, depth, turn)
        elif kind == 'door':
            solid('lintel', x, y+DOOR, z, size, height-DOOR, depth, turn)
            node(place((x, y, z)))
        else:
            assert size == PANEL[0]
            panel(x, y, z, turn)
        at += size


def ramp(a, b, width):
    a, b = place(a), place(b)
    dx, dy, dz = (t-s for s, t in zip(a, b))
    yaw = math.atan2(dx, dz)
    pitch = -math.atan2(dy, math.hypot(dx, dz))
    length = math.dist(a, b)
    up = math.sin(yaw)*math.sin(pitch), math.cos(pitch), math.cos(yaw)*math.sin(pitch)
    centre = tuple((s+t-u)*.5 for s, t, u in zip(a, b, up))
    ramps.append((a, b, width, centre, length, yaw, pitch))
    collider('ramp', centre, (width, 1., length), (math.degrees(pitch), math.degrees(yaw), 0))
    path = [tuple(s+(t-s)*i/4 for s, t in zip(a, b)) for i in range(5)]
    for p, q in zip(path, path[1:]):
        link(p, q)


def node(p):
    p = tuple(round(v, 4) for v in p)
    if p not in by_point:
        by_point[p] = len(nodes)
        nodes.append([p, []])
    return by_point[p]


def link(a, b, both=True):
    links.append((node(a), node(b)))
    if both:
        links.append((node(b), node(a)))


def launch(a, b, flight):
    transits.append((node(place(a)), node(place(b)), 2.05, flight))


def item(tag, p):
    items.append((tag, node(place(p))))


def light(p, colour, direction=(0, -1, 0)):
    lights.append((place(p), direction, colour))


def objective(group, kind, p, size, stand):
    """A machine on the floor and the waypoint where a pilot uses it."""
    solid(kind, *p, *size)
    group.append((place(p), node(place(stand)), (frame) % 360))


# Street level, the plaza around the tower and its crown.
for a in (0, 60, 120):
    deck(0, 0, 0, RADIUS, 2*EDGE, 3.2, a, 'street')
    deck(0, 8, 0, 12, 12*math.sqrt(3), 1., a, 'ring')
    deck(0, 16, 0, 8, 8*math.sqrt(3), 1., a, 'crown')
for y in (0, 8):
    for a in (0, 45, 90, 135):
        solid('tower', 0, y, 0, 7.6, 7, 3.1, a)
for a in range(0, 360, 60):
    solid('rim', 0, 0, EDGE-.35, RADIUS-.4, 3.2, .7, a) if not a else None
    if a:
        x, z = math.sin(math.radians(a))*(EDGE-.35), math.cos(math.radians(a))*(EDGE-.35)
        solid('rim', x, 0, z, RADIUS-.4, 3.2, .7, a)
item('RocketLauncherDrop', (0, 16, 0))

for sector in range(3):
    frame = sector*120.
    # ---------------------------------------------------------- the block --
    deck(0, 8, 34, 32, 24)
    deck(-2, 16, 39, 20, 14)
    deck(0, 7.98, 16.4, 5, 12.4, 1., 0, 'bridge')   # to the tower
    wall((-16, 28), (16, 28), 0, [(3, 'wall'), (6, 'panel'), (4.3, 'wall'), (5.4, 'door'), (4.3, 'wall'),
                                  (6, 'panel'), (3, 'wall')])
    wall((-16, 45.7), (16, 45.7), 0, [(16, 'wall'), (6, 'panel'), (2, 'wall'), (5.4, 'door'), (2.6, 'wall')])
    wall((-15.7, 45.4), (-15.7, 28.3), 0, [(1.3, 'wall'), (6, 'panel'), (2.4, 'wall'), (5.4, 'door'), (2, 'wall')])
    wall((15.7, 28.3), (15.7, 45.4), 0, [(1.5, 'wall'), (6, 'panel'), (2.2, 'wall'), (5.4, 'door'), (2, 'wall')])
    for x in (-14.4, -6, 6, 14.4):
        solid('pillar', x, 0, 23.2, 1.3, 7, 1.3)
    wall((-12, 32.3), (8, 32.3), 8, [(2, 'wall'), (6, 'panel'), (2.5, 'wall'), (5.4, 'door'), (4.1, 'wall')])
    wall((-12, 45.7), (8, 45.7), 8, [(3, 'wall'), (6, 'panel'), (4.3, 'wall'), (5.4, 'door'), (1.3, 'wall')])
    wall((-11.7, 45.4), (-11.7, 32.6), 8, [(3.4, 'wall'), (6, 'panel'), (3.4, 'wall')])
    wall((7.7, 32.6), (7.7, 45.4), 8, [(12.8, 'wall')])
    # Back ramp to the terrace, side ramp to the roof.
    ramp((-18, 0, 49.5), (0, 8, 49.5), 6)
    deck(4.5, 8, 49.25, 9, 6.5)
    ramp((12.5, 8, 28), (12.5, 16, 46), 6)
    deck(8.75, 16, 48.1, 13.5, 4.2)
    solid('crate', -9.5, 0, 41, 3.4, 2.5, 2.4)
    solid('crate', 9.5, 0, 31.5, 2.4, 2.5, 3.4)
    solid('crate', -13, 8, 25, 2.2, 2.4, 3.6)
    solid('crate', -9, 16, 35, 3.6, 2.4, 1.6)
    solid('crate', 4, 16, 40, 1.6, 2.4, 3.6)
    objective(vaults, 'vault', (0, 0, 38), (2.6, 2.7, 2.6), (0, 0, 35))
    objective(vaults, 'vault', (-4, 16, 39.5), (2.6, 2.7, 2.6), (-4, 16, 36.5))
    objective(stations, 'station', (-3, 8, 40), (2.2, 2.9, 1.4), (-3, 8, 37.4))
    launch((-10, 0, 17), (-9, 8, 25.6), 1.4)
    launch((5.2, 16, 34.6), (0, 16, 4.8), 1.55)
    link(place((0, 16, 6.2)), place((0, 8, 14)), False)
    item('LifeObject', (9.5, 0, 39))
    item('LifeObject', (5, 8, 36))
    item('AsaltoDrop', (4.6, 8, 25))
    item('SniperDrop', (5.5, 16, 44.4))
    for x, z in ((-23, 53), (-29, 55), (-26, 47), (23, 53), (29, 55), (25, 47)):
        spawns.append(node(place((x, 0, z))))
    cores.append(node(place((-4, 8, 29.5))))
    light((0, 6.6, 37), (.80, .66, .48))
    light((-3, 14.6, 39), (.31, .62, .95))
    light((0, 7, 24), (.34, .60, .92))
    for x, z in ((0, 31.5), (-5, 42.6), (5, 42.6), (12, 42), (-12, 33), (6, 35)):
        node(place((x, 0, z)))
    for x, z in ((0, 24), (8, 25), (-7, 29.7), (6, 29.7), (12.5, 25), (-13.8, 30), (-13.8, 38), (-13.8, 44)):
        node(place((x, 8, z)))
    for x, z in ((4.6, 41), (-8, 37), (4.6, 34.4)):
        node(place((x, 8, z)))
    for x, z in ((2.2, 8), (4, 8)):
        node(place((x, 8, z)))
    node(place((4.5, 8, 48)))
    for x, z in ((-9.5, 43.5), (1, 43), (1, 35), (-9.8, 38.5)):
        node(place((x, 16, z)))
    node(place((6, 16, 48)))
    node(place((12.5, 16, 48)))
    for x, z in ((0, 5), (3, 4), (-3, 4)):
        node(place((x, 16, z)))

    # -------------------------------------------- the plaza between blocks --
    frame = sector*120. + 60
    deck(0, 7.99, 26.4, 33.4, 5, 1., 0, 'bridge')
    ramp((0, 0, 48), (0, 8, 28.9), 7)
    # A hut with the second station. Open towards the ramp.
    deck(17, 8, 44, 8, 8, 1., 0, 'hut')
    for x in (13.5, 20.5):
        for z in (40.5, 47.5):
            solid('pillar', x, 0, z, 1, 7, 1)
    panel(17, 0, 47.5)
    panel(17, 0, 40.5)
    panel(20.5, 0, 44, 90)
    objective(stations, 'station', (17.8, 0, 44), (1.4, 2.9, 2.2), (15, 0, 44))
    objective(vaults, 'vault', (-16, 0, 44), (2.6, 2.7, 2.6), (-16, 0, 41))
    solid('crate', -21, 0, 43, 1.6, 2.4, 5)
    solid('crate', -14, 0, 50, 6, 2.4, 1.6)
    solid('crate', -9, 0, 21.5, 5, 2.4, 1.8)
    solid('crate', 9, 0, 21.5, 5, 2.4, 1.8)
    solid('kiosk', 11, 0, 31.5, 4.4, 4.6, 4.4)
    solid('kiosk', -11, 0, 31.5, 4.4, 4.6, 4.4)
    launch((0, 0, 17.5), (0, 8, 8.2), 1.4)
    item('RocketLauncherDrop', (0, 8, 26.4))
    item('AsaltoDrop', (-6.4, 0, 33))
    item('LifeObject', (7, 0, 54))
    if sector < 2:
        cores.append(node(place((7.4, 0, 37))))
    light((16, 6.7, 44), (.31, .64, .92))
    light((0, 6.7, 25), (.82, .62, .44))
    light((-16, 7, 44), (.80, .62, .42))
    for x in (-13, -7, 6, 12):
        node(place((x, 8, 26.4)))
    for x, z in ((0, 53), (7.4, 44), (11, 44), (-7, 44), (0, 23), (-10.5, 41)):
        node(place((x, 0, z)))


def inside(p, centre, w, d, angle, margin=0.):
    a = math.radians(angle)
    x, z = p[0]-centre[0], p[2]-centre[2]
    u, v = x*math.cos(a)-z*math.sin(a), x*math.sin(a)+z*math.cos(a)
    return abs(u) <= w/2+margin and abs(v) <= d/2+margin


def supported(p):
    return any(abs(c[1]-p[1]) < .06 and inside(p, c, w, d, a, .02) for c, w, d, _, a, _ in decks)


def blocked(p, gap):
    """No room for a standing capsule with this clearance around it."""
    x, y, z = p
    for _, c, w, h, d, a in solids:
        if c[1] < y+4.05 and c[1]+h > y+.3 and inside(p, c, w, d, a, gap):
            return True
    for c, a in panels:
        if c[1] < y+4.05 and c[1]+PANEL[1] > y+.3 and inside(p, c, PANEL[0], PANEL[2], a, gap):
            return True
    for a, b, width, *_ in ramps:
        dx, dz = b[0]-a[0], b[2]-a[2]
        run = math.hypot(dx, dz)
        along = ((x-a[0])*dx+(z-a[2])*dz)/run
        across = abs((x-a[0])*dz-(z-a[2])*dx)/run
        if across > width/2+gap or along < -gap or along > run+gap:
            continue
        top = a[1]+(b[1]-a[1])*min(1, max(0, along/run))
        if top > y+.5 and top-1.35 < y+4.05:
            return True
    return False


def clear_path(a, b, reach=11.):
    """Support underfoot and room for a full capsule. Ramps link explicitly."""
    d = math.dist(a, b)
    if abs(a[1]-b[1]) > .06 or d > reach:
        return False
    n = math.ceil(d/.5)
    side = (b[2]-a[2])/d*.5, (a[0]-b[0])/d*.5
    for i in range(n+1):
        p = [s+(t-s)*i/n for s, t in zip(a, b)]
        if blocked(p, .66) or not supported(p):
            return False
        if 0 < i < n and not all(supported((p[0]+s*side[0], p[1], p[2]+s*side[1])) for s in (-1, 1)):
            return False
        for source, _, radius, _ in transits:
            q = nodes[source][0]
            if q != tuple(b) and abs(q[1]-p[1]) < 1 and math.hypot(p[0]-q[0], p[2]-q[2]) < radius+.8:
                return False
    return True


def fill_streets():
    """Even coverage of the open floor. The authored nodes mark the doors."""
    for sector in range(6):
        for z in range(14, 60, 7):
            for x in range(-35, 36, 7):
                p = place((x+(3.5 if z % 2 else 0), 0, z), sector*60.)
                if abs(x+3.5) > z*math.tan(math.radians(30))+3.5 or blocked(p, 1.3) or not supported(p):
                    continue
                if min(math.dist(p, q) for q, _ in nodes) < 4.2 or math.hypot(p[0], p[2]) > 66:
                    continue
                if any(math.dist(p, nodes[s][0]) < r+1.6 for s, _, r, _ in transits):
                    continue
                node(p)


def bake():
    fill_streets()
    for p, _ in nodes:
        on_ramp = any(min(math.dist(p, a), math.dist(p, b)) < math.dist(a, b) and
                      abs(math.dist(p, a)+math.dist(p, b)-math.dist(a, b)) < .01 for a, b, *_ in ramps)
        assert on_ramp or (supported(p) and not blocked(p, .55)), ('waypoint without room', p)
    entrances = {a: b for a, b, _, _ in transits}
    for i, (p, exits) in enumerate(nodes):
        if i not in entrances:
            exits[:] = sorted({b for a, b in links if a == i} |
                              {j for j, (q, _) in enumerate(nodes) if i != j and clear_path(p, q)})

    def visit(reverse):
        edges = [(i, n) for i, (_, route) in enumerate(nodes) for n in route] + list(entrances.items())
        if reverse:
            edges = [(b, a) for a, b in edges]
        table = {}
        for a, b in edges:
            table.setdefault(a, []).append(b)
        start = by_point[place((0, 0, 14), 0)]
        seen, pending = {start}, [start]
        while pending:
            for b in table.get(pending.pop(), ()):
                if b not in seen:
                    seen.add(b)
                    pending.append(b)
        lost = [p for i, (p, _) in enumerate(nodes) if i not in seen]
        assert not lost, ('unreachable ' + ('from' if reverse else 'to'), start, lost[:24], len(lost))
    visit(False)
    visit(True)

    def clean(o):
        if isinstance(o, (list, tuple)):
            return [clean(v) for v in o]
        return round(o, 4) if isinstance(o, float) else o

    sections = dict(boxes=boxes, nodes=nodes, spawns=spawns, items=items, transits=transits, lights=lights,
                    vaults=vaults, stations=stations, cores=cores)
    print('Distrito', ', '.join(f'{len(v)} {k}' for k, v in sections.items()), f'{len(panels)} panels,',
          sum(len(e) for _, e in nodes), 'links')
    parts = ['"format": "distrito-1"']
    for name, entries in sections.items():
        lines = ',\n    '.join(json.dumps(clean(v)) for v in entries)
        parts.append(f'"{name}": [\n    {lines}\n  ]')
    (OUT/'distrito.json').write_text('{\n  ' + ',\n  '.join(parts)+'\n}\n', encoding='utf-8', newline='\n')


if __name__ == '__main__':
    bake()
