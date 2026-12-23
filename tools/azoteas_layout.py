"""Haneul after tools/azoteas.html. Plan units in, metres out (Y up, -Z north).

Every outline is the one of the plan, straightened by half a metre at the most.
One scale for all, across and up: 38 units are a storey there.
Run it with a scale (metres to the unit) and a folder to write its map.
"""
from pathlib import Path
import json
import math
import sys

SCALE = float(sys.argv[1]) if len(sys.argv) > 2 and __name__ == '__main__' else .25
ROOT = Path(__file__).resolve().parents[1]
STOREY = 38
THICK, DEPTH = .8, .6
CORE = 1.          # the walls of the stairs
GAP = .17          # what is only a screen stays this far from what carries
CONCRETE, BRICK, PLASTER, GLASS, STEEL, WOOD = range(6)
RAW, FACADE, ACCENT, INTERIOR, TILES, BOARDS, CEILING, ROOF, PANE, METAL, CRATE = range(11)
LOBBY, PLANT, HANOK, WORKS, DEPOT, CAFE = range(4, 10)

boxes, grounds, slabs, sites, transits, nodes = [], [], [], [], [], []
buildings, ground_pieces, art = [], [], []
furniture, ways = [], []     # what furnish() leaves, for its models; the doors
overlaps = []


def X(u):
    return (u-780)*SCALE


def Z(v):
    return (v-1080)*SCALE


def H(h):
    return h*SCALE


def pairs(flat):
    return [(flat[i], flat[i+1]) for i in range(0, len(flat), 2)]


def rect(x, y, a, b):
    return [(x, y), (a, y), (a, b), (x, b)]


def inside(poly, x, y):
    hit = False
    for (a, b), (c, d) in zip(poly, poly[1:]+poly[:1]):
        if (b > y) != (d > y) and x < a+(y-b)/(d-b)*(c-a):
            hit = not hit
    return hit


def pieces(poly, holes=()):
    """Cut into trapezoids (y0, y1, left at y0, left at y1, right at y0, right at y1)."""
    cuts = sorted({y for _, y in poly} | {y for h in holes for y in (h[1], h[3])})
    low, high = min(y for _, y in poly), max(y for _, y in poly)
    rows = []
    for a, b in zip(cuts, cuts[1:]):
        if a < low-.01 or b > high+.01 or b-a < .01:
            continue
        mid, edges = (a+b)/2, []
        for (p, q), (r, s) in zip(poly, poly[1:]+poly[:1]):
            if (q > mid) != (s > mid):
                at = lambda y: p+(y-q)/(s-q)*(r-p)
                edges.append((at(mid), at(a), at(b)))
        edges.sort()
        for left, right in zip(edges[::2], edges[1::2]):
            spans = [(left[1:], right[1:])]
            for x0, y0, x1, y1 in holes:
                if y0 < mid < y1:
                    after = []
                    for l, r in spans:
                        if x1 <= min(l) or x0 >= max(r):
                            after.append((l, r))
                            continue
                        if x0 > max(l):
                            after.append((l, (x0, x0)))
                        if x1 < min(r):
                            after.append(((x1, x1), r))
                    spans = after
            rows += [[a, b, *l, *r] for l, r in spans if max(r)-min(l) > .5]
    out = []
    for row in rows:
        for o in out:         # on from the one above, with the same sides
            if abs(o[1]-row[0]) < .01 and abs(o[3]-row[2]) < .01 and abs(o[5]-row[4]) < .01 and \
                    all(abs((o[k+1]-o[k])/(o[1]-o[0])-(row[k+1]-row[k])/(row[1]-row[0])) < 1e-4 for k in (2, 4)):
                o[1], o[3], o[5] = row[1], row[3], row[5]
                break
        else:
            out.append(row)
    return out


def slab(site, tone, corner, u, v, size, stuff, front, back=None, rim=None, grain=3.4, loose=False, clips=()):
    back = front if back is None else back
    slabs.append([site, tone, corner, u, v, list(size), stuff, front, back, back if rim is None else rim, grain, int(loose), *clips])


def plate(site, tone, piece, top, above, below, thick=THICK, grain=3.6, stuff=CONCRETE):
    """A floor, or the part of it in one trapezoid. top in metres."""
    a, b, l0, l1, r0, r1 = piece
    x0, x1, z0, z1 = X(min(l0, l1)), X(max(r0, r1)), Z(a), Z(b)
    clips = []
    # u is +x and v is -z, from the corner at x0, z1.
    for at0, at1, side in ((l0, l1, -1), (r0, r1, 1)):
        if abs(at0-at1) > .01:
            p, q = (X(at0)-x0, z1-z0), (X(at1)-x0, 0)
            n = (q[1]-p[1], p[0]-q[0])
            if n[0]*side < 0:
                n = (-n[0], -n[1])
            size = math.hypot(*n)
            clips.append((n[0]/size, n[1]/size, (n[0]*p[0]+n[1]*p[1])/size))
    slab(site, tone, (x0, top-thick, z1), (1, 0, 0), (0, 0, -1), (x1-x0, z1-z0, thick), stuff, above, below, ACCENT, grain, clips=clips)


def fixed(kind, poly, bottom, top, ground=False):
    """What never falls. The slanted corners are boxes too, turned along them."""
    y, h = H(bottom+top)/2, H(top-bottom)
    for a, b, l0, l1, r0, r1 in pieces(poly):
        left, right = max(l0, l1), min(r0, r1)
        if right-left > .5:
            boxes.append([kind, (X((left+right)/2), y, Z((a+b)/2)), ((right-left)*SCALE, h, (b-a)*SCALE), (0, 0, 0)])
            if ground:
                grounds.append((X(left), X(right), Z(a), Z(b)))
        for p, q, side in ((l0, l1, 1), (r0, r1, -1)):
            if abs(p-q) < .01:
                continue
            length = math.hypot(q-p, b-a)
            deep = abs(q-p)*(b-a)/length+.8
            n = side*(b-a)/length, -side*(q-p)/length      # inwards
            mx, my = (p+q)/2+n[0]*deep/2, (a+b)/2+n[1]*deep/2
            overlaps.append((poly, [(e+n[0]*deep*k*.96+(mx-e)*.02, f+n[1]*deep*k*.96) for e, f in ((p, a), (q, b)) for k in (.04, 1)]))
            boxes.append(['corner' if kind == 'deck' else kind+'-corner', (X(mx), y, Z(my)), (length*SCALE, h, deep*SCALE),
                          (0, -math.atan2(b-a, q-p), 0)])
            if ground:
                n = max(1, round((b-a)*SCALE))
                for k in range(n):
                    s = a+(b-a)*(k+.5)/n
                    e = p+(q-p)*(k+.5)/n
                    x0, x1 = (e, left) if side > 0 else (right, e)
                    if x1-x0 > .2:
                        grounds.append((X(x0), X(x1), Z(a+(b-a)*k/n), Z(a+(b-a)*(k+1)/n)))
    art.append((kind, poly, bottom, top))


def deck(*flat):
    poly = pairs(flat)
    fixed('deck', poly, -13, 0, True)
    ground_pieces.append((poly, 0))


def bridge(x, y, a, b, h=0):
    fixed('deck', rect(x, y, a, b), h-15 if h == 0 else h-8, h, True)
    ground_pieces.append((rect(x, y, a, b), h))


class Building:
    """Volumes that hold each other up, with floors, walls and stairs."""

    def __init__(self, tone, fill=('glass', 'window'), frame=True, bay=84, column=2.4, beam=(2., 1.5), xs=None, zs=None, slants=(), more=()):
        """frame: few large columns and beams carry the floors, and nothing else
        but the walls of the stairs does. Without it, its outer walls do."""
        self.tone, self.fill, self.site = tone, fill, len(sites)
        self.volumes, self.stairs, self.extra, self.cores, self.voids, self.rooms = [], [], [], [], [], []
        self.frame, self.bay, self.column, self.beam, self.xs, self.zs = frame, bay, column, beam, xs, zs
        self.floors = CONCRETE
        self.slants, self.more = slants, more      # rows of columns along a slanted wall, and single ones
        sites.append(0.)
        buildings.append(self)

    def vol(self, poly, top, bottom=0, open=False, solid=False, floors=None):
        """Floors every 38 units from `bottom`, and a roof at `top`."""
        levels = floors or [bottom+STOREY*k for k in range(max(1, math.ceil((top-bottom)/STOREY-.45)))]
        self.volumes.append(dict(poly=poly, levels=levels, top=top, open=open, solid=solid))
        return self

    def flight(self, axis, low, start, end, across, width=20, top=None, hole=True):
        """A ramp from `low` up a storey: from start to end along the axis."""
        self.stairs.append((axis, low, start, end, across, width, low+STOREY if top is None else top, hole))
        return self

    def core(self, axis, a, b, x, storeys, low=0, gap=23, width=20):
        self.cores.append((axis, min(a, b), max(a, b), x-width/2, x+gap+width/2, low, storeys))
        for k in range(storeys):
            start, end = (a, b) if k % 2 == 0 else (b, a)
            self.flight(axis, low+STOREY*k, start, end, x+gap*(k % 2), width)
        return self

    def void(self, level, x, z):
        """No floor at that level in the bay of that point."""
        self.voids.append((level, x, z))
        return self

    def plan(self, level, *walls):
        """Partitions of one storey: (axis they run along, where, kind, from, to)."""
        self.rooms += [(level, *w) for w in walls]
        return self

    def walled(self, level, low, storeys):
        """All the way up, the last storey included if there is one over the stairs."""
        high = low+STOREY*storeys
        return low-1 < level < high-1 or abs(level-high) < 1 and any(framed(self, v, level, level+STOREY) and level in v['levels'] for v in self.volumes)

    def shafts(self, level):
        """The stairs between their walls, seen from above, on the storey at that level."""
        out = []
        for axis, a, b, p, q, low, storeys in self.cores:
            if self.walled(level, low, storeys):
                w = CORE/SCALE
                out.append((a-2, p-w, b+2, q+w) if axis == 'x' else (p-w, a-2, q+w, b+2))
        return out

    def lines(self):
        """Where the columns stand: along the outer walls, and evenly between."""
        if not self.xs:
            self.xs = spread(self, 0)
        if not self.zs:
            self.zs = spread(self, 1)
        return self.xs, self.zs

    def open_bays(self, level):
        out = []
        xs, zs = self.lines()
        for l, x, z in self.voids:
            if abs(l-level) < .5:
                m = self.column/2/SCALE+4
                out.append((max(v for v in xs if v < x)+m, max(v for v in zs if v < z)+m, min(v for v in xs if v > x)-m, min(v for v in zs if v > z)-m))
        return out

    def holes(self, level):
        out = self.open_bays(level)
        for axis, low, start, end, across, width, top, hole in self.stairs:
            if hole and abs(top-level) < .5:
                share = min(.9, max(0, 1-(4.6+THICK)/H(top-low)))      # headroom over the foot of the stairs
                a, b = sorted((start+(end-start)*share, end))
                w = width/2+.8
                out.append((a, across-w, b, across+w) if axis == 'x' else (across-w, a, across+w, b))
        return out

    def stair_holes(self, level):
        return self.holes(level)[len(self.open_bays(level)):]

    def foot(self, level):
        out = []
        for axis, low, start, end, across, width, top, _ in self.stairs:
            if abs(low-level) < .5:
                a, b, w = min(start, end), max(start, end), width/2
                out.append((a, across-w, b, across+w) if axis == 'x' else (across-w, a, across+w, b))
        return out


def spread(b, k):
    """Lines of columns across one axis."""
    inset = (DEPTH+GAP+b.column/2)/SCALE
    at = []
    for v in b.volumes:
        poly = v['poly']
        for p, q in zip(poly, poly[1:]+poly[:1]):
            if abs(p[k]-q[k]) < .01 and abs(p[1-k]-q[1-k]) > 30 and not v['solid']:
                m = [0, 0]
                m[k], m[1-k] = p[k]+1, (p[1-k]+q[1-k])/2
                at.append((v['top'], p[k]+(inset if inside(poly, *m) else -inset)))
    out = []
    for _, x in sorted(at, reverse=True):          # those of the highest floors first: they stand on the others
        if all(abs(x-o) > 34 for o in out):
            out.append(x)
    out.sort()
    full = []
    for p, q in zip(out, out[1:]):
        n = math.ceil((q-p)/b.bay-.12)
        full += [p+(q-p)*i/n for i in range(n)]
    return full+out[-1:]


def storey_at(x, y, level, but=None):
    """The volume that has a room there."""
    for b in buildings:
        for v in b.volumes:
            if v is not but and any(abs(k-level) < 1 for k in v['levels']) and inside(v['poly'], x, y):
                return b, v
    return None


spans = []     # walks in the air: (polygon, heights)


def walkable(x, y, level):
    if any(inside(p, x, y) and any(abs(h-level) < 1 for h in heights) for p, heights in spans):
        return True
    if any(abs(h-level) < 1 and inside(p, x, y) for p, h in ground_pieces):
        return True
    return any((abs(v['top']-level) < 1 or any(abs(k-level) < 1 for k in v['levels'][1:])) and inside(v['poly'], x, y)
               for b in buildings for v in b.volumes)


def wall(b, p, q, out, y, h, fill, doors, cut, light=False, carries=False):
    """From p to q (metres), its inner side `DEPTH` behind the line. cut: metres off each end."""
    length = math.hypot(q[0]-p[0], q[1]-p[1])
    d = (q[0]-p[0])/length, (q[1]-p[1])/length
    # u x up looks outwards.
    if d[1]*-1*out[0]+d[0]*out[1] < 0:
        p, q, d, cut = q, p, (-d[0], -d[1]), cut[::-1]
        doors = [length-t for t in doors]
    tone, site = b.tone, b.site
    front = ACCENT if y < 1 else FACADE

    def piece(s, e, low, high, stuff, face, back, thick, grain):
        if e-s < .08 or high-low < .08:
            return
        off = DEPTH/2+thick/2
        slab(site, tone, (p[0]+d[0]*s-out[0]*off, y+low, p[1]+d[1]*s-out[1]*off), (d[0], 0, d[1]), (0, 1, 0), (e-s, high-low, thick),
             stuff, face, back, face if stuff != GLASS else PANE, grain)

    stuff = PLASTER if light or fill == 'glass' and not carries else BRICK          # the frame of a glass front carries nothing

    def part(s, e, low=0., high=h):
        piece(s, e, low, high, stuff, front, INTERIOR, DEPTH, 3.2)
    start, end = -cut[0], length+cut[1]
    top = min(5.6, h-.5)
    spans, at = [], start
    ways.extend((p[0]+d[0]*c, y, p[1]+d[1]*c) for c in doors)
    for c in sorted(doors):
        spans += [(at, c-2.8, 0), (c-2.8, c+2.8, 1)]
        at = c+2.8
    spans.append((at, end, 0))
    for s, e, door in spans:
        if e-s < .08:
            continue
        if door:
            part(s, e, top)
            continue
        n = max(1, round((e-s)/7.4))
        if fill == 'solid' or e-s < 4 or h < 5:
            part(s, e)
            continue
        size = (e-s)/n
        side = .4 if fill == 'glass' else max(.8, (size-4.8)/2)
        low, high = (.45, h-1) if fill == 'glass' else (1.6, min(h-1, 6.2))
        part(s, e, high)
        part(s, e, 0, low)
        for k in range(n+1):          # one upright between every two windows
            at = s+size*k
            part(max(s, at-side), min(e, at+side), low, high)
        for k in range(n):
            piece(s+size*k+side, s+size*(k+1)-side, low, high, GLASS, PANE, PANE, .1, 3.4)


FACING = [(935, 1391, 0)]          # the covered bridge, from the clinic: the door gave on one of its posts


def walls(b, v, level, y, h, hung):
    poly = v['poly']
    middle = sum((r-p)*(s+q) for (p, q), (r, s) in zip(poly, poly[1:]+poly[:1])) > 0
    n = len(poly)
    for i in range(n):
        a, c = poly[i], poly[(i+1) % n]
        length = math.hypot(c[0]-a[0], c[1]-a[1])
        if length < 1:
            continue
        d = (c[0]-a[0])/length, (c[1]-a[1])/length
        out = (-d[1], d[0]) if middle else (d[1], -d[0])
        if inside(poly, (a[0]+c[0])/2+out[0]*.5, (a[1]+c[1])/2+out[1]*.5):
            out = -out[0], -out[1]

        def corner(at, other, end):
            """Metres to add there: walls along x take the corners."""
            flat = abs(d[1]) < .01
            e = (other[0]-at[0], other[1]-at[1])
            along = (d[0], d[1]) if end else (-d[0], -d[1])       # out of this wall's end
            reflex = e[0]*out[0]+e[1]*out[1] > 0
            slanted = abs(d[0]) > .01 and abs(d[1]) > .01
            if reflex:
                return DEPTH if flat else 0
            return 0 if flat else -DEPTH if not slanted else -DEPTH*.6
        tall = h-(.15 if framed(b, v, level, level+STOREY) and abs(d[0]) > .01 and abs(d[1]) > .01 else 0)
        ends = corner(a, poly[i-1], False), corner(c, poly[(i+2) % n], True)
        # What is on the other side, along the way.
        steps = max(1, round(length/2))
        runs = []
        for k in range(steps):
            t = (k+.5)/steps*length
            x, z = a[0]+d[0]*t+out[0]*2.2, a[1]+d[1]*t+out[1]*2.2
            room = storey_at(x, z, level, v)
            if room and not room[1]['open'] and not v['open']:
                other = room[0]
                kind = 'none' if other is b or other.site < b.site else 'room'
            else:
                kind = 'way' if walkable(x, z, level) else 'air'
            if runs and runs[-1][0] == kind:
                runs[-1][2] = (k+1)/steps*length
            else:
                runs.append([kind, k/steps*length, (k+1)/steps*length])
        for kind, s, e in runs:
            if kind == 'none' or v['open']:
                continue
            size = (e-s)*SCALE
            doors = []
            if kind != 'air' and not v['solid'] and size > 5.4 and h > 4.6:
                count = max(1, round(size/19))
                doors = [size*(k+.5)/count for k in range(count)]
                def ahead(t):          # is there a column in the way?
                    x, z = a[0]+d[0]*(s+t/SCALE), a[1]+d[1]*(s+t/SCALE)
                    return any(abs((p-x)*d[0]+(q-z)*d[1])*SCALE < 4.2 and abs((p-x)*out[0]+(q-z)*out[1])*SCALE < 5
                               for o in buildings for p, q in o.standing.get(round(level), ()))
                for i, t in enumerate(doors):
                    doors[i] = next((t+g for g in (0, 1.5, -1.5, 3, -3, 4.5, -4.5, 6, -6) if 3.2 < t+g < size-3.2 and not ahead(t+g)), t)
                for x, z, at in FACING:          # and the nearest one looks straight at what it leads to
                    t = ((x-a[0])*d[0]+(z-a[1])*d[1]-s)*SCALE
                    if at == level and abs((x-a[0])*out[0]+(z-a[1])*out[1]) < 3 and 3.2 < t < size-3.2:
                        doors[min(range(count), key=lambda i: abs(doors[i]-t))] = t
            fill = 'solid' if v['solid'] else b.fill[0 if level == 0 else -1]
            wall(b, (X(a[0]+d[0]*s), Z(a[1]+d[1]*s)), (X(a[0]+d[0]*e), Z(a[1]+d[1]*e)), out, y, tall, fill, doors,
                 (ends[0] if s == 0 else 0, ends[1] if e >= length-.01 else 0), b.frame and level >= 76 and b is not atrium and not hung, not hung)


def post(b, x, z, y, h, w=.95, finish=INTERIOR, stuff=CONCRETE, deep=None):
    """x and z in units, the rest in metres."""
    deep = deep or w
    slab(b.site, b.tone, (X(x)-w/2, y, Z(z)-deep/2), (1, 0, 0), (0, 1, 0), (w, h, deep), stuff, finish, grain=3.2)


def chords(poly, axis, at, cuts=()):
    """The stretches of that line inside the outline, less those rectangles."""
    k = 0 if axis == 'x' else 1
    hits = sorted(p[k]+(at-p[1-k])/(q[1-k]-p[1-k])*(q[k]-p[k]) for p, q in zip(poly, poly[1:]+poly[:1]) if (p[1-k] > at) != (q[1-k] > at))
    spans = list(zip(hits[::2], hits[1::2]))
    for c in cuts:
        low, high, near, far = (c[0], c[2], c[1], c[3]) if axis == 'x' else (c[1], c[3], c[0], c[2])
        if near < at < far:
            spans = [t for s, e in spans for t in ((s, min(e, low)), (max(s, high), e)) if t[1]-t[0] > .5]
    return spans


def busy(b, level):
    """The stairs of a storey and where one steps on and off them."""
    return [(p-14, q, r+14, s) if r-p > s-q else (p, q-14, r, s+14) for p, q, r, s in b.foot(level)+b.stair_holes(level)]


def nodes_of(b, polys, level):
    xs, zs = b.lines()
    m = (DEPTH+b.column/2)/SCALE-.5
    no = busy(b, level)+b.shafts(level)
    w = b.column/2/SCALE+.5
    room = lambda x, z: any(inside(p, x, z) for p in polys)
    free = lambda x, z: not any(p-w < x < r+w and q-w < z < s+w for p, q, r, s in no)
    out = [(x, z) for x in xs for z in zs if all(room(x+i, z+j) for i in (-m, m) for j in (-m, m)) and free(x, z)]
    return out+[q for q in [*b.more, *(q for l in b.slants for q in l)] if q not in out and room(*q) and free(*q)]


def framed(b, v, level, top):
    return b.frame and not v['solid'] and top-level > (20 if b is atrium else 32)


def frames(b):
    """The volumes that share a storey: one frame for all of them."""
    out = {}
    for v in b.volumes:
        for level, top in zip(v['levels'], v['levels'][1:]+[v['top']]):
            if framed(b, v, level, top):
                out.setdefault((level, top), []).append(v)
    return out


def columns(b, vs, level, y, h, top):
    """Few and large, one over another, with a beam from each to the next."""
    polys = [v['poly'] for v in vs]
    here = nodes_of(b, polys, level)
    xs, zs = b.lines()
    wide, tall = b.beam
    if h < 6:          # a low storey: flat beams, so that a pilot walks under them
        tall = .55
    for x, z in here:
        post(b, x, z, y, h, b.column, RAW if b.tone == WORKS else INTERIOR)
    shut = b.holes(top)+b.shafts(level)
    half, thick = b.column/2/SCALE, wide/2/SCALE
    edge = (DEPTH+GAP)/SCALE

    def across(axis, at):
        """All of its way under this frame, clear of the outer walls."""
        out = []
        for v in vs:
            for s, e in chords(v['poly'], axis, at):
                near = [t for q in (at-1, at+1) for t in chords(v['poly'], axis, q)]
                bias = [max([abs(t[i]-w)/1 for t in near if abs(t[i]-w) < 4] or [0]) for i, w in ((0, s), (1, e))]
                out.append([s, e, *(0 if v['open'] else edge*(1+1.9*min(1, k)) for k in bias)])
        out.sort()
        joined = []
        for s, e, p, q in out:
            if joined and s < joined[-1][1]+.6:
                if e > joined[-1][1]:
                    joined[-1][1], joined[-1][3] = e, q
            else:
                joined.append([s, e, p, q])
        spans = [(s+p, e-q) for s, e, p, q in joined]
        for c in shut:
            low, high, near, far = (c[0], c[2], c[1], c[3]) if axis == 'x' else (c[1], c[3], c[0], c[2])
            if near < at < far:
                spans = [t for s, e in spans for t in ((s, min(e, low)), (max(s, high), e)) if t[1]-t[0] > .5]
        return spans
    runs = {(axis, at): across(axis, at) for axis, all_ in (('x', zs), ('y', xs)) for at in all_}
    for (axis, at), spans in runs.items():
        k = 0 if axis == 'x' else 1
        for s, e in spans:
            on = [p[k] for p in here if abs(p[1-k]-at) < .1 and s < p[k] < e]
            if not on and not any(abs(t-c) < 1 for t in (s, e) for q in b.shafts(level) for c in (q[k], q[k+2])):
                continue
            stops = [(p, half) for p in on]
            if axis == 'y':          # the others go through where there is no column
                stops += [(z, thick) for z in zs if s < z < e and z not in on and any(a < at < c for a, c in runs['x', z])]
            stops.sort()
            a = s
            for p, w in stops+[(e, 0)]:
                if p-w-a > 3:
                    c, l = (a+p-w)/2, (p-w-a)*SCALE
                    u, z = (c, at) if axis == 'x' else (at, c)
                    d = (1, 0, 0) if axis == 'x' else (0, 0, 1)
                    n = (0, 0, 1) if axis == 'x' else (-1, 0, 0)
                    slab(b.site, b.tone, (X(u)-d[0]*l/2-n[0]*wide/2, y+h-tall, Z(z)-d[2]*l/2-n[2]*wide/2), d, (0, 1, 0), (l, tall, wide), CONCRETE,
                         RAW if b.tone == WORKS else CEILING, grain=4.)
                a = p+w
    for row in b.slants:
        for p, q in zip(row, row[1:]):
            if p in here and q in here:
                l = math.dist(p, q)
                d = (q[0]-p[0])/l, (q[1]-p[1])/l
                off = half/max(abs(d[0]), abs(d[1]))
                n = (-d[1], d[0])
                slab(b.site, b.tone, (X(p[0]+d[0]*off)-n[0]*wide/2, y+h-tall, Z(p[1]+d[1]*off)-n[1]*wide/2), (d[0], 0, d[1]), (0, 1, 0),
                     ((l-2*off)*SCALE, tall, wide), CONCRETE, CEILING, grain=4.)
    return here


def shear(b, level, y, h):
    """The walls on both sides of the stairs, all the way up."""
    for axis, a, c, p, q, low, storeys in b.cores:
        if b.walled(level, low, storeys):
            for at in (p*SCALE-CORE, q*SCALE):
                l = (c-a+4)*SCALE
                if axis == 'x':
                    slab(b.site, b.tone, (X(a-2), y, at-1080*SCALE), (1, 0, 0), (0, 1, 0), (l, h, CORE), CONCRETE, RAW if b.tone == WORKS else INTERIOR, grain=3.8)
                else:
                    slab(b.site, b.tone, (at-780*SCALE+CORE, y, Z(a-2)), (0, 0, 1), (0, 1, 0), (l, h, CORE), CONCRETE, RAW if b.tone == WORKS else INTERIOR, grain=3.8)


def partitions(b, v, level, y, h, here):
    """Thin walls that carry nothing. Every stretch has a way through."""
    mine = [r[1:] for r in b.rooms if abs(r[0]-level) < 1]
    shut = busy(b, level)+b.shafts(level)
    half = b.column/2/SCALE
    under = {(axis, round(at)) for axis, l in (('x', b.lines()[1]), ('y', b.lines()[0])) for at in l}
    for axis, at, kind, low, high in mine:
        k = 0 if axis == 'x' else 1
        line = [p for p in here if abs(p[1-k]-at) < half+1]
        cuts = shut+b.open_bays(level)+[(p-half-.7, q-half-.7, p+half+.7, q+half+.7) for p, q in line]
        if axis == 'y':          # those along x go through
            cuts += [(s, z-1.5, e, z+1.5) for a, z, _, s, e in mine if a == 'x' and s-2 < at < e+2]
        for s, e in chords(v['poly'], axis, at, cuts):
            s, e = max(s, low), min(e, high)
            for t, sign in ((s, 1), (e, -1)):          # clear of the outer wall
                if not any(abs(t-c) < 1.1 for q in cuts for c in (q[k], q[k+2])) and t not in (low, high):
                    if sign > 0:
                        s = t+(DEPTH+GAP)/SCALE
                    else:
                        e = t-(DEPTH+GAP)/SCALE
            size = (e-s)*SCALE
            if size < 2:
                continue
            top = h-GAP-(b.beam[1] if (axis, round(at)) in under else 0)
            n = 0 if size < 6.7 else max(1, round(size/16))
            stuff, face, thick, grain = {'wall': (PLASTER, INTERIOR, .4, 3.6), 'glass': (GLASS, PANE, .12, 4.4), 'wood': (WOOD, BOARDS, .35, 3.6),
                                         'brick': (BRICK, FACADE, .5, 3.4), 'low': (PLASTER, INTERIOR, .5, 3.6)}[kind]
            tall = 2.2 if kind == 'low' else top
            at_, first = s*SCALE, []
            for i in range(n):          # doors towards one end of their stretch, by turns
                c = s*SCALE+size*(i+(.5 if n > 1 or size < 9 else .3 if round(at) % 2 else .7))/n
                c = min(max(c, s*SCALE+3.3), e*SCALE-3.3)
                ways.append((c-780*SCALE, y, Z(at)) if axis == 'x' else (X(at), y, c-1080*SCALE))
                first.append((at_, c-2.4, 0))
                if tall > 5.8:
                    first.append((c-2.4, c+2.4, 5.2))
                at_ = c+2.4
            first.append((at_, e*SCALE, 0))
            if (axis, round(at)) not in under and tall > 5.8:          # lower where a beam goes over it
                notch = b.beam[0]/2+GAP
                over = [t*SCALE for t in b.lines()[0 if axis == 'x' else 1] if s-4 < t < e+4]
                cutup = []
                for a, c, foot in first:
                    stops = sorted({a, c, *(t+o for t in over for o in (-notch, notch) if a < t+o < c)})
                    cutup += [(p, q, foot, any(abs((p+q)/2-t) < notch for t in over)) for p, q in zip(stops, stops[1:])]
                first = cutup
            else:
                first = [(*o, False) for o in first]
            for a, c, foot, low_ in first:
                if c-a < .3:
                    continue
                full, tall = tall, h-GAP-b.beam[1] if low_ else tall
                if axis == 'x':
                    slab(b.site, b.tone, (a-780*SCALE, y+foot, Z(at)-thick/2), (1, 0, 0), (0, 1, 0), (c-a, tall-foot, thick), stuff, face, grain=grain)
                else:
                    slab(b.site, b.tone, (X(at)+thick/2, y+foot, a-1080*SCALE), (0, 0, 1), (0, 1, 0), (c-a, tall-foot, thick), stuff, face, grain=grain)
                tall = full


def ramp(b, axis, low, start, end, across, width, top, thick=.85):
    a = (start, across) if axis == 'x' else (across, start)
    c = (end, across) if axis == 'x' else (across, end)
    a, c = (X(a[0]), H(low), Z(a[1])), (X(c[0]), H(top), Z(c[1]))
    v = [t-s for s, t in zip(a, c)]
    size = math.hypot(*v)
    v = [t/size for t in v]
    flat = math.hypot(v[0], v[2])
    n = -v[0]*v[1]/flat, flat, -v[2]*v[1]/flat
    u = v[1]*n[2]-v[2]*n[1], v[2]*n[0]-v[0]*n[2], v[0]*n[1]-v[1]*n[0]
    w = width*SCALE
    slab(b.site, b.tone, [a[i]-u[i]*w/2-n[i]*thick for i in range(3)], u, v, (w, size-.05, thick), CONCRETE, TILES, CEILING, ACCENT)


def furnish(b, v, level, y, here):
    """What each kind of place is full of, clear of the ways through."""
    poly, no = v['poly'], busy(b, level)+b.shafts(level)+b.open_bays(level)
    m = 2.7/SCALE
    marks = [(n[0][0]/SCALE+780, n[0][2]/SCALE+1080) for n in nodes if abs(n[0][1]-y) < 1]
    marks += [(u, w) for u, w in MACHINES if level == 0]
    kinds = {CAFE: ((5.4, 1.9, .9, WOOD, BOARDS), (4.2, 1.9, 1.2, WOOD, BOARDS), (3.4, 1.7, 1.6, WOOD, ACCENT)),
             LOBBY: ((4.6, 1.7, 2., WOOD, BOARDS), (2.2, 1.2, 2.2, WOOD, ACCENT), (4.4, 2.2, .7, PLASTER, INTERIOR)),
             PLANT: ((3.6, 1.2, 2.4, WOOD, INTERIOR), (3., 1.9, .9, WOOD, BOARDS), (3., 1.7, 1.4, WOOD, ACCENT)),
             WORKS: ((4.6, 3., 2.6, STEEL, ACCENT), (2.6, 2.6, 2.6, WOOD, CRATE), (5.4, 3.6, 1., STEEL, METAL)),
             DEPOT: ((2.6, 2.6, 2.6, WOOD, CRATE), (3.6, 1.8, 2.4, WOOD, CRATE), (2.6, 2.6, 2.6, WOOD, CRATE))}[b.tone]
    xs, zs = [p[0] for p in poly], [p[1] for p in poly]
    step = 30
    for i in range(int((max(xs)-min(xs))/step)+1):
        for j in range(int((max(zs)-min(zs))/step)+1):
            x, z = min(xs)+step*(i+.6), min(zs)+step*(j+.6)
            if not all(inside(poly, x+a, z+c) for a in (-m*1.3, m*1.3) for c in (-m*1.3, m*1.3)) or (i*7+j*5+int(level)//38) % 5 not in ((0,) if b.tone == WORKS else (0, 2)):
                continue
            if any(p-m < x < r+m and q-m < z < s+m for p, q, r, s in no) or any(math.hypot(x-p, z-q) < m*1.6 for p, q in here+marks):
                continue
            if any(abs((z if a == 'x' else x)-at) < m*1.15 for l, a, at, _, s, e in b.rooms if abs(l-level) < 1 and s-m < (x if a == 'x' else z) < e+m):
                continue
            kind = (i+2*j+int(level)//38) % 3
            w, h, d, stuff, face = kinds[kind]
            furniture.append((len(slabs), b, kind, X(x), y, Z(z), (i+j) % 2))
            if (i+j) % 2:
                slab(b.site, b.tone, (X(x)-w/2, y, Z(z)-d/2), (1, 0, 0), (0, 1, 0), (w, h, d), stuff, face, grain=6.)
            else:
                slab(b.site, b.tone, (X(x)+d/2, y, Z(z)-w/2), (0, 0, 1), (0, 1, 0), (w, h, d), stuff, face, grain=6.)


def erect():
    for b in buildings:
        b.standing = {}
        for (level, _), vs in frames(b).items():
            b.standing.setdefault(round(level), []).extend(nodes_of(b, [v['poly'] for v in vs], level))
    for b in buildings:
        for v in b.volumes:
            tops = v['levels'][1:]+[v['top']]
            for level, top in zip(v['levels'], tops):
                y, h = H(level), H(top-level)-(.4 if v['solid'] else THICK)
                holes = b.holes(top)
                for part in pieces(v['poly'], holes):
                    covered = top != v['top'] or storey_at((part[2]+part[5])/2, (part[0]+part[1])/2, top, v)
                    plate(b.site, b.tone, part, H(top), TILES if covered else ROOF, CEILING, .4 if v['solid'] else THICK, stuff=b.floors)
                hung = framed(b, v, level, top)
                if not v['open']:
                    walls(b, v, level, y, h-(GAP if hung else 0), hung)
                if v['solid']:          # a low plant room: walls across it every eight metres
                    x0, x1, z0, z1 = [f(p[k] for p in v['poly']) for k in (0, 1) for f in (min, max)]
                    long = x1-x0 > z1-z0
                    lo, hi, c0, c1 = (x0, x1, z0, z1) if long else (z0, z1, x0, x1)
                    n = round((hi-lo)/32)
                    for i in range(1, n):
                        at = lo+(hi-lo)*i/n
                        if long:
                            slab(b.site, b.tone, (X(at)+.3, y, Z(c0)+DEPTH), (0, 0, 1), (0, 1, 0), ((c1-c0)*SCALE-2*DEPTH, h, .4), CONCRETE, RAW, grain=4.)
                        else:
                            slab(b.site, b.tone, (X(c0)+DEPTH, y, Z(at)-.3), (1, 0, 0), (0, 1, 0), ((c1-c0)*SCALE-2*DEPTH, h, .4), CONCRETE, RAW, grain=4.)
        for (level, top), vs in frames(b).items():
            y, h = H(level), H(top-level)-THICK
            here = columns(b, vs, level, y, h, top)
            for v in vs:
                partitions(b, v, level, y, h, here)
                if not v['open']:
                    furnish(b, v, level, y, here)
        for level in sorted({k for v in b.volumes for k in v['levels']}):
            shear(b, level, H(level), H(STOREY)-THICK)
        for axis, low, start, end, across, width, top, _ in b.stairs:
            ramp(b, axis, low, start, end, across, width, top)
        for call in b.extra:
            call(b)


def node(u, v, y):
    nodes.append([(X(u), y, Z(v)), []])
    return len(nodes)-1


def zip_line(a, b, speed=34.):
    p, q = node(a[0], a[1], H(a[2])), node(b[0], b[1], H(b[2]))
    transits.append((p, q, 1.35, round(math.dist(nodes[p][0], nodes[q][0])/speed, 3), 'zip'))


def rope(a, b):
    p, q = node(a[0], a[1], H(a[2])), node(b[0], b[1], H(b[2]))
    transits.append((p, q, 1.35, round(H(b[2]-a[2])/18+.4, 3), 'rope'))


def launch(a, b, time=1.4):
    p, q = node(a[0], a[1], H(a[2])), node(b[0], b[1], H(b[2]))
    transits.append((p, q, 2.05, time))


# ------------------------------------------------------------------ the roofs --
deck(415, 236, 1020, 236, 1020, 677, 415, 677)
deck(70, 727, 329, 727, 329, 666, 415, 666, 415, 677, 643, 677, 643, 1037, 507, 1037, 507, 1057, 466, 1057, 466, 1096, 377, 1096, 338, 1057,
     70, 1057)
deck(1117, 373, 1475, 373, 1475, 627, 1485, 627, 1485, 921, 1473, 921, 1473, 985, 1466, 1011, 1445, 1033, 1413, 1043, 1177, 1043,
     1150, 1034, 1128, 1011, 1119, 976, 1119, 638, 1145, 638, 1145, 487, 1117, 487)
deck(585, 1122, 1278, 1122, 1278, 1216, 1143, 1351, 1019, 1351, 1019, 1391, 957, 1391, 957, 1404, 691, 1404, 691, 1390, 678, 1390,
     585, 1296, 585, 1288, 577, 1288, 533, 1240, 585, 1186)
deck(592, 1652, 1018, 1652, 1018, 1895, 991, 1922, 744, 1922, 744, 1939, 575, 1939, 575, 1768, 592, 1768)
for b in ((690, 1404, 812, 1652), (603, 1037, 625, 1122), (1232, 1043, 1254, 1122), (1020, 643, 1119, 667)):
    bridge(*b)
for y in (376, 455, 533):
    bridge(1064, y, 1114, y+66, 26)

# -------------------------------------------------------- north: the galleries --
mall = Building(CAFE, xs=[466, 536, 604, 671], zs=[278, 366, 450, 534, 640], slants=[[(466, 534), (522, 589), (604, 640)]])
mall.vol(pairs([459, 542, 459, 374, 513, 374, 513, 271, 678, 271, 678, 647, 564, 647]), 114)
mall.vol(rect(571, 356, 678, 616), 123, 114, solid=True, floors=[114]).vol(rect(622, 296, 678, 356), 123, 114, solid=True, floors=[114])
mall.core('y', 500, 564, 588, 2).core('x', 540, 604, 420, 2)
atrium = Building(LOBBY, ('glass',), xs=[705, 799, 893, 986], zs=[278, 354, 456, 558, 640], more=[(986, 322), (986, 590)])
atrium.vol(rect(678, 271, 993, 330), 136, floors=[0, 38, 76, 114]).vol(rect(678, 582, 993, 647), 136, floors=[0, 38, 76, 114])
atrium.vol(rect(678, 330, 712, 582), 136, floors=[0, 38, 76, 114])
atrium.core('x', 740, 804, 283, 3).core('x', 900, 964, 611, 3)
for part in (rect(712, 330, 940, 361), rect(712, 361, 744, 551), rect(712, 551, 940, 582)):
    atrium.vol(part, 114, open=True)
atrium.flight('y', 0, 440, 361, 846, 24, hole=False)


# Deep enough on their masts, and not without them.
RIB, GIRDER = (.7, .3), (1.1, .4)


def glasshouse(b):
    """Three rings of galleries, and a roof of glass that slopes down to the east."""
    # Ribs of steel, from one side to the other, on two rows of masts.
    profile = [(712, 136), (754, 136), (796, 136), (838, 136), (880, 136), (912, 125), (944, 114)]
    rows = [332+248/18*j for j in range(19)]
    for j, y in enumerate(rows):
        main = j % 2 == 0
        for (x, z), (u, w) in zip(profile, profile[1:]):
            beam(b, (x, z-((.05+RIB[0]/2)/SCALE if main else .8), y), (u, w-((.05+RIB[0]/2)/SCALE if main else .8), y), RIB[1] if main else .3, RIB[0] if main else .3)
        if main:
            slab(b.site, b.tone, (X(944)-.25, 0, Z(y)-.25), (1, 0, 0), (0, 1, 0), (.5, H(112), .5), STEEL, METAL, grain=6.)
    for a, c in zip(rows[::2], rows[2::2]):
        for x, z in profile:
            slab(b.site, b.tone, (X(x)+.15, H(z)-.1-min(.7, RIB[0]-.1), Z(a)+.25), (0, 0, 1), (0, 1, 0), ((c-a)*SCALE-.5, min(.7, RIB[0]-.1), .3), STEEL, METAL, grain=8.)
    for x, z in profile[1:-1]:
        for y in (414, 498):
            if x in (796, 880):
                post(b, x, y, 0, H(z)-.05-RIB[0]-GIRDER[0], .8, METAL, STEEL)
        if x in (796, 880):          # two girders along, on the masts and on the galleries
            for y in (354, 558):
                post(b, x, y, H(114), H(z-114)-.05-RIB[0]-GIRDER[0], .6, METAL, STEEL)
            slab(b.site, b.tone, (X(x)+GIRDER[1]/2, H(z)-.05-RIB[0]-GIRDER[0], Z(345)), (0, 0, 1), (0, 1, 0), (222*SCALE, GIRDER[0], GIRDER[1]), STEEL, METAL, grain=8.)
    for a, c in zip(rows, rows[1:]):
        for (x, z), (u, w) in zip(profile, profile[1:]):
            run = math.hypot(u-x, w-z)
            d = (u-x)/run, (w-z)/run
            # u: north, v: down the slope; their normal looks up.
            slab(b.site, b.tone, (X(x)+d[0]*.09, H(z), Z(c)+-.09), (0, 0, -1), (d[0], d[1], 0), ((c-a)*SCALE-.18, run*SCALE-.18, .12), GLASS, PANE, grain=4.)
    for a, c in zip(rows[::2], rows[2::2]):
        for low, high in ((5, 38), (38, 76), (76, 113)):
            if low == 5 and rows.index(a) in (4, 8, 12):
                low = 24      # the doors
            slab(b.site, b.tone, (X(944)-.06, H(low), Z(c)+.3), (0, 0, -1), (0, 1, 0), ((c-a)*SCALE-.6, H(high-low)-.1, .12), GLASS, PANE, grain=4.)
            slab(b.site, b.tone, (X(944)-.2, H(high)-.25, Z(c)+-.25), (0, 0, -1), (0, 1, 0), ((c-a)*SCALE-.5, .3, .4), STEEL, METAL, grain=6.)


def beam(b, p, q, w, tall=None):
    """Steel, from one point to another at the same y. (x, height, y) in units."""
    tall = tall or w
    a, c = (X(p[0]), H(p[1]), Z(p[2])), (X(q[0]), H(q[1]), Z(q[2]))
    size = math.dist(a, c)
    d = [(t-s)/size for s, t in zip(a, c)]
    n = (-d[1], d[0], 0)
    slab(b.site, b.tone, (a[0]-n[0]*tall/2, a[1]-n[1]*tall/2, a[2]-w/2), d, n, (size, tall, w), STEEL, METAL, grain=8.)


atrium.extra.append(glasshouse)

# ------------------------------------------- west: the court and its galleries --
flats = Building(PLANT, ('window',), xs=[349, 418, 480, 541], zs=[748, 822, 900, 992], column=2.2)
flats.vol(rect(342, 729, 557, 767), 114).vol(rect(342, 767, 428, 893), 114).vol(rect(525, 767, 557, 909), 114)
flats.vol(rect(394, 893, 428, 909), 114).vol(rect(394, 909, 557, 944), 114)
flats.vol(rect(394, 944, 557, 999), 76)
flats.core('y', 790, 854, 362, 3, gap=30).core('x', 440, 504, 960, 1)


def crossings(b):
    for z in (38, 76, 114):
        plate(b.site, b.tone, (825, 847, 428, 428, 525, 525), H(z), BOARDS, CEILING)
        post(b, 476.5, 836, H(z-38), H(38)-THICK, 1.6, ACCENT)
        for s, e in ((428, 473.3), (479.7, 525)):
            slab(b.site, b.tone, (X(s), H(z)-THICK-1.4, Z(836)-.6), (1, 0, 0), (0, 1, 0), ((e-s)*SCALE, 1.4, 1.2), CONCRETE, ACCENT, grain=4.)


flats.extra.append(crossings)
spans.append((rect(428, 825, 525, 847), (38, 76)))
low_wing = Building(PLANT, ('window',), xs=[313, 390, 490], zs=[1033], column=2.2)
low_wing.vol(rect(339, 999, 506, 1057), 38).vol(rect(288, 1024, 339, 1057), 38)


def gallery(*flat, posts=()):
    b = Building(HANOK, frame=False)
    b.vol(pairs(flat), 38, open=True)

    def legs(b):
        for x, y in posts:
            post(b, x, y, 0, H(38)-THICK, 1.2, ACCENT)
    b.extra.append(legs)
    return b


corner = Building(HANOK, ('window',), frame=False)
corner.vol(rect(71, 728, 155, 810), 38)
gallery(155, 727, 342, 727, 342, 760, 155, 760, posts=[(x, y) for x in (186.5, 255.5, 330.5) for y in (731, 756)]+[(159, 731), (159, 756)])
gallery(70, 810, 101, 810, 101, 1023, 288, 1023, 288, 1057, 70, 1057,
        posts=[(x, y) for y in (814, 849.5, 912.5, 977.5) for x in (74, 97)]+[(74, 1053), (74, 1027), (97, 1027)] +
        [(x, y) for x in (137.5, 204.5, 270.5) for y in (1027, 1053)])

# ------------------------------------------------------- east: the park blocks --
east = Building(LOBBY, ('glass', 'window'), xs=[1160, 1232, 1313, 1390, 1458], zs=[648, 719, 790, 862, 935, 1000], more=[(1352, 719), (1352, 790), (1352, 862)])
base = pairs([1152, 638, 1192, 638, 1192, 627, 1234, 627, 1234, 641, 1250, 641, 1250, 627, 1485, 627, 1485, 921, 1422, 921, 1422, 1013,
              1351, 1013, 1351, 892, 1324, 892, 1324, 798, 1152, 798])
east.vol(base, 38)
east.vol(pairs([1192, 641, 1467, 641, 1467, 906, 1417, 906, 1417, 958, 1377, 958, 1377, 981, 1363, 981, 1363, 882, 1336, 882, 1336, 746,
                1323, 746, 1323, 756, 1192, 756]), 76, 38)
east.vol(rect(1344, 688, 1463, 871), 114, 76).vol(rect(1219, 693, 1258, 745), 114, 76)
east.vol(rect(1204, 716, 1219, 745), 107, 76, solid=True, floors=[76])
east.vol(rect(1356, 702, 1449, 780), 120, 114, solid=True, floors=[114]).vol(rect(1356, 794, 1449, 860), 120, 114, solid=True, floors=[114])
east.core('y', 782, 846, 1378, 2, gap=28).core('x', 1240, 1304, 668, 1)
huts = Building(DEPOT, ('window',), frame=False)
huts.vol(rect(1118, 374, 1152, 487), 35).vol(rect(1152, 374, 1259, 431), 26).vol(rect(1159, 381, 1187, 425), 42, 26, solid=True, floors=[26])
sheds = Building(DEPOT, ('window',), frame=False)
sheds.vol(rect(1376, 374, 1417, 428), 32).vol(rect(1417, 374, 1475, 627), 19, solid=True)

# ------------------------------------------------------------ south: the clinic --
clinic = Building(PLANT, ('glass', 'window'), xs=[624, 710, 796], zs=[1185, 1272, 1360], slants=[[(624, 1252), (672, 1302), (735, 1360), (796, 1360)]])
clinic.vol(pairs([617, 1178, 803, 1178, 803, 1367, 724, 1367, 617, 1260]), 114).vol(rect(748, 1228, 803, 1285), 139, 114)
clinic.core('y', 1196, 1260, 652, 3, gap=26)
heart = Building(LOBBY, ('glass', 'window'), xs=[822, 918, 1006], zs=[1135, 1220, 1303, 1380])
heart.vol(pairs([803, 1123, 941, 1123, 941, 1257, 1021, 1257, 1021, 1391, 803, 1391]), 114)
heart.vol(rect(803, 1337, 846, 1391), 138, 114).vol(rect(980, 1338, 1021, 1391), 138, 114)
heart.core('y', 1150, 1214, 862, 3, gap=26)
annex = Building(DEPOT, ('window',), xs=[1030, 1120], zs=[1230, 1285, 1341], column=2.)
annex.vol(rect(1021, 1258, 1133, 1350), 76).vol(rect(1076, 1220, 1129, 1258), 100).vol(rect(1076, 1258, 1129, 1277), 100, 76)
annex.core('x', 1036, 1100, 1308, 2)

# ---------------------------------------------------- far south: the last block --
last = Building(WORKS, ('glass', 'window'), xs=[604, 680, 758, 855, 952, 1008], zs=[1664, 1757, 1840, 1911], column=2.4, beam=(1.8, 1.4), more=[(1006, 1786)])
last.vol(pairs([592, 1652, 960, 1652, 960, 1768, 1018, 1768, 1018, 1799, 965, 1799, 965, 1922, 744, 1922, 744, 1768, 592, 1768]), 114)
last.vol(rect(960, 1652, 1018, 1709), 38).vol(rect(960, 1709, 1018, 1768), 76).vol(rect(779, 1867, 814, 1922), 138, 114)
last.core('x', 830, 894, 1712, 3).core('x', 640, 704, 1700, 3)
tower = Building(CAFE, ('window',), xs=[587, 660, 732], zs=[1780, 1853, 1927])
tower.vol(rect(575, 1768, 744, 1939), 152)
tower.core('y', 1800, 1864, 610, 4, gap=26)
covered = gallery(912, 1391, 958, 1391, 958, 1652, 912, 1652, posts=[(x, min(y+2.5, 1649)) for y in (1393, 1455, 1519, 1583, 1647) for x in (915, 955)])
covered.floors = WOOD
# Its roof has a joint over each pair of posts: in one piece it would hold the bridge up by itself.
whole = covered.volumes.pop()
for z0, z1 in ((1391, 1457.2), (1457.8, 1521.2), (1521.8, 1585.2), (1585.8, 1652)):
    covered.volumes.append(dict(whole, poly=rect(912, z0, 958, z1)))
SPAN = (912, 1404, 958, 1652)
art.append(('span', rect(*SPAN), -13, 0))
ground_pieces.append((rect(*SPAN), 0))


def strut(b, p, q, tall, wide, grain=2.1):
    """Steel in an upright plane along the bridge, between two points in metres."""
    size = math.dist(p, q)
    d = [(t-s)/size for s, t in zip(p, q)]
    v = (0, -d[2], d[1]) if abs(d[2]) < .5 else (0, abs(d[2]), -d[1]*(1 if d[2] > 0 else -1))
    n = d[1]*v[2]-d[2]*v[1]          # u x v lies along x
    slab(b.site, LOBBY, (p[0]-n*wide/2, p[1]-v[1]*tall/2, p[2]-v[2]*tall/2), d, v, (size, tall, wide), STEEL, METAL, grain=grain)


def trusses(b):
    """What carries the covered bridge: nothing is fixed but its two ends, that lie on the decks."""
    x0, z0, x1, z1 = X(SPAN[0]), Z(SPAN[1]), X(SPAN[2]), Z(SPAN[3])
    floor, low, n = .6, -5.5, 10
    tall, wide, thin = .8, .64, .44
    at, top = [z0+(z1-z0)*i/n for i in range(n+1)], -floor-tall/2
    # The floor in spans with a joint between them: it weighs, but only the trusses carry.
    for z in range(n//2):
        a, c = SPAN[1]+(SPAN[3]-SPAN[1])*z*2/n+(.3 if z else .6), SPAN[1]+(SPAN[3]-SPAN[1])*(z+1)*2/n-(.3 if z < n//2-1 else .6)
        plate(b.site, LOBBY, pieces(rect(SPAN[0], a, SPAN[2], c))[0], 0, BOARDS, RAW, floor, grain=4.2, stuff=WOOD)
    for x in (x0+.5, x1-.5):
        for i in range(n):          # joined at every upright: there it gives way
            strut(b, (x, top, at[i]+(.6 if i == 0 else 0)), (x, top, at[i+1]-(.6 if i == n-1 else 0)), tall, wide)
            if 0 < i < n-1:
                strut(b, (x, low, at[i]), (x, low, at[i+1]), tall*.8, wide)
        for a, c in ((z0, z0+.6), (z1-.6, z1)):          # the bearings: short, so that they turn
            strut(b, (x, top, a), (x, top, c), 1.7, 1.7)
        for i in range(1, n):
            strut(b, (x, low+tall*.2, at[i]), (x, top-tall*.2, at[i]), thin, thin)
        for i in range(n):
            a, c = (i, i+1) if i < n/2 else (i+1, i)          # they go down towards the middle: pulled, not pressed
            ends = i in (0, n-1)          # clear of the decks: only the upper chords lie on them, and turn there
            strut(b, (x, top, at[a]+(.9 if a == 0 else -.9 if a == n else 0)), (x, low, at[c]), tall*.8 if ends else thin, wide if ends else thin)
    for i, z in enumerate(at):
        z = min(max(z, z0+.45), z1-.45)
        slab(b.site, LOBBY, (x0+.5+wide*.4, -floor-.7, z+.3), (1, 0, 0), (0, 1, 0), (x1-x0-1-wide*.8, .7, .6), STEEL, METAL, grain=6.)
        if 0 < i < n:
            slab(b.site, LOBBY, (x0+.5+wide*.4, low-.2, z+.2), (1, 0, 0), (0, 1, 0), (x1-x0-1-wide*.8, .4, .4), STEEL, METAL, grain=6.)


covered.extra.append(trusses)

# ------------------------------------------------------------- the unfinished one --
footprint = pairs([646, 686, 1010, 686, 1010, 881, 1094, 881, 1094, 1096, 879, 1096, 879, 1011, 646, 1011, 646, 891, 748, 891, 748, 809,
                   842, 809, 842, 747, 646, 747])
BASE = 284
fixed('shaft', footprint, -185, BASE)
fixed('shaft', rect(646, 747, 696, 891), -185, BASE)
# Open down to the street, in the dark.
WELL = pairs([696, 747, 842, 747, 842, 809, 748, 809, 748, 891, 696, 891])
ground_pieces += [(footprint, BASE), (rect(646, 747, 696, 891), BASE)]
FLOORS = {322: [[646, 686, 1010, 686, 1010, 765, 960, 765, 960, 747, 696, 747, 696, 891, 646, 891],
                [878, 747, 923, 747, 923, 765, 1010, 765, 1010, 881, 1094, 881, 1094, 1096, 879, 1096, 879, 1011, 646, 1011, 646, 891,
                 708, 891, 708, 918, 758, 918, 758, 891, 845, 891, 845, 871, 878, 871]],
          360: [[646, 891, 708, 891, 708, 918, 758, 918, 758, 891, 879, 891, 879, 1011, 646, 1011],
                [878, 747, 923, 747, 923, 765, 1010, 765, 1010, 881, 902, 881, 902, 803, 878, 803]]}
STEPS = ((284, 'y', 834, 891, 831.5), (322, 'y', 803, 870, 890), (284, 'x', 708, 758, 897.5), (322, 'x', 758, 708, 911.5))
summit = Building(WORKS, frame=False)


def bare(b):
    for z, polys in FLOORS.items():
        for p in polys:
            for part in pieces(pairs(p)):
                plate(b.site, b.tone, part, H(z), RAW, RAW)
        ground_pieces.extend((pairs(p), z) for p in polys)
    posts_ = ((651, 690, 332), (713, 690, 332), (779, 690, 332), (843, 690, 332), (915, 690, 332), (996, 690, 332), (682, 759, 332),
                      (682, 822, 332), (754, 814, 312), (848, 793, 312), (651, 895, 373), (651, 998, 373), (712, 998, 373), (787, 998, 373),
                      (866, 998, 373), (783, 895, 373), (866, 895, 373), (884, 751, 373), (995, 769, 373), (995, 865, 373), (910, 866, 373),
                      (1081, 886, 336), (1081, 949, 336), (1081, 1015, 336), (1081, 1083, 336), (1014, 1083, 336), (949, 1083, 336),
                      (885, 1083, 336), (980, 962, 336), (921, 939, 336))
    for x, y, top in posts_:
        for low, high in ((BASE, 322), (322, 360), (360, 400)):
            end = min(high, top)
            if end-low > 2:
                post(b, x+4, y+4, H(low), H(end-low)-(THICK if end == high else 0), 2., RAW)
    # From one column to the next, under each floor.
    at = [(x+4, y+4, top) for x, y, top in posts_]
    for z, polys in FLOORS.items():
        for x, y, top in at:
            for k in (0, 1):
                on = [q for q in at if abs(q[1-k]-(x, y)[1-k]) < 20 and q[k] > (x, y)[k]+20 and q[2] >= z-10 and top >= z-10]
                if not on:
                    continue
                q = min(on, key=lambda q: q[k])
                l = math.dist((x, y), q[:2])
                d = (q[0]-x)/l, (q[1]-y)/l
                n = -d[1], d[0]
                way = [(x+d[0]*l*f/20, y+d[1]*l*f/20) for f in range(1, 20)]
                if sum(not any(inside(pairs(p), *w) for p in polys) for w in way) > 2:
                    continue
                if any(lo == z-38 and min(s_, e_)-3 < (w if ax == 'x' else w[::-1])[0] < max(s_, e_)+3 and abs((w if ax == 'x' else w[::-1])[1]-o) < 16
                       for lo, ax, s_, e_, o in STEPS for w in way):
                    continue
                slab(b.site, b.tone, (X(x+d[0]*4)-n[0]*.6, H(z)-THICK-1.5, Z(y+d[1]*4)-n[1]*.6), (d[0], 0, d[1]), (0, 1, 0), ((l-8)*SCALE, 1.5, 1.2),
                     CONCRETE, RAW, grain=4.)
        # Beside the stairs, from the corner to the next column.
        slab(b.site, b.tone, (X(892), H(z)-THICK-1.5, Z(756)-.6), (1, 0, 0), (0, 1, 0), (29*SCALE, 1.5, 1.2), CONCRETE, RAW, grain=4.)
        slab(b.site, b.tone, (X(912)+.6, H(z)-THICK-1.5, Z(758.4)), (0, 0, 1), (0, 1, 0), (107.6*SCALE, 1.5, 1.2), CONCRETE, RAW, grain=4.)
    for low in (BASE, 322):
        post(b, 916, 756, H(low), H(38)-THICK, 1.4, RAW)
    ramp(b, 'y', 284, 834, 891, 831.5, 27, 322)
    ramp(b, 'y', 322, 803, 870, 890, 23, 360)
    post(b, 890, 838, H(322), 3.62, 1.2, RAW)
    ramp(b, 'x', 284, 708, 758, 897.5, 13, 322)
    plate(b.site, b.tone, (891, 918, 758, 758, 779, 779), H(322)-.01, RAW, RAW)
    ramp(b, 'x', 322, 758, 708, 911.5, 13, 360)


summit.extra.append(bare)

MACHINES = ((430, 260), (430, 640), (1000, 260), (600, 900), (250, 950), (1300, 900), (600, 1140), (1000, 1870))
# --------------------------------------------------------------- the interiors --
# Large rooms, of two bays or more: a wall only where one place ends and another
# begins, never the same on two storeys. What there is to see is the frame.
for l in (0, 38, 76):
    ground, middle = l == 0, l == 38
    mall.plan(l, *((('y', 604, 'glass', 271, 450), ('x', 450, 'brick', 459, 604)) if ground else (('x', 450, 'brick', 604, 678), ('y', 604, 'glass', 450, 647)) if middle
                   else (('x', 366, 'wood', 536, 678), ('x', 534, 'brick', 536, 678))))
    atrium.plan(l, *((('y', 846, 'glass', 271, 330), ('y', 846, 'glass', 582, 647)) if ground else (('y', 846, 'wall', 271, 330), ('y', 760, 'glass', 582, 647)) if middle
                     else (('y', 893, 'glass', 271, 330), ('y', 826, 'wall', 582, 647))))
    flats.plan(l, *((('y', 450, 'wall', 729, 767), ('x', 909, 'wall', 394, 557)) if ground else (('x', 767, 'wall', 342, 428), ('y', 480, 'wall', 893, 999)) if middle
                    else (('x', 767, 'wall', 525, 557), ('y', 418, 'wall', 729, 767), ('x', 909, 'wall', 394, 480))))
    east.plan(l, *((('y', 1313, 'brick', 627, 798), ('x', 868, 'glass', 1324, 1485)) if ground else (('x', 719, 'glass', 1152, 1313), ('x', 868, 'wall', 1324, 1485)) if middle
                   else (('y', 1313, 'wall', 627, 798), ('x', 790, 'glass', 1313, 1485))))
    clinic.plan(l, *((('x', 1272, 'glass', 617, 803),) if ground else (('y', 710, 'wall', 1178, 1272), ('x', 1272, 'wall', 710, 803)) if middle
                     else (('y', 710, 'wall', 1272, 1367),)))
    heart.plan(l, *((('x', 1303, 'glass', 803, 1021),) if ground else (('y', 918, 'wall', 1220, 1391),) if middle else (('x', 1303, 'wall', 918, 1021), ('x', 1220, 'glass', 803, 918))))
    last.plan(l, *((('y', 758, 'brick', 1652, 1757), ('x', 1840, 'low', 744, 965)) if ground else (('x', 1757, 'glass', 592, 758), ('y', 952, 'brick', 1652, 1767)) if middle
                   else (('x', 1757, 'glass', 855, 1018), ('y', 680, 'wall', 1652, 1768))))
low_wing.plan(0, ('y', 390, 'brick', 999, 1057))
tower.plan(0, ('y', 660, 'glass', 1768, 1939)).plan(38, ('x', 1853, 'wall', 660, 744)).plan(76, ('y', 660, 'wood', 1768, 1853))
# Storeys in one: the shops, the entrance of the galleries, the lobby and its
# upper hall, the park's, the clinic's, the café's; three in the works.
mall.void(38, 570, 320).void(38, 570, 490).void(76, 500, 410)
heart.void(38, 870, 1260).void(76, 962, 1340)
east.void(38, 1350, 690).void(76, 1270, 755)
clinic.void(38, 753, 1310)
tower.void(38, 696, 1890)
for l in (38, 76):
    last.void(l, 800, 1800).void(l, 900, 1800)

HOMES = ((790, 253), (210, 900), (1290, 540), (992, 1850))
START = (560, 253)
# Ways up to the unfinished one and down from it, and over the void.
for a, b in (((560, 330, 114), (652, 700, 284)), ((420, 733, 114), (650, 960, 284)), ((1350, 760, 114), (1090, 905, 284)),
             ((640, 1182, 114), (902, 1088, 284)), ((830, 1656, 114), (890, 1387, 114)), ((984, 1092, 284), (900, 1656, 114)),
             ((672, 1003, 284), (220, 900, 0)), ((1006, 700, 284), (1300, 500, 0))):
    zip_line(a, b)
# Up the fronts, where there are no stairs.
rope((448, 420, 0), (472, 420, 114))
rope((1456, 676, 76), (1456, 695, 114))
# A step up to the roof beside each of the decks to the north-east: middle and size.
BLOCKS = [((83.05, 7.05, Z(v)), (2.7, 1.1, 5.)) for v in (410, 490)]
boxes += [['wall', c, size, (0, 0, 0)] for c, size in BLOCKS]
launch((1009, 409, 0), (1089, 409, 26), 1.3)
launch((1075, 485, 26), (1009, 485, 0), 1.2)
launch((1100, 566, 26), (1160, 566, 0), 1.2)
launch((1158, 536, 0), (1089, 548, 26), 1.4)


# What each building wears: the order of LOOKS in tools/haneul/materials.py.
WEARS = ['galerias', 'invernadero', 'viviendas', 'hanok', 'datos', 'casetas', 'clinica', 'anexo', 'taller', 'cafe', 'obra', 'pasarela']
WORN = [(mall, 'galerias'), (atrium, 'invernadero'), (flats, 'viviendas'), (low_wing, 'viviendas'), (corner, 'hanok'), (east, 'datos'),
        (huts, 'casetas'), (sheds, 'casetas'), (clinic, 'clinica'), (heart, 'clinica'), (annex, 'anexo'), (last, 'taller'),
        (tower, 'cafe'), (summit, 'obra')]


def bake(out, dress=None, routes=None):
    """dress() adds to the building; routes() gives what replaces the plain nodes."""
    erect()
    worn = {b.site: 16+WEARS.index(name) for b, name in WORN}
    for s in slabs:
        s[1] = worn.get(s[0], 16+WEARS.index('hanok' if s[1] == HANOK else 'pasarela'))
    if dress:
        dress()
    for poly, corners in overlaps:
        for x, y in corners:
            if not inside(poly, x, y):
                print('a slanted corner sticks out at', round(x), round(y))
    spawns = []
    for x, y in HOMES:
        for k in range(12):
            spawns.append(node(x+(k % 4-1.5)*18, y+(k//4-1)*8, 0))
    start = spawns[0]
    machines = [((X(u), 0, Z(v)), start, 0) for u, v in MACHINES]
    sections = dict(boxes=boxes, grounds=grounds, nodes=nodes, spawns=spawns, items=[], transits=transits, lights=[], vaults=machines, stations=machines[:2],
                    cores=spawns[:5], canisters=[], dressing=[], slabs=slabs, sites=sites)
    if routes:
        sections.update(routes())
    print('scale', SCALE, ', '.join(f'{len(v)} {k}' for k, v in sections.items()))
    out.mkdir(parents=True, exist_ok=True)
    write(out/'haneul.json', sections)


def write(file, sections):
    def clean(o):
        if isinstance(o, (list, tuple)):
            return [clean(v) for v in o]
        return round(o, 4) if isinstance(o, float) else o
    lines = [f'"{name}": [\n    '+',\n    '.join(json.dumps(clean(v)) for v in entries)+'\n  ]' for name, entries in sections.items() if name != 'format']
    file.write_text('{\n  "format": "haneul-3",\n  '+',\n  '.join(lines)+'\n}\n', encoding='utf-8', newline='\n')


if __name__ == '__main__':
    bake(Path(sys.argv[2]))
