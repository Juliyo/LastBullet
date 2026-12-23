"""Outdoors: seats, planters and what grows in them, lights, signs. Metres."""
import math
import plants
from kit import REGIONS, IDENT, Prop, turn, facing, Vector, X, Y, Z
from parts import *

OAK, DARKSTEEL, PALE = 'a5876a', '33393c', 'c4c2ba'


def bench(p, l=1.8):
    """Slats of oak on two cast frames with their arms; bolted through, and to the ground."""
    side = flow([(-.30, .015), (-.245, .015), (-.20, .16), (-.16, .325), (-.04, .375), (.14, .375), (.205, .335), (.215, .16), (.235, .015), (.29, .015), (.262, .18), (.255, .37), (.20, .418), (-.02, .418), (-.15, .43), (-.205, .56), (-.262, .84), (-.30, .835), (-.265, .60), (-.225, .40), (-.255, .20)], steps(p, 3, 2, 1))
    for x in (-l/2+.24, l/2-.24):
        p.outline(side, .045, (x, 0, 0), turn(y=-90), 'lacquer', DARKSTEEL, .006)
        p.pipe([(x, .60, -.255), (x, .645, -.10), (x, .645, .16), (x, .60, .235), (x, .40, .235)], .015, 'lacquer', DARKSTEEL, bend=.09)
        slat(p, (x, .664, -.14), (x, .664, .19), .055, .016, up=Y)
        for z in (.262, -.272):
            rbox(p, (x, .008, z), (.10, .016, .075), 'lacquer', DARKSTEEL, .02, .003)
            p.bolts([(x+s*.032, .017, z) for s in (-1, 1)], Y, .008)
            p.rusty((x, .014, z), .05, .7)
    for i in range(6):
        z, y = .235-i*.074, .436-(.012 if i in (2, 3) else .004 if i in (1, 4) else 0)
        slat(p, (-l/2, y, z), (l/2, y, z), .062, .030, tint=('a5876a', '9c7f62', 'ab8d70')[i % 3])
        p.bolts([(x, y+.015, z) for x in (-l/2+.24, l/2-.24)], Y, .007, 'steel', '9aa0a4')
    for i in range(4):
        y = .525+i*.082
        z = -.196-(y-.42)*.215
        slat(p, (-l/2, y, z), (l/2, y, z), .070, .026, tint=('a88a6d', 'a08266', '9b7e61', 'ab8d70')[i], up=Vector((0, .21, 1)))
        p.bolts([(x, y+.0, z+.014) for x in (-l/2+.24, l/2-.24)], Vector((0, .21, 1)), .007, 'steel', '9aa0a4')
    for k in range(5):
        p.grime((-l/2+.2+k*.35, .44, .1), .10, .4)


def bench_long(p):
    """A block of granite on its recessed foot, with a seat of oak let into it, for the plazas."""
    for s, x0, x1 in ((0, -1.2, -.003), (1, .003, 1.2)):
        rbox(p, ((x0+x1)/2, .215, 0), (x1-x0, .33, .52), 'stone', ('a3a29d', '9b9a95')[s], .012, .010, axis='x')
    p.box((0, .03, 0), (2.28, .06, .40), 'stone', '4a4c4d', .003)
    p.box((0, .215, 0), (.008, .31, .50), 'rubber', '2a2c2e', 0)
    for i in range(6):
        slat(p, (-1.13, .410, .205-i*.082), (.42, .410, .205-i*.082), .070, .034, tint=('a5876a', '9c7f62', 'ab8d70')[i % 3])
    for x in (-1.0, -.36, .29):
        p.box((x, .3865, 0), (.05, .013, .46), 'steel', '6d7478', .002)
        screws(p, [(x, .427, .205-i*.082) for i in range(6)], Y, .006)
    p.outline(rr(.11, .05, .008), .003, (.80, .26, .2615), IDENT, 'steel', 'b9bec2', .0006)
    p.box((.80, .383, 0), (.040, .010, .50), 'chrome', 'b4b9bc', .002)          # skate stops
    for z in (-.16, .16):
        p.box((.80, .392, z), (.05, .022, .035), 'chrome', 'b4b9bc', .005)
    for x in (-.9, -.2, .5, 1.0):
        p.drip((x, .375, .262), .05, .22, .5)
        p.grime((x, .07, .26), .16, .6)


# ------------------------------------------------------------------- growing --
def tuft(p, at, r, h, n, tint='c8d2a8', name='blades', count=8):
    at, spots = Vector(at), []
    n = (n, n//3, n//8)[p.detail]
    big = (1, 1.5, 2.4)[p.detail]
    for _ in range(n):
        a, d = p.random.uniform(0, 6.283), math.sqrt(p.random.random())*r
        out = Vector((math.cos(a), 0, math.sin(a)))
        way = (Y+out*(.15+.55*d/max(r, .01))*p.random.uniform(.4, 1.3)).normalized()
        yaw = p.random.uniform(0, 6.283)
        across = Vector((math.cos(yaw), 0, math.sin(yaw))).cross(way).normalized()
        spots.append((at+out*d, way, across*big, h*p.random.uniform(.6, 1.1), (Y*.9+out*.5).normalized()))
    p.leaves(spots, name, count, tint)


def crown(p, middle, size, n, leaf, name, count, tint, hollow=.55, ends=None):
    """Leaves in a cloud, thicker outside, lit as the round thing they make."""
    middle, size = Vector(middle), Vector(size)
    n, big = (n, n//4, n//14)[p.detail], (1, 1.75, 3.0)[p.detail]
    spots = []
    lumps = ends or [Vector((0, 0, 0))]
    while len(spots) < n:
        c = p.random.choice(lumps)
        d = Vector([p.random.gauss(0, 1) for _ in range(3)]).normalized()
        r = p.random.uniform(hollow, 1.)
        q = c+Vector((d.x*size.x, d.y*size.y, d.z*size.z))*r
        way = (d*.8+Vector([p.random.uniform(-.8, .8) for _ in range(3)])-Y*.25).normalized()
        across = way.cross(Vector([p.random.uniform(-1, 1) for _ in range(3)])).normalized()
        whole = (q*.55+d*.7+Y*.25).normalized()
        spots.append((middle+q, way, across, leaf*big*p.random.uniform(.7, 1.15), whole))
    p.leaves(spots, name, count, tint)


def limb(p, a, b, r, thin, crook=.12):
    a, b = Vector(a), Vector(b)
    l, pts = (b-a).length, [a]
    for k in (1, 2):
        pts.append(a.lerp(b, k/3)+Vector([p.random.uniform(-crook, crook)*l*.5 for _ in range(3)]))
    pts.append(b)
    p.pipe(pts, r, 'bark', '9a8a78', 12, r*6, thin=thin)


def tree(p, h=6.5, spread=2.6, leaves=5200, leaf=.17, name='maple', count=4, tint='dfe8c8'):
    p.random.seed(h)
    fork = h*.36
    limb(p, (0, -.1, 0), (.08, fork, -.05), h*.022, .72, .06)
    for i in range(5 if p.detail < 2 else 0):         # the flare of its roots
        a = i*1.26+.3
        limb(p, (math.cos(a)*.34, -.06, math.sin(a)*.34), (math.cos(a)*.07, .42, math.sin(a)*.07), .06, .8, .03)
    ends = []
    for i in range(6):
        a, up = i*2*math.pi/6+p.random.uniform(-.3, .3), p.random.uniform(.55, 1.)
        e = Vector((math.cos(a)*spread*.62*(1.25-up*.5), fork+(h-fork)*up*.78, math.sin(a)*spread*.62*(1.25-up*.5)))
        limb(p, (.06, fork-.12-.1*i, -.04), e, h*.011, .4)
        ends.append(e)
        if p.detail == 0:
            for _ in range(3):
                q = e+Vector([p.random.uniform(-.9, .9), p.random.uniform(-.1, .9), p.random.uniform(-.9, .9)])*spread*.33
                limb(p, e.lerp(Vector((.06, fork, -.04)), p.random.uniform(.0, .45)), q, h*.0045, .3, .2)
    middle = Vector((0, fork+(h-fork)*.55, 0))
    lumps = [(e-middle)*.95 for e in ends]+[Vector((0, h*.18, 0)), Vector((.2, .1, .1))]
    crown(p, middle, (spread*.47, spread*.40, spread*.47), leaves, leaf, name, count, tint, .45, lumps)


def tree_old(p):
    """A maple of the courtyard, 6.5 m."""
    plants.tree(p, 6.5, 2.5, .15, .30, 18, 7600, .205, 'maple', 4, 'dfe8c8')


def tree_young(p):
    """A zelkova of a few years, 5 m, tied to its three stakes over its iron grate."""
    p.size = 1024
    plants.tree(p, 5.0, 1.75, .062, .34, 16, 6400, .155, 'oval', 6, 'd8d0b6')
    plants.stakes(p, .058)
    plants.grate(p)


def shrub(p, r=.55, h=.8, n=2100, leaf=.095, tint='c8c0a6'):
    plants.shrub(p, (0, 0, 0), r, h, 11, n, leaf, tint=tint)


def shrub_low(p):
    plants.shrub(p, (0, 0, 0), .42, .48, 10, 1500, .078, tint='bdb79c', bare=.05)


def hedge(p):
    """Box, clipped, 1.2 m of it: a dark core of twigs and a skin of small leaves."""
    n = (6200, 1500, 260)[p.detail]
    big = (1, 1.7, 3.4)[p.detail]
    surface(p, lambda u, v: (lambda a, k: (math.copysign(abs(math.cos(a))**.35, math.cos(a))*.55*k, .03+.545*v**.8 if v < 1 else .575, math.copysign(abs(math.sin(a))**.35, math.sin(a))*.17*k))(u*TAU, 1. if v < .999 else .02), 20, 5, 'fabric', '1c2413', around=True)
    for k in range(steps(p, 9, 4, 0)):
        x = -.52+k*.13
        limb(p, (x, 0, p.random.uniform(-.06, .06)), (x+p.random.uniform(-.06, .06), .2, p.random.uniform(-.1, .1)), .010, .6)
    spots = []
    for _ in range(n):
        side = p.random.choice((X, -X, Z, -Z, Z, -Z, Z, -Z, Y, Y, Y))
        q = Vector((p.random.uniform(-.6, .6), p.random.uniform(.02, .62), p.random.uniform(-.22, .22)))
        wave = .012*math.sin(q.x*9+q.y*7)+.008*math.sin(q.z*21+q.x*17)
        q = Vector((side.x*(.585+wave) if side.x else q.x, .605+wave if side.y else q.y, side.z*(.205+wave) if side.z else q.z))
        way = (side*.7+Y*.3+Vector([p.random.uniform(-.8, .8) for _ in range(3)])).normalized()
        across = way.cross(Vector([p.random.uniform(-1, 1) for _ in range(3)])).normalized()
        spots.append((q-side*.03, way, across, .066*big*p.random.uniform(.6, 1.15), (side+Y*.3+across.cross(way)*.35).normalized()))
    p.leaves(spots, 'oval', 6, 'aaa88c', .1)


def grasses(p):
    plants.grass(p, (0, 0, 0), .16, .9, 210, 'd6c8a0', droop=.7)


def meadow(p):
    """Grass and daisies, to scatter: a round of turf that thins out at its rim."""
    plants.grass(p, (0, 0, 0), .34, .26, 230, 'bfb78e', droop=.9)
    plants.grass(p, (.08, 0, .05), .5, .17, 200, 'aeb487', droop=1.1)
    spots = []
    for _ in range((26, 14, 0)[p.detail]):
        a, d = p.random.uniform(0, 6.283), math.sqrt(p.random.random())*.45
        q = Vector((math.cos(a)*d, p.random.uniform(.16, .27), math.sin(a)*d))
        yaw = p.random.uniform(0, 6.283)
        flat = Vector((math.cos(yaw), .3, math.sin(yaw))).normalized()
        if p.detail == 0:
            p.pipe([(q.x*.92, 0, q.z*.92), (q.x*.97, q.y*.5, q.z*.97), q], .0016, 'leaf', '8f9a5a', bend=-1, caps=False)
        spots.append((q-flat*.024, flat, flat.cross(Y).normalized(), .048, Y))
    if spots:
        p.leaves(spots, 'flowers', 6, 'f4f1ea')


def monstera(p, at=(0, 0, 0), h=1.1, n=15):
    """Large leaves on long stems: what survives indoors."""
    at = Vector(at)
    spots = []
    for i in range(n if p.detail < 2 else n*2//3):
        a, lean = i*2.4, .25+.75*i/n
        tip = at+Vector((math.cos(a)*lean*h*.42, h*(.98-.45*lean), math.sin(a)*lean*h*.42))
        if p.detail < 2:
            p.pipe([at+Vector((math.cos(a)*.03, 0, math.sin(a)*.03)), at.lerp(tip, .55)+Y*h*.12, tip], .008, 'plastic', '5d7a45', 6, .2)
        out = Vector((math.cos(a), -.35, math.sin(a))).normalized()
        spots.append((tip-out*.05, out, out.cross(Y).normalized(), .34*h*p.random.uniform(.8, 1.1), (Y+out*.3).normalized()))
    p.leaves(spots, 'oval', 6, 'a2aa8c')


# ---------------------------------------------------------------- its vessels --
def soil(p, at, size):
    p.box(at, size, 'gravel', '4a3d32', 0)


def trough(p, l, w, h, t=.07, mat='cast', tint=PALE, foot=.045):
    """Cast in one piece: thick walls with an eased lip, set back at the ground."""
    top, low = h, foot
    n = steps(p, 4, 2)
    out, inn = rr(l, w, .03, n), rr(l-2*t, w-2*t, .015, n)
    k = len(out)
    levels = [(out, low, .985), (out, low+.012, 1), (out, top-.010, 1), (out, top, .992), (inn, top, 1.012), (inn, top-.010, 1), (inn, top-.16, .99)]
    v = [Vector((x*s, y, z*s)) for ring, y, s in levels for x, z in ring]
    p.shape(v, [(j*k+i, j*k+k+i, j*k+k+(i+1) % k, j*k+(i+1) % k) for j in range(len(levels)-1) for i in range(k)], mat, tint, soft=None)
    p.box((0, low+.005, 0), (l-.10, .01, w-.10), mat, '6b6a66', 0)
    p.box((0, low/2, 0), (l-.12, low, w-.12), 'rubber', '26282a', 0)


def bed_soil(p, y, l, w):
    """Earth of a long bed, heaped, with chips of bark."""
    n = steps(p, 24, 10, 3)
    rows = [[p.random.uniform(-1, 1) for _ in range(9)] for _ in range(n+1)]
    surface(p, lambda u, v: ((u-.5)*l, y+.028*math.sin(math.pi*v)**.6+rows[round(u*n)][round(v*8)]*.006*(0 < v < 1), (.5-v)*w), n, 8 if p.detail == 0 else 4, 'gravel', '4a3a2c')
    spots = []
    for _ in range(int(steps(p, 150, 40, 0)*l*w/.8)):
        q = Vector((p.random.uniform(-.47, .47)*l, y+.032, p.random.uniform(-.44, .44)*w))
        d = Vector((p.random.uniform(-1, 1), p.random.uniform(-.25, .25), p.random.uniform(-1, 1))).normalized()
        spots.append((q-d*.02, d, Y.cross(d).normalized(), .05*p.random.uniform(.6, 1.25), Y))
    if spots:
        p.leaves(spots, 'chip', 3, 'ffffff')


def planter(p, l=2.4, w=.7, h=.5):
    """Long, of pale concrete: thick lip, a drain with its stain, grasses among low shrubs."""
    trough(p, l, w, h)
    for x in (-.8, .8):
        p.cyl((x, .09, w/2+.001), Z, .014, .012, 'plastic', '2c2f31', bevel=.002)
        p.drip((x, .085, w/2), .03, .05, .9)
    bed_soil(p, h-.075, l-.14, w-.14)
    r = p.random
    for i in range(5):
        plants.grass(p, (-.98+i*.49+r.uniform(-.06, .06), h-.07, r.uniform(-.10, .10)), .10, r.uniform(.45, .72), 64, 'cfc49c', droop=.8)
    for i in range(4):
        plants.shrub(p, (-.73+i*.49, h-.07, (-.07, .07)[i % 2]), .25, .31, 6, 430, .062, tint='b5b39a', bare=.05)
    for k in range(6):
        p.drip((-1.05+k*.42, h-.01, w/2), .06, .25, .45)
        p.drip((-1.0+k*.42, h-.01, -w/2), .06, .25, .45)
        p.grime((-1.05+k*.42, .06, w/2), .18, .6)


def planter_box(p):
    """Boards of oak in a frame of steel on low feet, with a zinc tray and an areca: 1.05 x .57 x 1.05 as cover."""
    w, d, h = 1.05, .57, .62
    for a in (-1, 1):
        for b in (-1, 1):
            section(p, (a*(w/2-.02), .0, b*(d/2-.02)), (a*(w/2-.02), h+.045, b*(d/2-.02)), 'box', .04, .04, .003, 'lacquer', DARKSTEEL, Z)
    for y in (.055, h+.03):
        for b in (-1, 1):
            section(p, (-w/2+.04, y, b*(d/2-.02)), (w/2-.04, y, b*(d/2-.02)), 'box', .03, .04, .003, 'lacquer', DARKSTEEL)
        for a in (-1, 1):
            section(p, (a*(w/2-.02), y, -d/2+.04), (a*(w/2-.02), y, d/2-.04), 'box', .03, .04, .003, 'lacquer', DARKSTEEL)
    tints = ('857060', '7d6857', '8c7767', '806b5a', '8a7362')
    for i in range(5):
        y = .125+i*.108
        for b in (-1, 1):
            slat(p, (-w/2+.042, y, b*(d/2-.024)), (w/2-.042, y, b*(d/2-.024)), .101, .020, tint=tints[(i*2+b) % 5], up=Z*b)
            screws(p, [(s*(w/2-.065), y+q, b*(d/2-.0135)) for s in (-1, 1) for q in (-.03, .03)], Z*b, .004)
        for a in (-1, 1):
            slat(p, (a*(w/2-.024), y, -d/2+.042), (a*(w/2-.024), y, d/2-.042), .101, .020, tint=tints[(i*3+a) % 5], up=X*a)
    p.box((0, .07, 0), (w-.08, .02, d-.08), 'lacquer', '202426', 0)
    for y0, s in ((h+.02, 1),):
        panel(p, (0, y0, 0), (w-.075, d-.075), .012, 'galvanised', '8d9498', [(0, 0, w-.12, d-.12, .01)], turn(x=-90), bevel=.001)
    bed_soil(p, h-.035, w-.11, d-.11)
    for x in (-.24, .26):
        plants.areca(p, (x, h-.02, 0), .95, 12)
    plants.shrub(p, (0, h-.02, .04), .22, .26, 6, 360, .06, 'rubber', 1, 'eaf6d2', .05)
    p.grime((0, .08, d/2), .4, .5)


def planter_low(p):
    """Terrazzo, 2.1 x 1.05 x .33: snake plants, monstera and low shrubs; it parts a room without closing it."""
    w, d, h = 2.1, 1.05, .33
    trough(p, w, d, h, .055, 'terrazzo', 'dcd8ce', .03)
    p.box((0, h-.03, d/2+.0008), (w-.06, .012, .0025), 'chrome', 'b99a52', 0)
    p.box((0, h-.03, -d/2-.0008), (w-.06, .012, .0025), 'chrome', 'b99a52', 0)
    bed_soil(p, h-.05, w-.11, d-.11)
    y = h-.03
    plants.sword(p, (-.72, y, -.12), .62, 15, .12)
    plants.sword(p, (.80, y, .18), .55, 12, .10)
    plants.monstera(p, (.18, y, -.10), .72, 11)
    for x, z in ((-.42, .22), (-.95+.12, .28), (.5, .28), (.55, -.28), (-.28, -.26)):
        plants.shrub(p, (x, y, z), .23, .27, 6, 300, .066, 'rubber' if x > 0 else 'oval', 1 if x > 0 else 6, 'eaf6d2' if x > 0 else 'a8b08c', .05)
    for k in range(4):
        p.grime((-.8+k*.53, .04, d/2), .16, .5)


def vessel(p, profile, mat, tint, sides=36, bevel=0):
    """A pot turned from its outline, with the inside too."""
    p.lathe((0, 0, 0), Y, profile, mat, tint, sides, bevel, caps=False, closed=True)


def pot(p):
    """A monstera in fibre cement: 52 across, its saucer, its plant 1.5 high."""
    p.lathe((0, 0, 0), Y, [(0, .20), (.004, .215), (.022, .235), (.028, .233), (.024, .20), (.010, .19)], 'cast', 'b9b3a6', caps=False)
    vessel(p, [(.012, .165), (.016, .178), (.10, .206), (.25, .243), (.375, .260), (.412, .264), (.422, .260), (.424, .246), (.418, .234), (.36, .228), (.30, .10)], 'cast', 'd6d0c4')
    p.lathe((0, .365, 0), Y, [(0, .2575), (.006, .2545), (.012, .2605)], 'cast', 'c6c0b4', caps=False)
    plants.soil(p, .355, .232)
    plants.monstera(p, (0, .36, 0), 1.02, 14)
    for k in range(5):
        a = k*1.3+.4
        p.grime((math.cos(a)*.19, .05, math.sin(a)*.19), .10, .5)
        p.drip((math.cos(a)*.262, .41, math.sin(a)*.262), .02, .14, .35)


def pot_sword(p):
    """Snake plant in a round-shouldered glazed pot on a stand of oak."""
    vessel(p, [(.135, .11), (.138, .14), (.17, .185), (.24, .215), (.32, .222), (.40, .210), (.442, .196), (.452, .190), (.450, .178), (.40, .19), (.30, .12)], 'ceramic', '3f6a66')
    for k in range(4):
        a = k*TAU/4+.4
        c = Vector((math.cos(a), 0, math.sin(a)))
        p.pipe([c*.232, c*.232+Y*.215], .014, 'oak', 'a5876a')
        p.lathe(c*.232+Y*.212, Y, [(0, .014), (.004, .013), (.007, .008)], 'oak', 'a5876a')
    for a in (.4, .4+TAU/4):
        c = Vector((math.cos(a), 0, math.sin(a)))
        p.beam(c*-.224+Y*(.120+.012*(a > 1)), c*.224+Y*(.120+.012*(a > 1)), .022, .020, 'oak', '9c7f62', .003)
    plants.soil(p, .405, .19)
    plants.sword(p, (0, .41, 0), .92, 21, .13)


def pot_fig(p):
    """A fiddle-leaf fig in a square tapered planter."""
    w = .235
    n = [(.0, .74), (.01, .76), (.36, .985), (.395, 1.), (.402, .99), (.402, .90), (.34, .87), (.30, .4)]

    def side(u, v):
        k = v*(len(n)-1)
        i = min(int(k), len(n)-2)
        y, q = (n[i][j]+(n[i+1][j]-n[i][j])*(k-i) for j in (0, 1))
        t = u*4
        c, f = int(t) % 4, t-int(t)
        s = [(1, 1), (-1, 1), (-1, -1), (1, -1)]
        a, b = s[c], s[(c+1) % 4]
        x, z = a[0]+(b[0]-a[0])*f, a[1]+(b[1]-a[1])*f
        m = max(1, (abs(x)**9+abs(z)**9)**(1/9))
        return (x/m*w*q, y, z/m*w*q)
    surface(p, side, steps(p, 40, 16, 4), len(n)-1, 'granite', '6f7476', around=True, soft=None)
    plants.soil(p, .35, w*.86, 1.)
    plants.lyrata(p, (0, .35, 0), 1.42, 30)
    for s in (-1, 1):
        p.grime((s*.15, .03, .17), .10, .5)


def pots(p):
    """What a neighbour keeps by the door: three pots, a can, a trowel left in the earth."""
    for x, z, r, h, c, m in ((-.3, 0, .15, .26, 'b06a48', 'cast'), (.08, .12, .11, .2, '8d5a40', 'cast'), (.36, -.05, .17, .3, '4f6a72', 'ceramic')):
        vessel_at(p, (x, 0, z), [(.008, r*.62), (.0, r*.70), (h*.05, r*.74), (h*.80, r*.97), (h*.805, r*1.06), (h*.98, r*1.09), (h, r*1.06), (h*.985, r*.97), (h*.80, r*.90), (h*.4, r*.6)], m, c)
        p.lathe((x, 0, z), Y, [(0, r*.8), (.004, r*.95), (.026, r*1.06), (.028, r*1.03), (.010, r*.88)], m, c, caps=False)
        p.cyl((x, h*.86, z), Y, r*.92, .012, 'gravel', '4a3a2c', bevel=0)
        p.grime((x, .04, z+r*.8), r*.7, .6)
        p.drip((x+r*.3, h*.8, z+r*.95), .03, .12, .5)
    plants.grass(p, (-.3, .22, 0), .07, .46, 60, 'b4c492', droop=1.)
    plants.shrub(p, (.08, .17, .12), .14, .22, 6, 300, .048, tint='bdb79c', bare=.05)
    plants.shrub(p, (.36, .25, -.05), .24, .50, 8, 560, .072, 'rubber', 1, 'e2f0cc', .15)


def vessel_at(p, at, profile, mat, tint):
    p.lathe(at, Y, profile, mat, tint, 40, 0, caps=False, closed=True)


# -------------------------------------------------------------- light and way --
def lamp_post(p):
    """4 m: base with its cover, door with the fuses, a bend, and a flat head with its lens and cooling ribs."""
    p.box((0, .008, 0), (.34, .016, .34), 'galvanised', 'aab1b4', .002)
    for x in (-.125, .125):
        for z in (-.125, .125):
            p.bolts([(x, .017, z)], Y, .013)
            p.cyl((x, .055, z), Y, .008, .05, 'galvanised', 'a4abae', bevel=.001)
            p.outline([(0, 0), (.07, 0), (0, .10)], .008, (x*.55, .016, z*.55), turn(y=-math.degrees(math.atan2(z, x))), 'lacquer', DARKSTEEL, .001)
    p.lathe((0, 0, 0), Y, [(.016, .078), (.03, .078), (.60, .075), (.625, .070), (.66, .056), (.70, .053), (2.4, .046), (3.78, .040)], 'lacquer', DARKSTEEL, 24, caps=False)
    p.outline(rr(.085, .26, .012), .006, (0, .36, .0755), IDENT, 'lacquer', '3b4347', .0015)
    for y in (.255, .465):
        lock(p, (0, y, .079), IDENT, .007)
    p.picture('warn_volt', (0, .39, .0792), (.05, .05))
    p.lathe((0, 3.74, 0), Y, [(0, .041), (.004, .047), (.07, .047), (.075, .040)], 'lacquer', DARKSTEEL, caps=False)
    p.pipe([(0, 3.80, 0), (0, 4.075, 0), (.56, 4.075, 0)], .030, 'lacquer', DARKSTEEL, bend=.26)
    p.lathe((.50, 4.075, 0), X, [(0, .031), (.005, .037), (.07, .037), (.08, .034)], 'lacquer', DARKSTEEL)
    p.bolts([(.54, 4.113, 0), (.555, 4.113, 0)][:1], Y, .006)
    head = flow([(.55, -.045), (.62, -.075), (.80, -.102), (1.02, -.102), (1.10, -.085), (1.125, 0), (1.10, .085), (1.02, .102), (.80, .102), (.62, .075), (.55, .045)], steps(p, 3, 1, 1))
    p.outline(head, .036, (0, 4.062, 0), turn(x=90), 'lacquer', DARKSTEEL, .007)
    for k in range(steps(p, 9, 0, 0)):
        p.box((.68+k*.030, 4.088, 0), (.005, .020, .13), 'lacquer', DARKSTEEL, .001)
    p.lathe((1.035, 4.08, 0), Y, [(0, .024), (.012, .024), (.016, .020), (.030, .018), (.032, .001)], 'plastic', '1f2224', caps=False)
    panel(p, (.86, 4.041, 0), (.40, .165), .006, 'lacquer', '20262a', [(0, 0, .37, .14, .02)], turn(x=90), .025, .001)
    p.box((.86, 4.0415, 0), (.37, .003, .14), 'glow', 'fff1d8', 0, glow=1.1)
    for i in range(steps(p, 6, 0, 0)):
        for j in (-1, 1):
            p.lathe((.715+i*.058, 4.040, j*.034), -Y, [(0, .020), (.004, .017), (.006, .001)], 'glow', 'fffaf0', 10, glow=1.6, caps=False)
    p.lamp((.86, 3.98, 0), colour=(2.2, 1.8, 1.2), reach=6., cone=.3)
    p.picture('tag_check', (0, 1.55, .0515), (.05, .075))
    p.rusty((0, .02, .1), .14, .8)
    p.rusty((.03, .1, .07), .06, .6)
    p.grime((0, .05, 0), .2, .7)


def bollard(p):
    """Brushed steel: domed top, two bands that shine back, its ring at the ground."""
    p.lathe((0, 0, 0), Y, [(0, .0570), (.875, .0570), (.892, .054), (.900, .046), (.904, .030), (.906, .001)], 'steel', 'b4b9bb', 32, caps=False)
    for y in (.70, .79):
        p.lathe((0, y, 0), Y, [(-.024, .0572), (-.023, .0582), (.023, .0582), (.024, .0572)], 'plastic', 'e9e6dc', 32, caps=False)
    p.lathe((0, 0, 0), Y, [(0, .098), (.006, .098), (.012, .090), (.016, .062), (.020, .057)], 'steel', '9aa0a4', 32, caps=False)
    p.bolts([(math.cos(a)*.078, .012, math.sin(a)*.078) for a in (.4, 2.5, 4.6)], Y, .006, 'steel', '8f969a')
    p.seam((0, .03, -.057), (0, .88, -.057), .003, -.0006)
    p.dent((.03, .46, .048), .05, .004)
    p.dent((-.05, .28, .03), .04, .003)
    p.grime((0, .06, .05), .12, .7)


def bin_(p):
    """For litter, in two halves: folded sheet, a roof against the rain, deep mouths, doors with their lock."""
    c = '3c4a4f'
    for x in (-.25, .25):
        for z in (-.12, .12):
            foot(p, (x, 0, z), .05, .022)
    rbox(p, (0, .445, -.03), (.62, .79, .30), 'lacquer', c, .03, .003)
    panel(p, (0, .445, .150), (.62, .79), .060, 'lacquer', c, [(s*.150, .267-.0, .235, .150, .02) for s in (-1, 1)], IDENT, .012, .003)
    rbox(p, (0, .872, 0), (.68, .030, .42), 'steel', 'b0b5b8', .05, .006)
    p.box((0, .850, 0), (.56, .02, .30), 'lacquer', '1f2426', 0)
    for s, tint, name in ((-1, '2c7a4b', 'label_care'), (1, '3f78a8', 'label_keep')):
        x = s*.150
        panel(p, (x, .712, .1815), (.26, .185), .012, 'lacquer', tint, [(0, -.004, .205, .115, .04)], IDENT, .02, .0015)
        p.box((x, .705, .1215), (.24, .155, .004), 'plastic', '050606', 0)
        p.outline(rr(.205, .06, .02), .003, (x, .742, .170), turn(x=28), 'rubber', '1d1f21', 0)
        rbox(p, (x, .345, .184), (.272, .50, .012), 'lacquer', c, .014, .002, axis='z')
        rbox(p, (x, .345, .1905), (.21, .35, .003), 'lacquer', c, .01, .001, axis='z')
        p.outline([(0, .062), (-.054, -.031), (.054, -.031)], .002, (x, .40, .193), IDENT, 'lacquer', tint, 0)
        p.outline([(0, .034), (-.030, -.016), (.030, -.016)], .003, (x, .40, .1935), IDENT, 'lacquer', c, 0)
        lock(p, (x-s*.105, .555, .190), IDENT, .010)
        hinge(p, (x+s*.137, .16, .190), Y, .05, .005)
        hinge(p, (x+s*.137, .53, .190), Y, .05, .005)
        p.drip((x+.03, .65, .19), .06, .3, .7)
        p.grime((x, .70, .19), .14, .6)
        p.grime((x, .10, .19), .16, .6)
    p.dent((.31, .4, .02), .09, .006)
    p.rusty((.29, .06, .16), .05, .7)
    p.rusty((-.29, .06, .16), .04, .7)


def sign_stand(p, name='panel_books'):
    """An A board on the pavement: tube frames, their hinges, the strap that keeps them open."""
    for s in (-1, 1):
        r = turn(x=-s*11)
        c = Vector((0, .47, s*.098))
        q = lambda x, y, z=0.: c+r @ Vector((x, y, z*s))
        p.pipe([q(-.29, -.475), q(-.29, .445), q(.29, .445), q(.29, -.475)], .0125, 'lacquer', '2a2e30', bend=.05)
        p.cyl(q(0, -.40), X, .010, .565, 'lacquer', '2a2e30', bevel=0)
        rbox(p, q(0, .025, .002), (.555, .80, .008), 'lacquer', '33383b', .010, .0015, r, 'z')
        t = r if s > 0 else r @ turn(y=180)
        p.picture(name, q(0, .325, .0066), (.53, .151), t)
        p.picture('poster2' if s > 0 else 'poster0', q(0, -.075, .0066), (.30, .58), t)
        for x in (-1, 1):
            p.lathe(q(x*.29, -.475), r @ -Y, [(-.02, .0128), (-.02, .0150), (.004, .0150), (.006, .012)], 'rubber', RUBBER)
            p.lathe(q(x*.264, .395, .006), r @ Z*s, [(0, .005), (.002, .003)], 'steel', '9aa0a4', 8)
    for x in (-.2, .2):
        p.cyl((x, .918, 0), X, .008, .07, 'galvanised', 'a4abae', bevel=.001)
        for s in (-1, 1):
            p.box((x, .908, s*.012), (.06, .035, .003), 'galvanised', 'a4abae', .0005, turn(x=-s*11))
    for x in (-.27, .27):
        curve(p, [(x, .40, -.105), (x, .372, 0), (x, .40, .105)], .003, 'rubber', '1e2022')
    p.dent((.27, .2, .15), .03, .002)


def cone(p):
    """Moulded in one: square foot with its feet, collar of light, a rim to lift it by."""
    p.outline(rr(.38, .38, .045), .022, (0, .021, 0), turn(x=90), 'rubber', '26282a', .006)
    for x in (-.14, .14):
        for z in (-.14, .14):
            rbox(p, (x, .006, z), (.07, .012, .07), 'rubber', '1f2122', .012, .002)
    shell = [(.030, .162), (.036, .158), (.046, .142), (.060, .136), (.70, .030), (.712, .031), (.722, .029), (.724, .022), (.715, .018), (.60, .036)]
    p.lathe((0, 0, 0), Y, shell, 'plastic', 'e2551c', 40, caps=False)
    r = lambda y: .136-(y-.06)*.1656
    for a, b in ((.26, .40), (.47, .55)):
        p.lathe((0, 0, 0), Y, [(a, r(a)+.0004), (a+.001, r(a)+.0022), (b-.001, r(b)+.0022), (b, r(b)+.0004)], 'plastic', 'ece9e0', 40, caps=False)
    p.lathe((0, .715, 0), -Y, [(0, .018), (.03, .012), (.031, .001)], 'plastic', '3a1608', caps=False)
    p.dent((.07, .33, .06), .05, .006)
    p.grime((0, .05, .12), .16, .8)
    p.grime((.1, .1, 0), .08, .6)
    p.grime((0, .7, 0), .04, .6)


def extinguisher(p):
    """Six kilos of powder in its bracket: cylinder with welded domes, valve, gauge, levers with pin and seal, hose with horn, label; the sign over it."""
    c, red = Vector((0, .34, .125)), 'a3170f'
    r = .080
    dome = [(math.sin(k*math.pi/16)*0+.062-.062*math.cos(k*math.pi/16), r*math.sin(k*math.pi/16)**.75) for k in range(9)]
    prof = [(.0, r*.80), (.004, r*.86), (.018, r*.88), (.022, r*.96), (.034, r)]+[(.44-.034, r), (.44-.030, r+.0012), (.44-.022, r+.0012), (.44-.018, r)]
    prof += [(.422+.060*math.sin(k*math.pi/16), max(.022, r*math.cos(k*math.pi/16)**.8)) for k in range(1, 9)]
    p.lathe(c, Y, prof, 'gloss', red, 44, caps=False)
    p.lathe(c, Y, [(-.004, r*.84), (.0, r*.90), (.020, r*.92), (.022, r*.86)], 'plastic', '1b1d1f', 40, caps=False)
    top = c+Y*.480
    p.lathe(top, Y, [(-.004, .024), (.012, .024), (.014, .019), (.026, .019), (.028, .022), (.040, .022), (.044, .015)], 'chrome', 'b9a06a', 28, caps=False)
    q = lambda x, y, z: top+Vector((x, y, z))
    p.box(q(0, .054, .004), (.026, .040, .050), 'aluminium', 'a9afb2', .004)
    p.outline([(-.05, -.004), (.10, -.018), (.105, -.008), (.02, .012), (-.05, .012)], .020, q(0, .062, .016), turn(y=-90), 'gloss', '15181a', .002)     # the handle that carries it
    p.outline([(-.052, .0), (.02, .010), (.112, .030), (.112, .038), (.015, .022), (-.052, .012)], .020, q(0, .078, .016), turn(y=-90), 'gloss', red, .002)
    p.cyl(q(0, .084, -.028), X, .004, .030, 'chrome', 'c2c7c9', bevel=0)
    p.cyl(q(.004, .080, .030), X, .0022, .046, 'chrome', 'c2c7c9', bevel=0)
    p.ring(q(.040, .080, .030), Z, .0125, .0016, 'chrome', 'c2c7c9', 22, 5)
    p.pipe([q(.020, .080, .032), q(.018, .062, .040), q(-.006, .052, .038), q(-.018, .070, .036)], .0012, 'plastic', 'd9a92b', bend=.008)
    p.lathe(q(0, .046, .030), Z, [(0, .013), (.004, .017), (.014, .017), (.016, .015), (.012, .014)], 'chrome', 'c2c7c9', 24, caps=False)
    p.picture('gauge0', q(0, .046, .0425), (.026, .026))
    p.lathe(q(.013, .050, .0), X, [(0, .010), (.014, .010), (.016, .013), (.030, .013), (.032, .009)], 'chrome', 'b9a06a', 16)
    curve(p, [q(.045, .050, .0), q(.085, .040, .010), q(.110, -.06, .030), q(.104, -.20, .030), q(.098, -.29, .024)], .0085, 'rubber', '1b1d1f', 7)
    p.lathe(q(.098, -.285, .024), Vector((-.02, -1, -.02)), [(0, .0095), (.004, .013), (.03, .014), (.05, .012), (.10, .021), (.104, .023), (.104, .019), (.06, .008)], 'plastic', '15181a', 22, caps=False)
    n = steps(p, 9, 6, 3)
    def band(u, v):                                      # its label follows the round
        a = (u-.5)*2.1
        return c+Vector((math.sin(a)*(r+.0006), .13+v*.20, math.cos(a)*(r+.0006)))
    surface(p, band, n, 1, 'paper', 'e6e3d8')
    for y0, y1, t in ((.300, .325, red), (.135, .150, '2b3134'), (.262, .272, '2b3134'), (.212, .222, '2b3134')):
        surface(p, lambda u, v: c+Vector((math.sin((u-.5)*(1.9 if t == red else 1.3))*(r+.0012), y0+(y1-y0)*v, math.cos((u-.5)*(1.9 if t == red else 1.3))*(r+.0012))), n, 1, 'paper', t)
    p.box((0, .60, .006), (.055, .36, .005), 'galvanised', '9aa0a4', .001)
    p.bolts([(0, y, .009) for y in (.45, .74)], Z, .006)
    p.box((0, .775, .030), (.034, .004, .05), 'galvanised', '9aa0a4', .001)
    p.box((0, .355, .060), (.08, .004, .11), 'galvanised', '9aa0a4', .001)
    m = steps(p, 22, 12, 8)
    surface(p, lambda u, v: c+Vector((math.sin(u*TAU)*(r+.0025), .355+v*.020, math.cos(u*TAU)*(r+.0025))), m, 1, 'galvanised', '9aa0a4', .001, around=True)
    p.box(c+Vector((.0, .365, r+.007)), (.022, .026, .010), 'galvanised', '8f969a', .002)
    p.box((0, 1.5, .008), (.50, .14, .010), 'aluminium', 'b4babd', .002)
    p.picture('label_fire', (0, 1.5, .0137), (.48, .12))
    for x in (-.24, .24):
        p.screw((x, 1.5, .013), Z)


NAMES = {'gallery': ('0f8296', 'f1f1ec', '하늘 갤러리'), 'court': ('8d3f2c', 'f3ead8', '달빛 마당'), 'data': ('1d2a36', 'f2c21a', '해달 데이터'),
         'clinic': ('dfe3e0', '13568f', '새봄 의원'), 'works': ('c84a22', 'f1f1ec', '별마루 공방'), 'cafe': ('2d2622', 'f0c690', '별마루 카페')}


def name_sign(p, key, w=6.4):
    """The name of a building: a folded box on brackets with raised letters lit from inside. Back to the wall."""
    p.size = 1024
    h = w*170/1024
    back, ink, text = NAMES[key]
    rbox(p, (0, 0, .125), (w+.10, h+.10, .13), 'lacquer', back, .035, .004, axis='z')
    p.box((0, 0, .05), (w-.1, h-.1, .02), 'aluminium', '30363a', 0)
    for s in (-1, 1):
        rbox(p, (0, s*(h/2+.035), .13), (w+.12, .03, .16), 'aluminium', '3d4448', .010, .002, axis='x')
        rbox(p, (s*(w/2+.045), 0, .13), (.03, h+.04, .16), 'aluminium', '3d4448', .010, .002, axis='y')
    face, big = .19, h*.60
    x = -w/2+.045*w
    wide = letters(p, text, (x, -h/2+h*.29, face), big, .055, tint=ink, glow=.85)
    sheet, u0, v0, u1, v1 = REGIONS['name_'+key]
    tall = h*.17
    p.picture('name_'+key, (x+.02*h+tall*(u1-u0)/(v1-v0)/2, -h/2+h*.155, face+.0015), (tall*(u1-u0)/(v1-v0), tall), glow=.25)
    p.box((x+wide+.18*h, 0, face+.012), (.030*h, h*.70, .024), 'glow', ink, 0, glow=.7)
    c, r = Vector((w/2-.085*w, 0, face)), .27*h
    put = lambda pts, tint=ink, g=.8: (p.outline(pts, .045, c+Z*.0225, IDENT, 'aluminium', '8d9498', 0), p.outline(pts, .004, c+Z*.047, IDENT, 'glow', tint, 0, g))
    if key == 'gallery':
        for i in range(3):
            put([(-r, r*(.72-i*.56)-.12*r), (r-i*.52*r, r*(.72-i*.56)-.12*r), (r-i*.52*r, r*(.72-i*.56)+.12*r), (-r, r*(.72-i*.56)+.12*r)])
    elif key == 'court':
        a = [(math.cos(t)*r, math.sin(t)*r) for t in [math.radians(62+k*(236)/22) for k in range(23)]]
        b = [(.42*r+math.cos(t)*r*.90, .06*r+math.sin(t)*r*.90) for t in [math.radians(282-k*(204)/18) for k in range(1, 18)]]
        put(a+b)
    elif key == 'data':
        for i in range(4):
            for j in range(4):
                q = (i-1.5)*.52*r, (j-1.5)*.52*r
                on = (i*3+j*5) % 4
                put([(q[0]+a*.17*r, q[1]+b*.17*r) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))], ink if on else '4a5866', .8 if on else 0)
    elif key == 'clinic':
        k = .30*r
        put([(-k, -r), (k, -r), (k, -k), (r, -k), (r, k), (k, k), (k, r), (-k, r), (-k, k), (-r, k), (-r, -k), (-k, -k)], '2fa36b')
    else:
        put([(math.sin(i*math.pi/4)*r*(1.08 if i % 2 == 0 else .32), math.cos(i*math.pi/4)*r*(1.08 if i % 2 == 0 else .32)) for i in range(8)])
    for x in (-w*.40, -w*.13, w*.13, w*.40):
        for s in (-1, 1):
            section(p, (x, s*h*.32, .0), (x, s*h*.32, .062), 'box', .05, .05, .004, 'galvanised', 'a4abae')
            p.box((x, s*h*.32, .004), (.12, .10, .008), 'galvanised', 'a4abae', .001)
        p.seam((x+w*.13, h/2, face), (x+w*.13, -h/2, face), .004, .002)
        p.drip((x+.2, h/2, face), .08, .5, .35)
        p.drip((x-.1, -h/2+.1, face), .05, .12, .4)
    p.pipe([(w*.45, h/2+.045, .11), (w*.45, h/2+.14, .11), (w*.45, h/2+.14, .02), (w*.45, h/2+.30, .02)], .012, 'galvanised', 'a4abae', bend=.05)
    gland(p, (w*.45, h/2+.05, .11), Y, .010)


def sign_gallery(p): name_sign(p, 'gallery')
def sign_court(p): name_sign(p, 'court', 5.)
def sign_data(p): name_sign(p, 'data')
def sign_clinic(p): name_sign(p, 'clinic')
def sign_works(p): name_sign(p, 'works')
def sign_cafe(p): name_sign(p, 'cafe', 4.6)


def hanging(p, key):
    """What says where to go, from the ceiling: rods in their cups, end caps, a groove round the box. Its pivot is up there."""
    w, h = 1.6, .456
    y = -.44-h/2
    for x in (-w*.38, w*.38):
        p.cyl((x, -.215, 0), Y, .005, .43, 'steel', '9aa0a4', bevel=0)
        p.lathe((x, 0, 0), -Y, [(0, .032), (.010, .032), (.016, .026), (.020, .009), (.045, .008)], 'steel', '9aa0a4', caps=False)
        p.lathe((x, -.395, 0), -Y, [(0, .006), (.004, .010), (.022, .010), (.026, .016), (.034, .016)], 'steel', '9aa0a4', caps=False)
    rbox(p, (0, y, 0), (w+.03, h+.05, .058), 'aluminium', 'aab0b3', .010, .002, axis='x')
    for s in (-1, 1):
        rbox(p, (s*(w/2+.022), y, 0), (.014, h+.056, .064), 'plastic', '3a3f43', .012, .003, axis='x')
        p.box((0, y+s*(h/2+.008), 0), (w+.028, .003, .060), 'aluminium', '6d7478', 0)
        screws(p, [(s*(w/2+.029), y+q*.19, 0) for q in (-1, 1)], X*s, .005)
    p.picture('panel_'+key, (0, y, .0296), (w, h))
    p.picture('panel_'+key, (0, y, -.0296), (w, h), turn(y=180))
    curve(p, [(w*.38+.05, 0, 0), (w*.38+.045, -.15, .004), (w*.38+.03, -.32, 0), (w*.38+.05, -.41, 0)], .0035, 'rubber', '1e2022')


def hang_info(p): hanging(p, 'info')
def hang_exit(p): hanging(p, 'exit')
def hang_stairs(p): hanging(p, 'stairs')
def hang_store(p): hanging(p, 'store')
def hang_rest(p): hanging(p, 'rest')
def hang_wait(p): hanging(p, 'wait')
def hang_server(p): hanging(p, 'server')


def shop(p, key):
    """The sign of a shop on its wall: a folded box, trim, its lamps on two arms."""
    w, h = 1.5, .428
    rbox(p, (0, 0, .055), (w+.05, h+.05, .11), 'lacquer', '2a2e30', .02, .003, axis='z')
    panel(p, (0, 0, .113), (w+.054, h+.054), .010, 'lacquer', '20262a', [(0, 0, w-.004, h-.004, .006)], IDENT, .022, .002)
    p.picture('panel_'+key, (0, 0, .1125), (w, h), glow=.30)
    screws(p, [(a*w*.49, b*(h/2+.012), .1182) for a in (-1, 0, 1) for b in (-1, 1)], Z, .0045)
    for x in (-w*.27, w*.27):
        p.pipe([(x, h/2+.02, .03), (x, h/2+.13, .03), (x, h/2+.13, .30)], .007, 'lacquer', '2a2e30', bend=.06)
        c, d = Vector((x, h/2+.125, .30)), Vector((0, -1, -.55)).normalized()
        p.lathe(c, d, [(-.03, .010), (-.01, .022), (.03, .030), (.055, .042), (.056, .039), (.030, .026), (.02, .001)], 'lacquer', '2a2e30', caps=False)
        p.lathe(c+d*.036, d, [(0, .027), (.004, .024), (.006, .001)], 'glow', 'ffe6bf', glow=1.2, caps=False)


def shop_books(p): shop(p, 'books')
def shop_bread(p): shop(p, 'bread')
def shop_glasses(p): shop(p, 'glasses')
def shop_paper(p): shop(p, 'paper')
def shop_flowers(p): shop(p, 'flowers')


def label(p, key, w=.6):
    """Enamelled plate, slightly raised on its spacers, a screw at each corner."""
    h = w/4
    p.box((0, 0, .003), (w-.03, h-.03, .006), 'rubber', '2a2c2e', 0)
    p.outline(rr(w, h, .012), .004, (0, 0, .008), IDENT, 'aluminium', 'b4babd', .001)
    p.picture('label_'+key, (0, 0, .0104), (w-.012, h-.012))
    for x in (-1, 1):
        for y in (-1, 1):
            p.lathe((x*(w/2-.012), y*(h/2-.012), .010), Z, [(0, .006), (.0015, .0055), (.0025, .003), (.0026, .0005)], 'steel', '9aa0a4', 10, caps=False)
    if p.detail == 0:
        p.fine = True


def label_volt(p): label(p, 'volt')
def label_keep(p): label(p, 'keep')
def label_safety(p): label(p, 'safety', 1.6)
def label_works(p): label(p, 'works_', 1.6)


def paint(p, name, w, h):
    """On the floor: its pivot is there."""
    p.picture(name, (0, .006, 0), (w, h), turn(x=-90))


def paint_arrow(p): paint(p, 'paint_arrow', 1.6, 1.6)
def paint_hazard(p): paint(p, 'paint_hazard', 2.4, 1.2)
def paint_exit(p): paint(p, 'paint_word1', 1.8, 1.8)
def paint_stairs(p): paint(p, 'paint_word2', 1.8, 1.8)
def paint_info(p): paint(p, 'paint_word0', 1.8, 1.8)
def paint_works(p): paint(p, 'paint_word3', 1.8, 1.8)
def paint_ring(p): paint(p, 'paint_ring', 2.2, 2.2)
def paint_cross(p): paint(p, 'paint_cross', 4.8, 2.4)
def stain(p): paint(p, 'stain', 2.2, 1.1)


def vending(p):
    """Drinks, by the wall: lit window with cans on their shelves, buttons, slots, flap, vents."""
    p.size = 1024
    w, h, d, red = 1.1, 1.85, .72, 'a92a22'
    f = d/2
    rng = p.random
    for x in (-.45, .45):
        for z in (-.27, .27):
            foot(p, (x, 0, z), .06, .025)
    rbox(p, (0, h/2+.03, -.13), (w, h-.05, d-.26), 'lacquer', red, .025, .003)
    for s in (-1, 1):                                  # the sides go on to the door
        p.box((s*(w/2-.010), h/2+.03, .23), (.020, h-.05, .22), 'lacquer', red, .003)
        p.box((0, h/2+.03+s*(h/2-.035), .23), (w-.02, .020, .22), 'lacquer', red, .003)
        p.seam((s*w/2, .12, f-.027), (s*w/2, h-.02, f-.027), .004, .003)
    p.box((0, .075, .02), (w-.05, .09, d-.06), 'lacquer', '1c1f21', .002)
    grille(p, (0, .075, f-.006), (w-.10, .07), IDENT, 36, 2, .0018, 'lacquer', '2b2f32', 0)
    # The door, with its window: an opening with depth.
    panel(p, (0, h/2+.05, f-.012), (w-.006, h-.115), .030, 'lacquer', red, [(-.13, .29, .78, 1.10, .02), (.40, .30, .20, .62, .012), (-.08, -.62, .62, .20, .02)], IDENT, .025, .004)
    x0, y0 = -.13, h/2+.05+.29
    p.box((x0, y0, f-.205), (.80, 1.12, .01), 'plastic', 'dfe4e6', 0, glow=.12)
    for s in (-1, 1):
        p.box((x0+s*.395, y0, f-.11), (.01, 1.12, .18), 'plastic', 'd9dee0', 0)
        p.box((x0+s*.375, y0, f-.045), (.016, 1.08, .012), 'glow', 'f2f8ff', 0, glow=1.1)
        p.box((x0, y0+s*.555, f-.11), (.80, .01, .18), 'plastic', 'd9dee0', 0)
    palette = ('d9d2b8', 'b5281e', '2c6fa8', '2f7a4b', 'e0a21c', '3a3f42', 'c86f9a', 'd8dcdd')
    for r in range(4):
        y = y0-.50+r*.27
        p.box((x0, y-.008, f-.11), (.78, .014, .165), 'steel', 'b9bec2', .001)
        p.box((x0, y-.012, f-.034), (.78, .044, .010), 'plastic', '1f2427', .002)
        for k in range(8):
            c, x = palette[(r*3+k//2*5) % 8], x0-.336+k*.096
            if p.detail < 2:
                can(p, (x, y, f-.085), c, .031, .122 if r % 2 else .150, (r*8+k)*.9)
                if p.detail == 0:
                    p.lathe((x, y, f-.155), Y, [(0, .029), (.118 if r % 2 else .146, .029)], 'gloss', c, 8)
                p.box((x, y-.012, f-.0275), (.040, .016, .005), 'glow', '6fe3a0' if (r*5+k) % 7 else 'e35a3a', .001, glow=.7)
        if p.detail == 2:
            p.box((x0, y+.07, f-.09), (.74, .13, .05), 'plastic', palette[r], 0)
    # What takes the money.
    c = Vector((.40, y0+.01, f-.010))
    p.box(c-Z*.004, (.20, .62, .010), 'plastic', '22282b', .002)
    p.picture('panel_till', c+Vector((0, .20, .0020)), (.165, .13), glow=.8)
    p.picture('keypad', c+Vector((0, .02, .0020)), (.10, .125))
    rbox(p, c+Vector((0, -.10, .006)), (.12, .045, .022), 'plastic', '3a4347', .010, .003, axis='z')
    p.box(c+Vector((0, -.10, .0172)), (.078, .006, .002), 'plastic', '070808', 0)
    p.lathe(c+Vector((-.045, -.19, 0)), Z, [(0, .020), (.010, .020), (.012, .016), (.009, .014), (.009, .001)], 'chrome', 'b9bdc0', caps=False)
    p.box(c+Vector((-.045, -.19, .0095)), (.003, .022, .002), 'plastic', '070808', 0)
    p.box(c+Vector((.045, -.19, .006)), (.034, .034, .012), 'chrome', 'b9bdc0', .004)
    panel(p, c+Vector((0, -.262, .004)), (.13, .06), .010, 'chrome', 'b0b5b8', [(0, 0, .10, .036, .006)], IDENT, .008, .001)
    lock(p, (.505, y0-.45, f+.003), IDENT, .014)
    # The mouth where they fall: its flap set back.
    y1 = h/2+.05-.62
    p.box((-.08, y1, f-.14), (.62, .20, .01), 'plastic', '0c0e0f', 0)
    for s in (-1, 1):
        p.box((-.08, y1+s*.10, f-.08), (.62, .006, .12), 'plastic', '15181a', 0)
        p.box((-.08+s*.31, y1, f-.08), (.006, .20, .12), 'plastic', '15181a', 0)
    p.box((-.08, y1+.012, f-.045), (.60, .165, .006), 'black_glass', '1a1f22', .001, turn(x=-9))
    p.picture('label_care', (-.36, .19, f+.0040), (.22, .055))
    p.picture('scan_me', (.40, .50, f+.0040), (.10, .10))
    for s in (-1, 1):
        p.seam((s*.35, .15, f+.003), (s*.35, .19, f+.003), .003, .001)
    p.grime((-.08, y1-.11, f), .34, .6)
    p.grime((.40, y0-.2, f), .12, .5)
    p.grime((0, .13, f), .6, .6)
    p.dent((.52, .5, .1), .08, .004)
    p.lamp((x0, y0, f+.12), (0, -.1, 1), (1.3, 1.45, 1.6), 2.2, .0)


def can(p, at, tint, r=.031, h=.122, spin=0.):
    """Of drink: necked at both ends, its lid with the ring, a band and a mark of another colour."""
    at = Vector(at)
    if p.detail:
        p.lathe(at, Y, [(0, r), (h, r)], 'gloss', tint)
        return
    p.lathe(at, Y, [(0, r*.76), (.003, r*.80), (.009, r*.98), (.012, r), (h-.010, r), (h-.007, r*.97), (h-.002, r*.86)], 'gloss', tint, 20, caps=False)
    p.lathe(at, Y, [(h-.003, r*.86), (h, r*.88), (h, r*.80), (h-.005, r*.78), (h-.005, .0006)], 'aluminium', 'c9ced1', 20, caps=False)
    p.lathe(at, Y, [(h*.24, r+.0001), (h*.24+.0004, r+.0005), (h*.40, r+.0005), (h*.40+.0004, r+.0001)], 'gloss', 'ece7da', 20, caps=False)
    p.outline(disc(0, 0, r*.52, 14), .001, at+Vector((0, h*.66, r*.99)), IDENT, 'gloss', 'ece7da', 0)


def fence_wood(p):
    """The lattice of the court: posts with their stone foot and cap, rails pegged through, bars with a flower at their crossings."""
    dark, warm = '6b4027', '7a4a2c'
    for x in (-.88, .88):
        rbox(p, (x, .05, 0), (.14, .10, .14), 'stone', 'a5a49f', .015, .008)
        p.box((x, .60, 0), (.09, 1.0, .09), 'oak', dark, .010, along='y')
        p.box((x, 1.105, 0), (.125, .022, .125), 'oak', dark, .005)
        p.lathe((x, 1.116, 0), Y, [(0, .055), (.012, .050), (.030, .030), (.036, .010), (.037, .001)], 'oak', dark, caps=False)
    for y, h in ((.13, .07), (.98, .06)):
        slat(p, (-.838, y, 0), (.838, y, 0), .05, h, tint=dark, r=.008)
        for x in (-.855, .855):
            for s in (-1, 1):
                p.lathe((x, y, s*.045), Z*s, [(0, .008), (.004, .0075), (.006, .003), (.0062, .0005)], 'oak', '4a2b18', 8, caps=False)
    n = 12
    for k in range(n-1):
        x = -.838+(k+1)*1.676/n
        slat(p, (x, .165, .006), (x, .95, .006), .026, .024, tint=warm, up=Z, r=.004)
    for y in (.36, .56, .76):
        slat(p, (-.838, y, -.008), (.838, y, -.008), .022, .024, tint=warm, r=.004)
        for k in range(n-1) if p.detail == 0 else ():
            x = -.838+(k+1)*1.676/n
            p.lathe((x, y, .018), Z, [(0, .0045), (.002, .004), (.003, .0005)], 'steel', '3b3833', 7, caps=False)
    for x in (-.88, .88):
        p.grime((x, .12, .045), .10, .6)
        p.drip((x, 1.0, .046), .04, .3, .4)


def lantern(p):
    """Of paper over its hoops, from the eaves: caps of wood, cord, a tassel."""
    p.cyl((0, -.10, 0), Y, .003, .20, 'rubber', '3b3833', bevel=0)
    n = steps(p, 10, 6, 3)
    m = steps(p, 4, 2, 1)
    prof = []
    for k in range(n*m+1):
        t = k/(n*m)
        r = .195*math.sin(math.pi*(.13+.74*t))**.55
        prof.append((-.62+.40*t, r-(.0055*math.sin(math.pi*(k % m)/m) if m > 1 else 0)))
    p.lathe((0, 0, 0), Y, prof, 'glow', 'ffe2b0', 40, glow=.50, caps=False)
    for k in range(1, n) if p.detail == 0 else ():
        y, r = prof[k*m]
        p.lathe((0, y, 0), Y, [(-.0016, r), (0, r+.0018), (.0016, r)], 'oak', 'b98f5f', 40, caps=False)
    for y, s in ((-.62, -1), (-.22, 1)):
        p.lathe((0, y, 0), Y*s, [(-.014, .100), (-.012, .110), (.012, .110), (.018, .104), (.020, .060), (.012, .056)], 'oak', '4a2e1c', 32, caps=False)
    for a in (0, 2.1, 4.2):
        p.pipe([(math.cos(a)*.09, -.205, math.sin(a)*.09), (0, -.10, 0)], .002, 'rubber', '3b3833', caps=False)
    p.lathe((0, -.10, 0), Y, [(-.008, .005), (0, .010), (.008, .005)], 'chrome', 'b99a52')
    p.cyl((0, -.665, 0), Y, .002, .05, 'fabric', 'b2261d', bevel=0)
    p.lathe((0, -.69, 0), -Y, [(-.012, .003), (-.006, .012), (.004, .012), (.010, .008), (.014, .010), (.085, .016), (.088, .001)], 'fabric', 'b2261d', caps=False)
    p.lamp((0, -.5, 0), colour=(2.2, 1.25, .55), reach=3.4, cone=-2.)


def jars(p):
    """Glazed jars for sauces on their stone, as every court has: rings from the wheel, lids with their knob, a ladle."""
    p.size = 1024
    top = flow([(-.96, -.38), (-.5, -.46), (.1, -.44), (.7, -.47), (.97, -.3), (.93, .15), (.96, .40), (.4, .46), (-.2, .43), (-.8, .47), (-.95, .2)], steps(p, 4, 2, 1))
    p.outline(top, .115, (0, .0575, 0), turn(x=-90), 'stone', 'a5a49f', .014)
    for i, (x, z, s) in enumerate(((-.6, -.05, 1.), (.02, .08, .82), (.55, -.12, .94), (-.20, -.27, .6), (.32, .28, .5), (.80, .24, .38))):
        at, tint = (x, .114, z), ('4a2a1c', '52301f', '452619', '56351f', '3f2417', '4d2c1d')[i]
        prof = [(0, .145), (.006, .155)]
        for k in range(1, 9):
            t = k/9
            prof.append((.54*t, .155+.118*math.sin(math.pi*min(1, t*.93+.02))**.8*(1-.18*t)))
        prof += [(.553, .176), (.565, .172), (.578, .186), (.592, .196), (.602, .192), (.600, .172), (.55, .160), (.45, .20)]
        p.lathe(at, Y, [(y*s, r*s) for y, r in prof], 'ceramic', tint, 48, caps=False)
        for y in (.33, .37, .41):
            r = .155+.118*math.sin(math.pi*min(1, y/.54*.93+.02))**.8*(1-.18*y/.54)
            p.lathe((x, .114+y*s, z), Y, [(-.004*s, r*s), (0, (r+.0035)*s), (.004*s, r*s)], 'ceramic', '6a4229', 48, caps=False)
        p.lathe((x, .114+.602*s, z), Y, [(q*s, r*s) for q, r in ((-.012, .214), (.004, .222), (.014, .218), (.040, .170), (.062, .085), (.070, .045), (.084, .036), (.098, .046), (.112, .042), (.118, .020), (.119, .0006))], 'ceramic', tint, 48, caps=False)
        for a in (.6, 2.4):
            p.drip((x+math.cos(a)*.2*s, .114+.5*s, z+math.sin(a)*.2*s), .05*s, .35*s, .35)
        p.grime((x, .13, z), .24*s, .6)
