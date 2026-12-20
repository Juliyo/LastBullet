"""Distrito. Gameplay layout in metres, Y up. Shared by Blender and Bullet.

One sector is authored and repeated every 120 degrees, so the three squads
always play the same arena. Plain Python: run it to regenerate the server map.
build_distrito.py makes a complete build, including the render meshes.
"""
from pathlib import Path
import math
import json
import random

OUT = Path(__file__).resolve().parents[1] / 'art' / 'distrito'
OUT.mkdir(exist_ok=True)
RADIUS = 128.                     # of the hexagonal street level
EDGE = RADIUS * math.sqrt(3) / 2  # distance from the centre to each side
DOOR = 5.2
STOREY = 7.                       # from a floor to the ceiling above it
TILE = 2.15                       # a wall breaks in pieces about this wide
WIDE = 2.95                       # or this, in the big buildings
ROWS = 3                          # and as many high
SLAB = 4.4                        # the same for the floors
BEAM = 1.5                        # steel frame around every floor, it never breaks
# How a piece looks: plain wall, window, wall marked to be blown up, lintel, floor.
PLAIN, WINDOW, MARKED, LINTEL, FLOOR = range(5)
boxes, nodes, spawns, items, transits, lights = [], [], [], [], [], []
vaults, stations, cores = [], [], []
decks, ramps, solids = [], [], []
barriers = []      # whole walls, for the waypoints
cells = []         # [group, column, row, anchored, style] of each breakable box
canisters = []
dressing = []      # [prop, centre, yaw, [sx, sy, sz]]: CC0 street props from art/props
intents = []       # the solids they gather around, resolved in dress_streets()
groups = 0
links = []
by_point = {}
frame = 0.  # rotation of the sector being written, degrees


def place(p, angle=None):
    a = math.radians(frame if angle is None else angle)
    x, y, z = p
    return (round(x*math.cos(a)+z*math.sin(a), 4), round(y, 4), round(z*math.cos(a)-x*math.sin(a), 4))


def collider(kind, centre, size, angles=(0, 0, 0)):
    boxes.append([kind, centre, size, angles])


def new_group():
    global groups
    groups += 1
    return groups-1


def piece(kind, group, column, row, anchored, style, centre, size, angle):
    cells.append([group, column, row, int(anchored), style])
    collider(kind, tuple(round(v, 4) for v in centre), tuple(round(v, 4) for v in size), (0, angle, 0))


def deck(x, y, z, w, d, h=1., turn=0., style='block', fragile=False, size=SLAB):
    a = (frame+turn) % 360
    c = place((x, y, z))
    decks.append((c, w, d, h, a, style, fragile))
    if not fragile:
        collider('deck', (c[0], y-h/2, c[2]), (w, h, d), (0, a, 0))
        return
    ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))

    def at(u, v):
        return c[0]+u*ca+v*sa, y-h/2, c[2]-u*sa+v*ca
    for s in (-1, 1):
        collider('deck', at(0, s*(d-BEAM)/2), (w, h, BEAM), (0, a, 0))
        collider('deck', at(s*(w-BEAM)/2, 0), (BEAM, h, d-2*BEAM), (0, a, 0))
    iw, id_ = w-2*BEAM, d-2*BEAM
    columns, rows = max(1, round(iw/size)), max(1, round(id_/size))
    group = new_group()
    for i in range(columns):
        for j in range(rows):
            edge = i in (0, columns-1) or j in (0, rows-1)
            piece('slab', group, i, j, edge, FLOOR, at(((i+.5)/columns-.5)*iw, ((j+.5)/rows-.5)*id_),
                  (iw/columns, h, id_/rows), a)


def solid(kind, x, y, z, w, h, d, turn=0.):
    a = (frame+turn) % 360
    c = place((x, y, z))
    solids.append((kind, c, w, h, d, a))
    barriers.append((kind, c, w, h, d, a))
    if kind == 'car':
        # No box: the car model parked here collides with the pieces fitted
        # to its own mesh (tools/bake_colliders.cpp).
        pass
    else:
        collider(kind, (c[0], y+h/2, c[2]), (w, h, d), (0, a, 0))
    if kind in ('crate', 'kiosk', 'planter', 'car') and y < 1:
        intents.append((kind, x, z, w, h, d, turn, frame))


def wall(a, b, y, spans, height=STOREY, depth=.6, tile=TILE):
    """Breakable wall between two points. spans: (length, 'wall' | 'door' | 'panel').

    The bottom row stands on the floor and both ends hold on to a column.
    Whatever loses every connection to them comes down.
    """
    dx, dz = b[0]-a[0], b[1]-a[1]
    length = math.hypot(dx, dz)
    assert abs(sum(s for s, _ in spans)-length) < .001, (a, b, sum(s for s, _ in spans), length)
    turn = math.degrees(math.atan2(-dz, dx))
    angle = (frame+turn) % 360
    group = new_group()
    widths = [(size, kind, max(1, round(size/tile))) for size, kind in spans]
    last = sum(n for *_, n in widths)-1
    at, column = 0, 0
    for size, kind, count in widths:
        k = (at+size/2)/length
        low = DOOR if kind == 'door' else 0
        barriers.append((kind, place((a[0]+dx*k, y+low, a[1]+dz*k)), size, height-low, depth, angle))
        if kind == 'door':
            node(place((a[0]+dx*k, y, a[1]+dz*k)))
        for i in range(count):
            k = (at+size*(i+.5)/count)/length
            p = place((a[0]+dx*k, y, a[1]+dz*k))
            held = column+i in (0, last)
            if kind == 'door':
                piece('chunk', group, column+i, ROWS-1, held, LINTEL, (p[0], y+(DOOR+height)/2, p[2]),
                      (size/count, height-DOOR, depth), angle)
                continue
            style = MARKED if kind == 'panel' else WINDOW if size > 3.4 and i % 2 == 0 else PLAIN
            for row in range(ROWS):
                piece('chunk', group, column+i, row, held or row == 0, style,
                      (p[0], y+height*(row+.5)/ROWS, p[2]), (size/count, height/ROWS, depth), angle)
        at += size
        column += count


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


def zipline(a, b, speed=19.):
    """One way. a and b are already in world space."""
    transits.append((node(a), node(b), 1.35, round(math.dist(a, b)/speed, 3), 'zip'))


def rope(a, b):
    """A climbing rope down a facade: a is its foot on the street, b where it leaves
    the pilot on the roof. Both are already in world space. It climbs at 18 units/s."""
    transits.append((node(a), node(b), 1.35, round((b[1]-a[1])/18+.4, 3), 'rope'))


def canister(kind, x, y, z):
    canisters.append((place((x, y, z)), kind))


def item(tag, p):
    items.append((tag, node(place(p))))


def light(p, colour, direction=(0, -1, 0)):
    lights.append((place(p), direction, colour))


def bridge(a, b, width, y):
    """Straight walkway between two points in world space, a hair below y."""
    dx, dz = b[0]-a[0], b[2]-a[2]
    turn = math.degrees(math.atan2(dx, dz))
    c = (a[0]+b[0])/2, (a[2]+b[2])/2
    a2 = math.radians(-frame)    # deck() works in the frame of the sector
    local = c[0]*math.cos(a2)+c[1]*math.sin(a2), c[1]*math.cos(a2)-c[0]*math.sin(a2)
    length = math.hypot(dx, dz)
    deck(local[0], y, local[1], width, length, 1., turn-frame, 'bridge')
    for k in range(1, int(length//9)):
        t = k/int(length//9)
        node((a[0]+dx*t, y, a[2]+dz*t))


def storey(w, z0, z1, y, front, back, left, right):
    """The four walls of one floor of a big building and its steel corners."""
    x = w/2-.3
    wall((-w/2, z0+.3), (w/2, z0+.3), y, front, tile=WIDE)
    wall((-w/2, z1-.3), (w/2, z1-.3), y, back, tile=WIDE)
    wall((-x, z1-.6), (-x, z0+.6), y, left[::-1], tile=WIDE)
    wall((x, z0+.6), (x, z1-.6), y, right, tile=WIDE)
    for u in (-1, 1):
        for z in (z0+.38, z1-.38):
            solid('column', u*(w/2-.38), y, z, .9, 7, .9)


def objective(group, kind, p, size, stand):
    """A machine on the floor and the waypoint where a pilot uses it."""
    solid(kind, *p, *size)
    group.append((place(p), node(place(stand)), (frame) % 360))


def inside(p, centre, w, d, angle, margin=0.):
    a = math.radians(angle)
    x, z = p[0]-centre[0], p[2]-centre[2]
    u, v = x*math.cos(a)-z*math.sin(a), x*math.sin(a)+z*math.cos(a)
    return abs(u) <= w/2+margin and abs(v) <= d/2+margin


def grid_of(things, reach):
    """Things by square of 12 m, to look only at what is close."""
    table = {}
    for t, (x, z) in things:
        for i in range(math.floor((x-reach(t))/12), math.floor((x+reach(t))/12)+1):
            for j in range(math.floor((z-reach(t))/12), math.floor((z+reach(t))/12)+1):
                table.setdefault((i, j), []).append(t)
    return table


tables = {}


def around(name, source, centre, reach, p):
    known = tables.get(name)
    if not known or known[0] != len(source):
        known = tables[name] = len(source), grid_of([(t, centre(t)) for t in source], reach)
    return known[1].get((math.floor(p[0]/12), math.floor(p[2]/12)), ())


def supported(p):
    near = around('decks', decks, lambda t: (t[0][0], t[0][2]), lambda t: math.hypot(t[1], t[2])/2, p)
    return any(abs(c[1]-p[1]) < .06 and inside(p, c, w, d, a, .02) for c, w, d, _, a, *_ in near)


def blocked(p, gap):
    """No room for a standing capsule with this clearance around it."""
    x, y, z = p
    for _, c, w, h, d, a in around('barriers', barriers, lambda t: (t[1][0], t[1][2]),
                                   lambda t: math.hypot(t[2], t[4])/2+3, p):
        if c[1] < y+4.05 and c[1]+h > y+.3 and inside(p, c, w, d, a, gap):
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


# Street level, the plaza around the tower and its crown.
for a in (0, 60, 120):
    deck(0, 0, 0, RADIUS, 2*EDGE, 3.2, a, 'street')
    deck(0, 8, 0, 12, 12*math.sqrt(3), 1., a, 'ring')
    deck(0, 16, 0, 11, 11*math.sqrt(3), 1., a, 'ring')
    deck(0, 24, 0, 8, 8*math.sqrt(3), 1., a, 'crown')
for y in (0, 8, 16):
    for a in (0, 45, 90, 135):
        solid('tower', 0, y, 0, 7.6, 7, 3.1, a)
for a in range(0, 360, 60):
    solid('rim', 0, 0, EDGE-.35, RADIUS-.4, 3.2, .7, a) if not a else None
    if a:
        x, z = math.sin(math.radians(a))*(EDGE-.35), math.cos(math.radians(a))*(EDGE-.35)
        solid('rim', x, 0, z, RADIUS-.4, 3.2, .7, a)
item('RocketLauncherDrop', (0, 24, 0))
for a in range(0, 360, 60):
    node(place((0, 16, 8.3), a))
    node(place((0, 24, 4), a))

def skyscraper():
    """Five floors with the stairs outside, left and right in turns."""
    half, z0, z1 = 13., 72., 104.
    plain = [(6.4, 'wall'), (6, 'panel'), (6, 'wall'), (6, 'panel'), (6.4, 'wall')]
    near = [(1.2, 'wall'), (5.4, 'door'), (6.2, 'wall'), (6, 'panel'), (12, 'wall')]   # door at the front
    far = near[::-1]                                                                   # or at the back
    both = [(1.2, 'wall'), (5.4, 'door'), (5.6, 'wall'), (6, 'panel'), (6, 'wall'), (5.4, 'door'), (1.2, 'wall')]
    centre = [(4.3, 'wall'), (6, 'panel'), (5.4, 'door'), (6, 'panel'), (4.3, 'wall')]
    closed = [(4, 'wall'), (6, 'panel'), (6, 'wall'), (6, 'panel'), (4, 'wall')]
    over = [(4, 'wall'), (6, 'panel'), (9.05, 'wall'), (5.4, 'door'), (1.55, 'wall')]  # towards the bridge
    sides = {0: (near, near), 8: (far, far), 16: (near, near), 24: (far, far), 32: (near, near)}
    for y, (left, right) in sides.items():
        storey(2*half, z0, z1, y, over if y == 16 else centre if y == 0 else closed, centre if y == 0 else closed,
               left, right)
        deck(0, y+8, (z0+z1)/2, 2*half, z1-z0, fragile=True, size=5.2)
        grid = [(x, z) for x in (-8.5, 0, 8.5) for z in (76.5, 84, 92, 99.5)]
        for x, z in grid:
            free.append((x, y, z))
        light((0, y+6.6, 80), (.80, .66, .48) if y % 16 else (.34, .62, .92))
        light((0, y+6.6, 96), (.34, .62, .92) if y % 16 else (.80, .66, .48))
    for x, z in ((-8.5, 76.5), (0, 80), (8.5, 76.5), (-8.5, 92), (8.5, 88), (0, 99), (9.5, 99.5), (-9.5, 99.5),
                 (8.5, 94), (0, 92.5), (4.5, 82), (-9, 88), (0, 79)):
        free.append((x, 40, z))
    for y in (8, 24):
        wall((-12.4, 88), (12.4, 88), y, [(4, 'wall'), (5.7, 'panel'), (5.4, 'door'), (5.7, 'panel'), (4, 'wall')],
             tile=WIDE)
    # Landings and flights. The right side goes up from the front to the back.
    for y in (8, 24, 40):
        deck(half+3.5, y, 100.75, 7, 7.5)
        ramp((half+3.8, y-8, 79), (half+3.8, y, 97), 6)
        free.append((half+3.6, y, 100.5))
    for y in (16, 32):
        deck(-half-3.5, y, 75.25, 7, 7.5)
        deck(half+3.5, y, 75.25, 7, 7.5)
        deck(-half-3.5, y-8, 100.75, 7, 7.5)
        ramp((-half-3.8, y-8, 97), (-half-3.8, y, 79), 6)
        for p in ((-half-3.6, y, 75.5), (half+3.6, y, 75.5), (-half-3.6, y-8, 100.5)):
            free.append(p)
    # Walkway from the roof of the low block.
    deck(8.75, 16, 61.1, 5.4, 21.8, 1., 0, 'bridge')
    for z in (48.6, 54, 61, 68):
        node(place((8.75, 16, z)))
    objective(vaults, 'vault', (0, 8, 96), (2.6, 2.7, 2.6), (0, 8, 93))
    objective(vaults, 'vault', (0, 40, 88), (2.6, 2.7, 2.6), (0, 40, 85))
    objective(stations, 'station', (-4.5, 24, 81), (2.2, 2.9, 1.4), (-4.5, 24, 83.6))
    for x, y, z, w, d in ((-8, 0, 88, 2.4, 5), (8, 0, 88, 2.4, 5), (4.4, 16, 90, 5, 2.4), (-5, 16, 82, 2.4, 4),
                          (5, 32, 94, 2.4, 5), (-4.5, 32, 86, 5, 2.4), (7.5, 40, 82, 2.4, 4.6),
                          (-7.5, 40, 84, 4.6, 2.4)):
        solid('crate', x, y, z, w, 2.5, d)
    for kind, x, y, z in ((0, 10, 0, 100), (2, -10, 8, 78), (1, 10, 16, 99), (0, -10, 24, 99), (1, 10, 32, 77),
                          (0, -10, 40, 78), (2, 10, 24, 78)):
        canister(kind, x, y, z)
    launch((-17, 0, 58), (-half-3.6, 16, 75.5), 1.75)
    # The roof is five flights up: a rope on the front, just past the walkway, goes
    # straight there.
    rope(place((12.4, 0, 70.4)), place((12.4, 40, 74.6)))


def market():
    """Two floors of shops around an atrium and a building site on the roof."""
    half, z0, z1 = 20., 71., 103.
    near = [(1.2, 'wall'), (5.4, 'door'), (6.2, 'wall'), (6, 'panel'), (12, 'wall')]
    far = near[::-1]
    front = [(4, 'wall'), (6, 'panel'), (7.3, 'wall'), (5.4, 'door'), (7.3, 'wall'), (6, 'panel'), (4, 'wall')]
    closed = [(5, 'wall'), (6, 'panel'), (6, 'wall'), (6, 'panel'), (6, 'wall'), (6, 'panel'), (5, 'wall')]
    for y, left, right in ((0, near, near), (8, far, far)):
        storey(2*half, z0, z1, y, front if y == 0 else closed, front if y == 0 else closed, left, right)
        for x in (-13, 13):
            deck(x, y+8, 87, 14, 32, fragile=True, size=5.2)
            light((x, y+6.6, 80), (.82, .62, .44))
            light((x, y+6.6, 95), (.36, .62, .9))
        deck(0, y+8, 75, 12, 8)
        deck(0, y+8, 99, 12, 8)
    deck(0, 8, 87, 12, 4.4, 1., 0, 'bridge')
    for x in (-6.8, 6.8):
        for z in (80, 94):
            solid('pillar', x, 0, z, 1.2, 7, 1.2)
            solid('pillar', x, 8, z, 1.2, 7, 1.2)
    for y in (0, 8, 16):
        for x in (-16, -10, 10, 16):
            for z in (76.5, 84, 91, 99):
                free.append((x, y, z))
        for x, z in ((0, 75), (0, 99), (0, 87)):
            if y < 16 or z != 87:
                free.append((x, y, z))
    for x, z in ((-3, 74), (5, 75)):
        free.append((x, 16, z))
    for x, z in ((0, 80.5), (0, 93.5), (-4, 87), (4, 87)):
        free.append((x, 0, z))
    deck(half+3.5, 8, 99.75, 7, 7.5)
    ramp((half+3.8, 0, 78), (half+3.8, 8, 96), 6)
    deck(-half-3.5, 8, 99.75, 7, 7.5)
    ramp((-half-3.8, 8, 96), (-half-3.8, 16, 78), 6)
    for s in (-1, 1):
        deck(s*(half+3.5), 16, 74.25, 7, 7.5)
        free.append((s*(half+3.6), 8, 99.5))
        free.append((s*(half+3.6), 16, 74.5))
    # The building site: two bare floors that can be blown up.
    deck(-6, 24, 92, 24, 18, fragile=True, size=5.2)
    for x in (-17.2, -6, 5.2):
        for z in (84, 100.2):
            solid('column', x, 16, z, .9, 7, .9)
    ramp((14.5, 16, 80), (14.5, 24, 98), 5.6)
    deck(12, 24, 100.4, 12, 4.8)
    deck(-21.25, 24, 100.5, 6.5, 5)
    ramp((-21.5, 24, 98), (-21.5, 32, 80), 5.6)
    deck(-21.25, 32, 77.5, 6.5, 5)
    deck(-8, 32, 83, 20, 16, fragile=True, size=5.2)
    for x in (-17.2, 1.2):
        solid('column', x, 24, 90.2, .9, 7, .9)
        solid('column', x, 16, 75.9, .9, 15, .9)
    for x, z in ((14.4, 100.4), (8.5, 100.4), (1.5, 100), (-6, 99), (-14, 100), (-21.4, 100.5), (2, 92), (-6, 91.5),
                 (-14, 92), (-13, 86), (0, 86)):
        free.append((x, 24, z))
    for x, z in ((-21.4, 77.5), (-14, 78), (-14, 87), (-2, 78), (-2, 87), (-8, 78.2)):
        free.append((x, 32, z))
    light((-6, 30.6, 92), (.9, .7, .4))
    objective(vaults, 'vault', (0, 0, 87), (2.6, 2.7, 2.6), (0, 0, 84))
    objective(vaults, 'vault', (-10, 32, 82.6), (2.6, 2.7, 2.6), (-7, 32, 82.6))
    objective(stations, 'station', (14, 8, 87.4), (2.2, 2.9, 1.4), (14, 8, 84.8))
    for x, y, z, w, d in ((-13, 0, 88, 5, 2.4), (13, 0, 80, 2.4, 5), (-13, 8, 87.5, 2.4, 5), (-13, 16, 80, 5, 2.4)):
        solid('crate', x, y, z, w, 2.5, d)
    for kind, x, y, z in ((0, -17.6, 0, 79), (1, 17.6, 0, 95), (2, 17, 8, 78), (0, -17, 8, 95), (1, 8.5, 16, 85),
                          (0, 3.8, 24, 96), (0, 1, 32, 81)):
        canister(kind, x, y, z)
    launch((22, 0, 59), (half+3.6, 16, 74.5), 1.75)
    # And one on the front straight up to the top of the building site.
    rope(place((-8, 0, 69.4)), place((-8, 32, 77.4)))


TREES = 4    # variants in art/trees, one on every planter
planted = []  # (x, z, frame) of every planter: its tree goes on top


def greenery(cars, trees):
    """Parked cars, low cover that a jump clears, and planters that are stepped on."""
    for x, z, turn in cars:
        solid('car', x, 0, z, 3.6, 3.1, 8.2, turn)
    for x, z in trees:
        solid('planter', x, 0, z, 2.6, .35, 2.6)  # under the step: walked over, never a snag
        planted.append((x, z, frame))


free = []     # waypoints that are dropped when something stands there


def release():
    for p in free:
        q = place(p)
        if not blocked(q, 1.) and supported(q) and min(math.dist(q, o) for o, _ in nodes) > 2.2:
            node(q)
    free.clear()


def outskirts(sector):
    """The outer ring: a skyscraper, a market and the walkways between them."""
    global frame
    frame = sector*120.
    skyscraper()
    for x, z, w, d in ((-9, 64.5, 9, 2.8), (21, 62, 2.8, 9), (-27, 78, 2.8, 9), (28, 84, 2.8, 9), (27, 104, 9, 2.8),
                       (-26, 105, 9, 2.8), (-40, 88, 2.8, 9), (41, 89, 2.8, 9)):
        solid('crate', x, 0, z, w, 2.9, d)
    for x, z in ((-25, 66), (30, 70)):
        solid('kiosk', x, 0, z, 4.4, 4.6, 4.4)
    greenery(((-9, 58, 90), (14, 66, 80), (-36, 72, 10), (36, 76, -12), (6, 108.6, 90), (-9, 108.6, 90)),
             ((-19, 66), (-31, 84), (31, 78), (-13, 56.5), (46, 92), (-45, 98)))
    canister(0, -22, 0, 88)
    canister(2, 24, 0, 92)
    canister(1, -6, 0, 60.5)
    light((0, 7.4, 64), (.34, .60, .92))
    light((-33, 7, 94), (.5, .6, .9))
    light((33, 7, 94), (.5, .6, .9))
    right, left = place((18.4, 16, 75.2)), place((-18.4, 16, 75.2))
    roof, high = place((11.5, 40, 88)), place((-16.2, 32, 75.5))
    release()
    frame = sector*120.+60
    market()
    for x, z, w, d in ((-12, 62, 9, 2.8), (11, 57, 2.8, 8), (-33, 80, 2.8, 9), (33, 92, 2.8, 9), (-30, 99, 8, 2.8)):
        solid('crate', x, 0, z, w, 2.9, d)
    greenery(((-24, 62, 70), (25, 66, -8), (4, 108.6, 90), (-16, 108.6, 90), (-37, 90, 5), (37, 82, -5), (5, 59, 85)),
             ((-19, 66.6), (12, 67), (31, 72), (-30, 72), (30, 101), (-38, 101), (0, 56.5)))
    canister(0, 2, 0, 63)
    canister(0, -31, 0, 88)
    light((0, 7.4, 64), (.82, .62, .44))
    # A ring of walkways sixteen metres up, and ziplines above them.
    after = sector*120.+120
    bridge(right, place((-25.4, 16, 74.5)), 5, 15.98)
    bridge(place((25.4, 16, 74.5)), place((-18.4, 16, 75.2), after), 5, 15.98)
    release()
    zipline(roof, place((-14, 32, 87)), 24.)
    zipline(place((-2, 32, 87)), place((-16.6, 32, 75.5), after), 24.)
    zipline(place((0, 40, 75), sector*120.), place((0, 24, 4), sector*120.), 26.)
    frame = sector*120.


for sector in range(3):
    frame = sector*120.
    # ---------------------------------------------------------- the block --
    deck(0, 8, 34, 32, 24, fragile=True)
    deck(-2, 16, 39, 20, 14, fragile=True)
    deck(0, 7.98, 16.4, 5, 12.4, 1., 0, 'bridge')   # to the tower
    wall((-16, 28), (16, 28), 0, [(3, 'wall'), (6, 'panel'), (4.3, 'wall'), (5.4, 'door'), (4.3, 'wall'),
                                  (6, 'panel'), (3, 'wall')])
    wall((-16, 45.7), (16, 45.7), 0, [(16, 'wall'), (6, 'panel'), (2, 'wall'), (5.4, 'door'), (2.6, 'wall')])
    wall((-15.7, 45.4), (-15.7, 28.3), 0, [(1.3, 'wall'), (6, 'panel'), (2.4, 'wall'), (5.4, 'door'), (2, 'wall')])
    wall((15.7, 28.3), (15.7, 45.4), 0, [(1.5, 'wall'), (6, 'panel'), (2.2, 'wall'), (5.4, 'door'), (2, 'wall')])
    for x in (-14.4, -6, 6, 14.4):
        solid('pillar', x, 0, 23.2, 1.3, 7, 1.3)
    # The steel skeleton stays up when the walls are gone.
    for x in (-15.62, 15.62):
        for z in (28.08, 45.62):
            solid('column', x, 0, z, .9, 7, .9)
    for x in (-11.62, 7.62):
        for z in (32.38, 45.62):
            solid('column', x, 8, z, .9, 7, .9)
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
    solid('crate', -4.5, 16, 40.4, 1.6, 2.4, 3.6)
    objective(vaults, 'vault', (3.6, 16, 40.4), (2.6, 2.7, 2.6), (3.6, 16, 37.4))
    objective(stations, 'station', (-3, 8, 40), (2.2, 2.9, 1.4), (-3, 8, 37.4))
    launch((5.2, 16, 34.6), (0, 16, 6.9), 1.55)
    link(place((0, 16, 8.3)), place((0, 8, 14)), False)
    link(place((0, 24, 4)), place((0, 8, 14)), False)
    item('LifeObject', (9.5, 0, 39))
    item('LifeObject', (5, 8, 36))
    item('AsaltoDrop', (4.6, 8, 25))
    item('SniperDrop', (5.5, 16, 44.4))
    for x, z in ((30, 98), (37, 96), (33, 90), (23, 98), (37, 102), (-30, 98), (-37, 96), (-33, 90), (-23, 98), (-37, 102)):
        spawns.append(node(place((x, 0, z))))
    cores.append(node(place((-4, 8, 29.5))))
    canister(0, -13.6, 0, 43.4)
    canister(1, 12.6, 0, 36.5)
    canister(0, 13.8, 8, 23.6)
    canister(1, -8.5, 8, 34.6)
    canister(0, -10.5, 16, 33.4)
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
    node(place((11.6, 16, 47.6)))

    # -------------------------------------------- the plaza between blocks --
    frame = sector*120. + 60
    deck(0, 7.99, 26.4, 33.4, 5, 1., 0, 'bridge')
    ramp((0, 0, 48), (0, 8, 28.9), 7)
    # A hut with the second station. Open towards the ramp.
    deck(17, 8, 44, 8, 8, 1., 0, 'hut')
    for x in (13.5, 20.5):
        for z in (40.5, 47.5):
            solid('pillar', x, 0, z, 1, 7, 1)
    wall((14, 47.5), (20, 47.5), 0, [(6, 'panel')], depth=.5)
    wall((14, 40.5), (20, 40.5), 0, [(6, 'panel')], depth=.5)
    wall((20.5, 47), (20.5, 41), 0, [(6, 'panel')], depth=.5)
    # Round trip over the roofs: block, hut, next block.
    over, hut = place((14.2, 16, 48.7), sector*120.), place((15.6, 8, 42.4))
    zipline(over, hut)
    link(over, place((11.6, 16, 47.6), sector*120.))
    link(hut, place((15.6, 0, 53.4)), False)
    canister(0, -19, 0, 40.5)
    canister(1, 8.6, 0, 47.5)
    canister(0, 6, 0, 23.5)
    canister(0, 13, 8, 27.4)
    objective(stations, 'station', (17.8, 0, 44), (1.4, 2.9, 2.2), (15, 0, 44))
    objective(vaults, 'vault', (-16, 0, 44), (2.6, 2.7, 2.6), (-16, 0, 41))
    solid('crate', -21, 0, 43, 1.6, 2.4, 5)
    solid('crate', -14, 0, 50, 6, 2.4, 1.6)
    solid('crate', -9, 0, 21.5, 5, 2.4, 1.8)
    solid('crate', 9, 0, 21.5, 5, 2.4, 1.8)
    solid('kiosk', 11, 0, 31.5, 4.4, 4.6, 4.4)
    solid('kiosk', -11, 0, 31.5, 4.4, 4.6, 4.4)

    item('RocketLauncherDrop', (0, 8, 26.4))
    item('AsaltoDrop', (-6.4, 0, 33))
    item('LifeObject', (7, 0, 54))
    if sector < 2:
        cores.append(node(place((7.4, 0, 37))))
    outskirts(sector)
    frame = sector*120. + 60
    light((16, 6.7, 44), (.31, .64, .92))
    light((0, 6.7, 25), (.82, .62, .44))
    light((-16, 7, 44), (.80, .62, .42))
    for x in (-13, -7, 6, 12):
        node(place((x, 8, 26.4)))
    for x, z in ((0, 53), (7.4, 44), (11, 44), (-7, 44), (0, 23), (-10.5, 41)):
        node(place((x, 0, z)))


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
        for source, _, radius, *_ in transits:
            q = nodes[source][0]
            if q != tuple(b) and abs(q[1]-p[1]) < 1 and math.hypot(p[0]-q[0], p[2]-q[2]) < radius+.8:
                return False
    return True


PROPS = json.loads((OUT.parent/'props'/'props.json').read_text())
# Waypoints that a pile of props once cut off from the rest: nothing is piled near them.
AVOID_FILE = Path(__file__).with_name('distrito_avoid.json')
AVOID = json.loads(AVOID_FILE.read_text()) if AVOID_FILE.exists() else []
# The pilot is 3.8 units tall: two units to the metre keep the imported props
# (modelled in metres) in proportion with the pilots and the buildings.
SCALE = 2.
CARS = ('Sedan', 'Taxi', 'Hatchback', 'Wagon', 'Police', 'CoveredCar')
# What piles up against each kind of solid: a few choices, each a row of props.
PILES = {
    'crate': (('WoodCrate2', 'PlasticCrate'), ('BarrelRed', 'BarrelBlue'), ('TrashBag', 'TrashBag', 'Cardboard'),
              ('Generator', 'Jerrycan'), ('BarrelOld', 'Tyre'), ('Propane', 'WoodCrate'), ('HandTruck', 'Cardboard')),
    'kiosk': (('TrashCan', ), ('WetFloor', 'Cardboard'), ('Utility', ), ('AirCon', ), ('TrashBag', 'TrashCan')),
    'planter': ((), ),  # nothing around the trees: the bots walk past them
}


def room_for(c, w, d, a, parent=None):
    """A footprint on the street, clear of solids, ramps, waypoints and canisters."""
    radius = math.hypot(w, d)/2
    ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
    points = [c] + [(c[0]+u*w/2*ca+v*d/2*sa, 0, c[2]-u*w/2*sa+v*d/2*ca) for u in (-1, 1) for v in (-1, 1)]
    if not all(supported(p) for p in points):
        return False
    for _, o, ow, oh, od, oa in around('barriers', barriers, lambda t: (t[1][0], t[1][2]),
                                       lambda t: math.hypot(t[2], t[4])/2+3, c):
        if o[1] < 2.5 and o[1]+oh > 0 and any(inside(p, o, ow, od, oa, .02) for p in points):
            return False
        if o[1] < 2.5 and o[1]+oh > 0 and inside(o, c, w, d, a, .02):
            return False
        # Never narrow a passage: keep a corridor to everything but the solid it leans on.
        if o[1] < 4 and o[1]+oh > .3 and o not in (parent or ()) and any(inside(p, o, ow, od, oa, 2.2) for p in points):
            return False
    for a_, b, width, *_ in ramps:
        if min(math.dist(c, a_), math.dist(c, b)) < math.dist(a_, b)+radius:
            dx, dz = b[0]-a_[0], b[2]-a_[2]
            run = math.hypot(dx, dz)
            along = ((c[0]-a_[0])*dx+(c[2]-a_[2])*dz)/run
            across = abs((c[0]-a_[0])*dz-(c[2]-a_[2])*dx)/run
            if across < width/2+radius+.5 and -radius-.5 < along < run+radius+.5:
                return False
    if any(abs(p[1]) < 1.5 and math.dist(p, c) < radius+1.1 for p, _ in nodes):
        return False
    return all(math.dist(p, c) > radius+1.5 for p, _ in canisters)


def dress(name, local, yaw, frame_, scale=None, solid_=True, parent=None, collide=None):
    """solid_ keeps it clear of the rest; collide makes it block (its fitted mesh)."""
    global frame
    frame = frame_
    c = place(local)
    a = (frame_+yaw) % 360
    w, h, d = PROPS[name]
    s = scale or [SCALE]*3
    w, h, d = w*s[0], h*s[1], d*s[2]
    if solid_ and any(math.hypot(c[0]-x, c[2]-z) < 8 for x, z in AVOID):
        return False
    if solid_ and not room_for(c, w, d, a, parent):
        return False
    collide = solid_ if collide is None else collide
    dressing.append([name, c, round(a, 2), [round(v, 3) for v in s], int(collide)])
    if solid_:
        barriers.append(('prop', c, w, h, d, a))
    return True


def dress_streets():
    """Cars where the parking boxes are, and props piled against the rest."""
    global frame
    for kind, x, z, w, h, d, turn, sector in intents:
        rng = random.Random(f'{kind}{x:.1f}{z:.1f}{turn:.0f}')
        if kind == 'car':
            # One scale for the three axes: a car keeps its own shape, as long
            # as its parking box allows. Its mesh is its collider.
            name = rng.choice(CARS)
            pw, ph, pd = PROPS[name]
            k = min((w-.06)/pw, (d-.06)/pd)
            dress(name, (x, 0, z), turn, sector, [k, k, k], False, collide=True)
            continue
        for _ in range(2 if kind == 'crate' else 1):
            pile = rng.choice(PILES[kind])
            side = rng.randrange(4)
            q = math.radians(turn+side*90)
            # Out of the face of this side, and along it.
            n = (math.sin(q), math.cos(q))
            t = (math.cos(q), -math.sin(q))
            depth, length = (d, w) if side % 2 == 0 else (w, d)
            at = rng.uniform(-.35, .35)*length
            frame = sector
            parent = place((x, 0, z))
            parent = next((b[1] for b in barriers if b[0] == kind and abs(b[1][0]-parent[0]) < .01 and
                           abs(b[1][2]-parent[2]) < .01), None)
            pile_props = []
            for name in pile:
                pw, _, pd = (v*SCALE for v in PROPS[name])
                out = depth/2+pd/2+.06
                local = (x+n[0]*out+t[0]*at, 0, z+n[1]*out+t[1]*at)
                if dress(name, local, turn+side*90+rng.uniform(-12, 12), sector, parent=[parent]+pile_props):
                    pile_props.append(dressing[-1][1])
                    at += pw/2+rng.uniform(.25, .5)+(PROPS[pile[min(pile.index(name)+1, len(pile)-1)]][0]*SCALE)/2


def fill_streets():
    """Even coverage of the open floor. The authored nodes mark the doors."""
    for sector in range(6):
        for z in range(14, 108, 7):
            for x in range(-63, 64, 7):
                p = place((x+(3.5 if z % 2 else 0), 0, z), sector*60.)
                if abs(x+3.5) > z*math.tan(math.radians(30))+3.5 or blocked(p, 1.3) or not supported(p):
                    continue
                if min(math.dist(p, q) for q, _ in nodes) < 4.6 or z > EDGE-5:
                    continue
                if any(abs(o[1]) < .1 and math.dist(p, o) < 2.6 for _, o, *_ in dressing):
                    continue
                if any(math.dist(p, nodes[s][0]) < r+1.6 for s, _, r, *_ in transits):
                    continue
                node(p)


def bake():
    # The trees block: trunk and crown collide with the pieces fitted to them.
    for x, z, sector in planted:
        k = int(abs(x*7.3+z*3.1)) % TREES
        PROPS.setdefault(f'trees/Tree{k}', [1, 1, 1])
        dress(f'trees/Tree{k}', (x, .35, z), (x*37+z*11) % 360, sector, [1, 1, 1], False, collide=True)
    dress_streets()
    fill_streets()
    for p, _ in nodes:
        on_ramp = any(min(math.dist(p, a), math.dist(p, b)) < math.dist(a, b) and
                      abs(math.dist(p, a)+math.dist(p, b)-math.dist(a, b)) < .01 for a, b, *_ in ramps)
        assert on_ramp or (supported(p) and not blocked(p, .55)), ('waypoint without room', p)
    for a, b, *rest in transits:    # nothing may hang in the way of a zipline
        if rest[-1] == 'zip':
            p, q = nodes[a][0], nodes[b][0]
            steps = int(math.dist(p, q)/.7)
            for k in range(3, steps-2):
                at = tuple(p[i]+(q[i]-p[i])*k/steps for i in range(3))
                if blocked((at[0], at[1]+.05, at[2]), .5):
                    print('zipline blocked', [round(v, 1) for v in p], [round(v, 1) for v in q], 'at',
                          [round(v, 1) for v in at])
                    break
    entrances = {a: b for a, b, *_ in transits}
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
        if lost:
            for p in lost:
                if abs(math.degrees(math.atan2(p[0], p[2]))-30) < 60:
                    for turn in (0, 60):
                        q = place(p, -turn)
                        if abs(math.degrees(math.atan2(q[0], q[2]))) <= 30:
                            print("unreachable", "from" if reverse else "to", turn, q)
        if lost and __name__ == '__main__':
            AVOID_FILE.write_text(json.dumps(sorted(AVOID+[[round(p[0], 1), round(p[2], 1)] for p in lost]))+'\n')
            print('props cut off', len(lost), 'waypoints: run again')
            raise SystemExit(2)
        assert not lost, len(lost)
    visit(False)
    visit(True)

    def clean(o):
        if isinstance(o, (list, tuple)):
            return [clean(v) for v in o]
        return round(o, 4) if isinstance(o, float) else o

    sections = dict(boxes=boxes, nodes=nodes, spawns=spawns, items=items, transits=transits, lights=lights,
                    vaults=vaults, stations=stations, cores=cores,
                    cells=cells, canisters=canisters, dressing=dressing)
    print('Distrito', ', '.join(f'{len(v)} {k}' for k, v in sections.items()), f'{groups} groups,',
          sum(len(e) for _, e in nodes), 'links')
    parts = ['"format": "distrito-2"']
    for name, entries in sections.items():
        lines = ',\n    '.join(json.dumps(clean(v)) for v in entries)
        parts.append(f'"{name}": [\n    {lines}\n  ]')
    (OUT/'distrito.json').write_text('{\n  ' + ',\n  '.join(parts)+'\n}\n', encoding='utf-8', newline='\n')


if __name__ == '__main__':
    bake()
