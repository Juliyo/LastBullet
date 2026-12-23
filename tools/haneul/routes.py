"""Where the show happens in Haneul and how its bots walk through it.

objectives(world) puts down the machines before the furniture; bake(world)
samples every floor of the finished building and links what can be walked. The
floors are found in the geometry itself, so the net is never out of date.
"""
import math
import os
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
sys.path[:0] = [str(Path(__file__).resolve().parents[1])]
import azoteas_layout as layout
from azoteas_layout import X, Z, H

STEP = 6.4             # between one point and the next, in the open
LEAP = 2.3             # what the bots climb with a jump (kLeap in src/ai/ruins.cpp)
REACH = 10.4
HEAD = 4.05            # what a pilot needs over the floor
SIZE = {'vault': (2.6, 2.7, 2.6), 'station': (2.1, 4.2, 1.5)}

# In units of the plan: x, y, height. Two or three ways lead to each of them.
VAULTS = ((500, 430, 0), (640, 585, 38), (650, 310, 76), (850, 610, 0), (960, 300, 38), (560, 300, 114),
          (380, 745, 0), (490, 965, 38), (365, 850, 76), (110, 960, 0), (420, 1035, 0),
          (1200, 710, 0), (1420, 770, 38), (1400, 845, 76), (1390, 970, 0), (1200, 400, 0),
          (640, 1200, 0), (840, 1350, 38), (960, 1355, 0), (870, 1230, 76), (1080, 1315, 38),
          (640, 1690, 0), (920, 1690, 38), (900, 1880, 0), (690, 1890, 38), (610, 1900, 114),
          (920, 1040, 284), (970, 710, 284), (840, 960, 322))
STATIONS = ((560, 620, 0), (760, 610, 38), (520, 640, 76), (540, 760, 0), (460, 760, 76), (200, 745, 0),
            (1300, 900, 0), (1240, 700, 38), (1130, 460, 0), (900, 1150, 0), (680, 1300, 38), (1050, 1240, 0),
            (640, 1800, 0), (800, 1700, 38), (1000, 1690, 0), (1050, 1040, 284))
ITEMS = (('RocketLauncherDrop', 930, 930, 322), ('RocketLauncherDrop', 850, 610, 76), ('RocketLauncherDrop', 700, 1850, 114),
         ('SniperDrop', 960, 720, 322), ('SniperDrop', 1400, 787, 114), ('SniperDrop', 600, 340, 114), ('SniperDrop', 640, 1720, 114),
         ('AsaltoDrop', 850, 460, 0), ('AsaltoDrop', 450, 840, 0), ('AsaltoDrop', 1240, 760, 0), ('AsaltoDrop', 900, 1330, 0), ('AsaltoDrop', 860, 1800, 0),
         ('LifeObject', 470, 260, 0), ('LifeObject', 120, 760, 0), ('LifeObject', 1330, 620, 0), ('LifeObject', 1130, 1160, 0), ('LifeObject', 751, 1520, 0),
         ('LifeObject', 820, 860, 284), ('LifeObject', 500, 1010, 0))
CORES = ((850, 530, 0), (250, 880, 0), (1250, 900, 0), (930, 1290, 0), (860, 1840, 0))
# Red and blue: what bursts and what burns.
BARRELS = ((1300, 700, 0), (1180, 660, 0), (1420, 820, 38), (1260, 460, 0), (1340, 470, 0), (1210, 940, 0), (1290, 960, 0), (1380, 940, 38),
           (660, 1740, 0), (760, 1690, 0), (900, 1700, 0), (800, 1860, 0), (940, 1840, 0), (700, 1700, 38), (980, 1740, 38), (880, 1690, 76),
           (1050, 1290, 0), (1110, 1330, 38), (1100, 1240, 38), (720, 720, 284), (1040, 920, 284), (940, 860, 284), (700, 960, 284), (1060, 1050, 284),
           (800, 960, 322), (960, 1040, 322), (500, 500, 114), (840, 610, 114), (480, 780, 114), (700, 1230, 114), (960, 1280, 114), (820, 1740, 114),
           (520, 880, 38), (430, 750, 76), (1230, 720, 0), (1100, 1260, 0), (690, 1330, 0), (900, 600, 76), (640, 1870, 76), (640, 290, 0),
           (440, 1040, 0), (540, 740, 0), (600, 560, 0), (980, 610, 38), (640, 1880, 0), (720, 1800, 38), (1200, 420, 0), (1160, 470, 0))

vaults, stations, items, cores, canisters, homes = [], [], [], [], [], []


def starts(world, dress):
    """Twelve places for each squad, in the open and near its own."""
    pads = [layout.nodes[t[0]][0] for t in layout.transits]
    for u, v in layout.HOMES:
        own = []
        for x, z in dress.around(X(u), Z(v), 26., 2.1):
            if len(own) < 12 and all(math.hypot(x-a, z-b) > 4.1 for a, _, b in own) and dress.clear(x, 0., z, 0., 1.3, 1.3, HEAD, .1, True, False) and \
                    world.ray((x, 1., z), (0, 1, 0), 30.)[1] < 0 and all(math.dist((x, 0, z), p) > 4.6 for p in pads):
                own.append((x, 0., z))
        homes.extend(own)
        dress.kept += [(x, z, 1.9, 0.) for x, _, z in own]
        print('home', (u, v), len(own), 'places, up to', round(max(math.hypot(a-X(u), b-Z(v)) for a, _, b in own), 1))


def machines(world, dress):
    """Each with its back to something, if there is something, and room in front."""
    for kind, where, out in (('vault', VAULTS, vaults), ('station', STATIONS, stations)):
        w, h, d = SIZE[kind]
        for u, v, level in where:
            y = H(level)
            best = None
            for x, z in dress.around(X(u), Z(v), 14., 1.4):
                for k in range(4):
                    fx, fz = ((0, 1), (1, 0), (0, -1), (-1, 0))[k]
                    yaw = k*math.pi/2
                    if not dress.clear(x, y, z, yaw, w/2, d/2, h, .25) or not dress.clear(x+fx*3.4, y, z+fz*3.4, 0., 1.2, 1.2, HEAD, 0., True, False):
                        continue
                    back = world.ray((x, y+1.5, z), (-fx, 0, -fz), 8.)[0]
                    cost = math.hypot(x-X(u), z-Z(v))+1.6*max(0, back-d/2)+(4 if back > 7 else 0)
                    if best is None or cost < best[0]:
                        best = cost, x, z, k, back
            if not best:
                print('   no room for a', kind, 'at', u, v, level)
                continue
            _, x, z, k, back = best
            fx, fz = ((0, 1), (1, 0), (0, -1), (-1, 0))[k]
            away = max(0, back-d/2-.35) if back < 5 else 0          # against its wall
            if away and dress.clear(x-fx*away, y, z-fz*away, k*math.pi/2, w/2, d/2, h, .02):
                x, z = x-fx*away, z-fz*away
            size = (w, h, d) if k % 2 == 0 else (d, h, w)
            layout.boxes.append([kind, (x, y+h/2, z), size, (0, 0, 0)])
            world.add([None, 0, (x-size[0]/2, y, z-size[2]/2), (1, 0, 0), (0, 1, 0), size, layout.STEEL])
            stand = (x+fx*3., y, z+fz*3.)
            out.append(((x, y, z), stand, round(k*90., 1)))
            dress.kept.append((stand[0], stand[2], 2.4, y))
    for u, v, level in BARRELS:
        for x, z in dress.around(X(u), Z(v), 8.):
            if dress.clear(x, H(level), z, 0., .8, .8, 2.2, .35):
                canisters.append(((x, H(level), z), len(canisters) % 3 == 2))
                dress.kept.append((x, z, 1.2, H(level)))
                break
    print(len(vaults), 'vaults,', len(stations), 'stations,', len(canisters), 'barrels')


def places(world, dress):
    """A free spot for what is picked up, once everything stands."""
    for name, u, v, level in ITEMS:          # off the joints of the slabs
        for x, z in dress.around(X(u)+.23, Z(v)+.37, 14.):
            if dress.clear(x, H(level), z, 0., 1.2, 1.2, HEAD, .2, True, False):
                items.append((name, (x, H(level), z)))
                break
        else:
            print('   no room for', name, u, v, level)
    for u, v, level in CORES:
        for x, z in dress.around(X(u), Z(v), 14.):
            if dress.clear(x, H(level), z, 0., 1.6, 1.6, HEAD, .4, True, False):
                cores.append((x, H(level), z))
                break


# The slow questions are shared out among processes.
held = {}


def hold(net, pads):
    held.update(net=net, pads=pads)


def walks(pair):
    """Can one walk between two points, there and back?"""
    p, q = pair
    net, pads = held['net'], held['pads']
    there = net.path(p, q, pads)
    ends = {x for x, _ in pads}
    return there, there if q not in ends and p not in ends else net.path(q, p, pads)


def leap(pair):
    """Over the edge of a roof, and up to where a double jump reaches."""
    p, q = pair
    side = math.hypot(q[0]-p[0], q[2]-p[2])
    if not 2. < side < 9.5:
        return False
    high = max(p[1], q[1])+.8
    body = [(x+a, y, z+b) for x, z, l, h in ((p[0], p[2], p[1]+.4, high+HEAD), (q[0], q[2], q[1]+.4, high+HEAD)) for y in np.arange(l, h, .8) for a, b in ((0, 0), (.62, 0), (-.62, 0), (0, .62), (0, -.62))]
    n = math.ceil(side/.6)
    body += [(p[0]+(q[0]-p[0])*k/n+a, high+h, p[2]+(q[2]-p[2])*k/n+b) for k in range(n+1) for h in (.1, 1.2, 2.4, 3.7) for a, b in ((0, 0), (.62, 0), (-.62, 0), (0, .62), (0, -.62))]
    return not held['net'].solid(body).any()


class Net:
    def __init__(self, world, furniture):
        self.w = world
        self.points, self.near, self.exits = [], {}, []
        solid = np.ones(len(world.a), bool)
        solid[list(furniture)] = False
        up = world.f[:, :, 1]
        self.floor = solid & ~world.glass
        self.top = world.high[:, 1]
        self.cells = {}
        for i in range(len(world.a)):
            a, b = np.floor(world.low[i][[0, 2]]/8).astype(int), np.floor(world.high[i][[0, 2]]/8).astype(int)
            for p in range(a[0], b[0]+1):
                for q in range(a[1], b[1]+1):
                    self.cells.setdefault((p, q), []).append(i)
        self.cells = {k: np.array(v) for k, v in self.cells.items()}
        self.up = up

    def column(self, x, z):
        """Every floor over and under a point: its height, if there is headroom."""
        ids = self.cells.get((math.floor(x/8), math.floor(z/8)))
        if ids is None:
            return []
        w = self.w
        ids = ids[(w.low[ids, 0] < x) & (w.high[ids, 0] > x) & (w.low[ids, 2] < z) & (w.high[ids, 2] > z)]
        if not len(ids):
            return []
        o, d = np.array((x, 200., z)), np.array((0, -1., 0))
        p, q = np.einsum('ijk,ik->ij', w.f[ids], o-w.c[ids]), w.f[ids] @ d
        with np.errstate(divide='ignore', invalid='ignore'):
            t = np.stack([-p/q, (w.size[ids]-p)/q])
        flat = np.abs(q) < 1e-9
        out = flat & ((p < 0) | (p > w.size[ids]))
        t0, t1 = np.where(flat, -1e9, t.min(0)), np.where(flat, 1e9, t.max(0)).min(1)
        axis, t0 = t0.argmax(1), t0.max(1)
        ok = (t1 > t0) & ~out.any(1) & w.within((p+q*np.where(np.isfinite(t0), t0, 0)[:, None])[None], ids)[0]
        ids, t0, t1, level = ids[ok], t0[ok], t1[ok], np.abs(q[np.arange(len(q)), axis])[ok]
        found = []
        for i, a, n in zip(ids, t0, level):
            y = 200-a
            if self.floor[i] and n > .999 and y > -.5 and not any(t0[k] < a-1e-3 and t1[k] > a-HEAD for k in range(len(ids)) if ids[k] != i):
                found.append(y)
        return sorted(set(round(y, 3) for y in found))

    def solid(self, pts):
        """Is any of the points in something? By cells, and so quick."""
        pts = np.asarray(pts, float)
        keys = {(int(a), int(b)) for a, b in np.floor(pts[:, [0, 2]]/8)}
        ids = [self.cells[k] for k in keys if k in self.cells]
        if not ids:
            return np.zeros(len(pts), bool)
        ids = np.unique(np.concatenate(ids))
        w = self.w
        ids = ids[((w.low[ids] <= pts.max(0)) & (w.high[ids] >= pts.min(0))).all(1)]
        q = np.einsum('ijk,pik->pij', w.f[ids], pts[:, None]-w.c[ids][None])
        return (((q > -.001) & (q < w.size[ids]+.001)).all(2) & w.within(q, ids)).any(1)

    def fits(self, p, gap=1.):
        x, y, z = p
        body = [(x+a*gap, y+h, z+b*gap) for a, b in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1), (.7, .7), (-.7, .7), (.7, -.7), (-.7, -.7)) for h in (.4, 1.2, 2., 3., 4.)]
        if self.solid(body).any():
            return False
        return bool(self.solid([(x+a, y-.1, z+b) for a, b in ((0, 0), (.9, 0), (-.9, 0), (0, .9), (0, -.9))]).all())

    def crowded(self, p, gap):
        i, j = math.floor(p[0]/8), math.floor(p[2]/8)
        return any(abs(self.points[k][1]-p[1]) < 1.5 and math.dist(self.points[k], p) < gap for a in (-1, 0, 1) for b in (-1, 0, 1) for k in self.near.get((i+a, j+b), ()))

    def add(self, p, gap=0., must=False):
        p = tuple(round(float(v), 4) for v in p)
        if not must and (self.crowded(p, gap) or not self.fits(p)):
            return -1
        self.points.append(p)
        self.near.setdefault((math.floor(p[0]/8), math.floor(p[2]/8)), []).append(len(self.points)-1)
        return len(self.points)-1

    def path(self, a, b, pads):
        d = math.dist(a, b)
        n = max(1, math.ceil(d/.55))
        t = np.arange(n+1)[:, None]/n
        line = np.array(a)+(np.array(b)-np.array(a))*t
        l = math.hypot(b[0]-a[0], b[2]-a[2])
        side = np.array(((b[2]-a[2])/l, 0, (a[0]-b[0])/l))
        slope = abs(a[1]-b[1]) > .06
        body = np.concatenate([line+side*o+np.array((0, h, 0)) for o in (-.68, 0, .68) for h in ((.55, 1.2, 2., 3., 4.) if not slope else (1., 2., 3., 3.9))])
        if self.solid(body).any():
            return False
        feet = np.concatenate([line[1:-1]+side*o-np.array((0, .12, 0)) for o in (-.6, 0, .6)]) if n > 1 else line-np.array((0, .12, 0))
        if slope:
            feet = np.concatenate([line-np.array((0, .3, 0))])
        if not self.solid(feet).all():
            return False
        for q, r in pads:
            if q != b and abs(q[1]-line[:, 1]).min() < 1.2 and (np.hypot(line[:, 0]-q[0], line[:, 2]-q[2]) < r+.8).any():
                return False
        return True


def judge(folder, closed):
    """The last word is the game's: takes out the links that it finds closed
    (LB_WRONG=1 LastBulletHeistTests haneul part 0) and what they cut off."""
    import json
    file = folder/'haneul.json'
    data = json.loads(file.read_text())
    nodes = data['nodes']
    bad = {tuple(map(int, l.split()[1:3])) for l in closed if l.startswith('closed ')}
    bad -= {(t[0], t[1]) for t in data['transits']}
    links = [[b for b in e if (a, b) not in bad] for a, (_, e) in enumerate(nodes)]
    ends = {t[0]: t[1] for t in data['transits']}

    def reach(back):
        graph = {}
        for a, e in enumerate(links):
            for b in ([ends[a]] if a in ends else e):
                graph.setdefault(b if back else a, []).append(a if back else b)
        start = data['spawns'][0]
        start = start[0] if isinstance(start, list) else start
        seen, todo = {start}, [start]
        while todo:
            for b in graph.get(todo.pop(), ()):
                if b not in seen:
                    seen.add(b)
                    todo.append(b)
        return seen
    good = reach(False) & reach(True)
    new = {k: i for i, k in enumerate(sorted(good))}
    print(len(bad), 'links closed;', len(nodes)-len(good), 'waypoints with them')
    # Whoever loses its place takes the nearest one that is left.
    near = lambda k: new[k] if k in new else new[min((j for j in good if abs(nodes[j][0][1]-nodes[k][0][1]) < 1), key=lambda j: math.dist(nodes[j][0], nodes[k][0]))]
    lost = [k for k in {t[0] for t in data['transits']} | {t[1] for t in data['transits']} if k not in new]
    if lost:
        raise SystemExit(f'cut off: {[nodes[k][0] for k in lost]}')
    data['nodes'] = [[nodes[k][0], [new[b] for b in links[k] if b in new]] for k in sorted(good)]
    data['spawns'] = [near(k) for k in data['spawns']]
    data['items'] = [[name, near(k)] for name, k in data['items']]
    data['transits'] = [[new[t[0]], new[t[1]], *t[2:]] for t in data['transits']]
    for kind in ('vaults', 'stations'):
        data[kind] = [[p, near(k), a] for p, k, a in data[kind]]
    data['cores'] = [near(k) for k in data['cores']]
    layout.write(file, data)


def chart(net, exits, good, folder):
    """One picture for each storey: what is solid at the height of the chest, and the net."""
    from PIL import Image, ImageDraw
    k = 4
    for level in (0, 38, 76, 114, 284, 322):
        y = H(level)
        im = Image.new('RGB', (365*k, 430*k), 'white')
        px = im.load()
        xs, zs = np.arange(-180, 185, 1/2), np.arange(-213, 217, 1/2)
        for z in zs:
            pts = [(x, y+1.6, z) for x in xs]
            hit = net.solid(pts)
            low = net.solid([(x, y+3.7, z) for x in xs])
            for x, a, b in zip(xs, hit, low):
                if a or b:
                    for i in (0, 1):
                        for j in (0, 1):
                            px[int((x+180)*k)+i, int((z+213)*k)+j] = (90, 90, 90) if a else (240, 190, 90)
        d = ImageDraw.Draw(im)
        at = lambda p: ((p[0]+180)*k, (p[2]+213)*k)
        for a, e in enumerate(exits):
            if abs(net.points[a][1]-y) < .5:
                for b in e:
                    if abs(net.points[b][1]-y) < .5:
                        d.line([at(net.points[a]), at(net.points[b])], (170, 200, 240))
        for a, p in enumerate(net.points):
            if abs(p[1]-y) < .5:
                u, v = at(p)
                d.ellipse([u-2, v-2, u+2, v+2], (0, 150, 60) if a in good else (230, 0, 0))
        im.save(f'{folder}/level{level}.png')


def bake(world, dress):
    """nodes, spawns and the rest of what the game reads."""
    furniture = {i for i, s in enumerate(layout.slabs) if s[11] & 2}
    # Slabs, then what never falls, then what was added: only the first two are floors.
    skip = {i for i in furniture if i < world.real} | set(range(world.first, len(world.a)))
    net = Net(world, skip)
    pads = []
    transits = []
    for a, b, radius, time, *line in layout.transits:
        p, q = net.add(layout.nodes[a][0], must=True), net.add(layout.nodes[b][0], must=True)
        pads.append((net.points[p], radius))
        transits.append([p, q, radius, time, *line])
    wanted = set(range(len(net.points)))

    def must(p):
        k = net.add(p, must=True)
        wanted.add(k)
        if not net.fits(p, .7):
            print('   waypoint without room at', [round(v, 1) for v in p])
        return k
    for p in homes:
        must(p)
    machines_ = {name: [(p, must(s), a) for p, s, a in l] for name, l in (('vaults', vaults), ('stations', stations))}
    things = [(name, must(p)) for name, p in items]
    seats = [must(p) for p in cores]
    # Stairs: before them, on them and after them.
    on_ramp, climbs = {}, []
    flights = [(low, axis, s, e, at, top) for b in layout.buildings for axis, low, s, e, at, width, top, _ in b.stairs]
    flights += [(284, 'y', 834, 891, 831.5, 322), (322, 'y', 803, 870, 890, 360), (284, 'x', 708, 758, 897.5, 322), (322, 'x', 758, 708, 911.5, 360)]
    for low, axis, s, e, at, top in flights:
        way = 1 if e > s else -1
        ends = []
        for t, y in ((s-way*9, H(low)), (e+way*9, H(top))):
            u, v = (t, at) if axis == 'x' else (at, t)
            ends.append((X(u), y, Z(v)))
        inner = []
        for f in (.02, .26, .5, .745, .985):          # no pilot goes for a point over 3.5 above it
            t = s+(e-s)*f
            u, v = (t, at) if axis == 'x' else (at, t)
            inner.append((X(u), H(low)+(H(top)-H(low))*f, Z(v)))
        ids = []
        for p, slope in ((ends[0], False), *((p, True) for p in inner), (ends[1], False)):
            if not slope and not net.fits(p, .7):
                for k in (6., 12., 4., 15.):
                    t = (s-way*k) if p is ends[0] else (e+way*k)
                    u, v = (t, at) if axis == 'x' else (at, t)
                    p = (X(u), p[1], Z(v))
                    if net.fits(p, .7):
                        break
                else:
                    for back, side in ((b, o) for b in (1.5, 5, 9) for o in (18, -18, 22, -22)):          # or off to a side of its top
                        t = e-way*back if p[1] > H(low)+1 else s+way*back
                        u, v = (t, at+side) if axis == 'x' else (at+side, t)
                        p = (X(u), p[1], Z(v))
                        if net.fits(p, .7):
                            break
                if not net.fits(p, .7):
                    print('   nowhere to step', 'on' if slope is False and len(ids) == 0 else 'off', 'the stairs at', at, s, e, low)
            ids.append(net.add(p, must=True))
        for a, b in zip(ids, ids[1:]):
            on_ramp.setdefault(a, set()).add(b)
            on_ramp.setdefault(b, set()).add(a)
        for k in ids[1:-1]:
            on_ramp.setdefault(k, set())
        net.ramp = getattr(net, 'ramp', set()) | set(ids[1:-1])
        climbs.append((low, axis, s, e, at, ids))
    # The doors, and both sides of each.
    for x, y, z in layout.ways:
        if net.add((x, y, z), 1.6) < 0:
            for a, b in ((.8, 0), (-.8, 0), (0, .8), (0, -.8)):
                if net.add((x+a, y, z+b), 1.6) >= 0:
                    break
        for a, b in ((3., 0), (-3., 0), (0, 3.), (0, -3.)):
            net.add((x+a, y, z+b), 2.4)
    # An even cover of every floor, and a finer one where it is narrow.
    low, high = world.low.min(0), world.high.max(0)
    low, high = np.maximum(low, (-215, 0, -220)), np.minimum(high, (215, 0, 225))
    for step, gap in ((STEP, 4.7), (STEP/2, 4.2)):
        for i in range(int((high[0]-low[0])/step)+1):
            for j in range(int((high[2]-low[2])/step)+1):
                x, z = low[0]+step*(i+.5), low[2]+step*(j+.5)
                for y in net.column(x, z):
                    p = (x, y, z)
                    if any(abs(q[1]-y) < 1 and math.hypot(q[0]-x, q[2]-z) < r+1.8 for q, r in pads):
                        continue
                    net.add(p, gap)
    entrances = {t[0]: t[1] for t in transits}
    exits = []

    def about(p, k):
        i, j = math.floor(p[0]/8), math.floor(p[2]/8)
        return [b for u in range(-k, k+1) for v in range(-k, k+1) for b in net.near.get((i+u, j+v), ())]

    def link(some):
        """What can be walked to from there, in both ways."""
        while len(exits) < len(net.points):
            exits.append(set())
        pairs = []
        for a in some:
            exits[a] |= on_ramp.get(a, set())
            p = net.points[a]
            pairs += [(a, b) for b in about(p, 2) if a not in net.ramp and b < a and b not in net.ramp and abs(p[1]-net.points[b][1]) < .06 and
                      math.dist(p, net.points[b]) < REACH]
        for (a, b), (there, back) in zip(pairs, pool.map(walks, [(net.points[a], net.points[b]) for a, b in pairs], chunksize=200)):
            if there and a not in entrances:
                exits[a].add(b)
            if back and b not in entrances:
                exits[b].add(a)

    def reach(start, back):
        graph = {}
        for a in range(len(exits)):
            for b in ([entrances[a]] if a in entrances else exits[a]):
                graph.setdefault(b if back else a, []).append(a if back else b)
        seen, todo = {start}, [start]
        while todo:
            for b in graph.get(todo.pop(), ()):
                if b not in seen:
                    seen.add(b)
                    todo.append(b)
        return seen
    pool = ProcessPoolExecutor(max(2, os.cpu_count()-3), initializer=hold, initargs=(net, pads))
    link(range(len(net.points)))
    # Where a way is narrow the even cover misses it: look closer around what
    # was left alone.
    for gap in (2., 1.4):
        good = reach(seats[0], False) & reach(seats[0], True)
        before = len(net.points)
        for a in range(before):
            if a not in good and a not in net.ramp:
                x, y, z = net.points[a]
                for i in range(-4, 5):
                    for j in range(-4, 5):
                        p = (x+i*1.6, y, z+j*1.6)
                        if not any(abs(q[1]-y) < 1 and math.hypot(q[0]-p[0], q[2]-p[2]) < r+1.8 for q, r in pads) and not net.crowded(p, gap) and net.fits(p, .75):
                            net.add(p, must=True)
        link(range(before, len(net.points)))
    ups = downs = 0
    fliers = {t[0] for t in transits}
    tries = {}
    for a in range(len(net.points)):
        if a in net.ramp or a in fliers:
            continue
        p = net.points[a]
        tries[a] = sorted((k for k in about(p, 1) if k not in net.ramp and k not in fliers and abs(net.points[k][1]-p[1]) > .3), key=lambda k: math.dist(net.points[k], p))
        tries[a] = [k for k in tries[a] if -25.5 < net.points[k][1]-p[1] < LEAP]
    pairs = [(a, b) for a, near in tries.items() for b in near]
    can = dict(zip(pairs, pool.map(leap, [(net.points[a], net.points[b]) for a, b in pairs], chunksize=400)))
    pool.shutdown()
    for a, near in tries.items():
        p = net.points[a]
        low = high = 0
        for b in near:
            q = net.points[b]
            dy = q[1]-p[1]
            if 0 < dy and high < 2 and can[a, b]:
                exits[a].add(b)
                high += 1
                ups += 1
            elif dy < 0 and low < 2 and can[a, b]:
                exits[a].add(b)
                low += 1
                downs += 1
    # Of the ways over even floor only those that no other two replace.
    before = sum(map(len, exits))
    links = [set(e) for e in exits]
    for a in range(len(net.points)):
        p, sure = net.points[a], []
        for b in sorted(links[a], key=lambda k: math.dist(net.points[k], p)):
            q = net.points[b]
            if a in net.ramp or b in net.ramp or a in fliers or abs(p[1]-q[1]) > .06 or \
                    not any(b in links[c] and c not in fliers and math.dist(p, net.points[c])+math.dist(net.points[c], q) < 1.07*math.dist(p, q) for c in sure):
                sure.append(b)
        exits[a] = set(sure)
    print('links:', before, 'of which', sum(map(len, exits)), 'are needed')
    exits = [sorted(e) for e in exits]
    n = len(net.points)
    print('jumps:', ups, 'up,', downs, 'down')
    start = seats[0]
    good = reach(start, False) & reach(start, True)
    for low, axis, s, e, at, ids in climbs:
        ways = [len([b for b in exits[ids[k]] if b not in net.ramp]) for k in (0, -1)]
        if min(ways) == 0 or ids[0] not in good or ids[-1] not in good:
            print('   stairs from', low, axis, s, e, at, 'ways', ways, 'good', ids[0] in good, ids[-1] in good, 'fits', net.fits(net.points[ids[0]], .7), net.fits(net.points[ids[-1]], .7), [tuple(round(v, 1) for v in net.points[k]) for k in ids])
    for k in sorted(wanted-good):
        print('   cut off', [round(v, 1) for v in net.points[k]], 'to' if k not in reach(start, False) else '', 'from' if k not in reach(start, True) else '')
    left = set(range(n))-good
    while left:          # each island that nobody can walk to and from
        some, todo = set(), [min(left)]
        while todo:
            a = todo.pop()
            if a in left:
                left.discard(a)
                some.add(a)
                todo += exits[a]
        if len(some) > 7:
            q = [net.points[k] for k in some]
            print('   island of', len(some), 'at height', round(q[0][1]/.25), 'x', *(round(f(p[0] for p in q)/.25+780) for f in (min, max)), 'y', *(round(f(p[2] for p in q)/.25+1080) for f in (min, max)))
    lost = [net.points[k] for k in range(n) if k not in good]
    print(len(good), 'waypoints;', len(lost), 'dropped, as at', sorted({(round(p[0]/20)*20, round(p[1]), round(p[2]/20)*20) for p in lost})[:12])
    if len(sys.argv) > 2:
        chart(net, exits, good, sys.argv[2])
    new = {k: i for i, k in enumerate(sorted(good))}
    nodes = [[net.points[k], [new[b] for b in exits[k] if b in new]] for k in sorted(good)]
    spawns = []
    for u, v in layout.HOMES:
        found = []
        chosen = {tuple(round(float(c), 4) for c in p) for p in homes}
        for i in sorted(range(len(nodes)), key=lambda i: math.dist(nodes[i][0], (X(u), 0, Z(v)))):
            if nodes[i][0] in chosen and len(found) < 12:
                found.append(i)
        print('home', (u, v), 'reaches', round(math.dist(nodes[found[-1]][0], (X(u), 0, Z(v)))))
        spawns += found
    # Is the air clear for those who fly?
    for a, b, radius, time, *line in transits:
        p, q = net.points[a], net.points[b]
        if line:
            steps = int(math.dist(p, q)/.7)
            for k in range(5, steps-4):
                at = [p[i]+(q[i]-p[i])*k/steps for i in range(3)]
                if net.solid([(at[0]+e, at[1]+h, at[2]+f) for e, f in ((0, 0), (.5, 0), (-.5, 0), (0, .5), (0, -.5)) for h in (.3, 2., 3.8)]).any():
                    print('   zip line blocked from', [round(v) for v in p], 'at', [round(v, 1) for v in at])
                    break
        else:
            up = (q[1]-p[1])/time+16*time
            for k in range(1, 40):
                t = time*k/40
                at = (p[0]+(q[0]-p[0])*t/time, p[1]+up*t-16*t*t+.05, p[2]+(q[2]-p[2])*t/time)
                if net.solid([(at[0]+e, at[1]+h, at[2]+f) for e, f in ((0, 0), (.7, 0), (-.7, 0), (0, .7), (0, -.7)) for h in (.4, 2., 3.8)]).any():
                    print('   launch blocked from', [round(v) for v in p], 'at', [round(v, 1) for v in at])
                    break
    return dict(nodes=nodes, spawns=spawns, items=[(name, new[k]) for name, k in things if k in new], transits=[[new[t[0]], new[t[1]], *t[2:]] for t in transits if t[0] in new and t[1] in new],
                vaults=[(p, new[k], a) for p, k, a in machines_['vaults'] if k in new], stations=[(p, new[k], a) for p, k, a in machines_['stations'] if k in new],
                cores=[new[k] for k in seats if k in new], canisters=canisters)


if __name__ == '__main__':
    judge(Path(sys.argv[1]), sys.stdin)
