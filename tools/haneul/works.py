"""The works: what a stalled tower keeps on its last floor. Metres."""
import math
from kit import Prop, turn, facing, Vector, X, Y, Z
from indoor import pallet

YELLOW, RED, GALV, FORM = 'dcae12', 'b2261d', 'b9bfc2', 'a5793f'


def crane(p):
    """A tower crane: 32 m from its foot, the jib over the works. Lattice."""
    s, step, high = .8, 1.6, 30.
    c = YELLOW
    fine = p.detail < 2

    def lattice(a, b, frame, half, n, w=.14, brace=.07):
        """Four chords from a to b, crossed on their four sides."""
        a, b = Vector(a), Vector(b)
        x, y = frame
        corners = [x*i*half[0]+y*j*half[1] for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for q in corners:
            p.beam(a+q, b+q, w, w, 'lacquer', c, 0)
        for k in range(n):
            u, v = a.lerp(b, k/n), a.lerp(b, (k+1)/n)
            for i in range(4):
                q, r = corners[i], corners[(i+1) % 4]
                if k % 2:
                    q, r = r, q
                p.beam(u+q, v+r, brace, brace, 'lacquer', c, 0)
                if fine:
                    p.beam(v+q, v+r, brace, brace, 'lacquer', c, 0)
    p.box((0, .3, 0), (3.4, .6, 3.4), 'concrete', 'a5a29a', .03)
    lattice((0, .5, 0), (0, high, 0), (X, Z), (s, s), int(high/step) if fine else 9)
    p.cyl((0, high+.25, 0), Y, 1.15, .5, 'lacquer', '4a5256', 24, .02)
    top = high+.6
    lattice((0, top, 0), (0, top+5.4, 0), (X, Z), (.55, .55), 3)
    # The cab.
    p.box((1.35, top+1.05, 1.25), (1.5, 1.9, 1.2), 'lacquer', 'e9e6dc', .05)
    p.box((1.62, top+1.25, 1.25), (1.02, 1.1, 1.23), 'black_glass', '1c2b31', .02)
    lattice((1.0, top+1.9, 0), (30., top+1.9, 0), (Y, Z), (.55, .55), 18 if fine else 9, .11, .055)
    lattice((-1.0, top+1.9, 0), (-10.5, top+1.9, 0), (Y, Z), (.42, .55), 6 if fine else 4, .11, .055)
    for k in range(3):
        p.box((-9.6+k*.62, top+.9, 0), (.54, 2.4, 1.3), 'concrete', '97948c', .02)
    peak = (0, top+5.4, 0)
    for x in (13., 24.):
        p.beam(peak, (x, top+2.45, 0), .05, .05, 'steel', '6d757a', 0)
    p.beam(peak, (-9.4, top+2.3, 0), .05, .05, 'steel', '6d757a', 0)
    # Trolley, cable and hook.
    p.box((17., top+1.25, 0), (1.3, .22, 1.3), 'lacquer', '4a5256', .02)
    for z in (-.2, .2):
        p.cyl((17., top-3.9, z), Y, .02, 10., 'steel', '4a4f52', 6, 0)
    p.box((17., top-9.1, 0), (.5, .7, .6), 'lacquer', c, .04)
    p.pipe([(17., top-9.4, 0), (17., top-9.9, 0), (17.25, top-10.15, 0), (17., top-10.4, 0), (16.8, top-10.2, 0)], .06, 'steel', '6d757a', 10, .12)
    p.picture('name_works', (4.6, top+1.9, .62), (6., 1.0))
    p.picture('name_works', (4.6, top+1.9, -.62), (6., 1.0), turn(y=180))


def scaffold(p):
    """One bay, 2.4 x 1.1 x 2.0, with its planks and its cross."""
    for x in (-1.2, 1.2):
        for z in (-.5, .5):
            p.cyl((x, 1.03, z), Y, .024, 2.0, 'galvanised', GALV, 10, 0)
            p.box((x, .012, z), (.14, .024, .14), 'steel', '8f969a', .003)
            p.cyl((x, .06, z), Y, .032, .10, 'steel', '8f969a', 10, 0)
        for y in (.35, 1.05, 1.95):
            p.cyl((x, y, 0), Z, .02, 1.0, 'galvanised', GALV, 10, 0)
    for z in (-.5, .5):
        p.cyl((0, 1.95, z), X, .02, 2.4, 'galvanised', GALV, 10, 0)
        p.beam((-1.2, .3, z), (1.2, 1.9, z), .028, .028, 'galvanised', GALV, 0)
        p.beam((-1.2, 1.9, z), (1.2, .3, z), .028, .028, 'galvanised', GALV, 0)
    for i in range(4):
        p.box((0, 2.0, -.36+i*.24), (2.44, .045, .22), 'boards', 'a5825a', .004, along='x')


def rebar(p):
    """What is left out of a column to go on with it: .8 square, 1.1 m high."""
    r = p.random
    for i in range(12):
        a = i % 4
        t = (-.27, 0, .27)[i//4]
        x, z = ((t, .27), (.27, t), (-t, -.27), (-.27, -t))[a]
        p.pipe([(x, -.05, z), (x+r.uniform(-.01, .01), .6, z+r.uniform(-.01, .01)), (x+r.uniform(-.05, .05), r.uniform(.95, 1.25), z+r.uniform(-.05, .05))], .013, 'rust', '6e4a38', 8)
    for y in (.12, .34, .56):
        q = [(-.29, y, -.29), (.29, y, -.29), (.29, y+.01, .29), (-.29, y+.01, .29), (-.29, y+.02, -.27)]
        p.pipe(q, .007, 'rust', '6e4a38', 6, .03)


def strut(p, h=2.95):
    """Holds a slab up while it sets: as tall as the storey allows."""
    p.box((0, .006, 0), (.15, .012, .15), 'steel', '8f969a', .002)
    p.cyl((0, h*.28, 0), Y, .032, h*.56, 'lacquer', RED, 12, 0)
    p.cyl((0, h*.77, 0), Y, .024, h*.46, 'galvanised', GALV, 12, 0)
    p.cyl((0, h*.565, 0), Y, .042, .10, 'steel', '9aa0a4', 14)
    p.pipe([(-.05, h*.60, 0), (.09, h*.60, 0), (.09, h*.57, 0)], .006, 'steel', '9aa0a4', 6, .02)
    p.box((0, h-.006, 0), (.18, .012, .18), 'steel', '8f969a', .002)


def fence(p):
    """A barrier, 2.0 x 1.1, on its feet."""
    for x in (-.92, .92):
        p.box((x, .03, 0), (.10, .06, .56), 'rubber', '26282a', .015)
        p.cyl((x, .58, 0), Y, .02, 1.05, 'lacquer', YELLOW, 12, 0)
    for y in (.22, 1.08):
        p.cyl((0, y, 0), X, .018, 1.84, 'lacquer', YELLOW, 12, 0)
    for k in range(11):
        p.cyl((-.75+k*.15, .65, 0), Y, .008, .86, 'lacquer', YELLOW, 8, 0)
    p.box((0, .84, .014), (1.2, .30, .012), 'aluminium', 'c3c9cb', .002)
    p.picture('label_works_', (0, .84, .021), (1.18, .28))
    p.picture('label_works_', (0, .84, .0075), (1.18, .28), turn(y=180))


def cement(p):
    """Forty bags on a pallet, some gone."""
    pallet(p)
    r = p.random
    for j in range(5):
        for i in range(6 if j < 4 else 3):
            x, z = -.39+(i % 3)*.39, -.2+(i//3)*.40
            q = Vector((x+r.uniform(-.02, .02), .215+j*.115, z+r.uniform(-.02, .02)))
            p.box(q, (.37, .115, .40), 'fabric', r.choice(('c9c0ae', 'c1b7a4', 'b9b2a2')), .035, turn(y=r.uniform(-5, 5)))
            p.box(q+Y*.0565, (.20, .002, .22), 'plastic', '2c6f7a', 0, turn(y=r.uniform(-5, 5)))


def mixer(p):
    for s in (-1, 1):
        p.beam((-.45, .0, s*.34), (0, .78, s*.30), .05, .05, 'lacquer', YELLOW)
        p.beam((.45, .22, s*.34), (0, .78, s*.30), .05, .05, 'lacquer', YELLOW)
        p.cyl((.45, .20, s*.40), Z, .20, .08, 'rubber', '232527', 22, .02)
        p.cyl((.45, .20, s*.40), Z, .11, .085, 'lacquer', 'c3c9cb', 18)
    p.lathe((.0, .82, 0), turn(z=28) @ Y, [(-.40, .16), (-.36, .24), (-.12, .36), (.10, .36), (.42, .22), (.44, .24), (.44, .20), (.10, .33), (-.12, .33), (-.34, .2)], 'chipped', 'd46a1c', 30, caps=False)
    p.ring((.02, .80, 0), turn(z=28) @ Y, .37, .022, 'steel', '6d757a', 30)
    p.box((-.42, .70, 0), (.30, .42, .32), 'lacquer', YELLOW, .025)
    p.ring((0, .92, .46), Z, .22, .016, 'lacquer', RED, 24)


def generator(p):
    """1.9 x .9 x 1.15, soundproofed."""
    p.box((0, .08, 0), (1.95, .12, .92), 'lacquer', '2b3134', .01)
    p.box((0, .66, 0), (1.86, 1.0, .86), 'lacquer', '3f7f4a', .03)
    for s in (-1, 1):
        for i in range(2):
            p.box((-.42+i*.86, .66, s*.435), (.80, .84, .016), 'lacquer', '478a53', .006)
            p.box((-.72+i*.86, .66, s*.45), (.03, .12, .02), 'plastic', '1b1d1f', .005)
        for k in range(8 if p.detail < 2 else 0):
            p.box((-.32, .40+k*.045, s*.446), (.44, .018, .008), 'lacquer', '26502d', .002)
    p.box((.932, .74, 0), (.012, .5, .56), 'lacquer', '23282b', .004)
    p.box((.94, .84, -.1), (.008, .12, .2), 'glow', 'ffb03a', 0, glow=.7)
    p.cyl((-.62, 1.24, .2), Y, .045, .2, 'rust', '8a6a55', 14)
    p.pipe([(-.5, 1.16, 0), (-.5, 1.24, 0), (.5, 1.24, 0), (.5, 1.16, 0)], .02, 'steel', '8f969a', 10, .05)
    p.picture('label_volt', (.42, .95, .4445), (.5, .125))


def site_hut(p):
    """A cabin, 4.8 x 2.3 x 2.5."""
    w, h, d = 4.8, 2.5, 2.3
    p.box((0, h/2+.08, 0), (w-.08, h-.14, d-.08), 'corrugated', 'd4d8d6', 0)
    for x in (-w/2+.06, w/2-.06):
        for z in (-d/2+.06, d/2-.06):
            p.box((x, h/2, z), (.14, h, .14), 'lacquer', '2c5f8a', .010)
    for y in (.09, h-.07):
        for z in (-d/2+.06, d/2-.06):
            p.box((0, y, z), (w, .16, .12), 'lacquer', '2c5f8a', .010)
        for x in (-w/2+.06, w/2-.06):
            p.box((x, y, 0), (.12, .16, d), 'lacquer', '2c5f8a', .010)
    p.box((-1.35, 1.18, d/2-.02), (.92, 2.02, .06), 'lacquer', 'e4e4de', .008)
    p.box((-1.02, 1.12, d/2+.02), (.03, .14, .04), 'chrome', 'b9bdc0', .005)
    p.box((.75, 1.45, d/2-.02), (1.5, .95, .07), 'lacquer', 'e4e4de', .008)
    for x in (.38, 1.12):
        p.box((x, 1.45, d/2+.018), (.68, .84, .01), 'black_glass', '22343b', .002)
    p.picture('label_safety', (.75, 2.14, d/2-.036), (1.5, .30))
    p.box((-1.35, 2.14, d/2+.05), (.24, .08, .10), 'glow', 'fff0d8', .01, glow=1.)


def drum_cable(p):
    """A cable reel on its side rims."""
    for z in (-.36, .36):
        p.cyl((0, .55, z), Z, .55, .05, 'boards', 'a5825a', 30, .006)
        for k in range(6 if p.detail == 0 else 0):
            a = k*math.pi/3
            p.cyl((math.cos(a)*.36, .55+math.sin(a)*.36, z*1.09), Z, .02, .02, 'steel', '8f969a', 8)
    p.cyl((0, .55, 0), Z, .22, .68, 'boards', '8d6d49', 24, 0)
    n = (9, 5, 2)[p.detail]
    for k in range(n):
        p.ring((0, .55, -.30+k*.60/(n-1)), Z, .36, .30/(n-1)*1.02, 'rubber', '1d1f21', 28, 6)


def formwork(p):
    """Panels leaning, or stacked flat: 2.4 x 1.2."""
    r = p.random
    for k in range(7):
        q = Vector((r.uniform(-.05, .05), .06+k*.075, r.uniform(-.04, .04)))
        a = turn(y=r.uniform(-2.5, 2.5))
        p.box(q, (2.4, .020, 1.2), 'plywood', FORM if k % 2 else 'b58745', .002, a)
        for z in (-.5, 0, .5):
            p.box(q-Y*.035, (2.4, .045, .07), 'boards', 'c2a06a', .002, a, along='x')


def tubes(p):
    """A stack of pipes held by chocks, 3 m."""
    for x in (-1., 1.):
        p.box((x, .05, 0), (.1, .1, 1.1), 'boards', '9c7a52', .004, along='z')
        for s in (-1, 1):
            p.box((x, .16, s*.50), (.1, .14, .1), 'boards', '8d6d49', .004)
    n = 4
    y, k = .10, n
    while k > 1:
        for i in range(k):
            z = (i-(k-1)/2)*.225
            p.lathe((p.random.uniform(-.05, .05), y+.11, z), X, [(-1.5, .110), (1.5, .110), (1.5, .098), (-1.5, .098)], 'plastic', 'c46a28', 18, closed=True)
        y += .195
        k -= 1


def barrow(p):
    p.shape([(-.30, .32, -.22), (.30, .28, -.20), (.30, .28, .20), (-.30, .32, .22), (-.42, .58, -.32), (.50, .60, -.30), (.50, .60, .30), (-.42, .58, .32)],
            [(0, 1, 2, 3), (4, 5, 1, 0), (5, 6, 2, 1), (6, 7, 3, 2), (7, 4, 0, 3)], 'chipped', '3f7f4a', 0)
    p.box((.02, .50, 0), (.72, .02, .48), 'gravel', '9a968c', 0)
    for s in (-1, 1):
        p.pipe([(.62, .19, s*.04), (.20, .27, s*.20), (-.40, .34, s*.26), (-1., .56, s*.28)], .017, 'steel', '6d757a', 10, .1)
        p.beam((-.30, .33, s*.25), (-.34, .0, s*.26), .03, .03, 'steel', '6d757a', 0)
        p.cyl((-.98, .555, s*.28), (-1, .36, 0), .022, .16, 'rubber', '1d1f21', 10)
    p.cyl((.62, .19, 0), Z, .19, .08, 'rubber', '1d1f21', 22, .02)


def flood(p):
    """Lights on a tripod."""
    for i in range(3):
        a = i*2.094+.5
        p.beam((0, .75, 0), (math.cos(a)*.55, .01, math.sin(a)*.55), .03, .03, 'lacquer', YELLOW, 0)
    p.cyl((0, 1.05, 0), Y, .02, 1.6, 'steel', 'a9afb2', 12, 0)
    p.box((0, 1.86, 0), (.9, .04, .04), 'lacquer', YELLOW, .004)
    for x in (-.28, .28):
        p.box((x, 1.98, .06), (.34, .24, .10), 'lacquer', '2b3134', .012, turn(x=14))
        p.box((x, 1.968, .112), (.28, .18, .006), 'glow', 'fff0d8', 0, turn(x=14), glow=1.6)
    p.lamp((0, 1.97, .2), (0, -.35, 1), (7.5, 6.6, 5.2), 8., .55)


def debris_net(p):
    """A lattice of orange plastic between two posts: 2.4 x 1.1."""
    for x in (-1.2, 1.2):
        p.box((x, .56, 0), (.05, 1.12, .05), 'boards', 'a5825a', .003, along='y')
        p.box((x, .02, 0), (.3, .04, .3), 'steel', '8f969a', .004)
    for y in (.12, .30, .48, .66, .84, 1.02):
        p.box((0, y, .02), (2.4, .045, .004), 'plastic', 'e0601c', 0)
    for k in range(24 if p.detail < 2 else 12):
        p.box((-1.15+k*(2.3/23 if p.detail < 2 else 2.3/11), .57, .022), (.03, .94, .004), 'plastic', 'e0601c', 0)


def buckets(p):
    for x, z, c in ((-.18, 0, '2b3134'), (.16, .1, '2b3134'), (.05, -.24, 'dfe3e3')):
        p.lathe((x, 0, z), Y, [(0, .11), (.30, .15), (.30, .16), (.28, .16), (.28, .145), (.02, .105)], 'plastic', c, 20, caps=False)
        p.cyl((x, .2, z), Y, .13, .01, 'gravel', '9a968c', 16, 0)
