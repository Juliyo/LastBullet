"""Small things that stand on others: books, boxes, jugs, cups, screens. Metres; `at` is where they stand."""
import math
from kit import IDENT, X, Y, Z, Vector, facing, turn
from parts import *

SPINES = ('7b2d26', '1f4e5f', 'd8cdb4', '2f4b3a', 'b8862d', '3b3a5c', 'c7693f', '51626b', '8d9a8c', '232a30')
GLAZES = ('d8d2c2', '7fa6a0', '2f4f55', 'b8593a', 'b9a27c', '39423f', 'c9b48a')
CARTON = ('a98a68', '9e8060', 'a48562')


def books(p, at, w, d, tall=.24, rot=IDENT):
    """A run of them, some leaning at its end, some lying down."""
    at, r, x = Vector(at), p.random, -w/2
    q = lambda a, b, c: at+rot @ Vector((a, b, c))
    if p.detail == 2:
        return p.box(q(0, tall*.42, 0), (w*.9, tall*.84, d*.8), 'paper', r.choice(SPINES), 0, rot)
    while x < w/2-.05:
        if r.random() < .22 and x < w/2-.24:
            y = 0.
            for _ in range(r.randint(2, 4)):
                t = r.uniform(.018, .036)
                book(p, q(x+.11, y+t/2, r.uniform(-.008, .008)), (t, .20*r.uniform(.85, 1.1), d*r.uniform(.6, .8)), rot @ turn(y=r.uniform(-6, 6)) @ turn(z=90), r.choice(SPINES))
                y += t
            x += .25
            continue
        for _ in range(r.randint(4, 9)):
            t, h = r.uniform(.016, .042), tall*r.uniform(.74, 1.)
            if x+t > w/2:
                break
            book(p, q(x+t/2, h/2, d*.5-d*r.uniform(.40, .46)), (t-.001, h, d*r.uniform(.68, .82)), rot, r.choice(SPINES))
            x += t
        if x < w/2-.10 and r.random() < .7:
            t, h, a = r.uniform(.02, .034), tall*r.uniform(.8, .95), r.uniform(9, 17)
            k = math.radians(a)
            book(p, q(x+t/2*math.cos(k)+h/2*math.sin(k), h/2*math.cos(k)+t/2*math.sin(k), 0), (t, h, d*.75), rot @ turn(z=a), r.choice(SPINES))
            x += h*math.sin(k)+t+.02
        x += r.uniform(.02, .10)


def closed_book(p, at, size, rot=IDENT, tint='7b2d26', page='e6dfcd'):
    """Lying down: two boards, the spine to the left, the pages set back."""
    at, (w, t, l) = Vector(at), size
    if p.detail:
        return p.box(at+Y*t/2, (w, t, l), 'paper', tint, 0, rot)
    for y in (.0015, t-.0015):
        p.box(at+Y*y, (w, .003, l), 'paper', tint, 0, rot)
    p.box(at+Y*t/2+rot @ Vector((-w/2+.0015, 0, 0)), (.003, t, l), 'paper', tint, 0, rot)
    p.box(at+Y*t/2, (w-.008, t-.004, l-.008), 'paper', page, 0, rot)


def display_book(p, at, rot=IDENT, k=0, h=.24):
    """Shown by its cover, on a little stand of wire."""
    at = Vector(at)
    t = rot @ turn(x=-17)
    c = at+rot @ Vector((0, .018, 0))+t @ Vector((0, h/2, 0))
    w = h*128/176
    p.box(c-t @ Vector((0, 0, .001)), (w-.006, h-.008, .018), 'paper', 'e6dfcd', 0, t)
    for z in (-.0095, .0095):
        p.box(c+t @ Vector((0, 0, z)), (w, h, .003), 'paper', SPINES[k % 10], 0, t)
    p.box(c-t @ Vector((w/2-.0015, 0, 0)), (.003, h, .021), 'paper', SPINES[k % 10], 0, t)
    p.picture(f'cover{k % 8}', c+t @ Vector((0, 0, .0118)), (w, h), t)
    if p.detail == 0:
        for s in (-1, 1):
            a = lambda x, y, z: at+rot @ Vector((x+s*w*.28, y, z))
            p.pipe([a(0, .045, .030), a(0, .010, .034), a(0, .006, -.02), a(0, .13, -.062)], .0022, 'chrome', 'b9bdc0', bend=.01)


def product(p, at, size, rot=IDENT, k=0, pile=1):
    """A printed box with a lid that shows, or a pile of them."""
    at, (w, h, d) = Vector(at), size
    base = ('2c6f86', 'c8602f', '2f7a4b', 'd9b98a')[k % 4]
    for i in range(pile):
        t = rot @ turn(y=((i*37) % 11-5)*.8*(i > 0))
        c = at+Y*(h*(i+.5)+.0005*i)
        rbox(p, c, (w, h-.001, d), 'paper', base, .004, .001, t)
        p.box(c+Y*h*.22, (w+.002, h*.54, d+.002), 'paper', base, .001, t)
        big = min(w*.94, h*2.8)
        p.picture(f'wrap{k % 4}', c+t @ Vector((0, 0, d/2+.0014)), (big, min(h*.92, big/3)), t)
        if i == pile-1:
            q = min(w*.94, d*2.7)
            p.picture(f'wrap{k % 4}', c+Y*(h/2+.0008), (q, q/3), t @ turn(x=-90))


def carton(p, at, size, rot=IDENT, tint=None, tape=True, label=0):
    """Corrugated board: flaps that meet on top, their tape, a label."""
    at, (w, h, d), tint = Vector(at), size, tint or p.random.choice(CARTON)
    c = at+Y*h/2
    p.box(c, (w, h, d), 'carton', tint, .004, rot)
    if p.detail < 2:
        for s in (-1, 1):
            p.box(c+rot @ Vector((0, h/2+.0015, s*(d/4+.0008))), (w-.003, .003, d/2-.003), 'carton', tint, .0008, rot)
        if tape:
            p.box(c+rot @ Vector((0, h/2+.0034, 0)), (w+.0006, .0006, .05), 'gloss', 'b89a6a', 0, rot)
            for s in (-1, 1):
                p.box(c+rot @ Vector((s*(w/2+.0005), h/2-.035, 0)), (.0008, .07, .05), 'gloss', 'b89a6a', 0, rot)
        name = ('label_freight', 'carton', 'label_freight')[label % 3]
        big = (min(w*.42, .16), min(w*.42, .16)*2/3) if name == 'label_freight' else (min(w, h)*.74,)*2
        p.picture(name, c+rot @ Vector((w*(.18 if name == 'label_freight' else 0), h*(.12 if name == 'label_freight' else -.02), d/2+.0009)), big, rot)


def vase(p, at, k=0, s=1., tint=None):
    """Five shapes from the wheel, hollow."""
    shapes = ([(0, .034), (.01, .042), (.06, .062), (.12, .066), (.17, .050), (.21, .024), (.25, .021), (.27, .027), (.272, .024), (.25, .016), (.20, .018)],
              [(0, .05), (.008, .058), (.05, .078), (.09, .082), (.13, .070), (.15, .058), (.158, .060), (.158, .054), (.13, .062), (.06, .068)],
              [(0, .036), (.01, .040), (.16, .046), (.28, .040), (.31, .042), (.312, .037), (.28, .034), (.10, .036)],
              [(0, .03), (.012, .034), (.022, .028), (.05, .060), (.10, .088), (.128, .096), (.13, .091), (.10, .080), (.05, .05)],
              [(0, .040), (.01, .048), (.09, .070), (.15, .060), (.18, .034), (.19, .032), (.24, .040), (.242, .035), (.19, .026), (.15, .05)])
    prof = [(y*s, r*s) for y, r in shapes[k % 5]]
    p.lathe(at, Y, prof, 'ceramic', tint or GLAZES[k*3 % 7], 40, caps=False, closed=True)
    if p.detail == 0 and k % 5 in (0, 2, 4):        # a band left without glaze
        y, r = prof[3]
        p.lathe(at, Y, [(.0, prof[1][1]+.0005), (.012*s, prof[1][1]+.0008)], 'cast', 'c9b79a', 40, caps=False)


def cup(p, at, tint='e9e6dc', saucer=True, yaw=0., s=1., full='3a2214'):
    at, t, was = Vector(at), turn(y=yaw), p.fine
    p.fine = True                                   # too small for a part of the map
    y = .008*s*saucer
    if saucer:
        p.lathe(at, Y, [(0, .032*s), (.003*s, .036*s), (.005*s, .058*s), (.011*s, .070*s), (.012*s, .068*s), (.007*s, .050*s), (.0045*s, .0006)], 'ceramic', tint, 32, caps=False)
    c = at+Y*y
    p.lathe(c, Y, [(0, .020*s), (.002*s, .024*s), (.018*s, .034*s), (.045*s, .040*s), (.062*s, .041*s), (.063*s, .0385*s), (.045*s, .037*s), (.012*s, .026*s), (.008*s, .0006)], 'ceramic', tint, 32, caps=False)
    if full:
        p.lathe(c, Y, [(.052*s, .0375*s), (.0525*s, .0006)], 'gloss', full, 24, caps=False)
    q = lambda a, b: c+t @ Vector((a*s, b*s, 0))
    if p.detail < 2:
        p.pipe([q(.038, .050), q(.060, .050), q(.062, .026), q(.034, .018)], .0036*s, 'ceramic', tint, bend=.012*s)
    p.fine = was


def monitor(p, at, name, rot=IDENT, w=.56, h=.33, glow=.8, back=True, stand=True, rise=.12):
    """Thin, on its foot: the screen is set into its rim."""
    at = Vector(at)
    q = lambda x, y, z: at+rot @ Vector((x, y, z))
    y = h/2+rise
    rbox(p, q(0, y, 0), (w, h, .018), 'plastic', '1b1e20', .008, .002, rot, 'z')
    rbox(p, q(0, y, -.016), (w*.62, h*.62, .024), 'plastic', '1b1e20', .02, .006, rot, 'z')
    panel(p, q(0, y, .0105), (w-.002, h-.002), .004, 'plastic', '15181a', [(0, .004, w-.022, h-.030, .002)], rot, .007, .0008)
    p.picture(name, q(0, y+.004, .0094), (w-.022, h-.030), rot, glow=glow)
    p.box(q(w*.46, y-h/2+.008, .0128), (.006, .003, .001), 'glow', '58e08a', 0, rot, glow=2.)
    if stand:
        rbox(p, q(0, rise/2+.04, -.030), (.05, rise+.08, .010), 'aluminium', '8d9498', .006, .001, rot @ turn(x=5), 'z')
        rbox(p, q(0, .006, -.012), (.24, .010, .17), 'aluminium', '8d9498', .02, .003, rot)
        curve(p, [q(.02, y-.05, -.03), q(.03, .08, -.055), q(.05, .012, -.075), q(.10, .004, -.12)], .003, 'rubber', '17191a')


def keyboard(p, at, rot=IDENT, w=.42):
    at, d = Vector(at), w/3
    t = rot @ turn(x=3)
    rbox(p, at+rot @ Vector((0, .008, 0)), (w, .013, d), 'plastic', '22272a', .008, .003, t)
    p.picture('keys', at+rot @ Vector((0, .0155, 0)), (w-.012, d-.010), t @ turn(x=-90))
    if p.detail == 0:                               # the rows stand out
        for k in range(5):
            p.box(at+rot @ Vector((-.004, .0150, (k-2)*(d-.012)/5)), (w-.02, .0014, .003), 'plastic', '17191b', 0, t)


def mouse(p, at, rot=IDENT):
    at = Vector(at)
    cushion(p, at+Y*.014, (.062, .034, .108), rot, 'plastic', '22272a', .35, 6)
    p.cyl(at+rot @ Vector((0, .030, -.028)), rot @ X, .009, .007, 'rubber', '3a3f42', bevel=0)


def papers(p, at, rot=IDENT, n=4, w=.21, l=.297):
    at = Vector(at)
    for i in range(n if p.detail == 0 else 1):
        t = rot @ turn(y=p.random.uniform(-7, 7)*(i > 0))
        p.box(at+Y*(.0012+.0024*i)+rot @ Vector((p.random.uniform(-.01, .01), 0, p.random.uniform(-.01, .01))), (w, .0022, l), 'paper', 'eeece4', 0, t)
        if i == n-1 or p.detail:
            p.picture('sheet_form', at+Y*(.0026+.0024*i), (w*.96, l*.97), t @ turn(x=-90))


def bottle(p, at, tint='2f5a48', h=.24, r=.034, label=None, mat='gloss'):
    p.lathe(at, Y, [(0, r*.86), (.004, r), (h*.62, r), (h*.72, r*.82), (h*.80, r*.38), (h*.94, r*.34), (h*.945, r*.42), (h, r*.42), (h, .0006)], mat, tint, 28, caps=False)
    if label:
        p.lathe(at, Y, [(h*.20, r+.0002), (h*.20+.0005, r+.0008), (h*.50, r+.0008), (h*.50+.0005, r+.0002)], 'paper', label, 28, caps=False)


def goods(p, at, w, d, kind):
    """What fills a shelf or a table top, w wide and d deep."""
    r, at, x = p.random, Vector(at), -w/2+.03
    if kind == 'books':
        return books(p, at, w-.04, d)
    if p.detail == 2:
        for k in range(max(1, int(w/.3))):
            p.box(at+Vector((-w/2+.15+k*.3, .09, 0)), (.2, .18, d*.6), 'paper', r.choice(SPINES), 0)
        return
    k = r.randrange(8)
    while x < w/2-.12:
        if kind == 'boxes':
            b, h = r.uniform(.14, .24), r.uniform(.055, .13)
            if x+b > w/2:
                break
            product(p, at+Vector((x+b/2, 0, r.uniform(-.02, .03))), (b, h, d*r.uniform(.5, .72)), turn(y=r.uniform(-5, 5)), k, r.choice((1, 2, 2, 3)) if h < .1 else 1)
            x += b+r.uniform(.03, .08)
        elif kind == 'covers':
            display_book(p, at+Vector((x+.09, 0, 0)), turn(y=r.uniform(-4, 4)), k, r.uniform(.21, .25))
            x += r.uniform(.21, .27)
        else:
            s = r.uniform(.75, 1.15)
            vase(p, at+Vector((x+.09*s, 0, r.uniform(-.05, .05)*d/.24)), k, s)
            x += .18*s+r.uniform(.04, .12)
        k += 1
