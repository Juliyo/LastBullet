"""Indoors: shops, clinic, homes, servers, workshop. Metres.

Those marked `cover` stand in for a block of the layout, and fill its box:
half the width to each side of the pivot, half the depth, and up its height.
"""
import math
from kit import Prop, turn, facing, Vector, X, Y, Z
from street import monstera, soil, crown

OAK, WALNUT, WHITE, DARK, STEEL, GALV = 'b39474', '6b5140', 'e6e6e1', '2f3538', 'b6bcbf', 'c2c8cb'


def legs(p, w, d, h, r=.022, mat='lacquer', tint=DARK, at=0.):
    for x in (-w/2+.06, w/2-.06):
        for z in (-d/2+.06, d/2-.06):
            p.box((x, at+h/2, z), (r*2, h, r*2), mat, tint, .004)


def drawers(p, at, size, rows, cols, mat, tint, knob='chrome', face=1):
    """Fronts in the plane z, with a gap between them and a pull each."""
    at, (w, h) = Vector(at), size
    for i in range(cols):
        for j in range(rows):
            x, y = at.x-w/2+(i+.5)*w/cols, at.y-h/2+(j+.5)*h/rows
            p.box((x, y, at.z), (w/cols-.008, h/rows-.008, .018), mat, tint, .003, along='x')
            p.box((x, y+h/rows*.24, at.z+face*.018), (min(.14, w/cols*.4), .012, .022), knob, 'b9bdc0', .003)


# ------------------------------------------------------------------ the shops --
def goods(p, at, w, d, kind):
    """What is on a shelf or a table."""
    r, at = p.random, Vector(at)
    x = -w/2+.05
    while x < w/2-.08 and p.detail < 2:
        if kind == 'books':
            n, size = r.randint(3, 7), r.uniform(.15, .23)
            for i in range(n):
                t = r.uniform(.018, .04)
                p.box(at+Vector((x+t/2, size/2, 0)), (t-.002, size*r.uniform(.9, 1), d*.7), 'fabric', r.choice(('7b2d26', '1f4e5f', 'd8cdb4', '2f4b3a', 'b8862d', '3b3a5c', 'c7693f', '51626b')), .002)
                x += t
            x += r.uniform(.03, .12)
        elif kind == 'boxes':
            b = r.uniform(.12, .26)
            h = r.uniform(.10, .26)
            p.box(at+Vector((x+b/2, h/2, r.uniform(-.03, .03))), (b, h, d*r.uniform(.6, .8)), 'plastic', r.choice(('e6e2d6', '2c6f7a', 'd9a92b', 'c25a35', 'dfe3e3', '3c4a54')), .006, turn(y=r.uniform(-5, 5)))
            x += b+r.uniform(.03, .10)
        else:
            q = r.uniform(.045, .075)
            h = r.uniform(.14, .28)
            p.lathe(at+Vector((x+q, 0, r.uniform(-.05, .05))), Y, [(0, q*.8), (h*.1, q), (h*.6, q), (h*.8, q*.4), (h, q*.42)], 'gloss', r.choice(('d8d2c2', '7fa6a0', '2f4f55', 'c7693f', 'b9a27c')), 16)
            x += 2*q+r.uniform(.03, .10)


def shelf_low(p):
    """cover 2.0 x .9 x .57: books on both sides."""
    w, h, d = 2., .9, .57
    p.box((0, .04, 0), (w-.06, .08, d-.06), 'lacquer', DARK, .004)
    p.box((0, h-.02, 0), (w, .04, d), 'oak', OAK, .006, along='x')
    p.box((0, h/2+.02, 0), (w-.04, h-.12, .02), 'oak', 'a58a6c', 0, along='x')
    for x in (-w/2+.018, 0, w/2-.018):
        p.box((x, h/2+.02, 0), (.036, h-.12, d-.02), 'oak', OAK, .004, along='y')
    for y in (.10, .48):
        p.box((0, y, 0), (w-.04, .03, d-.02), 'oak', OAK, .004, along='x')
        for s in (-1, 1):
            for x in (-.49, .49):
                goods(p, (x, y+.015, s*.14), .92, .24, 'books' if x < 0 or y < .3 else 'boxes')
    goods(p, (0, h, 0), 1.5, .4, 'vases')


def vitrine(p):
    """cover 2.57 x .9 x .43: a counter of glass with what is for sale."""
    w, h, d = 2.57, .9, .43
    p.box((0, .05, 0), (w-.08, .10, d-.06), 'lacquer', DARK, .004)
    p.box((0, .27, 0), (w, .34, d), 'lacquer', 'e4e2db', .008)
    drawers(p, (0, .27, -d/2-.006), (w-.06, .30), 1, 4, 'lacquer', 'e4e2db', face=-1)
    for x in (-w/2+.012, w/2-.012):
        for z in (-d/2+.012, d/2-.012):
            p.box((x, .67, z), (.024, .46, .024), 'steel', STEEL, .003)
    p.box((0, h-.012, 0), (w, .024, d), 'black_glass', '3d4c50', .003)
    p.box((0, .45, 0), (w-.03, .012, d-.03), 'fabric', '3a4a50', 0)
    p.box((0, .67, -d/2+.02), (w-.05, .42, .008), 'lacquer', 'cfd4d2', 0)
    p.box((0, .86, d/2-.03), (w-.06, .012, .016), 'glow', 'fff2dc', 0, glow=1.2)
    for s in (-.62, .62):
        goods(p, (s, .457, .02), 1.1, .3, 'vases' if s < 0 else 'boxes')
    p.box((.95, h+.11, .02), (.28, .20, .03), 'plastic', '1f2426', .006, turn(x=-14, y=180))
    p.box((.95, h+.02, .04), (.2, .03, .18), 'plastic', '1f2426', .006)


def table_goods(p):
    """cover 1.62 x .81 x .76."""
    w, h, d = 1.62, .81, .76
    p.box((0, h-.02, 0), (w, .04, d), 'oak', OAK, .008, along='x')
    legs(p, w, d, h-.04)
    for s in (-1, 1):
        p.box((s*(w/2-.06), .10, 0), (.03, .03, d-.12), 'lacquer', DARK, .003)
    p.box((0, .20, 0), (w-.12, .025, d-.10), 'oak', 'a58a6c', .004, along='x')
    goods(p, (0, .213, .12), w-.3, .3, 'boxes')
    goods(p, (0, h, -.16), w-.2, .24, 'books')
    goods(p, (0, h, .18), w-.2, .24, 'vases')


def rail(p):
    """Clothes on a rail."""
    for x in (-.65, .65):
        p.pipe([(x, .02, -.24), (x, .02, .24)], .016, 'steel', STEEL, 10)
        p.cyl((x, .72, 0), Y, .015, 1.42, 'steel', STEEL, 12, 0)
    p.cyl((0, 1.42, 0), X, .016, 1.36, 'steel', STEEL, 12, 0)
    r = p.random
    for i in range((15, 9, 5)[p.detail]):
        n = (15, 9, 5)[p.detail]
        x = -.58+i*1.16/(n-1)
        c = r.choice(('d8d2c4', '2f4858', '9c4a32', '51604a', '232629', 'c7a268', '8d99a0'))
        l = r.uniform(.62, .9)
        p.outline([(-.21, 0), (.21, 0), (.215, l*.6), (.24, l*.62), (.23, l*.9), (.10, l), (-.10, l), (-.23, l*.9), (-.24, l*.62), (-.215, l*.6)], .035 if p.detail < 2 else .08, (x, 1.34-l, 0), turn(y=90+r.uniform(-7, 7)), 'fabric', c, .012)
        if p.detail == 0:
            p.pipe([(x, 1.33, 0), (x, 1.40, 0), (x, 1.442, .012), (x, 1.43, .028)], .0035, 'chrome', STEEL, 6, .01)


def cafe_set(p):
    """cover 1.62 x .81 x .76: a table for two with its chairs."""
    p.cyl((0, .735, 0), Y, .34, .03, 'oak', OAK, 32, .008)
    p.cyl((0, .37, 0), Y, .028, .70, 'lacquer', DARK, 14, 0)
    p.lathe((0, 0, 0), Y, [(0, .23), (.012, .23), (.03, .05)], 'lacquer', DARK, 28)
    for s in (-1, 1):
        chair(p, (s*.55, 0, 0), 90*s)
    p.lathe((.10, .75, .08), Y, [(0, .028), (.01, .035), (.07, .042), (.07, .037), (.015, .03)], 'gloss', 'e9e6dc', 18, caps=False)
    p.cyl((.10, .752, .08), Y, .065, .006, 'gloss', 'e9e6dc', 20, 0)
    p.lathe((-.1, .75, -.07), Y, [(0, .03), (.09, .035), (.12, .015), (.14, .016)], 'gloss', '5d7f78', 14)


def chair(p, at=(0, 0, 0), yaw=0., tint=OAK):
    """Bent plywood on four thin legs."""
    f, at = turn(y=yaw), Vector(at)
    go = lambda x, y, z: at+f @ Vector((x, y, z))
    for x in (-.17, .17):
        p.beam(go(x*1.12, 0, .19), go(x, .44, .14), .022, .022, 'lacquer', DARK, 0)
        p.beam(go(x*1.12, 0, -.19), go(x*.95, .80, -.20), .022, .022, 'lacquer', DARK, 0)
    p.box(go(0, .452, 0), (.40, .022, .40), 'oak', tint, .010, f, along='x')
    p.box(go(0, .70, -.19), (.38, .20, .018), 'oak', tint, .008, f @ turn(x=-7), along='x')


def cafe_bar(p):
    """cover 2.57 x .9 x .43: with the coffee machine on it."""
    w, h, d = 2.57, .9, .43
    p.box((0, .05, 0), (w-.06, .10, d-.08), 'lacquer', '1f2426', 0)
    p.box((0, .47, 0), (w, .78, d-.04), 'oak', WALNUT, .008, along='y')
    for k in range(17 if p.detail < 2 else 0):
        p.box((-w/2+.08+k*.151, .47, d/2-.012), (.05, .76, .024), 'oak', '77604c', .006, along='y')
    p.box((0, h-.02, 0), (w, .04, d), 'terrazzo', 'dcd8ce', .008)
    # Coffee: two groups, a drip tray, the cups on top to stay warm.
    p.box((-.6, h+.24, -.02), (.72, .34, .36), 'steel', STEEL, .03)
    p.box((-.6, h+.04, .04), (.74, .07, .40), 'lacquer', '23282b', .012)
    p.box((-.6, h+.36, .165), (.6, .05, .02), 'lacquer', 'b2432a', .006)
    for x in (-.78, -.44):
        p.cyl((x, h+.20, .20), Y, .036, .07, 'chrome', 'c8ccce', 16)
        p.box((x, h+.165, .29), (.025, .022, .15), 'plastic', '1b1d1f', .006)
        p.lathe((x, h+.076, .21), Y, [(0, .025), (.05, .034), (.05, .03), (.01, .02)], 'gloss', 'e9e6dc', 14, caps=False)
    for i in range(6 if p.detail < 2 else 0):
        p.lathe((-.86+i*.10, h+.41, -.05), Y, [(0, .024), (.055, .036), (.055, .032), (.01, .02)], 'gloss', 'e9e6dc', 14, caps=False)
    p.box((.35, h+.13, 0), (.24, .26, .30), 'lacquer', '23282b', .02)
    p.lathe((.35, h+.26, 0), Y, [(0, .06), (.16, .10), (.17, .10)], 'plastic', '6d5a48', 18)
    goods(p, (.9, h, 0), .5, .24, 'vases')


def bakery(p):
    """cover 2.0 x .9 x .57."""
    w, h, d = 2., .9, .57
    p.box((0, .24, 0), (w, .44, d), 'oak', OAK, .008, along='x')
    p.box((0, .02, 0), (w-.06, .04, d-.08), 'lacquer', DARK, 0)
    for x in (-w/2+.012, w/2-.012):
        p.outline([(-d/2+.02, 0), (d/2-.02, 0), (d/2-.12, .44), (-d/2+.02, .44)], .02, (x, .46, 0), turn(y=-90), 'steel', STEEL, .002)
    p.box((0, h-.01, -.05), (w, .02, d-.12), 'oak', OAK, .004, along='x')
    for y, z in ((.475, 0), (.68, -.05)):
        p.box((0, y, z), (w-.05, .014, d-.10 if y < .5 else d-.24), 'steel', STEEL, .002)
        for k in range(9 if p.detail < 2 else 4):
            x = -.86+k*.215 if p.detail < 2 else -.8+k*.5
            c = p.random.choice(('b87935', 'a5632a', 'c98d4a', '8d5426'))
            if k % 3 == 0:
                p.lathe((x, y+.045, z), X, [(-.09, .015), (-.06, .036), (0, .044), (.06, .036), (.09, .015)], 'plaster', c, 12)
            else:
                p.lathe((x, y+.007, z), Y, [(0, .06), (.03, .072), (.055, .055), (.07, .02)], 'plaster', c, 14)
    p.box((0, h-.03, .14), (w-.06, .01, .014), 'glow', 'fff0d6', 0, glow=1.4)


# ----------------------------------------------------------------- the lobbies --
def sofa(p):
    """cover 2.2 x .81 x .95."""
    w, h, d, c = 2.2, .81, .95, '3f7f8a'
    for x in (-w/2+.10, w/2-.10):
        for z in (-d/2+.10, d/2-.10):
            p.cyl((x, .06, z), Y, .02, .12, 'chrome', 'b9bdc0', 12)
    p.box((0, .19, 0), (w, .14, d), 'fabric', '356d77', .02)
    for s in (-1, 1):
        p.box((s*(w/2-.08), .38, 0), (.16, .36, d), 'fabric', c, .045)
        p.box((s*.475, .34, .07), (.94, .18, d-.22), 'fabric', c, .05)
        p.box((s*.475, .60, -d/2+.18), (.92, .42, .20), 'fabric', c, .06, turn(x=-10))
    p.box((0, .46, -d/2+.06), (w-.30, .68, .12), 'fabric', '356d77', .03)
    p.box((-.72, .52, .0), (.38, .30, .12), 'fabric', 'd9a92b', .05, turn(x=-24, z=6))


def seats(p):
    """cover 2.2 x .81 x .95: a double row to wait on, back to back."""
    w = 2.2
    p.box((0, .33, 0), (w-.1, .06, .08), 'lacquer', '4a5256', .006)
    for x in (-.86, .86):
        p.box((x, .17, 0), (.05, .30, .07), 'lacquer', '4a5256', .006)
        p.box((x, .025, 0), (.06, .04, .86), 'aluminium', 'b9bfc2', .012)
    for s in (-1, 1):
        for i in range(4):
            x = -.81+i*.54
            p.box((x, .40, s*.27), (.49, .055, .40), 'vinyl', '2a6f9e', .02, turn(x=s*3))
            p.box((x, .62, s*.075), (.49, .36, .045), 'vinyl', '2a6f9e', .018, turn(x=s*-9))
            p.box((x, .37, s*.25), (.40, .02, .30), 'lacquer', '3b4347', .004)
        for i in range(5):
            x = -1.08+i*.54
            p.box((x, .56, s*.27), (.04, .025, .30), 'aluminium', 'b9bfc2', .010)
            p.box((x, .48, s*.20), (.025, .16, .03), 'aluminium', 'b9bfc2', .006)


def reception(p):
    """cover 2.1 x 1.05 x .33, on the long side: the desk of the clinic."""
    w, h, d = 2.1, 1.05, .33
    p.box((0, .05, 0), (w-.06, .10, d-.06), 'lacquer', '20303a', 0)
    p.box((0, .54, 0), (w, .90, d), 'lacquer', 'e6eaea', .012)
    p.box((0, h-.025, 0), (w, .05, d), 'oak', 'b8a184', .010, along='x')
    p.box((0, .34, d/2+.002), (w-.02, .28, .008), 'lacquer', '1560a0', .002)
    p.box((0, .50, d/2+.005), (w-.02, .012, .008), 'glow', 'dff0ff', 0, glow=1.6)
    p.picture('panel_desk', (0, .74, d/2+.0065), (1.0, .285))
    for x in (-.55, .5):
        p.box((x, h+.20, -.04), (.50, .30, .025), 'plastic', '22282b', .008, turn(y=180))
        p.picture('screen_console0', (x, h+.20, -.0535), (.47, .27), turn(y=180), glow=.7)
        p.box((x, h+.03, -.03), (.04, .10, .03), 'plastic', '22282b', .004)
        p.box((x, h+.006, -.02), (.22, .012, .16), 'plastic', '22282b', .004)
    p.box((-.02, h+.05, .06), (.16, .10, .10), 'plastic', 'dfe3e3', .012)


# ------------------------------------------------------------------ the clinic --
def bed(p):
    """cover 1.71 x .57 x 1.14, a stretcher on its wheels, across."""
    w, h, d = 1.71, .57, 1.14
    d_ = .74
    for x in (-.62, .62):
        for z in (-.28, .28):
            p.cyl((x, .06, z), Z, .06, .035, 'rubber', '26282a', 16)
            p.box((x, .13, z), (.03, .08, .05), 'steel', STEEL, .004)
    p.box((0, .20, 0), (1.42, .05, .62), 'lacquer', 'cfd6d8', .01)
    p.beam((-.5, .22, 0), (.35, .38, 0), .06, .3, 'steel', STEEL)
    p.box((0, .40, 0), (w-.04, .04, d_), 'steel', STEEL, .008)
    p.box((.22, .485, 0), (1.22, .11, d_-.06), 'vinyl', '2f7f9a', .03)
    p.box((-.60, .53, 0), (.50, .10, d_-.06), 'vinyl', '2f7f9a', .03, turn(z=-10))
    p.box((-.62, .60, 0), (.32, .09, .46), 'fabric', 'eef0ee', .035, turn(z=-10))
    for s in (-1, 1):
        p.pipe([(-.35, .42, s*.42), (-.35, .56, s*.44), (.45, .56, s*.44), (.45, .42, s*.42)], .012, 'chrome', 'c8ccce', 10, .06)
    # The trolley beside it, so that its cover is as wide as it looks.
    for z in (-.50, .50):
        p.box((.40, .28, z), (.50, .50, .13), 'lacquer', 'dfe5e6', .01)
        p.box((.40, .545, z), (.52, .02, .15), 'steel', STEEL, .006)
        p.box((.40, .02, z), (.44, .04, .10), 'rubber', '26282a', 0)


def medicine(p):
    """cover 1.43 x .9 x .43."""
    w, h, d = 1.43, .9, .43
    p.box((0, .05, 0), (w-.05, .1, d-.06), 'lacquer', '39454b', 0)
    p.box((0, .49, 0), (w, .78, d), 'lacquer', 'e4eaea', .010)
    drawers(p, (-w/4, .49, d/2+.004), (w/2-.04, .74), 4, 1, 'lacquer', 'dce5e7')
    drawers(p, (w/4, .49, d/2+.004), (w/2-.04, .74), 1, 2, 'lacquer', 'dce5e7')
    drawers(p, (0, .49, -d/2-.004), (w-.04, .74), 1, 4, 'lacquer', 'dce5e7', face=-1)
    p.box((0, h-.012, 0), (w+.01, .025, d+.01), 'steel', STEEL, .006)
    goods(p, (-.3, h, 0), .6, .26, 'boxes')
    p.box((.38, h+.09, 0), (.26, .18, .2), 'plastic', 'e8ecec', .02)
    p.box((.38, h+.11, .102), (.17, .09, .004), 'glow', '54d6a8', 0, glow=.8)


def desk(p):
    """cover 1.43 x .81 x .67."""
    w, h, d = 1.43, .81, .67
    top = h-.08
    p.box((0, top-.015, 0), (w, .03, d), 'lacquer', 'e2e4e1', .008)
    for x in (-w/2+.03, w/2-.03):
        p.box((x, top/2-.015, 0), (.04, top-.03, d-.06), 'lacquer', '4a5256', .006)
    p.box((0, top*.62, -d/2+.04), (w-.1, .42, .018), 'lacquer', '9aa6aa', .004)
    p.box((w/2-.25, .36, .02), (.36, .56, .5), 'lacquer', 'cfd6d8', .008)
    drawers(p, (w/2-.25, .36, .275), (.34, .54), 3, 1, 'lacquer', 'cfd6d8')
    p.box((-.12, top+.24, -.14), (.56, .34, .03), 'plastic', '1f2426', .008)
    p.picture('screen_console2', (-.12, top+.24, -.1235), (.53, .31), glow=.8)
    p.box((-.12, top+.05, -.16), (.05, .12, .03), 'plastic', '1f2426', .004)
    p.box((-.12, top+.006, -.14), (.24, .012, .17), 'plastic', '1f2426', .004)
    p.box((-.12, top+.012, .13), (.42, .02, .14), 'plastic', '2b3134', .006)
    p.box((.36, top+.012, .08), (.21, .022, .29), 'plastic', 'f0efe8', .002, turn(y=9))
    p.lathe((.55, top, -.18), Y, [(0, .035), (.095, .04), (.095, .036), (.01, .03)], 'gloss', '2f7f9a', 16, caps=False)


def folding(p):
    """A screen of three leaves."""
    for i, a in enumerate((18, -18, 18)):
        c = Vector(((i-1)*.62, .92, 0))
        r = turn(y=a)
        p.box(c, (.58, 1.36, .012), 'fabric', '8fbcc4', 0, r)
        for s in (-1, 1):
            q = c+r @ Vector((s*.305, 0, 0))
            p.cyl((q.x, .88, q.z), Y, .014, 1.6, 'steel', STEEL, 10, 0)
            p.cyl((q.x, .035, q.z), Z, .03, .03, 'rubber', '26282a', 12, 0)
        for y in (.24, 1.62):
            p.beam(c+r @ Vector((-.305, y-.92, 0)), c+r @ Vector((.305, y-.92, 0)), .02, .02, 'steel', STEEL, 0)


def drip(p):
    for i in range(5):
        a = i*2*math.pi/5
        p.beam((0, .09, 0), (math.cos(a)*.27, .07, math.sin(a)*.27), .025, .02, 'steel', STEEL, .004)
        p.cyl((math.cos(a)*.27, .03, math.sin(a)*.27), Z, .03, .02, 'rubber', '26282a', 12, 0)
    p.cyl((0, 1., 0), Y, .012, 1.85, 'chrome', 'c8ccce', 12, 0)
    p.pipe([(-.14, 1.92, 0), (-.14, 1.88, 0), (.14, 1.88, 0), (.14, 1.92, 0)], .006, 'chrome', 'c8ccce', 8, .03)
    p.box((.14, 1.74, 0), (.11, .20, .03), 'plastic', 'dfeaea', .014)
    p.pipe([(.14, 1.64, 0), (.12, 1.2, .03), (.05, 1.05, .06)], .004, 'plastic', 'dfeaea', 6)
    p.box((0, 1.1, .06), (.13, .2, .1), 'plastic', 'd3dcdf', .012)
    p.box((0, 1.13, .112), (.09, .06, .004), 'glow', '54d6a8', 0, glow=.8)


# ------------------------------------------------------------------- the homes --
def floor_table(p):
    """cover 1.71 x .57 x 1.14: a low table with a pot on it and its cushions."""
    p.box((0, .33, 0), (1.05, .035, .78), 'oak', WALNUT, .010, along='x')
    for x in (-.45, .45):
        for z in (-.32, .32):
            p.box((x, .155, z), (.055, .31, .055), 'oak', WALNUT, .008, along='y')
    for x, z, c, a in ((-.68, .0, 'b4543c', 90), (.68, .05, '51604a', 88), (.05, .47, 'c7a268', 2), (-.1, -.47, '3f5f74', -3)):
        p.box((x, .045, z), (.42, .09, .30) if a > 45 else (.46, .09, .22), 'fabric', c, .035, turn(y=a if a < 45 else a-90))
    p.lathe((0, .35, 0), Y, [(0, .10), (.03, .14), (.13, .15), (.16, .12), (.18, .03), (.21, .03)], 'gloss', '2b2f31', 24)
    for x, z in ((-.32, .18), (.34, -.16), (-.3, -.2), (.3, .2)):
        p.lathe((x, .348, z), Y, [(0, .035), (.045, .062), (.045, .056), (.01, .03)], 'gloss', 'dcd7c8', 18, caps=False)


def sideboard(p):
    """cover 1.43 x .9 x .43: with a television."""
    w, h, d = 1.43, .9, .43
    p.box((0, .26, 0), (w, .34, d), 'oak', OAK, .008, along='x')
    drawers(p, (0, .26, d/2+.004), (w-.03, .31), 1, 3, 'oak', 'b59a7a')
    legs(p, w-.05, d-.04, .10, .018, 'oak', WALNUT)
    p.box((0, .70, -.02), (1.0, .58, .035), 'plastic', '1b1e20', .006)
    p.box((0, .70, -.0015), (.975, .555, .003), 'black_glass', '0d1012', 0)
    p.box((0, .435, -.02), (.36, .012, .2), 'plastic', '1b1e20', .004)
    p.lathe((.60, .43, .04), Y, [(0, .04), (.06, .06), (.14, .03), (.18, .04)], 'gloss', '7fa6a0', 16)


def kitchen(p):
    """cover 1.43 x .81 x .67."""
    w, h, d = 1.43, .81, .67
    p.box((0, .05, 0), (w-.05, .1, d-.08), 'lacquer', '2f3538', 0)
    p.box((0, .43, 0), (w, .68, d-.03), 'lacquer', 'd9d3c4', .008)
    drawers(p, (0, .43, d/2-.008), (w-.03, .64), 2, 3, 'lacquer', 'cfc8b6')
    p.box((0, h-.02, 0), (w, .04, d), 'granite', '5a5c5b', .006)
    p.box((-.35, h+.004, 0), (.52, .010, .36), 'steel', STEEL, .004)
    p.box((-.35, h+.0095, 0), (.44, .002, .28), 'lacquer', '4a5256', 0)
    p.pipe([(-.35, h, -.22), (-.35, h+.26, -.22), (-.35, h+.26, -.06), (-.35, h+.20, -.06)], .013, 'chrome', 'c8ccce', 12, .07)
    p.box((.36, h+.004, 0), (.54, .008, .42), 'black_glass', '121516', .003)
    p.cyl((.36, h+.075, 0), Y, .12, .13, 'steel', 'a9afb2', 24, .01)
    p.cyl((.36, h+.146, 0), Y, .122, .012, 'steel', 'b9bec0', 24, .004)


# ------------------------------------------------------------------ the servers --
def rack(p):
    """.6 x 1.0 x 2.05, a door of mesh, lights behind it."""
    w, h, d = .6, 2.05, 1.
    p.box((0, h/2+.03, -.01), (w-.004, h-.06, d-.04), 'lacquer', '4a5359', .008)
    for s in (-1, 1):          # a line of light down its sides, and what shows at the back
        p.box((s*(w/2-.001), 1.05, d/2-.09), (.006, 1.7, .012), 'glow', '46d6ff', 0, glow=2.2)
    for k in range(7):
        p.box((0, .35+k*.24, -d/2+.008), (w-.12, .20, .012), 'lacquer', '2b3134' if k % 2 else '39424a', .003)
        if p.detail < 2:
            p.box((.17, .41+k*.24, -d/2), (.05, .012, .004), 'glow', '58e08a' if k % 3 else 'ffb03a', 0, glow=4)
    p.box((0, .03, 0), (w-.06, .06, d-.06), 'lacquer', '15181a', 0)
    p.box((0, 1.05, d/2-.022), (w-.09, h-.18, .01), 'plastic', '0f1214', 0)
    r = p.random
    y = .16
    while y < 1.9:
        u = r.choice((.045, .045, .09, .18))
        p.box((0, y+u/2, d/2-.014), (w-.11, u-.006, .012), 'lacquer', r.choice(('2c3337', '39424a', '1d2225')), .001)
        for k in range(r.randint(1, 5) if p.detail < 2 else 1):
            c = r.choice(('46d6ff', '46d6ff', '58e08a', '58e08a', 'ffb03a'))
            p.box((.20-k*.028, y+u*.6, d/2-.0065), (.010, .006, .003), 'glow', c, 0, glow=5)
        if r.random() < .4 and p.detail < 2:
            p.box((-.10, y+u*.5, d/2-.0065), (.22, min(.02, u*.4), .003), 'steel', '6d757a', 0)
        y += u
    for s in (-1, 1):
        p.box((s*(w/2-.022), 1.05, d/2+.006), (.040, h-.10, .025), 'lacquer', '2b3134', .005)
    for y in (.08, h-.03):
        p.box((0, y, d/2+.006), (w-.05, .05, .025), 'lacquer', '2b3134', .005)
    p.box((w/2-.03, 1.05, d/2+.024), (.018, .18, .018), 'chrome', 'b9bdc0', .004)
    if p.detail == 0:
        for k in range(13):
            p.box((-w/2+.075+k*.0375, 1.05, d/2+.004), (.004, h-.18, .004), 'lacquer', '15181a', 0)


def console(p):
    """cover 2.2 x .81 x .95: where the night shift sits."""
    w, h, d = 2.2, .81, .95
    top = .70
    p.box((0, top-.02, 0), (w, .04, d), 'lacquer', '39424a', .010)
    for x in (-w/2+.05, 0, w/2-.05):
        p.box((x, top/2-.02, 0), (.06, top-.04, d-.1), 'lacquer', '23282b', .008)
    p.box((0, .38, -.12), (w-.1, .5, .02), 'lacquer', '2c353c', .003)
    for i, (x, a) in enumerate(((-.72, 14), (0, 0), (.72, -14))):
        r = turn(y=a)
        c = Vector((x, top+.28, -.18+abs(x)*.09))
        p.box(c, (.66, .40, .03), 'plastic', '15181a', .008, r)
        p.picture(f'screen_console{i}', c+r @ Vector((0, 0, .0165)), (.63, .37), r, glow=1.1)
        p.box(c+r @ Vector((0, -.24, -.03)), (.06, .12, .04), 'plastic', '15181a', .004, r)
        p.box((c.x, top+.008, c.z), (.28, .014, .2), 'plastic', '15181a', .004, r)
    for x in (-.45, .45):
        p.box((x, top+.012, .24), (.44, .02, .15), 'plastic', '22282b', .006)
    p.box((.95, top+.05, .2), (.13, .10, .13), 'plastic', 'd9a92b', .02)


def ups(p):
    """cover 1.05 x .57 x 1.05."""
    w, h, d = 1.05, .57, 1.05
    p.box((0, .03, 0), (w-.08, .06, d-.08), 'rubber', '1c1f21', 0)
    p.box((0, h/2+.03, 0), (w, h-.06, d), 'lacquer', '39424a', .015)
    for s in (-1, 1):
        for k in range(9 if p.detail < 2 else 0):
            p.box((-.18, .15+k*.036, s*(d/2+.003)), (.52, .014, .008), 'lacquer', '23282b', .002)
        p.box((.34, .36, s*(d/2+.003)), (.22, .16, .008), 'black_glass', '101417', .003)
        p.box((.34, .38, s*(d/2+.008)), (.14, .05, .003), 'glow', '58e08a', 0, glow=1.5)
    p.box((0, h+.004, 0), (w-.2, .012, d-.2), 'chequer', '6d757a', .003)


def cabinet_low(p):
    """cover 2.1 x 1.05 x .33."""
    w, h, d = 2.1, 1.05, .33
    p.box((0, .04, 0), (w-.05, .08, d-.05), 'lacquer', '15181a', 0)
    p.box((0, h/2+.03, 0), (w, h-.06, d), 'lacquer', '4a5560', .010)
    for s in (-1, 1):
        for i in range(3):
            x = -w/3+i*w/3
            p.box((x, h/2+.03, s*(d/2+.005)), (w/3-.02, h-.14, .012), 'lacquer', '4a5560', .004)
            p.box((x+w/6-.06, h/2+.06, s*(d/2+.018)), (.02, .13, .02), 'chrome', 'b9bdc0', .004)
        p.picture('label_volt', (-w/3, h*.74, s*(d/2+.0115)), (.30, .075), turn(y=0 if s > 0 else 180))


# ----------------------------------------------------------------- the workshop --
def lathe_machine(p):
    """cover 2.19 x 1.43 x 1.24: a machining centre with its door."""
    w, h, d = 2.19, 1.43, 1.24
    p.box((0, .07, 0), (w-.12, .14, d-.12), 'lacquer', '2b3134', .01)
    p.box((0, .60, -.02), (w, .92, d-.04), 'lacquer', 'dfe2df', .03)
    p.box((0, 1.24, -.12), (w, .38, d-.24), 'lacquer', '3d7f8c', .03)
    p.box((-.28, .88, d/2-.03), (1.22, .74, .05), 'lacquer', '2b3134', .012)
    p.box((-.28, .90, d/2-.002), (.98, .54, .012), 'black_glass', '1a2529', .004)
    p.box((.24, .86, d/2+.018), (.03, .40, .03), 'chrome', 'c2c7c9', .008)
    p.box((.80, .98, d/2+.02), (.42, .54, .10), 'lacquer', '39424a', .015, turn(y=-6))
    p.picture('screen_console0', (.795, 1.10, d/2+.0745), (.34, .22), turn(y=-6), glow=.8)
    if p.detail < 2:
        for i in range(5):
            for j in range(3):
                p.box((.66+i*.065, .92-j*.055, d/2+.071-(i-2)*.007), (.045, .035, .012), 'plastic', ('c9cdcb', 'd9a92b', 'b2261d')[0 if (i+j) % 5 else 1+j % 2], .003, turn(y=-6))
    p.box((0, .24, d/2+.05), (1.6, .10, .22), 'steel', '9aa0a4', .008)
    for s in (-1, 1):
        for k in range(7 if p.detail < 2 else 0):
            p.box((s*(w/2+.004), .35+k*.05, -.2), (.010, .02, .5), 'lacquer', '2b3134', .002)
    p.cyl((-.92, 1.52, .2), Y, .035, .16, 'glow', '58e08a', 14, 0, glow=1.2)


def crate(p):
    """cover 1.24 x 1.24 x 1.24."""
    s = 1.24
    p.box((0, s/2, 0), (s-.05, s-.05, s-.05), 'plywood', 'b8a184', .004)
    for a in (0, 90, 180, 270):
        r = turn(y=a)
        for x in (-1, 1):
            p.box(r @ Vector((x*(s/2-.055), s/2, s/2-.012)), (.11, s, .028), 'boards', 'a08868', .004, r, along='y')
        for y in (.055, s-.055):
            p.box(r @ Vector((0, y, s/2-.010)), (s-.22, .11, .024), 'boards', 'a08868', .004, r, along='x')
        b = r @ turn(z=45)
        p.box(r @ Vector((0, s/2, s/2-.016)), (1.36, .10, .018), 'boards', '957e60', .003, b, along='x')
        if p.detail == 0:
            p.bolts([r @ Vector((x, y, s/2+.002)) for x in (-s/2+.055, s/2-.055) for y in (.03, .08, s-.03, s-.08)], r @ Z, .007, 'steel')
        if a in (0, 180):
            p.picture('label_care' if a else 'label_store_' if 0 else 'label_care', r @ Vector((-.25, .92, s/2-.012)), (.44, .11), r)


def steel_shelf(p):
    """cover 2.57 x 1.71 x .48: a rack for stock."""
    w, h, d = 2.57, 1.71, .48
    for x in (-w/2+.03, 0, w/2-.03):
        for z in (-d/2+.03, d/2-.03):
            p.box((x, h/2, z), (.05, h, .05), 'lacquer', '2c5f8a', .004)
    for x in (-w/2+.03, 0, w/2-.03):
        p.beam((x, .12, -d/2+.05), (x, 1.6, d/2-.05), .02, .02, 'lacquer', '2c5f8a', 0)
    for y in (.14, .64, 1.14, 1.62):
        for z in (-d/2+.03, d/2-.03):
            p.box((0, y, z), (w-.06, .07, .035), 'lacquer', 'd4552a', .003)
        p.box((0, y+.04, 0), (w-.08, .015, d-.06), 'plywood', 'b98f5f', 0)
    r = p.random
    for y in (.19, .69, 1.19):
        x = -w/2+.12
        while x < w/2-.3:
            b, t = r.uniform(.26, .42), r.uniform(.18, .34)
            if x < 0 < x+b+.03:
                x = .05
            if r.random() < .55:
                p.box((x+b/2, y+t/2, 0), (b, t, .36), 'plaster', r.choice(('a98a68', '9e8060')), .004, turn(y=r.uniform(-3, 3)))
                p.picture('carton', (x+b/2, y+t/2, .184), (b*.8, t*.8))
            elif r.random() < .6:
                p.box((x+b/2, y+.09, 0), (b, .18, .36), 'plastic', r.choice(('2c6fa8', 'c2392b', '3a4448')), .012)
                p.box((x+b/2, y+.165, 0), (b-.03, .03, .33), 'gravel', '6d6a66', 0)
            else:
                for k in range(3):
                    p.cyl((x+.06+k*.10, y+.13, 0), Y, .045, .26, 'gloss', r.choice(('d9dcd9', 'b5281e', '2c6fa8')), 14)
            x += b+r.uniform(.03, .14)


def pallet(p, at=(0, 0, 0)):
    a = Vector(at)
    for z in (-.35, 0, .35):
        p.box(a+Vector((0, .125, z*1.0)), (1.2, .02, .10), 'boards', '9c7a52', .002, along='x')
        for x in (-.54, 0, .54):
            p.box(a+Vector((x, .065, z)), (.12, .09, .10), 'boards', '8d6d49', .002)
        p.box(a+Vector((0, .01, z)), (1.2, .02, .10), 'boards', '9c7a52', .002, along='x')
    for k in range(7):
        p.box(a+Vector((-.55+k*.183, .145, 0)), (.115, .02, .80), 'boards', 'a5825a', .002, along='z')


def pallet_goods(p):
    """cover 1.71 x .86 x 1.14: two pallets close together, wrapped cartons."""
    r = p.random
    for x in (-.43, .43):
        for z in (-.38, 0, .38):
            p.box((x, .055, z), (.84, .11, .09), 'boards', '8d6d49', .002, along='x')
        p.box((x, .125, 0), (.84, .025, 1.12), 'boards', 'a5825a', .002, along='z')
        for i in range(2):
            for k in range(3):
                h = .35
                for j in range(2):
                    if j == 1 and r.random() < .12:
                        continue
                    q = Vector((x+(i-.5)*.41, .14+h*(j+.5), (k-1)*.37))
                    p.box(q, (.40, h-.004, .36), 'plaster', r.choice(('a98a68', '9e8060', 'a48562')), .006, turn(y=r.uniform(-2, 2)))
                    if k == 2:
                        p.picture('carton', q+Z*.1825, (.33, .28))
                    if i == (0 if x < 0 else 1):
                        s = -1 if x < 0 else 1
                        p.picture('carton', q+X*s*.2025, (.30, .28), turn(y=90*s))


def workbench(p):
    """2.0 x .75 x .9, a vice and the tools of the day; back to the wall."""
    w, h, d = 2., .9, .75
    p.box((0, h-.03, 0), (w, .06, d), 'oak', '9c8268', .008, along='x')
    for x in (-w/2+.08, w/2-.08):
        for z in (-d/2+.08, d/2-.08):
            p.box((x, (h-.06)/2, z), (.08, h-.06, .08), 'lacquer', '2c5f8a', .006)
        p.box((x, .18, 0), (.05, .05, d-.2), 'lacquer', '2c5f8a', .004)
    p.box((0, .2, 0), (w-.12, .03, d-.12), 'plywood', 'b98f5f', .003)
    p.box((.55, h-.19, d/2-.16), (.62, .24, .3), 'lacquer', '2c5f8a', .006)
    drawers(p, (.55, h-.19, d/2-.005), (.60, .22), 1, 2, 'lacquer', '356fa0')
    p.box((-.66, h+.05, d/2-.10), (.16, .10, .20), 'lacquer', '3b6a4a', .015)
    p.box((-.66, h+.13, d/2-.16), (.18, .08, .05), 'steel', '8f969a', .008)
    p.box((-.66, h+.13, d/2-.02), (.18, .08, .05), 'steel', '8f969a', .008)
    p.cyl((-.66, h+.06, d/2+.08), Z, .014, .22, 'steel', 'a9afb2', 10)
    p.cyl((-.66, h+.06, d/2+.17), X, .008, .22, 'steel', 'a9afb2', 8)
    p.box((0, h+.45, -d/2+.02), (w, .80, .03), 'plywood', 'ab947a', .004)
    r = p.random
    for k in range(9 if p.detail < 2 else 0):
        x, l = -.85+k*.2, r.uniform(.18, .34)
        p.box((x, h+.62-l/2, -d/2+.05), (.028, l, .02), 'plastic' if k % 2 else 'steel', r.choice(('c2392b', 'd9a92b', '2c3337', '9aa0a4')), .006)
        p.box((x, h+.64, -d/2+.05), (.07, .05, .018), 'steel', '9aa0a4', .006)
    p.box((.35, h+.10, -.1), (.42, .20, .22), 'lacquer', 'b2261d', .012)
    p.pipe([(.20, h+.20, -.1), (.20, h+.24, -.1), (.50, h+.24, -.1), (.50, h+.20, -.1)], .010, 'steel', '9aa0a4', 8, .03)


def drill(p):
    """A pillar drill, 1.75 high."""
    p.box((0, .05, .05), (.42, .10, .62), 'lacquer', '3b6a4a', .015)
    p.cyl((0, .85, -.12), Y, .05, 1.55, 'steel', 'a9afb2', 18)
    p.cyl((0, .82, .08), Y, .17, .04, 'steel', '8f969a', 24, .006)
    p.box((0, .80, -.05), (.09, .07, .24), 'lacquer', '3b6a4a', .01)
    p.box((0, 1.46, .04), (.24, .34, .56), 'lacquer', '3b6a4a', .03)
    p.box((0, 1.67, .02), (.27, .10, .62), 'lacquer', '2b3134', .02)
    p.cyl((0, 1.45, -.33), Y, .10, .26, 'lacquer', '39424a', 18, .01)
    p.cyl((0, 1.22, .16), Y, .032, .18, 'steel', 'b9bec0', 14)
    p.cyl((0, 1.08, .16), Y, .008, .14, 'chrome', 'c8ccce', 8, 0)
    for k in range(3):
        a = k*2.09+.4
        p.beam((.13, 1.40, .12), (.20, 1.40+math.sin(a)*.2, .12+math.cos(a)*.2), .012, .012, 'steel', 'a9afb2', 0)
    p.box((0, 1.48, .325), (.12, .10, .01), 'plastic', 'd9a92b', .003)


def drum(p):
    """A steel barrel."""
    p.lathe((0, 0, 0), Y, [(0, .285), (.01, .295), (.02, .285), (.28, .285), (.295, .297), (.31, .285), (.57, .285), (.585, .297), (.60, .285), (.86, .285), (.87, .295), (.88, .285)], 'chipped', '2c6fa8', 32)
    p.cyl((0, .868, 0), Y, .275, .008, 'chipped', '2c6fa8', 28, 0)
    p.cyl((.17, .878, 0), Y, .032, .015, 'steel', '9aa0a4', 12)


def lockers(p):
    """Four, 1.2 x .45 x 1.8."""
    w, h, d = 1.2, 1.8, .45
    p.box((0, .05, 0), (w-.04, .1, d-.05), 'lacquer', '2b3134', 0)
    p.box((0, h/2+.03, 0), (w, h-.06, d), 'lacquer', '6f8f9c', .008)
    for i in range(4):
        x = -w/2+(i+.5)*w/4
        p.box((x, h/2+.03, d/2+.004), (w/4-.014, h-.1, .016), 'lacquer', '7d9daa', .004)
        for y in (1.56, 1.52, 1.48, .30, .26):
            p.box((x, y, d/2+.013), (.14, .012, .006), 'lacquer', '39474e', 0)
        p.box((x+.09, .98, d/2+.018), (.02, .10, .02), 'chrome', 'b9bdc0', .004)


# -------------------------------------------------------------- walls and roofs --
def lamp_line(p):
    """A line of light hung from the ceiling: its pivot is up there; 2.4 long."""
    for x in (-.9, .9):
        p.cyl((x, -.25, 0), Y, .004, .5, 'steel', STEEL, 6, 0)
    p.box((0, -.53, 0), (2.4, .07, .07), 'lacquer', '2b3134', .006)
    p.box((0, -.567, 0), (2.36, .008, .05), 'glow', 'fff3e0', 0, glow=2.2)
    p.lamp((0, -.62, 0), colour=(3.6, 3.3, 2.9), reach=6.2)


def lamp_pendant(p):
    p.cyl((0, -.45, 0), Y, .004, .9, 'rubber', '1b1d1f', 6, 0)
    p.cyl((0, -.01, 0), Y, .05, .02, 'lacquer', '2b3134', 16)
    p.lathe((0, -1.12, 0), Y, [(0, .20), (.02, .20), (.14, .12), (.22, .045), (.25, .04)], 'lacquer', '2f4b3a', 26, caps=False)
    p.lathe((0, -1.12, 0), Y, [(.005, .19), (.13, .11), (.20, .04)], 'lacquer', 'efeadb', 26, caps=False)
    p.lathe((0, -1.07, 0), Y, [(0, .01), (.02, .04), (.07, .045), (.11, .02)], 'glow', 'ffe2b0', 14, glow=3.)
    p.lamp((0, -1.1, 0), colour=(4.4, 3.0, 1.7), reach=5., cone=.35)


def lamp_bay(p):
    """For high roofs."""
    p.cyl((0, -.2, 0), Y, .006, .4, 'steel', STEEL, 6, 0)
    p.cyl((0, -.48, 0), Y, .10, .16, 'aluminium', 'aeb4b7', 18)
    for k in range(12 if p.detail == 0 else 0):
        a = k*math.pi/6
        p.box((math.cos(a)*.13, -.48, math.sin(a)*.13), (.06, .14, .006), 'aluminium', 'aeb4b7', 0, turn(y=-math.degrees(a)))
    p.lathe((0, -.66, 0), Y, [(0, .24), (.02, .24), (.10, .12)], 'aluminium', 'c3c9cc', 26, caps=False)
    p.cyl((0, -.65, 0), Y, .22, .01, 'glow', 'fff0d8', 26, 0, glow=2.6)
    p.lamp((0, -.7, 0), colour=(4.6, 4.1, 3.4), reach=6.8, cone=.2)


def ceiling_duct(p):
    """A round duct under the slab, 3 m, with a grille; pivot at the ceiling."""
    p.cyl((0, -.42, 0), X, .20, 3., 'galvanised', 'c8cdd0', 24, 0)
    for x in (-1.48, -.5, .5, 1.48):
        p.cyl((x, -.42, 0), X, .208, .03, 'galvanised', 'b4babd', 24, .003)
    for x in (-1.1, 1.1):
        p.box((x, -.11, 0), (.03, .22, .004), 'steel', STEEL, 0)
        if p.detail == 0:
            p.ring((x, -.42, 0), X, .206, .005, 'steel', STEEL, 24, 4)
    p.box((0, -.50, .17), (.42, .14, .06), 'aluminium', 'd4d8d6', .004, turn(x=32))
    for k in range(5 if p.detail < 2 else 0):
        p.box((0, -.545+k*.024, .182+k*.010), (.38, .004, .05), 'aluminium', '6d757a', 0, turn(x=60))


def sprinklers(p):
    """Pipes along the ceiling, 3 m."""
    for z, r, c in ((-.1, .03, 'b2261d'), (.08, .022, 'd4d8d6'), (.17, .022, 'd4d8d6')):
        p.cyl((0, -.13, z), X, r, 3., 'lacquer', c, 12, 0)
    for x in (-1.2, 0, 1.2):
        p.box((x, -.17, .03), (.03, .02, .38), 'galvanised', GALV, .002)
        for z in (-.14, .20):
            p.cyl((x, -.085, z), Y, .004, .17, 'galvanised', GALV, 6, 0)
    p.cyl((.6, -.20, -.1), Y, .010, .09, 'lacquer', 'b2261d', 8)
    p.cyl((.6, -.25, -.1), Y, .022, .006, 'chrome', 'b9bdc0', 12, 0)


def queue(p):
    """The board of the turns, on the wall."""
    p.box((0, 0, .04), (1.9, .80, .07), 'plastic', '15181a', .010)
    p.picture('screen_queue', (0, 0, .0765), (1.82, .728), glow=1.5)


def directory(p):
    """Standing, two sides."""
    p.box((0, .03, 0), (.86, .06, .42), 'steel', '8f969a', .010)
    p.box((0, 1.0, 0), (.80, 1.9, .14), 'lacquer', '20292d', .015)
    for s in (0, 180):
        p.picture('screen_directory', turn(y=s) @ Vector((0, 1.10, .0725)), (.70, 1.4), turn(y=s), glow=1.0)


def poster(p, n):
    p.box((0, 0, .015), (.84, 1.62, .03), 'aluminium', '39424a', .004)
    p.picture(f'poster{n}', (0, 0, .031), (.78, 1.56), glow=.25)


def poster_a(p): poster(p, 0)
def poster_b(p): poster(p, 1)
def poster_c(p): poster(p, 2)


def clock(p):
    p.cyl((0, 0, .02), Z, .17, .04, 'plastic', '22282b', 32, .008)
    p.picture('clock', (0, 0, .0415), (.225, .225))


def notices(p):
    p.box((0, 0, .012), (1.6, .82, .024), 'aluminium', 'b4babd', .004)
    p.picture('notices', (0, 0, .025), (1.54, .77))


def led(p, n=0):
    p.box((0, 0, .04), (1.3, .36, .07), 'plastic', '101214', .008)
    p.picture(f'led{n}', (0, 0, .0765), (1.24, .31), glow=2.6)


def led_safe(p): led(p, 0)
def led_server(p): led(p, 1)


def handrail(p):
    """Along a corridor, 2.4 m; back to the wall."""
    p.cyl((0, .95, .075), X, .022, 2.4, 'oak', 'b98a58', 14, 0)
    for x in (-.9, 0, .9):
        p.pipe([(x, .90, 0), (x, .90, .075), (x, .93, .075)], .009, 'steel', STEEL, 8, .02)
        p.cyl((x, .90, .005), Z, .03, .01, 'steel', STEEL, 14, 0)


def switchboard(p):
    """Fuses on a wall."""
    p.box((0, 0, .07), (.5, .72, .13), 'lacquer', 'b9bfbd', .010)
    p.box((0, 0, .138), (.45, .67, .012), 'lacquer', 'c3c9c7', .004)
    p.box((.19, 0, .150), (.02, .08, .015), 'chrome', 'b4b8ba', .003)
    p.picture('label_volt', (0, .22, .1455), (.30, .075))
    for x in (-.12, .0, .12):
        p.cyl((x, .66, .06), Y, .014, .6, 'galvanised', GALV, 10, 0)


def bridge_crane(p):
    """The one of the workshop: 17 m between rails, its hoist to one side. Pivot at the rail."""
    l = 17.
    for z in (-.42, .42):
        p.box((0, .30, z), (l, .62, .05), 'lacquer', 'e0a512', .004)
        for y in (-.02, .62):
            p.box((0, y, z), (l, .04, .24), 'lacquer', 'e0a512', .004)
        for k in range(12 if p.detail < 2 else 0):
            p.box((-l/2+.7+k*(l-1.4)/11, .30, z), (.02, .56, .20), 'lacquer', 'e0a512', 0)
    for x in (-l/2+.1, l/2-.1):
        p.box((x, .16, 0), (.24, .34, 1.9), 'lacquer', 'e0a512', .012)
        for z in (-.75, .75):
            p.cyl((x, .06, z), X, .14, .12, 'steel', '8f969a', 20)
    p.box((3.2, .80, 0), (1.1, .34, 1.06), 'lacquer', '39424a', .02)
    p.cyl((3.2, 1.02, .0), Z, .17, .9, 'lacquer', '39424a', 20, .012)
    p.box((3.2, .98, .62), (.4, .34, .25), 'lacquer', 'e0a512', .012)
    for x in (3.12, 3.28):
        p.cyl((x, -.35, 0), Y, .008, 2.0, 'steel', '6d757a', 6, 0)
    p.box((3.2, -1.42, 0), (.24, .30, .16), 'lacquer', 'e0a512', .02)
    p.pipe([(3.2, -1.55, 0), (3.2, -1.72, 0), (3.30, -1.84, 0), (3.2, -1.94, 0), (3.10, -1.86, 0)], .028, 'steel', '8f969a', 10, .06)
    p.picture('label_safety', (-2.4, .30, .4465), (2.0, .5))
    p.picture('label_safety', (-2.4, .30, -.4465), (2.0, .5), turn(y=180))
