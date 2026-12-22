"""Haneul. Gameplay layout in metres, Y up. Shared by Blender and Bullet.

Rooftops over the clouds, by day, no two alike: a market, gardens, a park with a
hotel, a freight yard, and an old press at the end of two long bridges. Between
them rises a skyscraper that is still being built: only the two floors at its
top are played, and the way up is a cable. Each place is out of sight of most of the others: other skyscrapers stand
in the gaps, and buildings across the long streets.
The roofs and the bridges at street level (y = 0) never fall, so nothing that is
blown up can split the map; the buildings on top and the walkways between their
upper floors carry their own weight and come down.

Plain Python: run it to regenerate the server map. build_haneul.py makes a
complete build, including the render meshes.
"""
from pathlib import Path
import json
import math
import random

OUT = Path(__file__).resolve().parents[1] / 'art' / 'haneul'
OUT.mkdir(exist_ok=True)
DOOR, THICK = 5.2, .8
STOREY = 8-THICK
SILL, HEAD = 1.5, 5.2
FLOOR_GRAIN, WALL_GRAIN, POST_GRAIN = 3.1, 2.9, 2.6
CONCRETE, BRICK, PLASTER, GLASS, STEEL, WOOD = range(6)
RAW, FACADE, ACCENT, INTERIOR, TILES, BOARDS, CEILING, ROOF, PANE, METAL, CRATE = range(11)
# Whose colours a building wears (the shader has them): one for each place.
LOBBY, PLANT, HANOK, WORKS, DEPOT, CAFE = range(4, 10)

boxes, nodes, spawns, items, transits, lights = [], [], [], [], [], []
vaults, stations, cores, canisters, dressing = [], [], [], [], []
slabs, sites = [], []
decks = []       # x0, x1, z0, z1, y: whatever can be stood on
fixed = []       # the ones that never fall: podiums and footbridges
ramps = []       # a, b, width
barriers = []    # x0, x1, y0, y1, z0, z1
solids = []      # kind, centre, w, h, d, turn: what the art draws
pylons = []      # x, z of the piers over the void
rails = []       # x0, z0, x1, z1
links, by_point, wanted = [], {}, set()
site = None      # index, tone, centre


def rounded(p):
    return tuple(round(v, 4) for v in p)


def node(p, must=False):
    p = rounded(p)
    if p not in by_point:
        by_point[p] = len(nodes)
        nodes.append([p, []])
    if must:
        wanted.add(by_point[p])
    return by_point[p]


def begin(tone, x, z):
    global site
    site = len(sites), tone, (x, z)
    sites.append(0.)


def outdoors():
    global site
    site = None


def slab(corner, u, v, size, stuff, front, back=None, rim=None, grain=3., loose=False):
    back = front if back is None else back
    slabs.append([site[0], site[1], rounded(corner), rounded(u), rounded(v), list(size), stuff, front, back,
                  back if rim is None else rim, grain, int(loose)])


def deck(x0, x1, z0, z1, y, above=TILES, below=CEILING, stuff=CONCRETE, thick=THICK, rim=ACCENT):
    slab((x0, y-thick, z1), (1, 0, 0), (0, 0, -1), (x1-x0, z1-z0, thick), stuff, above, below, rim, FLOOR_GRAIN)
    decks.append((x0, x1, z0, z1, y))
    barriers.append((x0, x1, y-thick, y-.05, z0, z1))


def storey_floor(x0, x1, z0, z1, y, hole=None, **look):
    """A floor, in strips around its opening."""
    if not hole:
        deck(x0, x1, z0, z1, y, **look)
        return
    a, b, c, d = hole
    for strip in ((x0, x1, z0, c), (x0, x1, d, z1), (x0, a, c, d), (b, x1, c, d)):
        if strip[1]-strip[0] > .1 and strip[3]-strip[2] > .1:
            deck(*strip, y, **look)


def post(x, y, z, h=STOREY, w=.9, finish=INTERIOR, stuff=CONCRETE):
    slab((x-w/2, y, z-w/2), (1, 0, 0), (0, 1, 0), (w, h, w), stuff, finish, grain=POST_GRAIN)
    barriers.append((x-w/2, x+w/2, y, y+h, z-w/2, z+w/2))


def podium(x0, x1, z0, z1, thick=3.2):
    boxes.append(['deck', ((x0+x1)/2, -thick/2, (z0+z1)/2), (x1-x0, thick, z1-z0), (0, 0, 0)])
    decks.append((x0, x1, z0, z1, 0.))
    fixed.append((x0, x1, z0, z1, thick))


def solid(kind, x, z, w, h, d, turn=0., y=0.):
    """On the ground it never moves; on a floor it is loose and falls with it."""
    if turn % 180 == 90:
        w, d = d, w
    if y > 1:
        slab((x-w/2, y+.02, z+d/2), (1, 0, 0), (0, 0, -1), (w, d, h), WOOD, CRATE, grain=9., loose=True)
    else:
        solids.append((kind, (x, y, z), w, h, d, turn))
        boxes.append([kind, (x, y+h/2, z), (w, h, d), (0, 0, 0)])
    barriers.append((x-w/2, x+w/2, y, y+h, z-d/2, z+d/2))


def rail(x0, z0, x1, z1):
    """A parapet that a jump clears."""
    if math.hypot(x1-x0, z1-z0) < .5:
        return
    rails.append((x0, z0, x1, z1))
    cx, cz, w, d = (x0+x1)/2, (z0+z1)/2, abs(x1-x0)+.4, abs(z1-z0)+.4
    boxes.append(['rail', (cx, .65, cz), (w, 1.3, d), (0, 0, 0)])
    barriers.append((cx-w/2, cx+w/2, 0, 1.3, cz-d/2, cz+d/2))


def facade(a, b, y, doors=(), fill='glass', bay=7., height=STOREY, depth=.6, stuff=None, front=None):
    """A wall along an axis, from a to b (x, z). doors: where, along that axis.
    fill: glass (a curtain wall), window, solid or open (doors as wide as the bays)."""
    along = 0 if a[1] == b[1] else 1
    if a[along] > b[along]:
        a, b = b, a
    start, end = a[along], b[along]
    out = [0, 0]
    out[1-along] = 1 if a[1-along] > site[2][1-along] else -1
    # u x up looks outwards.
    forward = 1 if (along == 0) == (out[1-along] > 0) else -1
    u = [0, 0, 0]
    u[2*along] = forward
    if stuff is None:
        stuff = CONCRETE if fill in ('glass', 'open') else BRICK
    front = (ACCENT if y < 1 else FACADE) if front is None else front

    def piece(s, e, low, high, stuff, front, back, thick, grain):
        if e-s < .05 or high-low < .05:
            return
        p = [0, y+low, 0]
        p[2*along] = s if forward > 0 else e
        p[2*(1-along)] = a[1-along]-out[1-along]*thick/2
        slab(p, u, (0, 1, 0), (e-s, high-low, thick), stuff, front, back, front if stuff != GLASS else PANE, grain)

    def solid_part(s, e, low=0., high=height):
        piece(s, e, low, high, stuff, front, INTERIOR, depth, WALL_GRAIN)

    def barrier(s, e, low):
        box = [0, 0, y+low, y+height, 0, 0]
        i, j = (0, 4) if along == 0 else (4, 0)
        box[i], box[i+1] = s, e
        box[j], box[j+1] = a[1-along]-depth/2, a[1-along]+depth/2
        barriers.append(tuple(box))

    pieces, at = [], start
    for c in sorted(doors):
        pieces += [(at, c-2.7, None), (c-2.7, c+2.7, 'door')]
        at = c+2.7
    pieces.append((at, end, None))
    for s, e, kind in pieces:
        if e-s < .05:
            continue
        if kind == 'door':
            solid_part(s, e, DOOR)
            barrier(s, e, DOOR)
            p = [0, y, 0]
            p[2*along], p[2*(1-along)] = (s+e)/2, a[1-along]
            node(p)
            continue
        if fill != 'open':
            barrier(s, e, 0)
        n = round((e-s)/bay)
        if fill == 'solid' or n == 0:
            solid_part(s, e)
            continue
        size = (e-s)/n
        side = .45 if fill == 'glass' else .5 if fill == 'open' else max(.8, (size-4.4)/2)
        low, high = (.45, 6.3) if fill == 'glass' else (0, 6.3) if fill == 'open' else (SILL, HEAD)
        edges = [s] + [s+size*k for k in range(1, n)] + [e]
        for p, q in zip(edges, edges[1:]):
            solid_part(p, p+side)
            solid_part(q-side, q)
            solid_part(p+side, q-side, high)
            if fill != 'open':
                solid_part(p+side, q-side, 0, low)
                piece(p+side, q-side, low, high, GLASS, PANE, PANE, .1, 2.2)
        if fill == 'open':
            for p, q in zip(edges, edges[1:]):
                barrier(p, p+side, 0)
                barrier(q-side, q, 0)


def box_walls(x0, x1, z0, z1, y, north=(), south=(), west=(), east=(), **look):
    """The four walls of a floor. north is towards -z."""
    q = look.get('depth', .6)/2
    facade((x0, z0+q), (x1, z0+q), y, north, **look)
    facade((x0, z1-q), (x1, z1-q), y, south, **look)
    facade((x0+q, z0+2*q), (x0+q, z1-2*q), y, west, **look)
    facade((x1-q, z0+2*q), (x1-q, z1-2*q), y, east, **look)


def ramp(a, b, width, thick=.7, above=TILES):
    v = [t-s for s, t in zip(a, b)]
    rise = math.hypot(*v)
    v = [c/rise for c in v]
    flat = math.hypot(v[0], v[2])
    n = -v[0]*v[1]/flat, flat, -v[2]*v[1]/flat
    u = v[1]*n[2]-v[2]*n[1], v[2]*n[0]-v[0]*n[2], v[0]*n[1]-v[1]*n[0]
    slab([a[i]-u[i]*width/2-n[i]*thick for i in range(3)], u, v, (width, rise-.05, thick), CONCRETE, above, CEILING,
         ACCENT, FLOOR_GRAIN)
    ramps.append((a, b, width))
    path = [node([s+(t-s)*i/4 for s, t in zip(a, b)]) for i in range(5)]
    for p, q in zip(path, path[1:]):
        links.extend(((p, q), (q, p)))
    # Straight on from both ends, to get in and out squarely.
    back = [a[0]-v[0]/flat*2.4, a[1], a[2]-v[2]/flat*2.4]
    on = [b[0]+v[0]/flat*2.4, b[1], b[2]+v[2]/flat*2.4]
    free.extend((back, on))


def flight(axis, across, start, end, y, inner, landing=7.5, width=5., start_deck=None):
    """Stairs outside a wall, along x or z. inner: where the wall is; it takes 6 m
    from there. The landing goes on past the end. start_deck: how far the floor it
    starts from goes back, when that is not the ground."""
    s = 1 if end > start else -1
    low, high = min(inner, 2*across-inner), max(inner, 2*across-inner)
    outer = low if inner == high else high
    edge = outer+(.45 if outer < inner else -.45)

    def at(t, h):
        return (t, h, across) if axis == 'x' else (across, h, t)

    def plate(p, q, h):
        p, q = min(p, q), max(p, q)
        deck(*((p, q, low, high) if axis == 'x' else (low, high, p, q)), h)

    def leg(t, h):
        x, _, z = (t, 0, edge) if axis == 'x' else (edge, 0, t)
        post(x, 0, z, h-THICK, .8, ACCENT)
    ramp(at(start, y), at(end, y+8), width)
    if landing:
        plate(end, end+s*landing, y+8)
        leg(end+s*.45, y+8)
        leg(end+s*(landing-.45), y+8)
        free.append(at(end+s*landing/2, y+8))
    if start_deck:
        plate(start-s*start_deck, start, y)
        leg(start-s*.45, y)
        leg(start-s*(start_deck-.45), y)
        free.append(at(start-s*start_deck/2, y))


def walkway(axis, across, start, end, y, width=5.4):
    """Between two buildings, a hair away from both, on its own piers."""
    begin(PLANT, across if axis == 'z' else (start+end)/2, across if axis == 'x' else (start+end)/2)
    start, end = min(start, end)+.05, max(start, end)-.05
    w = width/2
    deck(*((start, end, across-w, across+w) if axis == 'x' else (across-w, across+w, start, end)), y-.02, above=BOARDS)
    count = max(2, math.ceil((end-start-4)/11.5)+1)
    for k in range(count):
        t = start+2+(end-start-4)*k/(count-1)
        x, z = (t, across) if axis == 'x' else (across, t)
        post(x, 0, z, y-.02-THICK, 1.1, ACCENT)
        if not any(a <= x <= b and c <= z <= d for a, b, c, d, _ in fixed):
            pylons.append((x, z))
            boxes.append(['pier', (x, -1.6, z), (2, 3.2, 2), (0, 0, 0)])
    outdoors()


def launch(a, b, flight_):
    transits.append((node(a, True), node(b, True), 2.05, flight_))


def zipline(a, b, speed=24.):
    transits.append((node(a, True), node(b, True), 1.35, round(math.dist(a, b)/speed, 3), 'zip'))


def rope(a, b):
    transits.append((node(a, True), node(b, True), 1.35, round((b[1]-a[1])/18+.4, 3), 'rope'))


def objective(group, kind, p, stand):
    size = (2.6, 2.7, 2.6) if kind == 'vault' else (2.2, 2.9, 1.4)
    x, y, z = p
    turn = abs(stand[0]-x) > abs(stand[2]-z)
    w, h, d = (size[2], size[1], size[0]) if turn else size
    boxes.append([kind, (x, y+h/2, z), (w, h, d), (0, 0, 0)])
    barriers.append((x-w/2, x+w/2, y, y+h, z-d/2, z+d/2))
    group.append((p, node(stand, True), round(math.degrees(math.atan2(stand[0]-x, stand[2]-z)) % 360, 2)))


def light(x, y, z, warm=True):
    lights.append(((x, y, z), (0, -1, 0), (.84, .76, .62) if warm else (.42, .62, .84)))


def crates(*where):
    for x, y, z, w, d in where:
        solid('crate', x, z, w, 2.5, d, 0, y)


def barrels(*where):
    for kind, x, y, z in where:
        canisters.append(((x, y, z), kind))


free = []        # waypoints that are dropped when something stands there

# ---------------------------------------------------------------- the podiums --
# Five roofs of different shapes. The market in the north and the gardens in the
# west share a street with the works, in the middle; the park and the hotel are
# across the void to the east; the depot hangs south of all, and the press is
# alone at the far end of two long bridges.
NORTH = ((-80, 52, -170, -92), (-56, 40, -188, -170))
WEST = ((-156, -58, -76, -8), (-58, -30, -58, -14))
STREET = ((-100, -30, -92, -76),)
MIDDLE = ((-30, 52, -92, -70), (-30, -20, -70, -44), (-2, 52, -70, -44), (-30, 52, -44, -14))
EAST = ((80, 152, -158, -100), (74, 156, -100, -10))
SOUTH = ((-42, 60, 10, 66), (60, 108, 10, 50), (60, 84, 50, 60))
PRESS = ((-46, 52, 126, 188), (-30, 18, 188, 200))
# Platforms for cleaning windows, hung over the void: the brave jump across.
STONES = ((59, 70, -152, -140), (58, 69, -131, -119), (60, 71, -113, -103))
roofs = NORTH+WEST+STREET+MIDDLE+EAST+SOUTH+PRESS
for g in roofs:
    podium(*g)
for g in STONES:
    podium(*g, thick=1.4)
# Where each squad starts: market, park, press and gardens.
HOMES = ((-10, -184), (146, -148), (-36, 184), (-150, -40))
bridges = ((52, 74, -98.5, -91.5), (-40.5, -33.5, -14, 10), (98, 105, -10, 10),
           (-20, 6, 66, 126), (30, 40, 66, 126))
for g in bridges:
    podium(*g, thick=1.2)
# The mast of the crane, in its pit.
boxes.append(['mast', (-11, 19, -57), (2.2, 126, 2.2), (0, 0, 0)])
barriers.append((-12.1, -9.9, -44, 82, -58.1, -55.9))
# Other skyscrapers, that go on up between the roofs. Nobody gets there: they
# are what keeps one half of the map out of sight of the other.
NEIGHBOURS = ((-114, -72, 20, 66, 58), (70, 114, 74, 118, 78), (57, 69, -34, -8, 46), (-134, -98, -150, -110, 52),
              (12, 54, -10.5, 6.5, 38), (64, 94, -6.5, 6.5, 44), (-50, -45, 14, 60, 34), (-72, -61.5, -8, 12, 30))
for x0, x1, z0, z1, top in NEIGHBOURS:
    boxes.append(['neighbour', ((x0+x1)/2, top/2-10, (z0+z1)/2), (x1-x0, top+20, z1-z0), (0, 0, 0)])
    barriers.append((x0, x1, -20, top, z0, z1))


def parapets():
    """Along every edge over the void, open where another roof or a bridge starts."""
    grounds = [g[:4] for g in fixed]
    for g in grounds:
        x0, x1, z0, z1 = g
        if g in STONES or g in bridges and x1-x0 < 24:
            continue
        for axis, across, lo, hi in (('x', z0, x0, x1), ('x', z1, x0, x1), ('z', x0, z0, z1), ('z', x1, z0, z1)):
            inward = .2 if across in (x0, z0) and (axis == 'x') == (across == z0) else -.2
            gaps = []
            for q in grounds:
                if q == g:
                    continue
                a, b, c, d = q if axis == 'x' else (q[2], q[3], q[0], q[1])
                if c-.3 <= across <= d+.3 and b > lo and a < hi:
                    gaps.append((max(a, lo), min(b, hi)))
            # Facing the hanging platforms there is nothing to climb over.
            if axis == 'z' and across in (52, 80):
                gaps += [(c, d) for _, _, c, d in STONES]
            at = lo
            for a, b in sorted(gaps)+[(hi, hi)]:
                if a > at:
                    rail(*((at, across+inward, a, across+inward) if axis == 'x' else (across+inward, at, across+inward, a)))
                at = max(at, b)


parapets()


def ground_solids(*entries):
    for x, z, w, h, d, kind in entries:
        solid(kind, x, z, w, h, d)


def grid(xs, zs, y, h=STOREY, w=.9, skip=(), **look):
    for x in xs:
        for z in zs:
            if (x, z) not in skip:
                post(x, y, z, h, w, **look)


# ------------------------------------------------ the skyscraper, half made --
# It stands high above the rest and nobody gets into it: what is played is the
# top, two floors of bare concrete. A cable is the way there.
SUMMIT = 48.
boxes.append(['shaft', (25, SUMMIT/2, -46), (44, SUMMIT, 40), (0, 0, 0)])
decks.append((3, 47, -66, -26, SUMMIT))
barriers.append((3, 47, 0, SUMMIT-.05, -66, -26))
begin(WORKS, 25, -46)
storey_floor(11.4, 47, -66, -26, 56, (16, 34, -53, -39), above=RAW)
deck(3, 11.4, -66, -44, 56, above=RAW)
for x in (4, 14, 25, 36, 46):
    for z in (-65, -55, -46, -37, -27):
        if (x, z) in ((25, -46), (4, -37), (4, -27)):
            continue
        post(x, SUMMIT, z, w=1.1)
        # And the columns of the next floor, that is not there yet.
        if (x, z) in ((14, -65), (25, -65), (36, -65), (46, -65), (46, -55), (46, -46), (14, -27), (25, -27)):
            post(x, 56, z, 9 if z == -65 or x == 46 else 4.6, 1.)
for x0, x1, z in ((13.5, 46.5, -65),):
    slab((x0, 65, z+.5), (1, 0, 0), (0, 0, -1), (x1-x0, 1, .9), CONCRETE, RAW, RAW, RAW, FLOOR_GRAIN)
slab((45.5, 65, -45.5), (1, 0, 0), (0, 0, -1), (1, 19, .9), CONCRETE, RAW, RAW, RAW, FLOOR_GRAIN)
ramp((34, 48, -51), (16, 56, -51), 4)
ramp((7.2, 48, -26.6), (7.2, 56, -44), 5)
RAWWALL = dict(fill='solid', stuff=BRICK, depth=.5, front=RAW)
BOARDED = dict(fill='solid', stuff=WOOD, depth=.3, front=ACCENT)
for a, b, y in (((15, -65), (24, -65), 48), ((46, -45), (46, -38), 48), ((26, -27), (35, -27), 48), ((4, -54), (4, -47), 48),
                ((25, -38), (25, -28), 48)):
    facade(a, b, y, **RAWWALL)
for a, b in (((26, -65), (45, -65)), ((46, -54), (46, -47)), ((14.8, -27), (24, -27)), ((4, -64), (4, -56))):
    facade(a, b, 56, height=4.6, **BOARDED)
objective(vaults, 'vault', (42, 48, -31), (39, 48, -31))
objective(vaults, 'vault', (30, 56, -61.4), (30, 56, -58.4))
objective(stations, 'station', (25, 48, -60.6), (25, 48, -57.8))
objective(stations, 'station', (-14, 0, -34), (-14, 0, -31.2))
crates((41, 48, -59, 4.6, 2.4), (10, 48, -58, 2.4, 4.6), (18, 48, -33, 4.6, 2.4), (30.6, 48, -44, 4, 4), (41, 56, -32, 4.6, 2.4),
       (20, 56, -33, 2.4, 4.6), (41, 56, -46, 2.4, 4.6), (18, 56, -60, 4.6, 2.4))
barrels((0, 43, 48, -52), (1, 8, 48, -51), (2, 31, 48, -31), (0, 38, 56, -60), (0, 30, 56, -30))
light(20, 54.5, -60)
light(41, 54.5, -42, False)
rope((20, 0, -24.2), (20, 48, -28.8))
outdoors()
# The street around it, the offices of the site and the pit of the crane.
begin(DEPOT, -12, -82)
box_walls(-26, 2, -89, -75, 0, north=(-10,), south=(-18, -4), west=(-82,), east=(-82,), fill='window', bay=6.4)
deck(-26, 2, -89, -75, 8, above=ROOF)
grid((-17, -7.6), (-82,), 0)
objective(vaults, 'vault', (-22.8, 0, -78.4), (-20, 0, -78.4))
crates((-22, 8, -78, 4.6, 2.4), (-2, 8, -78, 2.4, 4.4))
barrels((0, -1, 0, -86), (0, -23, 8, -87))
light(-12, 6.5, -82)
facade((-25.5, -88.6), (-14, -88.6), 8, height=5., **BOARDED)      # signs, that hide whoever is up there
rope((3.7, 0, -78), (-.6, 8, -82))
outdoors()
ground_solids((-25, -30, 2.8, 2.9, 9, 'crate'), (-14, -22, 9, 2.9, 2.8, 'crate'),
              (12, -19, 9, 2.9, 2.8, 'crate'), (36, -19, 9, 2.9, 2.8, 'crate'),
              (14, -80, 9, 2.9, 2.8, 'crate'), (34, -78, 2.8, 2.9, 9, 'crate'), (46, -84, 4.4, 4.6, 4.4, 'kiosk'),
              (-26, -56, 3, .9, 8, 'planter'))
barrels((0, -20, 0, -30), (1, 30, 0, -17), (0, 24, 0, -74))

# ----------------------------------------------- north: the market and its hall --
begin(CAFE, 10, -140)
box_walls(-16, 36, -162, -118, 0, north=(-6, 26), south=(-10, 10, 28), west=(-150, -130), east=(-140,), fill='glass', bay=7.4)
box_walls(-16, 36, -162, -118, 8, north=(10,), south=(-10,), west=(-132,), east=(-123.4,), fill='window', bay=7.4)
storey_floor(-16, 36, -162, -118, 8, (-2, 22, -151, -129), above=BOARDS)
storey_floor(-16, 36, -162, -118, 16, (3, 17, -146, -134), above=ROOF)
for y in (0, 8):
    grid((-9, 29), (-156, -145.4, -134.6, -124), y)
    grid((-2.7, 10, 22.7), (-151.7, -128.3), y)
    grid((-2.7, 22.7), (-140,), y)
grid((2.4, 17.6), (-146.6, -133.4), 0, h=16-THICK, w=1.1)
ramp((19, 0, -140), (-2, 8, -140), 4.6)
flight('z', 39, -126, -142, 8, 36, 7.5, start_deck=6)
objective(vaults, 'vault', (31.6, 0, -151), (28.6, 0, -151))
objective(vaults, 'vault', (-12, 8, -156), (-12, 8, -153))
objective(stations, 'station', (10, 0, -157), (10, 0, -154.2))
objective(stations, 'station', (-9, 16, -140), (-6.2, 16, -140))
crates((-11, 0, -140, 2.4, 5), (12, 0, -122.4, 4.6, 2.4), (26, 0, -133, 2.4, 4.6), (10, 8, -124, 4.6, 2.4), (31.6, 8, -146, 2.4, 4.6),
       (-10, 16, -155, 4.6, 2.4), (26, 16, -150, 4, 4), (10, 16, -125, 4.6, 2.4))
barrels((0, -13, 0, -121), (0, 32, 0, -121), (1, 20, 8, -157), (0, -12, 8, -146), (2, 30, 16, -124), (0, -2, 16, -158))
for x, z in ((-8, -150), (28, -128), (28, -156), (-6, -124)):
    light(x, 6.5, z, x > 0)
    light(x, 14.5, z, x < 0)
facade((-15.6, -136), (-15.6, -120), 16, height=5., **BOARDED)
facade((-13, -118.4), (4, -118.4), 16, height=5., **BOARDED)
rope((-17.7, 0, -156), (-13.4, 16, -152))
outdoors()
# The fish market beside it: one storey, with its terrace.
begin(PLANT, -56, -136)
box_walls(-70, -42, -150, -122, 0, north=(-56,), south=(-62, -48), west=(-136,), east=(-144, -128), fill='window', bay=6.6)
deck(-70, -42, -150, -122, 8, above=TILES)
grid((-60.6, -51.4), (-140.6, -131.4), 0)
deck(-68, -56, -148, -137, 16, above=ROOF)
grid((-67, -57), (-147, -138), 8, finish=ACCENT)
flight('z', -73, -128, -143, 0, -70)
objective(vaults, 'vault', (-46, 8, -146), (-49, 8, -146))
objective(stations, 'station', (-56, 0, -136), (-56, 0, -133.2))
crates((-46, 0, -136, 2.4, 4.6), (-66, 0, -126, 4, 2.4), (-62, 8, -126, 4.6, 2.4), (-46, 8, -126, 2.4, 4.6))
barrels((0, -67, 0, -147), (1, -45, 0, -125), (0, -66, 8, -145))
rope((-54.4, 8, -142.5), (-59, 16, -142.5))
light(-65, 6.5, -145)
light(-47, 6.5, -127, False)
outdoors()
walkway('x', -132, -42, -16, 8)           # the terrace of the fish market - the hall
walkway('z', -10, -118, -89, 8)           # the hall - the offices of the site
ground_solids((-30, -160, 4, 3, 6, 'hvac'), (-24, -146, 3, .9, 9, 'planter'), (-29, -122, 5, 2.4, 1.8, 'bench'),
              (-70, -108, 9, 2.9, 2.8, 'crate'), (-52, -112, 2.8, 2.9, 9, 'crate'), (-34, -104, 4.4, 4.6, 4.4, 'kiosk'),
              (-20, -98, 9, .9, 3, 'planter'), (4, -106, 4.4, 4.6, 4.4, 'kiosk'), (18, -98, 9, .9, 3, 'planter'),
              (43, -108, 2.8, 2.9, 9, 'crate'), (46, -156, 3, .9, 9, 'planter'), (-72, -160, 4, 6, 4, 'tank'),
              (-46, -163, 5, 3, 4, 'hvac'), (12, -170, 9, 2.9, 2.8, 'crate'), (30, -178, 3, .9, 8, 'planter'),
              (-14, -174, 5, 2.4, 1.8, 'bench'), (-44, -178, 4, 3, 5, 'hvac'))
barrels((0, -40, 0, -112), (1, 12, 0, -112), (0, 48, 0, -118), (0, -76, 0, -114), (0, 20, 0, -166))
# A gatehouse over the street, between the market, the gardens and the works.
begin(PLANT, -57, -84)
box_walls(-68, -46, -91, -77, 0, west=(-84,), east=(-84,), fill='window', bay=6.6)
box_walls(-68, -46, -91, -77, 8, north=(-57,), west=(-84,), east=(-84,), fill='window', bay=6.6)
deck(-68, -46, -91, -77, 8)
deck(-68, -46, -91, -77, 16, above=ROOF)
facade((-59, -90.6), (-47, -90.6), 16, height=5., **BOARDED)
facade((-67.6, -90), (-67.6, -80), 16, height=5., **BOARDED)
rope((-62, 0, -93.2), (-62, 16, -88.6))
objective(vaults, 'vault', (-64.6, 8, -80), (-61.6, 8, -80))
crates((-50, 8, -88, 4, 2.4), (-52, 16, -81, 4.6, 2.4))
barrels((0, -49, 0, -79.6), (2, -65, 16, -80))
light(-57, 6.5, -84)
light(-57, 14.5, -84, False)
outdoors()
walkway('x', -84, -46, -26, 8)            # the gatehouse - the offices of the site

# ------------------------------------------- west: the tea house and its gardens --
DX, DZ = -165, 23
begin(HANOK, 77+DX, -71+DZ)
box_walls(62+DX, 92+DX, -82+DZ, -60+DZ, 0, north=(77+DX,), south=(70+DX, 84+DX), west=(-72+DZ,), fill='window', bay=5.6,
          stuff=PLASTER, depth=.5)
box_walls(66+DX, 88+DX, -80+DZ, -66+DZ, 8, south=(72+DX, 82+DX), west=(-73+DZ,), east=(-73+DZ,), fill='window', bay=5.6,
          stuff=PLASTER, depth=.5)
deck(62+DX, 92+DX, -82+DZ, -60+DZ, 8, above=BOARDS)
grid([v+DX for v in (62.9, 69.6, 77, 84.4, 91.1)], [v+DZ for v in (-81.1, -74, -67, -60.9)], 0, w=1., stuff=WOOD, finish=ACCENT)
grid([v+DX for v in (67, 77, 87)], [v+DZ for v in (-79, -67)], 8, w=.8, stuff=WOOD, finish=ACCENT)
deck(64+DX, 90+DX, -82+DZ, -64+DZ, 16, above=ROOF, below=BOARDS)
# The roof proper: two slopes that lean on each other and on a spine.
slab((65+DX, 16, -73.2+DZ), (1, 0, 0), (0, 1, 0), (24, 3.3, .4), WOOD, ACCENT, grain=3.)
for s in (-1, 1):
    eave, ridge = (77+DX, 16.02, -73+DZ+s*8.6), (77+DX, 19.7, -73+DZ+s*.2)
    v = [b-a for a, b in zip(eave, ridge)]
    size = math.hypot(*v)
    v = [c/size for c in v]
    u = (-s, 0, 0)
    n = (u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0])
    if n[1] < 0:
        u, n = (s, 0, 0), tuple(-c for c in n)
    slab([eave[i]-u[i]*12.6 for i in range(3)], u, v, (25.2, size, .4), WOOD, ROOF, BOARDS, ACCENT, FLOOR_GRAIN)
barriers.append((64+DX, 90+DX, 16, 20.2, -82+DZ, -64+DZ))
flight('z', 95+DX, -61+DZ, -76+DZ, 0, 92+DX)
objective(vaults, 'vault', (77+DX, 0, -70.6+DZ), (80+DX, 0, -70.6+DZ))
objective(stations, 'station', (77+DX, 8, -77.6+DZ), (77+DX, 8, -75+DZ))
crates((66+DX, 0, -78+DZ, 4, 2.4), (88+DX, 0, -78+DZ, 2.4, 4), (64.4+DX, 8, -78+DZ, 2.4, 4.4), (89.8+DX, 8, -63+DZ, 2.4, 3.4))
barrels((0, 88.6+DX, 0, -63+DZ), (2, 66+DX, 0, -70+DZ), (0, 69+DX, 8, -63+DZ), (1, 85+DX, 8, -78+DZ))
light(70+DX, 6.5, -71+DZ)
light(84+DX, 6.5, -71+DZ)
light(77+DX, 14.5, -73+DZ)
outdoors()
# The hedges: a garden to cross under cover, not a corridor.
ground_solids((-140, -66, 14, .9, 3, 'planter'), (-118, -66, 10, .9, 3, 'planter'), (-128, -50, 3, .9, 14, 'planter'),
              (-140, -34, 3, .9, 12, 'planter'), (-118, -30, 12, .9, 3, 'planter'), (-130, -16, 14, .9, 3, 'planter'),
              (-112, -48, 3, .9, 10, 'planter'), (-100, -20, 10, .9, 3, 'planter'), (-80, -18, 3, .9, 9, 'planter'),
              (-120, -40, 1.6, 3.6, 1.6, 'lantern'), (-108, -12, 1.6, 3.6, 1.6, 'lantern'), (-146, -22, 1.6, 3.6, 1.6, 'lantern'),
              (-64, -68, 4.4, 4.6, 4.4, 'kiosk'), (-66, -30, 5, 2.4, 1.8, 'bench'), (-146, -56, 5, 2.4, 1.8, 'bench'),
              (-48, -44, 9, 2.9, 2.8, 'crate'), (-44, -26, 2.8, 2.9, 9, 'crate'), (-92, -82, 9, .9, 3, 'planter'),
              (-38, -80, 2.4, 2.4, 5, 'bench'))
barrels((0, -120, 0, -58), (0, -104, 0, -30), (1, -62, 0, -48), (0, -52, 0, -20))

# ------------------------------------------------ north-east: the glasshouse park --
begin(CAFE, 114, -138)
box_walls(98, 130, -150, -126, 0, north=(114,), south=(106, 122), west=(-138,), east=(-133,), fill='glass', bay=6., depth=.5)
storey_floor(98, 130, -150, -126, 8, (106, 122, -143, -133), above=BOARDS)
grid((105.4, 114, 122.6), (-143.6, -132.4), 0, finish=ACCENT)
flight('z', 95, -130, -145, 0, 98)
objective(vaults, 'vault', (114, 0, -138), (117, 0, -138))
objective(vaults, 'vault', (127, 8, -147), (124, 8, -147))
objective(stations, 'station', (126.6, 0, -146), (124, 0, -146))
crates((101, 8, -129, 4, 2.4), (126, 8, -130, 2.4, 4.4))
barrels((1, 101, 0, -129), (0, 114, 8, -147.6))
light(101, 6.5, -138)
light(127, 6.5, -138)
outdoors()
begin(PLANT, 141, -114)
box_walls(133, 149, -121, -107, 0, west=(-114,), south=(141,), fill='window', bay=5.)
box_walls(133, 149, -121, -107, 8, north=(136.4,), west=(-114,), fill='window', bay=5.)
deck(133, 149, -121, -107, 8)
deck(133, 149, -121, -107, 16, above=ROOF)
rope((131.3, 0, -109.6), (136, 16, -109.6))
objective(vaults, 'vault', (145.6, 8, -110.6), (142.8, 8, -110.6))
crates((145, 0, -118, 4, 2.4), (145, 16, -118, 2.4, 4))
barrels((0, 136, 0, -118.4), (0, 146, 16, -110))
light(141, 6.5, -114)
light(141, 14.5, -114, False)
outdoors()
ground_solids((88, -112, 3, .9, 12, 'planter'), (106, -114, 12, .9, 3, 'planter'), (88, -154, 9, .9, 2.4, 'planter'),
              (139, -140, 3, .9, 12, 'planter'), (120, -106, 9, .9, 3, 'planter'), (104, -155, 5, 2.4, 1.8, 'bench'),
              (146, -130, 1.6, 3.6, 1.6, 'lantern'), (100, -120, 1.6, 3.6, 1.6, 'lantern'))
barrels((0, 84, 0, -122), (0, 134, 0, -152), (1, 112, 0, -120))

# --------------------------------------------------- east: the hotel, on a court --
begin(LOBBY, 121, -61)
COURT = (111, 131, -70, -52)
for y in (0, 8, 16):
    box_walls(98, 144, -84, -38, y,
              north=(107, 135) if y == 0 else (121,) if y == 8 else (),
              south=(110, 132) if y == 0 else (104,) if y == 8 else (),
              west=(-74, -52) if y == 0 else (-46.4,) if y == 8 else (),
              east=(-61,) if y == 0 else (-78.8,) if y == 16 else (),
              fill='glass' if y == 0 else 'window', bay=7.4)
    storey_floor(98, 144, -84, -38, y+8, COURT, above=ROOF if y == 16 else TILES if y else BOARDS)
    grid((110.4, 121, 131.6), (-70.6, -51.4), y)
    grid((110.4, 131.6), (-61,), y)
    grid((104.4, 115.6, 126.4, 137.6), (-77.4, -44.6), y)
    grid((104.4, 137.6), (-66.4, -55.6), y)
    for x, z in ((104, -80), (138, -42), (104, -42), (138, -80)):
        light(x, y+6.5, z, x*z > -6000)
ramp((131, 0, -54.4), (111, 8, -54.4), 4.4)
ramp((111, 8, -67.6), (131, 16, -67.6), 4.4)
ramp((131, 16, -54.4), (111, 24, -54.4), 4.4)
objective(vaults, 'vault', (140.6, 0, -72), (137.8, 0, -72))
objective(vaults, 'vault', (121, 8, -41.4), (121, 8, -44.2))
objective(vaults, 'vault', (138, 24, -78), (135.2, 24, -78))
objective(stations, 'station', (121, 0, -61), (121, 0, -63.8))
objective(stations, 'station', (121, 16, -80.6), (121, 16, -77.8))
crates((102, 0, -61, 2.4, 5), (121, 0, -46, 4.6, 2.4), (132, 8, -78, 4.6, 2.4), (102, 8, -61, 2.4, 4.6), (140, 16, -50, 2.4, 4.6),
       (110, 16, -41.6, 4.6, 2.4), (104, 24, -78, 4.6, 2.4), (138, 24, -46, 4, 4), (110, 24, -43, 4.6, 2.4), (121, 24, -77, 2.4, 4.4))
barrels((0, 101, 0, -41), (0, 141, 0, -41), (1, 141, 8, -81), (0, 101, 8, -81), (2, 141, 16, -42), (0, 100.6, 16, -61), (0, 126, 24, -42),
        (1, 101, 24, -58))
rope((133, 0, -36.3), (133, 24, -40.6))
outdoors()
begin(DEPOT, 49, -36)
flight('z', 49.6, -26, -41, 0, 47.2, 9, width=4.2)
outdoors()
walkway('x', -46.4, 52, 98, 8)            # the works - the hotel
walkway('z', 121, -126, -84, 8)           # the glasshouse - the hotel
walkway('x', -114, 123.75, 133, 8, 5.)    # and from there to the pavilion
ground_solids((86, -86, 3, .9, 12, 'planter'), (86, -58, 4.4, 4.6, 4.4, 'kiosk'), (80, -72, 5, 2.4, 1.8, 'bench'),
              (88, -32, 9, 2.9, 2.8, 'crate'), (112, -22, 12, .9, 3, 'planter'), (134, -24, 2.8, 2.9, 9, 'crate'),
              (150, -30, 5, 3, 5, 'hvac'), (151, -56, 4, 4.4, 7, 'hvac'), (150, -92, 4, 3, 5, 'hvac'), (102, -92, 12, .9, 3, 'planter'),
              (80, -20, 2.8, 2.9, 7, 'crate'))
barrels((0, 90, 0, -22), (0, 78, 0, -50), (1, 122, 0, -16), (0, 152, 0, -78), (0, 136, 0, -94))

# ------------------------------------------------ south: the depot and its yard --
DX, DZ = 58, -30
begin(DEPOT, -76+DX, 65+DZ)
box_walls(-94+DX, -58+DX, 50+DZ, 80+DZ, 0, north=(-84+DX, -68+DX), south=(-76+DX,), east=(71+DZ,), fill='window', bay=7.)
box_walls(-94+DX, -58+DX, 50+DZ, 80+DZ, 8, north=(-76+DX,), south=(-61.1+DX,), west=(74.4+DZ,), fill='window', bay=7.)
storey_floor(-94+DX, -58+DX, 50+DZ, 80+DZ, 8, (-84+DX, -68+DX, 59+DZ, 71+DZ))
deck(-94+DX, -58+DX, 50+DZ, 80+DZ, 16, above=ROOF)
for y in (0, 8):
    grid([v+DX for v in (-84.6, -76, -67.4)], [v+DZ for v in (58.4, 71.6)], y, w=1.)
    grid([v+DX for v in (-84.6, -67.4)], (65+DZ,), y, w=1.)
    for x, z in ((-89, 55), (-63, 75), (-89, 75), (-63, 55)):
        light(x+DX, y+6.5, z+DZ, x*z < -4700)
flight('z', -97+DX, 56+DZ, 71+DZ, 0, -94+DX)
flight('x', 83+DZ, -64+DX, -79+DX, 8, 80+DZ, start_deck=6)
objective(vaults, 'vault', (-76+DX, 0, 65+DZ), (-73+DX, 0, 65+DZ))
objective(vaults, 'vault', (-90+DX, 16, 54+DZ), (-87+DX, 16, 54+DZ))
objective(stations, 'station', (-76+DX, 8, 77+DZ), (-76+DX, 8, 74.2+DZ))
crates((-88+DX, 0, 65+DZ, 2.4, 6), (-64+DX, 0, 64+DZ, 2.4, 5), (-90+DX, 8, 60+DZ, 2.4, 4.6), (-62+DX, 8, 70+DZ, 2.4, 4.6),
       (-67+DX, 16, 53+DZ, 4.6, 2.4), (-90+DX, 16, 75+DZ, 4.6, 2.4), (-74+DX, 16, 66+DZ, 4, 4))
barrels((0, -91+DX, 0, 53+DZ), (0, -61+DX, 0, 77+DZ), (1, -76+DX, 0, 57+DZ), (0, -91+DX, 8, 77+DZ), (2, -62+DX, 8, 53+DZ),
        (0, -62+DX, 16, 76+DZ), (1, -91+DX, 16, 62+DZ))
facade((-34, 20.4), (-20, 20.4), 16, height=5., **BOARDED)
facade((-.4, 32), (-.4, 44), 16, height=5., **BOARDED)
rope((1.8, 0, 26), (-2.6, 16, 26))
outdoors()
# The yard: the widest open ground of the map, with freight to hide behind.
ground_solids((16, 20, 9, 2.9, 2.8, 'crate'), (12, 40, 2.8, 2.9, 9, 'crate'), (28, 32, 9, 2.9, 2.8, 'crate'), (30, 52, 2.8, 2.9, 9, 'crate'),
              (46, 22, 2.8, 2.9, 9, 'crate'), (46, 44, 9, 2.9, 2.8, 'crate'), (54, 58, 5, 3, 5, 'hvac'), (14, 58, 4, 6, 4, 'tank'),
              (-8, 60, 9, .9, 3, 'planter'), (36, 13, 7, .9, 3, 'planter'))
barrels((0, 20, 0, 46), (1, 38, 0, 38), (0, 56, 0, 14), (0, 38, 0, 62), (0, 22, 0, 60))
begin(CAFE, 84, 30)
box_walls(70, 98, 20, 40, 0, north=(76,), south=(77, 91), west=(25.5,), east=(34,), fill='glass', bay=6.)
deck(70, 98, 20, 40, 8, above=BOARDS)
grid((78.5, 89.5), (25.5, 34), 0)
flight('x', 17, 72, 87, 0, 20)
deck(77, 91, 20.5, 28.5, 16, above=ROOF)
grid((78, 90), (21.4, 27.6), 8, finish=ACCENT)
objective(vaults, 'vault', (84, 0, 26), (84, 0, 29))
objective(stations, 'station', (95.6, 8, 31), (93, 8, 31))
crates((73.5, 8, 37, 4.4, 2.4), (94, 8, 37, 4.4, 2.4), (73, 8, 24, 2.4, 4.4))
barrels((0, 95.5, 0, 23), (1, 72.5, 0, 37), (2, 84, 16, 24.6))
light(77, 6.5, 35)
light(91, 6.5, 35)
outdoors()
ground_solids((104, 26, 3, .9, 12, 'planter'), (78, 46, 9, .9, 3, 'planter'), (66, 52, 5, 2.4, 1.8, 'bench'), (102, 45, 5, 2.4, 1.8, 'bench'))
barrels((0, 64, 0, 28), (0, 90, 0, 46))
# The long bridges. The wide one goes through a toll house that can be brought down.
begin(PLANT, -7, 97)
box_walls(-19.4, 5.4, 91, 103, 0, north=(-13, -1), south=(-13, -1), fill='window', bay=6.)
deck(-19.4, 5.4, 91, 103, 8, above=ROOF)
grid((-7,), (97,), 0)
crates((-14, 8, 97, 4.6, 2.4), (0, 8, 97, 2.4, 4.6))
barrels((0, -7, 0, 101), (1, 3, 8, 93))
rope((-7, 0, 89.4), (-7, 8, 94))
rope((-17, 0, 104.6), (-17, 8, 100))
light(-7, 6.5, 95)
outdoors()
ground_solids((-14, 74, 7, .9, 3, 'planter'), (0, 82, 5, 2.4, 1.8, 'bench'), (-14, 112, 5, 2.4, 1.8, 'bench'), (0, 118, 7, .9, 3, 'planter'),
              (33, 80, 5, 2.4, 1.8, 'bench'), (37, 96, 5, 2.4, 1.8, 'bench'), (33, 112, 5, 2.4, 1.8, 'bench'))
barrels((0, -17, 0, 86), (0, 3, 0, 108), (0, 38, 0, 88))

# --------------------------------------------------- far south: the old press --
begin(PLANT, 24, 157)
box_walls(4, 44, 140, 174, 0, north=(12, 36), south=(24,), west=(150, 166), east=(157,), fill='window', bay=6.8)
box_walls(4, 44, 140, 174, 8, north=(9.2,), south=(30,), west=(157,), fill='window', bay=6.8)
box_walls(4, 28, 140, 174, 16, north=(22.8,), south=(16,), east=(148,), fill='window', bay=6.8)
storey_floor(4, 44, 140, 174, 8, (14, 34, 149, 165))
deck(28, 44, 140, 174, 16, above=ROOF)
storey_floor(4, 28, 140, 174, 16)
deck(4, 28, 140, 174, 24, above=ROOF)
for y in (0, 8, 16):
    grid((13.4, 24, 34.6) if y < 16 else (13.4, 19.6), (148.4, 165.6), y, w=1.)
    grid((13.4, 34.6) if y < 16 else (13.4,), (157,), y, w=1.)
grid((27.4,), (141, 173), 8, w=1.)
grid((27.4,), (141, 173), 0, w=1.)
post(27.4, 0, 157, 16-THICK, 1.2)
for x, z in ((9, 145), (39, 169), (39, 145), (9, 169)):
    light(x, 6.5, z, x < 20)
    light(x, 14.5, z, x > 20)
light(16, 22.5, 157)
ramp((34, 0, 162.6), (14, 8, 162.6), 4.4)
flight('x', 177, 35.4, 20, 8, 174, start_deck=6.6)
flight('x', 137, 28.4, 13.4, 16, 140, start_deck=6)
objective(vaults, 'vault', (24, 0, 154), (24, 0, 156.8))
objective(vaults, 'vault', (39, 8, 170), (39, 8, 167.2))
objective(vaults, 'vault', (9, 24, 169), (9, 24, 166.2))
objective(stations, 'station', (39, 16, 157), (36.2, 16, 157))
objective(stations, 'station', (-26, 0, 150), (-26, 0, 152.8))
crates((9, 0, 157, 2.4, 5), (40, 0, 150, 2.4, 4.6), (9, 8, 146, 4.6, 2.4), (39, 8, 150, 2.4, 4.6), (24, 8, 170, 4.6, 2.4),
       (21, 16, 157, 2.4, 4.6), (38, 16, 145, 4.6, 2.4), (20, 24, 147, 4.6, 2.4), (10, 24, 153, 4, 4))
barrels((0, 7, 0, 143), (0, 41, 0, 171), (1, 41, 8, 143), (0, 7, 8, 171), (2, 7, 16, 143), (0, 41, 16, 171), (0, 25, 24, 171))
rope((45.7, 0, 146), (41.4, 16, 150))
outdoors()
# Its machines, in the yard.
ground_solids((-10, 134, 5, 3, 8, 'hvac'), (-24, 136, 4, 4.4, 4, 'hvac'), (-38, 142, 4, 3, 6, 'hvac'), (-12, 152, 4, 4.4, 7, 'hvac'),
              (-36, 160, 5, 3, 5, 'hvac'), (-20, 166, 8, 3, 4, 'hvac'), (-6, 170, 4, 3, 5, 'hvac'), (-40, 130, 4, 6, 4, 'tank'),
              (-30, 176, 9, 2.9, 2.8, 'crate'), (-8, 186, 9, 2.9, 2.8, 'crate'), (24, 184, 9, .9, 3, 'planter'), (47, 184, 4, 3, 5, 'hvac'))
barrels((0, -30, 0, 130), (0, -4, 0, 160), (1, -24, 0, 158), (0, -42, 0, 168), (0, 48, 0, 134))

# High ones, to cut the long views at street level: stacked freight and hedges.
ground_solids((-22, -93.6, 12, 5.8, 2.8, 'crate'), (14, -93.6, 12, 5.8, 2.8, 'crate'), (45, -95.6, 12, 5.8, 2.8, 'crate'),
              (-76, -96, 2.8, 5.8, 9, 'crate'), (47, -132, 2.8, 5.8, 9, 'crate'), (-34, -138, 2.8, 5.8, 9, 'crate'),
              (-86, -11, 14, 4.6, 2.4, 'hedge'), (-66, -11, 10, 4.6, 2.4, 'hedge'), (-61, -46, 2.4, 4.6, 14, 'hedge'),
              (-108, -68, 2.4, 4.6, 12, 'hedge'), (-134, -26, 12, 4.6, 2.4, 'hedge'), (-128, -70, 12, 4.6, 2.4, 'hedge'),
              (-36, -50, 2.8, 5.8, 9, 'crate'),
              (86, -139, 2.4, 4.6, 14, 'hedge'), (100, -103, 14, 4.6, 2.4, 'hedge'), (134, -100, 14, 4.6, 2.4, 'hedge'),
              (78, -46, 2.4, 4.6, 14, 'hedge'), (122, -30, 12, 4.6, 2.4, 'hedge'), (92, -13, 9, 5.8, 2.8, 'crate'),
              (8, 63, 9, 5.8, 2.8, 'crate'), (50, 34, 2.8, 5.8, 9, 'crate'), (24, 63.6, 7, 5.8, 2.8, 'crate'),
              (62, 40, 2.8, 5.8, 9, 'crate'), (26, 131, 14, 5.8, 2.8, 'crate'), (-26, 128.4, 9, 5.8, 2.8, 'crate'))

cars = ((-40, -98, 90), (-90, -87, 90), (-15, 121, 0), (1, 73, 0), (92, -96, 90), (142, -15, 90), (55, 24, 0))

# ------------------------------------------------------------------- the cables --
# Their ends are at the very edge of the floors: that way they clear them.
zipline((35, 16, -119), (30.6, 48, -65), 26.)         # the hall - up to the skyscraper
zipline((99, 24, -72), (46, 48, -59.6), 26.)          # the hotel - up to it
zipline((-6, 16, 21), (11, 48, -27), 26.)             # the depot - up to it
zipline((40.6, 48, -27), (16.5, 24, 141), 36.)        # and from its top, all the way to the press
zipline((4, 48, -44), (-112, 0, -24), 32.)            # to the gardens
zipline((46, 56, -58), (111, 8, -127), 30.)           # to the park
zipline((4.8, 24, 141), (-1.6, 16, 49), 26.)            # the press - the depot
zipline((-47, 16, -86), (4, 48, -59.4), 26.)          # the gatehouse - up to it
zipline((139, 16, -108), (139, 24, -83), 20.)         # the pavilion - the hotel

zipline((-12, 8, 92), (-12, 0, 68), 20.)              # the toll house - the yard

# Across the void there are pads, always in both directions.
launch((48, 0, -147), (62, 0, -149.4), 1.1)
launch((67.2, 0, -142.8), (92, 0, -141), 1.65)
launch((84, 0, -127), (66, 0, -128.4), 1.1)
launch((61, 0, -122), (43.6, 0, -122), 1.1)
launch((2, 0, -18), (7, 0, 16), 1.6)
launch((-6, 0, 14), (-3, 0, -20), 1.6)
launch((139.4, 16, -118), (139.4, 0, -128), 1.85)
launch((-32, 0, -112), (-46, 8, -134), 1.5)
launch((-64, 16, -140), (-11, 16, -147), 1.9)
launch((92, 0, -116), (101.8, 8, -136), 1.7)


# ------------------------------------------------------------- the waypoints --
def grid_of(things, area):
    table = {}
    for t in things:
        a, b, c, d = area(t)
        for i in range(math.floor(a/10), math.floor(b/10)+1):
            for j in range(math.floor(c/10), math.floor(d/10)+1):
                table.setdefault((i, j), []).append(t)
    return table


deck_table = barrier_table = None


def supported(p, margin=.12):
    return any(abs(y-p[1]) < .06 and a-margin <= p[0] <= b+margin and c-margin <= p[2] <= d+margin
               for a, b, c, d, y in deck_table.get((math.floor(p[0]/10), math.floor(p[2]/10)), ()))


def blocked(p, gap):
    x, y, z = p
    for a, b, low, high, c, d in barrier_table.get((math.floor(x/10), math.floor(z/10)), ()):
        if low < y+4.05 and high > y+.3 and a-gap < x < b+gap and c-gap < z < d+gap:
            return True
    for a, b, width in ramps:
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


def clear_path(a, b, reach=10.4):
    d = math.dist(a, b)
    if abs(a[1]-b[1]) > .06 or d > reach:
        return False
    n = math.ceil(d/.5)
    side = (b[2]-a[2])/d*.6, (a[0]-b[0])/d*.6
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


def clear_arc(a, b, time):
    """Whether a pilot thrown from anywhere on a pad gets there."""
    for k in range(9):
        r = 0 if k == 8 else 2.
        s = a[0]+r*math.sin(k*math.pi/4), a[1], a[2]+r*math.cos(k*math.pi/4)
        n = 40
        for i in range(1, n+1):
            t = time*i/n
            up = (b[1]-a[1])/time+16*time
            p = s[0]+(b[0]-s[0])*t/time, a[1]+up*t-16*t*t+.05, s[2]+(b[2]-s[2])*t/time
            if blocked(p, .75):
                return False
    return True


def fits(p, gap=1.):
    return not blocked(p, gap) and all(supported((p[0]+a, p[1], p[2]+b), 0) for a, b in ((.9, 0), (-.9, 0), (0, .9), (0, -.9)))


PROPS = json.loads((OUT.parent/'props'/'props.json').read_text())
CARS = ('Sedan', 'Taxi', 'Hatchback', 'Wagon')


def dress():
    """What stands about: cars, trees, and piles against the solids."""
    rng = random.Random(11)

    def add(name, x, z, yaw, scale, y=0.):
        w, h, d = PROPS[name] if name in PROPS else (.8, 8, .8)
        w, h, d = w*scale, h*scale, d*scale
        c, s = abs(math.cos(math.radians(yaw))), abs(math.sin(math.radians(yaw)))
        ex, ez = (w*c+d*s)/2, (w*s+d*c)/2
        box = (x-ex, x+ex, 0, y+h, z-ez, z+ez)
        if y == 0:
            for a, b, low, high, e, f in barriers:
                if low < 3 and high > .1 and box[0] < b+.02 and box[1] > a-.02 and box[4] < f+.02 and box[5] > e-.02:
                    return False
            if not all(any(a+.6 < px < b-.6 and e+.6 < pz < f-.6 for a, b, e, f, _ in fixed)
                       for px in box[:2] for pz in box[4:]):
                return False
            if any(q[1] < 1 and math.hypot(q[0]-x, q[2]-z) < max(ex, ez)+2.2 for q, _ in nodes):
                return False
            if any(q[1] < 1 and math.hypot(q[0]-x, q[2]-z) < max(ex, ez)+1.4 for q, _ in canisters):
                return False
            barriers.append(box)
        dressing.append([name, (round(x, 3), round(y, 3), round(z, 3)), round(yaw % 360, 1), [round(scale, 3)]*3, 1])
        return True
    for x, z, yaw in cars:
        name = rng.choice(CARS)
        if not add(name, x, z, yaw, 7.9/PROPS[name][2]):
            print('no room for the car at', x, z)
    tree = 0
    for kind, (x, y, z), w, h, d, _ in solids:
        if kind == 'planter':
            n = max(1, round(max(w, d)/5))
            for k in range(n):
                t = ((k+.5)/n-.5)*max(w, d)
                add(f'trees/Tree{tree % 4}', x+(t if w > d else 0), z+(0 if w > d else t), 47*tree, rng.uniform(.95, 1.25), h)
                tree += 1
    piles = {'crate': ('WoodCrate2', 'BarrelBlue', 'Generator', 'Propane', 'Cardboard', 'HandTruck'),
             'hvac': ('AirCon', 'Utility', 'Jerrycan', 'BarrelOld', 'AirCon'), 'tank': ('Utility2', 'Jerrycan'),
             'kiosk': ('TrashCan', 'WetFloor', 'PlasticCrate')}
    for kind, (x, y, z), w, h, d, _ in list(solids):
        for name in rng.sample(piles.get(kind, ()), min(2, len(piles.get(kind, ())))):
            pw, _, pd = (v*2 for v in PROPS[name])
            for _ in range(5):
                side, t = rng.randrange(4), rng.uniform(-.35, .35)
                out = (d if side % 2 == 0 else w)/2+max(pw, pd)/2+.1
                nx, nz = ((0, 1), (1, 0), (0, -1), (-1, 0))[side]
                if add(name, x+nx*out+(t*w if nx == 0 else 0), z+nz*out+(t*d if nz == 0 else 0), side*90, 2.):
                    break


def bake():
    global deck_table, barrier_table
    for tag, p in (('RocketLauncherDrop', (20, 56, -56.6)), ('SniperDrop', (40, 56, -40)), ('SniperDrop', (104, 24, -49)),
                   ('LifeObject', (-26, 0, -40)), ('LifeObject', (-50, 0, -140)), ('LifeObject', (-86, 0, -28)),
                   ('LifeObject', (108, 0, -104)), ('LifeObject', (38, 0, 26)), ('LifeObject', (-7, 0, 94)),
                   ('AsaltoDrop', (32, 8, -140)), ('AsaltoDrop', (-91, 8, -47)), ('AsaltoDrop', (138, 8, -61)),
                   ('AsaltoDrop', (8, 8, 157)), ('AsaltoDrop', (-32, 8, 40)), ('RocketLauncherDrop', (-22, 16, 40)),
                   ('SniperDrop', (15, 24, 171))):
        items.append((tag, node(p, True)))
    for p in ((-7, 0, -29), (-104, 0, -66), (26, 0, -112), (92, 0, -72), (22, 0, 28)):
        cores.append(node(p, True))
    dress()
    deck_table = grid_of(decks, lambda t: (t[0]-1, t[1]+1, t[2]-1, t[3]+1))
    barrier_table = grid_of(barriers, lambda t: (t[0]-2, t[1]+2, t[4]-2, t[5]+2))
    pads = [(nodes[s][0], r) for s, _, r, *_ in transits]
    near = {}

    def crowded(p, gap):
        i, j = math.floor(p[0]/8), math.floor(p[2]/8)
        return any(abs(q[1]-p[1]) < 1 and math.dist(p, q) < gap for a in (-1, 0, 1) for b in (-1, 0, 1)
                   for q in near.get((i+a, j+b), ()))

    def offer(p, gap):
        if crowded(p, gap) or not fits(p) or any(abs(q[1]-p[1]) < 1 and math.dist(p, q) < r+1.5 for q, r in pads):
            return
        node(p)
        near.setdefault((math.floor(p[0]/8), math.floor(p[2]/8)), []).append(rounded(p))
    bad = []
    for i, (p, _) in enumerate(nodes):
        near.setdefault((math.floor(p[0]/8), math.floor(p[2]/8)), []).append(p)
        if i in wanted:
            if not supported(p) or blocked(p, .6):
                bad.append(p)
                print('waypoint without room', p, 'on nothing' if not supported(p) else
                      [tuple(round(v, 1) for v in b) for b in barriers if b[2] < p[1]+4.05 and b[3] > p[1]+.3 and
                       b[0]-.6 < p[0] < b[1]+.6 and b[4]-.6 < p[2] < b[5]+.6][:3] or 'a ramp')
    assert not bad, len(bad)
    for p in free:
        offer(p, 1.6)
    # Both sides of every door, and then an even cover.
    for p, _ in list(nodes):
        for a, b in ((2.6, 0), (-2.6, 0), (0, 2.6), (0, -2.6)):
            offer((p[0]+a, p[1], p[2]+b), 2.2)
    for x0, x1, z0, z1, y in decks:
        nx, nz = max(1, round((x1-x0)/5.6)), max(1, round((z1-z0)/5.6))
        for i in range(nx):
            for j in range(nz):
                offer((x0+(i+.5)*(x1-x0)/nx, y, z0+(j+.5)*(z1-z0)/nz), 4.1)
    # And again between them, where the way is narrow.
    for x0, x1, z0, z1, y in decks:
        for i in range(int((x1-x0)/2.2)):
            for j in range(int((z1-z0)/2.2)):
                p = x0+1.1+i*2.2, y, z0+1.1+j*2.2
                if y < 1 and blocked(p, 2.6) and i % 2 == j % 2:
                    offer(p, 3.4)
    entrances = {a: b for a, b, *_ in transits}
    table = grid_of(range(len(nodes)), lambda i: (nodes[i][0][0]-10.4, nodes[i][0][0]+10.4, nodes[i][0][2]-10.4, nodes[i][0][2]+10.4))
    explicit = {}
    for a, b in links:
        explicit.setdefault(a, set()).add(b)
    for i, (p, exits) in enumerate(nodes):
        if i not in entrances:
            exits[:] = sorted(explicit.get(i, set()) |
                              {j for j in table.get((math.floor(p[0]/10), math.floor(p[2]/10)), ())
                               if j != i and clear_path(p, nodes[j][0])})

    def reach(start, reverse):
        graph = {}
        for a, b in [(i, n) for i, (_, route) in enumerate(nodes) for n in route] + list(entrances.items()):
            graph.setdefault(b if reverse else a, []).append(a if reverse else b)
        seen, pending = {start}, [start]
        while pending:
            for b in graph.get(pending.pop(), ()):
                if b not in seen:
                    seen.add(b)
                    pending.append(b)
        return seen
    start = by_point[rounded((-7, 0, -29))]
    good = reach(start, False) & reach(start, True)
    lost = [nodes[i][0] for i in wanted if i not in good]
    if lost:
        for i in sorted(wanted-good):
            print('cut off', nodes[i][0], 'to' if i not in reach(start, False) else '', 'from' if i not in reach(start, True) else '')
        raise SystemExit(2)
    print('dropped', len(nodes)-len(good), 'waypoints:',
          sorted(set((round(nodes[i][0][0]), round(nodes[i][0][1]), round(nodes[i][0][2])) for i in range(len(nodes)) if i not in good))[:30])
    order = sorted(good)
    new = {old: k for k, old in enumerate(order)}
    kept = [[nodes[i][0], [new[j] for j in nodes[i][1] if j in new]] for i in order]

    # Every squad starts in its own place, in the open, at the edge of the map.
    for home in HOMES:
        found = []
        for p, _ in sorted(kept, key=lambda n: math.dist(n[0], (home[0], 0, home[1]))):
            if (p[1] == 0 and fits(p, 1.2) and len(found) < 12 and all(math.dist(p, q) > 4.6 for q in found) and
                    not any(a < p[0] < b and c < p[2] < d and 1 < y for a, b, c, d, y in decks) and
                    all(math.dist(p, q) > r+2.5 for q, r in pads)):
                found.append(p)
        assert len(found) == 12, (home, len(found))
        print('home', home, 'reaches', round(math.dist(found[-1], (home[0], 0, home[1]))))
        spawns.extend(new[by_point[p]] for p in found)
    for a, b, *rest in transits:
        if rest[-1] == 'zip':
            p, q = nodes[a][0], nodes[b][0]
            steps = int(math.dist(p, q)/.7)
            for k in range(3, steps-2):
                at = tuple(p[i]+(q[i]-p[i])*k/steps for i in range(3))
                near_end = min(k, steps-k)*.7 < 3.2       # the feet may brush the edge of the floor they leave
                if blocked((at[0], at[1]+(.7 if near_end else .05), at[2]), .5):
                    print('zipline blocked', p, q, 'at', [round(v, 1) for v in at])
                    break

    for a, b, radius, time, *line in transits:
        if not line and not clear_arc(nodes[a][0], nodes[b][0], time):
            print('launch blocked', nodes[a][0], nodes[b][0])

    def clean(o):
        if isinstance(o, (list, tuple)):
            return [clean(v) for v in o]
        return round(o, 4) if isinstance(o, float) else o
    sections = dict(boxes=boxes, nodes=kept, spawns=spawns, items=[(t, new[i]) for t, i in items],
                    transits=[(new[a], new[b], *rest) for a, b, *rest in transits], lights=lights,
                    vaults=[(p, new[i], a) for p, i, a in vaults], stations=[(p, new[i], a) for p, i, a in stations],
                    cores=[new[i] for i in cores], canisters=canisters, dressing=dressing, slabs=slabs, sites=sites)
    print('Haneul', ', '.join(f'{len(v)} {k}' for k, v in sections.items()), sum(len(e) for _, e in kept), 'links')
    parts = ['"format": "haneul-3"']
    for name, entries in sections.items():
        lines = ',\n    '.join(json.dumps(clean(v)) for v in entries)
        parts.append(f'"{name}": [\n    {lines}\n  ]')
    (OUT/'haneul.json').write_text('{\n  ' + ',\n  '.join(parts)+'\n}\n', encoding='utf-8', newline='\n')


if __name__ == '__main__':
    bake()
