"""Indoors: shops, clinic, homes, servers, workshop. Metres.

Those marked `cover` stand in for a block of the layout, and fill its box:
half the width to each side of the pivot, half the depth, and up its height.
"""
import math
import plants
from kit import IDENT, Prop, turn, facing, Vector, X, Y, Z
from parts import *
from wares import *
from street import bed_soil, trough

OAK, WALNUT, WHITE, DARK, STEEL, GALV = 'b39474', '6b5140', 'dcdcd7', '2f3538', 'b6bcbf', 'aeb5b8'


def legs(p, w, d, h, r=.022, mat='lacquer', tint=DARK, at=0.):
    for x in (-w/2+.06, w/2-.06):
        for z in (-d/2+.06, d/2-.06):
            rbox(p, (x, at+h/2+.004, z), (r*2, h-.008, r*2), mat, tint, r*.3, .001)
            if at == 0 and mat != 'oak':
                p.box((x, .004, z), (r*2+.004, .010, r*2+.004), 'rubber', RUBBER, .002)


def drawers(p, at, size, rows, cols, mat, tint, knob='chrome', face=1):
    """Fronts in the plane z, with the dark of the gap between them and a pull each."""
    at, (w, h) = Vector(at), size
    f = IDENT if face > 0 else turn(y=180)
    p.box((at.x, at.y, at.z-face*.006), (w-.004, h-.004, .006), 'lacquer', '14171a', 0)
    for i in range(cols):
        for j in range(rows):
            x, y = at.x-w/2+(i+.5)*w/cols, at.y-h/2+(j+.5)*h/rows
            p.box((x, y, at.z+face*.002), (w/cols-.005, h/rows-.005, .018), mat, tint, .0025, along='x')
            handle(p, (x, y+h/rows*.5-min(.05, h/rows*.28), at.z+face*.011), f @ turn(z=90), min(.13, w/cols*.4), .024, .0045, knob, 'b9bdc0')


# ------------------------------------------------------------------ the shops --
def shelf_low(p):
    """cover 2.0 x .9 x .57: books on both sides, a few by their cover, jugs on top."""
    w, h, d = 2., .9, .57
    p.box((0, .035, 0), (w-.08, .07, d-.08), 'lacquer', DARK, .003)
    slat(p, (-w/2, h-.018, 0), (w/2, h-.018, 0), d, .036, tint=OAK, r=.005)
    p.box((0, h/2+.02, 0), (w-.04, h-.12, .012), 'oak', 'a58a6c', 0, along='x')
    for x in (-w/2+.014, 0, w/2-.014):
        p.box((x, h/2+.018, 0), (.028, h-.108, d-.012), 'oak', OAK, .003, along='y')
    for y in (.085, .475):
        p.box((0, y, 0), (w-.03, .026, d-.016), 'oak', OAK, .003, along='x')
        for s in (-1, 1):
            t = turn(y=0 if s > 0 else 180)
            for x in (-.49, .49):
                near = (x*s < 0) == (y < .3)
                if near or p.detail == 2:
                    books(p, (x, y+.013, s*.14), .90, .24, .27, t)
                else:
                    for k in range(4):
                        display_book(p, (x-.33+k*.22, y+.013, s*.13), t @ turn(y=(k*7) % 5-2), k+(s > 0)*3+(y < .3)*2, .23)
            p.box((-.49, y+.002, s*(d/2-.006)), (.16, .020, .002), 'paper', 'eeece4', 0)
    for x in (-w/2+.014, w/2-.014):
        for z in (-.18, .18):
            for y in (.10, .49, .86):
                p.lathe((x+math.copysign(.0141, x), y, z), X*math.copysign(1, x), [(0, .006), (.001, .005), (.0012, .0005)], 'oak', '8d7456', 8, caps=False)
    vase(p, (-.70, h, .05), 0, 1.15)
    vase(p, (-.52, h, -.08), 1, 1.)
    books(p, (.12, h, -.05), .42, .22, .24)
    display_book(p, (.62, h, .06), turn(y=-14), 5, .25)
    display_book(p, (.62, h, -.10), turn(y=166), 2, .25)
    p.grime((0, .08, d/2), .6, .4)


def vitrine(p):
    """cover 2.57 x .9 x .43: a counter with its case of glass, what is for sale lit from its edge, the till."""
    w, h, d = 2.57, .9, .43
    body = 'cfcdc5'
    p.box((0, .05, 0), (w-.08, .10, d-.06), 'lacquer', DARK, .003)
    p.box((0, .27, 0), (w, .34, d), 'lacquer', body, .005)
    drawers(p, (0, .27, -d/2-.004), (w-.06, .30), 1, 4, 'lacquer', body, face=-1)
    for k in range(5):
        p.seam((-w/2+k*w/4*1., .11, d/2), (-w/2+k*w/4, .43, d/2), .003, .002)
    p.box((0, .118, d/2-.002), (w-.01, .016, .008), 'chrome', 'b99a52', .002)
    for x in (-w/2+.010, 0, w/2-.010):
        for z in (-d/2+.010, d/2-.010):
            section(p, (x, .44, z), (x, h-.02, z), 'box', .018, .018, .002, 'steel', STEEL, Z)
    for z in (-d/2+.010, d/2-.010):
        section(p, (-w/2+.018, h-.026, z), (w/2-.018, h-.026, z), 'box', .018, .018, .002, 'steel', STEEL)
    for x in (-w/2+.010, w/2-.010):
        section(p, (x, h-.026, -d/2+.018), (x, h-.026, d/2-.018), 'box', .018, .018, .002, 'steel', STEEL)
    p.box((0, h-.008, 0), (w, .016, d), 'black_glass', '3d4c50', .003)
    p.box((0, .446, 0), (w-.03, .012, d-.03), 'fabric', '2c3a40', 0)
    p.box((0, .67, -d/2+.022), (w-.05, .42, .006), 'lacquer', 'b9bebc', 0)
    p.box((0, .66, -.04), (w-.05, .008, d*.52), 'gloss', 'a9b6b4', .001)
    for x in (-.9, -.35, .35, .9):
        p.box((x, .65, -.06), (.02, .012, d*.45), 'steel', STEEL, 0)
    p.box((0, .872, d/2-.026), (w-.06, .010, .014), 'glow', 'fff2dc', 0, glow=1.2)
    r = p.random
    for k in range(5):                                  # on their stands of cloth
        x = -1.13+k*.235
        p.box((x, .47, .07), (.15, .036, .15), 'fabric', ('7b2d26', 'd8cdb4', '1f4e5f')[k % 3], .008)
        vase(p, (x, .488, .07), k, .58)
    for k in range(4):
        product(p, (.20+k*.27, .452, .07), (.19, .06, .13), turn(y=r.uniform(-6, 6)), k, 1+k % 2)
        display_book(p, (-1.05+k*.29, .664, -.07), IDENT, k+3, .17)
    for k in range(6):
        vase(p, (.14+k*.18, .664, -.07), k+2, .62)
    # The till.
    t = turn(y=180)
    rbox(p, (.95, h+.045, .03), (.34, .09, .30), 'plastic', '22272a', .015, .004)
    p.box((.95, h+.045, -.122), (.30, .05, .004), 'plastic', '15181a', 0)
    monitor(p, (.95, h+.05, .05), 'panel_till', t @ turn(x=-10), .30, .27, .9)
    p.box((.62, h+.012, -.04), (.09, .022, .16), 'plastic', '2b3134', .006)
    p.picture('keypad', (.62, h+.024, -.03), (.07, .09), turn(x=-90, y=180))
    vase(p, (-1.02, h, .02), 3, 1.1)
    papers(p, (.25, h, -.02), turn(y=172), 3)
    p.grime((0, .13, d/2), .8, .4)


def table_goods(p):
    """cover 1.62 x .81 x .76: a table of new books, with its shelf below."""
    w, h, d = 1.62, .81, .76
    for k in range(5):
        z = -d/2+(k+.5)*d/5
        slat(p, (-w/2, h-.018, z), (w/2, h-.018, z), d/5-.0015, .036, tint=('b39474', 'ab8c6c', 'ba9b7b')[k % 3], r=.004)
    legs(p, w, d, h-.036, .020)
    for s in (-1, 1):
        section(p, (s*(w/2-.06), h-.055, -d/2+.08), (s*(w/2-.06), h-.055, d/2-.08), 'box', .03, .035, .002, 'lacquer', DARK)
        section(p, (s*(w/2-.06), .16, -d/2+.08), (s*(w/2-.06), .16, d/2-.08), 'box', .03, .03, .002, 'lacquer', DARK)
        section(p, (-w/2+.08, h-.055, s*(d/2-.06)), (w/2-.08, h-.055, s*(d/2-.06)), 'box', .03, .035, .002, 'lacquer', DARK)
    p.box((0, .186, 0), (w-.12, .022, d-.10), 'oak', 'a58a6c', .003, along='x')
    for k in range(4):
        product(p, (-.57+k*.38, .198, .16), (.26, .10, .19), turn(y=(k*53) % 9-4), k, 1+(k+1) % 3)
        carton(p, (-.52+k*.36, .198, -.17), (.27, .17+.05*(k % 2), .24), turn(y=(k*31) % 7-3), label=k)
    r = p.random
    for i in range(6):                                  # piles, by title
        for j in range(3):
            if (i, j) in ((1, 1), (4, 1)):
                continue
            x, z, k = -.66+i*.264, (j-1)*.235, i*3+j
            n, t, y = r.randint(2, 5) if p.detail < 2 else 1, .022, h
            for q in range(n):
                a = turn(y=r.uniform(-3, 3)*(q > 0))
                closed_book(p, (x, y, z), (.155, t-.0005, .213), a, SPINES[k % 10])
                y += t
            p.picture(f'cover{k % 8}', (x, y+.0003, z), (.155, .213), a @ turn(x=-90))
    for x in (-.396, .396):
        display_book(p, (x, h, .04), turn(y=-8 if x < 0 else 9), 3 if x < 0 else 6, .27)
        display_book(p, (x, h, -.06), turn(y=172), 1 if x < 0 else 4, .27)


def rail(p):
    """Clothes on a rail with wheels: cut, folds and hangers of their own."""
    for x in (-.65, .65):
        p.pipe([(x, .075, -.26), (x, .075, .26)], .014, 'steel', STEEL)
        p.cyl((x, .74, 0), Y, .0145, 1.34, 'steel', STEEL, bevel=0)
        p.lathe((x, .075, 0), Y, [(0, .020), (.03, .020), (.034, .015)], 'steel', STEEL, caps=False)
        for z in (-.25, .25):
            caster(p, (x, .066, z), .030, 20*z)
            p.lathe((x, .075, z*1.04), Z*math.copysign(1, z), [(-.004, .015), (.006, .015), (.008, .010)], 'plastic', DARK)
    p.cyl((0, .16, 0), X, .010, 1.30, 'steel', STEEL, bevel=0)
    p.pipe([(-.65, 1.38, 0), (-.65, 1.42, 0), (.65, 1.42, 0), (.65, 1.38, 0)], .0145, 'steel', STEEL, bend=.04)
    r, n = p.random, (15, 11, 7)[p.detail]
    for i in range(n):
        x, a = -.57+i*1.14/(n-1), 90+r.uniform(-8, 8)
        c, l = r.choice(('d8d2c4', '2f4858', '9c4a32', '51604a', '232629', 'c7a268', '8d99a0', '6d3b4a')), r.uniform(.66, .92)
        garment(p, (x, 1.345, 0), a, l, c, i)
        q = lambda u, y: Vector((x, y, 0))+turn(y=a) @ Vector((u, 0, 0))
        if p.detail == 0:
            p.pipe([q(-.19, 1.312), q(-.03, 1.352), q(.03, 1.352), q(.19, 1.312)], .0055, 'oak', OAK, bend=.03)
            p.pipe([q(0, 1.355), q(0, 1.392), q(.017, 1.412), q(.014, 1.436), q(-.006, 1.441), q(-.018, 1.428)], .0018, 'chrome', STEEL, bend=.008)


def garment(p, at, yaw, l, tint, k=0):
    """A coat or a shirt that hangs: shoulders, sleeves, folds that open towards the hem."""
    at, t, ph = Vector(at), turn(y=yaw), k*1.7
    nu, nv = steps(p, 28, 14, 8), steps(p, 9, 5, 2)

    def body(u, v):
        a = u*TAU
        half = .178+.040*v**.7
        y = -v*l-(.055*(abs(math.cos(a))**1.6))*(1-v)**6
        deep = .016+.030*min(1, v*5)+.012*v
        fold = 1+.30*v**1.1*math.sin(a*7+ph+2*v)*(abs(math.sin(a))**.5)
        s = .30+.70*min(1, v*14)**.5 if v < .08 else 1.
        return at+t @ Vector((math.copysign(abs(math.cos(a))**.75, math.cos(a))*half*s, y+.012, math.sin(a)*deep*fold))
    surface(p, body, nu, nv, 'fabric', tint, around=True)
    if p.detail < 2:
        for s in (-1, 1):
            m = l*(.62 if k % 3 else .34)
            pts = [at+t @ Vector((s*(.185+.012*j), -.030-m*j/4, .004*math.sin(j*2+ph))) for j in range(5)]
            f = lambda u, v, s=s, m=m: at+t @ Vector((s*(.196+.052*v**.7+.024*math.cos(u*TAU)*(1-.2*v)), -.040-m*v-.034*(1-v)*math.cos(u*TAU), .026*math.sin(u*TAU)*(1+.12*math.sin(v*17+ph))))
            surface(p, f, steps(p, 12, 7), steps(p, 8, 3), 'fabric', tint, around=True)
    if k % 2 and p.detail == 0:                        # buttons and the line where it closes
        for j in range(5):
            y = -.10-j*(l-.2)/4.4
            p.lathe(at+t @ Vector((.0, y, .049)), t @ Z, [(0, .006), (.002, .0055), (.0025, .0005)], 'plastic', '1f2224', 8, caps=False)


def cafe_set(p):
    """cover 1.62 x .81 x .76: a round table on its cast foot, two chairs, what they had."""
    p.lathe((0, .714, 0), Y, [(0, .30), (.004, .335), (.018, .345), (.028, .342), (.030, .336), (.030, .0006)], 'oak', OAK, 48, caps=False)
    p.lathe((0, 0, 0), Y, [(.0, .215), (.010, .222), (.018, .218), (.030, .16), (.055, .055), (.075, .034), (.70, .030), (.704, .075), (.714, .080)], 'lacquer', DARK, 40, caps=False)
    for k in range(4):
        a = k*TAU/4+.4
        p.lathe((math.cos(a)*.18, 0, math.sin(a)*.18), Y, [(0, .018), (.008, .018)], 'rubber', RUBBER)
    for s in (-1, 1):
        chair(p, (s*.55, 0, .02*s), 90*s+7)
    cup(p, (.13, .744, .10), yaw=30)
    cup(p, (-.15, .744, -.06), yaw=200)
    p.lathe((.02, .744, -.17), Y, [(0, .05), (.004, .075), (.010, .092), (.011, .090), (.006, .06), (.005, .0006)], 'ceramic', 'e2ded2', caps=False)
    croissant(p, (.02, .752, -.17), 25)
    vase(p, (-.06, .744, .16), 0, .55)
    plants.shrub(p, (-.06, .86, .16), .06, .13, 4, 60, .034, 'flowers', 6, 'f4f1ea', .5)
    papers(p, (.18, .744, -.10), turn(y=40), 1, .10, .15)


def croissant(p, at, yaw=0., s=1., tint='b87935'):
    """Coiled dough: ridges round a crescent."""
    at, t = Vector(at), turn(y=yaw)
    n = steps(p, 34, 14, 6)

    def skin(u, v):
        a = (u-.5)*2.4
        r = (.008+.026*math.cos((u-.5)*math.pi)**.7)*(1+.13*abs(math.sin(u*math.pi*7))**.6)
        c = Vector((math.sin(a)*.060, 0, (1-math.cos(a))*.060))
        b = v*TAU
        d = Vector((math.sin(a), 0, -math.cos(a)))
        return at+t @ ((c+d*math.cos(b)*r+Y*(r*.82+math.sin(b)*r*.82))*s)
    surface(p, lambda u, v: skin(v, u), steps(p, 14, 8, 5), n, 'crust', tint, around=True)


def loaf(p, at, yaw=0., s=1., tint='a5632a', kind=0):
    """A round of bread with its cuts, or a long one."""
    at, t = Vector(at), turn(y=yaw)
    a, b, h = ((.075, .075, .062), (.13, .042, .048), (.055, .055, .050))[kind]

    def skin(u, v):
        w, y = u*TAU, v
        k = math.sqrt(max(0, 1-(1-y)**2.2)) if y < .999 else 1.
        r = math.cos(math.asin(min(1, y)))
        q = Vector((math.cos(w)*a*r**.8, h*math.sin(y*math.pi/2)**.7, math.sin(w)*b*r**.8))
        cut = (.10*max(0, math.sin((q.x*.8+q.z)*(95 if kind else 70)))**6)*(y > .45)
        return at+t @ (q*(1-cut)*s)
    surface(p, skin, steps(p, 26, 12, 8), steps(p, 10, 5, 2), 'crust', tint, around=True)


def chair(p, at=(0, 0, 0), yaw=0., tint=OAK):
    """Two shells of bent plywood on a frame of thin tube."""
    f, at = turn(y=yaw), Vector(at)
    go = lambda x, y, z: at+f @ Vector((x, y, z))
    for s in (-1, 1):
        p.pipe([go(s*.205, .006, .205), go(s*.175, .428, .165), go(s*.165, .432, -.13), go(s*.180, .60, -.185), go(s*.170, .775, -.222)], .0095, 'lacquer', DARK, bend=.045)
        p.pipe([go(s*.205, .006, -.225), go(s*.168, .425, -.13)], .0095, 'lacquer', DARK)
        for z in (.205, -.225):
            p.lathe(go(s*.205, 0, z), Y, [(0, .013), (.018, .013), (.020, .010)], 'plastic', RUBBER)
    p.cyl(go(0, .426, .12), f @ X, .0085, .345, 'lacquer', DARK, bevel=0)
    p.cyl(go(0, .426, -.11), f @ X, .0085, .335, 'lacquer', DARK, bevel=0)

    def seat(u, v):
        x, z = (u-.5)*2, (v-.5)*2
        k = max(1, (abs(x)**5+abs(z)**5)**.2)
        x, z = x/k, z/k
        return go(x*.200, .447+.012*x*x-.014*(1-x*x)*(1-z*z)-.030*max(0, z-.55)**1.6, z*.198)

    def back(u, v):
        x, y = (u-.5)*2, (v-.5)*2
        k = max(1, (abs(x)**4+abs(y)**4)**.25)
        x, y = x/k, y/k
        return go(x*.198, .70+y*.092, -.196-.028*y+.030*x*x)
    surface(p, lambda u, v: seat(u, 1-v), steps(p, 12, 6, 2), steps(p, 10, 5, 2), 'oak', tint, .012)
    surface(p, back, steps(p, 12, 6, 2), steps(p, 6, 3, 1), 'oak', tint, .010)
    screws(p, [go(s*.15, .4605, z) for s in (-1, 1) for z in (.12, -.11)], Y, .006)
    screws(p, [go(s*.172, .70, -.176) for s in (-1, 1)], f @ Z, .006)


def cafe_bar(p):
    """cover 2.57 x .9 x .43: a front of fluted walnut, terrazzo on top, the coffee machine, its mill, cups, the till."""
    p.size = 1024
    w, h, d = 2.57, .9, .43
    p.box((0, .05, 0), (w-.06, .10, d-.08), 'lacquer', '1f2426', .002)
    p.box((0, .47, -.012), (w, .78, d-.045), 'oak', WALNUT, .003, along='y')
    n = steps(p, 46, 22, 0)
    for k in range(n):
        x = -w/2+(k+.5)*w/n
        q = w/n*.46
        p.outline([(math.cos(a)*q, math.sin(a)*q*.8) for a in [math.pi*i/steps(p, 6, 3) for i in range(steps(p, 6, 3)+1)]], .772, (x, .474, d/2-.034), turn(x=-90) @ turn(z=180), 'oak', ('77604c', '6f5946', '7d6551')[k % 3], 0)
    slat(p, (-w/2-.004, h-.020, 0), (w/2+.004, h-.020, 0), d+.008, .040, 'terrazzo', 'cfcbc1', r=.006)
    p.box((0, h-.045, d/2-.012), (w, .008, .02), 'chrome', 'b99a52', .001)
    p.cyl((0, .17, d/2+.035), X, .016, w-.1, 'chrome', 'b99a52', bevel=.003)
    for x in (-1.1, -.37, .37, 1.1):
        p.cyl((x, .17, d/2+.012), Z, .010, .045, 'chrome', 'b99a52', bevel=0)
    espresso(p, (-.62, h, -.01))
    # The mill.
    x = .02
    rbox(p, (x, h+.012, .0), (.18, .024, .28), 'lacquer', '23282b', .03, .004)
    rbox(p, (x, h+.17, -.05), (.15, .30, .16), 'lacquer', '23282b', .04, .008)
    p.lathe((x, h+.315, -.05), Y, [(0, .055), (.02, .058), (.15, .088), (.156, .088), (.156, .084)], 'black_glass', '4a3524', caps=False)
    p.lathe((x, h+.470, -.05), Y, [(0, .092), (.012, .092), (.020, .06), (.024, .02), (.034, .014), (.034, .0006)], 'plastic', '1b1d1f', caps=False)
    p.box((x, h+.20, .055), (.05, .035, .07), 'chrome', 'c2c7c9', .006)
    p.pipe([(x-.035, h+.115, .03), (x-.035, h+.115, .12), (x+.035, h+.115, .12), (x+.035, h+.115, .03)], .005, 'chrome', 'c2c7c9', bend=.015)
    # A board with the prices, a jar, bread under glass, the till.
    p.box((.42, h+.145, -.10), (.235, .285, .014), 'oak', WALNUT, .002, turn(x=-10))
    p.picture('menu', (.42, h+.147, -.0915), (.21, .25), turn(x=-10))
    p.lathe((.70, h, .02), Y, [(0, .10), (.006, .115), (.012, .115), (.012, .0006)], 'oak', OAK, 40, caps=False)
    for k in range(3):
        a = k*TAU/3
        croissant(p, (.70+math.cos(a)*.052, h+.013, .02+math.sin(a)*.052), 90-math.degrees(a), .85)
    t = turn(y=180)
    rbox(p, (1.02, h+.035, .02), (.30, .07, .28), 'plastic', '22272a', .015, .004)
    monitor(p, (1.02, h+.03, .04), 'panel_till', t @ turn(x=-10), .27, .24, .9)
    for i in range(2):
        for k in range(3):
            cup(p, (.27+k*.0, h+.055*k*1., .12-.10*i), saucer=False, yaw=40+80*k, full=None)
    p.grime((0, .12, d/2-.02), .9, .5)
    for k in range(4):
        p.grime((-1.+k*.66, h-.001, .1), .12, .25)


def espresso(p, at):
    """Two groups: body with bevelled sides, drip tray, handles, steam wands, gauge, cups kept warm on top."""
    o = Vector(at)
    q = lambda x, y, z: o+Vector((x, y, z))
    for x in (-.30, .30):
        for z in (-.13, .15):
            foot(p, q(x, 0, z), .045, .020)
    side = flow([(-.19, .045), (.19, .045), (.205, .075), (.20, .105), (.05, .115), (.02, .20), (.03, .29), (.16, .30), (.185, .33), (.17, .40), (.10, .43), (-.17, .43), (-.195, .40), (-.195, .08)], steps(p, 4, 2, 1))
    for s in (-1, 1):
        p.outline(side, .022, q(s*.365, 0, 0), turn(y=-90), 'lacquer', '23282b', .004)
    p.box(q(0, .235, -.085), (.71, .37, .20), 'steel', 'c4c9cb', .008)
    rbox(p, q(0, .355, .085), (.708, .10, .17), 'steel', 'c4c9cb', .02, .003, axis='x')
    p.box(q(0, .075, .085), (.70, .055, .22), 'steel', 'a4abae', .005)
    p.box(q(0, .1045, .095), (.64, .004, .17), 'lacquer', '15181a', 0)
    grille(p, q(0, .1085, .095), (.64, .17), turn(x=-90), 40, 3, .0018, 'chrome', 'b9bdc0', .003)
    for x in (-.16, .16):
        p.lathe(q(x, .315, .115), -Y, [(0, .050), (.03, .050), (.036, .044), (.044, .044), (.044, .040), (.052, .040), (.058, .036), (.058, .0006)], 'chrome', 'c8ccce', 32, caps=False)
        p.lathe(q(x, .275, .115), -Y, [(0, .040), (.016, .040), (.028, .024), (.030, .0006)], 'chrome', 'c8ccce', 32, caps=False)
        p.lathe(q(x, .262, .150), Vector((0, -.12, 1)), [(0, .007), (.035, .008), (.040, .013), (.07, .016), (.13, .0145), (.155, .016), (.165, .010), (.166, .0006)], 'plastic', '1b1d1f', 20, caps=False)
        for s in (-1, 1):
            p.pipe([q(x, .245, .115), q(x+s*.012, .232, .115), q(x+s*.012, .218, .115)], .0045, 'chrome', 'c8ccce', bend=.008)
        cup(p, q(x, .1105, .115), saucer=False, yaw=70, s=.9)
        for k in range(4):
            p.lathe(q(x-.045+k*.030, .362, .1705), Z, [(0, .010), (.003, .009), (.004, .0006)], 'plastic', '22272a', 14, caps=False)
            p.box(q(x-.045+k*.030, .383, .1702), (.006, .003, .001), 'glow', '6fd0ff', 0, glow=1.5)
    p.lathe(q(0, .358, .170), Z, [(0, .031), (.010, .031), (.012, .027), (.009, .026)], 'chrome', 'c8ccce', 28, caps=False)
    p.picture('gauge1', q(0, .358, .1795), (.050, .050))
    for s in (-1, 1):
        p.lathe(q(s*.315, .37, .165), Z, [(0, .012), (.02, .012), (.024, .022), (.045, .022), (.048, .018), (.048, .0006)], 'plastic', '1b1d1f', 20, caps=False)
        curve(p, [q(s*.315, .32, .15), q(s*.318, .29, .19), q(s*.322, .20, .205), q(s*.326, .135, .20)], .0045, 'chrome', 'c8ccce')
        p.pipe([q(s*.345, .445, -.15), q(s*.345, .48, -.15), q(s*.345, .48, .13), q(s*.345, .445, .13)], .005, 'chrome', 'c8ccce', bend=.02)
    p.pipe([q(-.345, .48, .13), q(.345, .48, .13)], .005, 'chrome', 'c8ccce')
    for i in range(7 if p.detail < 2 else 0):
        for j in range(2):
            if (i*5+j*3) % 7 != 2:
                cup(p, q(-.27+i*.090, .432, -.10+j*.10), saucer=False, yaw=(i*70+j*40) % 360, full=None, s=.95)
    p.grime(q(0, .11, .1), .2, .5)
    p.drip(q(.1, .30, .17), .04, .02, .4)


def bakery(p):
    """cover 2.0 x .9 x .57: a case of curved glass over drawers of oak; bread by kinds, on trays and in baskets."""
    w, h, d = 2., .9, .57
    p.box((0, .02, 0), (w-.06, .04, d-.08), 'lacquer', DARK, 0)
    p.box((0, .24, 0), (w, .40, d-.02), 'oak', OAK, .004, along='x')
    drawers(p, (0, .24, d/2-.008), (w-.02, .38), 1, 4, 'oak', 'b59a7a')
    p.box((0, .449, 0), (w+.004, .020, d+.004), 'steel', STEEL, .003)
    bow = flow([(-d/2+.02, .0), (d/2-.02, .0), (d/2-.025, .16), (d/2-.08, .33), (d/2-.17, .415), (-d/2+.02, .425)], 1)
    for x in (-w/2+.010, 0, w/2-.010):
        front = [(x, .46, d/2-.02), (x, .62, d/2-.025), (x, .79, d/2-.08), (x, .872, d/2-.17), (x, .882, -d/2+.03), (x, .46, -d/2+.03)]
        p.pipe(front, .008, 'steel', STEEL, bend=.10)
    slat(p, (-w/2, h-.010, -.055), (w/2, h-.010, -.055), d-.16, .020, tint=OAK, r=.004)
    for y, z, deep in ((.466, .0, d-.10), (.672, -.055, d-.23)):
        p.box((0, y, z), (w-.04, .008, deep), 'steel', STEEL, .001)
        p.box((0, y+.010, z+deep/2-.004), (w-.04, .024, .004), 'steel', STEEL, .001)
        for k in range(4):
            x = -.735+k*.49
            if (k+(y > .5)) % 2:
                basket(p, (x, y+.004, z), .43, deep*.82, .055)
            else:
                p.box((x, y+.010, z), (.44, .010, deep*.86), 'oak', 'a58a6c', .003, along='x')
                p.box((x, y+.0156, z), (.40, .001, deep*.76), 'paper', 'e6dfcd', 0)
            for i in range((4, 4, 2)[p.detail]):
                for j in range(2 if y < .5 else 1):
                    c = (x-.145+i*.097*(1 if p.detail < 2 else 2.5), y+.018, z+(-.09+j*.19 if y < .5 else 0))
                    tint = ('b87935', 'a5632a', 'c98d4a', '8d5426')[(i+j+k) % 4]
                    kind = (k+(y > .5)*2) % 4
                    if kind == 0:
                        croissant(p, c, 80+(i*17+j*31) % 25, 1.05, tint)
                    elif kind == 1:
                        loaf(p, c, (i*40) % 90, .72, tint, 0)
                    elif kind == 2:
                        loaf(p, c, 90+(i*9) % 14-7, .82, tint, 1)
                    else:
                        loaf(p, c, 0, .85, tint, 2)
            p.box((x, y+.030, z+deep/2+.003), (.10, .045, .003), 'paper', '1f2224', 0, turn(x=-12))
            p.box((x, y+.030, z+deep/2+.0055), (.07, .006, .001), 'paper', 'eeece4', 0, turn(x=-12))
    p.box((0, h-.026, .10), (w-.06, .008, .012), 'glow', 'fff0d6', 0, glow=1.4)
    for k in range(5):                                 # bags and tongs on top
        p.box((-.75, h+.004+k*.006, -.05), (.17, .005, .26), 'paper', 'c7a268', .001, turn(y=k*3-6))
    p.pipe([(-.46, h+.010, .04), (-.46, h+.014, -.12), (-.455, h+.030, -.135), (-.45, h+.014, -.12), (-.44, h+.010, .04)], .003, 'chrome', STEEL, bend=.01)
    vase(p, (.72, h, -.05), 2, .9)
    p.grime((0, .47, .1), .8, .25)


def basket(p, at, w, d, h):
    """Woven: rods upright and bands that go in and out of them."""
    at = Vector(at)
    n = steps(p, 34, 16, 0)
    p.box(at+Y*.006, (w-.02, .010, d-.02), 'weave', 'a5825a', 0)
    if not n:
        return p.box(at+Y*h/2, (w, h, d), 'weave', 'a5825a', 0)
    ring = rr(w-.012, d-.012, .03, 3)
    for j in range(steps(p, 5, 2)):
        y = .010+(h-.014)*(j+.5)/steps(p, 5, 2)
        pts = []
        for i, (x, z) in enumerate(ring+[ring[0]]):
            pts.append(at+Vector((x, y+.002*(-1)**(i+j), z)))
        p.pipe(pts, (h/steps(p, 5, 2))*.52, 'weave', ('a5825a', '94724c')[j % 2], bend=-1, caps=False)
    p.pipe([at+Vector((x, h, z)) for x, z in ring+[ring[0]]], .0075, 'weave', '8d6d49', bend=-1, caps=False)


# ----------------------------------------------------------------- the lobbies --
def sofa(p):
    """cover 2.2 x .81 x .95: two seats, stuffed, piped at their seams, on a frame of tube."""
    p.size = 1024
    w, h, d, c, deep = 2.2, .81, .95, '3f7f8a', '356d77'
    for x in (-w/2+.12, w/2-.12):
        p.pipe([(x, .13, -d/2+.10), (x, .010, -d/2+.10), (x, .010, d/2-.10), (x, .13, d/2-.10)], .012, 'lacquer', DARK, bend=.03)
    rbox(p, (0, .195, -.01), (w-.06, .13, d-.06), 'weave', deep, .03, .012)
    for s in (-1, 1):
        cushion(p, (s*(w/2-.085), .40, .0), (.17, .43, d-.02), IDENT, 'weave', c, .16, 9)
        p.seam((s*(w/2-.085), .616, -d/2+.05), (s*(w/2-.085), .616, d/2-.05), .004, .002)
        cushion(p, (s*.468, .355, .075), (.925, .19, d-.20), IDENT, 'weave', c, .13, 11, welt=deep, sag=.012)
        cushion(p, (s*.468, .615, -d/2+.215), (.915, .42, .20), turn(x=-11), 'weave', c, .20, 11, welt=None, sag=0)
        p.wrinkle((s*.468, .45, .1), .30, .006)
        p.wrinkle((s*.468, .62, -d/2+.31), .26, .005, (1, 0, 0), (0, 1, 0))
        p.seam((s*.468, .43, -d/2+.32), (s*.468, .79, -d/2+.255), .004, .002)
    rbox(p, (0, .47, -d/2+.075), (w-.20, .64, .13), 'weave', deep, .05, .02, axis='x')
    cushion(p, (-.72, .60, .06), (.42, .40, .15), turn(x=-24, y=8), 'weave', 'd0a02c', .38, 9, welt='a87f1c')
    cushion(p, (.80, .59, .05), (.38, .36, .14), turn(x=-27, y=-12), 'weave', 'd8cdb4', .38, 9)
    # A blanket left over one arm.
    def blanket(u, v):
        x, a = (u-.5)*.30, (v-.5)*2
        k = max(-1, min(1, a*2.1))
        side = max(0, abs(a)-.40)
        return (w/2-.085+math.sin(k*math.pi/2)*(.100+.006*math.sin(u*19)), .622+.012*math.cos(k*math.pi/2)-side*.40, .22+x+.012*math.sin(a*4+u*6))
    surface(p, blanket, steps(p, 14, 7, 2), steps(p, 22, 10, 6), 'weave', 'b4543c', .009)
    p.grime((0, .15, d/2-.05), .8, .4)


def seats(p):
    """cover 2.2 x .81 x .95: a beam with two rows to wait on, back to back; cast feet, arms, pads with their seam."""
    w, blue = 2.2, '2a6f9e'
    section(p, (-w/2+.05, .33, 0), (w/2-.05, .33, 0), 'box', .08, .06, .004, 'lacquer', '4a5256')
    for x in (-w/2+.05, w/2-.05):
        p.box((x, .33, 0), (.006, .064, .084), 'plastic', DARK, .001)
    for x in (-.86, .86):
        foot_ = flow([(-.43, .012), (-.40, .035), (-.12, .060), (-.05, .12), (-.045, .30), (.045, .30), (.05, .12), (.12, .060), (.40, .035), (.43, .012), (.40, .006), (0, .022), (-.40, .006)], steps(p, 4, 2, 1))
        p.outline(foot_, .052, (x, 0, 0), turn(y=90), 'aluminium', 'aeb4b7', .008)
        for z in (-.39, .39):
            p.lathe((x, 0, z), Y, [(0, .022), (.012, .022)], 'rubber', RUBBER)
    for s in (-1, 1):
        for i in range(4):
            x = -.81+i*.54
            p.outline([(-.02, -.02), (.02, -.02), (.05, .03), (.31, .036), (.31, .046), (.03, .046), (-.02, .02)], .040, (x, .355, s*.03), turn(y=-90 if s > 0 else 90), 'lacquer', '3b4347', .003)
            cushion(p, (x, .425, s*.265), (.490, .075, .42), turn(x=s*3), 'vinyl', blue, .10, 8, sag=.010)
            rbox(p, (x, .394, s*.265), (.47, .012, .40), 'plastic', '22282b', .05, .003, turn(x=s*3))
            cushion(p, (x, .630, s*.085), (.490, .36, .07), turn(x=s*-9), 'vinyl', blue, .10, 8)
            rbox(p, (x, .630, s*.056), (.47, .34, .012), 'plastic', '22282b', .05, .003, turn(x=s*-9), 'z')
            for k in (-1, 1):
                p.seam((x+k*.12, .465, s*.10), (x+k*.12, .465, s*.44), .004, .002)
                p.seam((x+k*.12, .47, s*.14), (x+k*.12, .79, s*.09), .004, .002)
            p.wrinkle((x, .46, s*.27), .14, .003)
        for i in range(5):
            x = -1.08+i*.54
            arm = flow([(.04, .30), (.075, .32), (.09, .50), (.13, .548), (.42, .552), (.43, .566), (.41, .576), (.10, .574), (.055, .52)], steps(p, 3, 2, 1))
            p.outline(arm, .034, (x, 0, 0), turn(y=-90 if s > 0 else 90), 'aluminium', 'aeb4b7', .006)
            rbox(p, (x, .582, s*.27), (.044, .012, .28), 'plastic', '22282b', .02, .004)


def reception(p):
    """cover 2.1 x 1.05 x .33, on the long side: the desk of the clinic, its ledge of oak, what they work with behind."""
    w, h, d = 2.1, 1.05, .33
    p.box((0, .05, 0), (w-.06, .10, d-.06), 'lacquer', '20303a', .002)
    p.box((0, .555, -.005), (w, .91, d-.01), 'lacquer', 'cdd2d2', .006)
    for k in range(1, 3):
        x = -w/2+k*w/3
        p.box((x, .555, d/2-.0006), (.005, .90, .002), 'lacquer', '3a4448', 0)
    slat(p, (-w/2-.012, h-.022, .006), (w/2+.012, h-.022, .006), d+.02, .044, tint='b8a184', r=.008)
    p.box((0, .29, d/2+.003), (w-.004, .36, .010), 'lacquer', '1560a0', .002)
    p.box((0, .478, d/2+.0045), (w-.004, .014, .010), 'glow', 'dff0ff', 0, glow=1.4)
    p.box((0, .105, d/2-.006), (w-.05, .010, .006), 'glow', 'dff0ff', 0, glow=.8)
    p.picture('panel_desk', (0, .74, d/2+.0012), (.92, .262))
    drawers(p, (-.52, .40, -d/2-.004), (.90, .52), 3, 2, 'lacquer', 'cdd2d2', face=-1)
    p.box((.52, .40, -d/2-.001), (.90, .54, .004), 'lacquer', '1b2226', 0)
    t = turn(y=180)
    for x in (-.55, .5):
        monitor(p, (x, h, .02), 'desktop0' if x < 0 else 'desktop1', t, .50, .30, .7)
        keyboard(p, (x, h, -.095), t, .36)
        mouse(p, (x-.23, h, -.09), t)
    rbox(p, (-.02, h+.030, .05), (.20, .055, .17), 'plastic', 'd0d4d4', .02, .006, turn(x=8))       # telephone
    p.picture('keypad', (-.055, h+.063, .045), (.075, .075), turn(x=8) @ turn(x=-90))
    cushion(p, (.055, h+.075, .05), (.046, .042, .19), turn(x=8), 'plastic', '2b3134', .25, 6)
    curve(p, [(.06, h+.04, -.05), (.10, h+.012, -.08), (.12, h+.01, 0), (.09, h+.02, .06)], .003, 'rubber', '1e2022')
    papers(p, (.18, h, -.01), turn(y=8), 4, .13, .19)
    rbox(p, (.93, h+.055, .02), (.09, .11, .09), 'plastic', 'd9dede', .015, .005)                   # the gel
    p.lathe((.93, h+.11, .02), Y, [(0, .016), (.012, .016), (.016, .006), (.04, .006), (.042, .012), (.050, .012), (.050, .0006)], 'plastic', '2f7f9a', caps=False)
    vase(p, (-.95, h, .03), 1, .8, 'd8d2c2')
    plants.shrub(p, (-.95, h+.09, .03), .11, .20, 5, 130, .05, 'rubber', 1, 'e2f0cc', .3)
    p.grime((0, .12, d/2), .8, .4)


# ------------------------------------------------------------------ the clinic --
def bed(p):
    """cover 1.71 x .57 x 1.14, a stretcher on its wheels, across, and a trolley at each side."""
    w, d_, blue = 1.71, .74, '2f7f9a'
    for x in (-.62, .62):
        for z in (-.27, .27):
            caster(p, (x, .155, z), .065, 15*x+30*z)
            p.cyl((x, .20, z), Y, .018, .09, 'chrome', 'c8ccce', bevel=.002)
        p.pipe([(x, .185, -.30), (x, .185, .30)], .010, 'lacquer', 'b2261d')
    rbox(p, (0, .235, 0), (1.42, .05, .60), 'plastic', 'c3cacc', .06, .008)
    p.box((.30, .285, 0), (.60, .045, .40), 'weave', '51626b', .006)                       # a folded blanket
    p.box((.30, .322, 0), (.58, .030, .385), 'weave', '7f8f94', .006)
    for s in (-1, 1):                                  # the scissors that lift it
        p.beam((-.52, .262, s*.20), (.42, .392, s*.20), .018, .035, 'lacquer', 'b9c0c2', .003)
        p.beam((.52, .262, s*.23), (-.42, .392, s*.23), .018, .035, 'lacquer', 'b9c0c2', .003)
    p.lathe((-.30, .262, 0), Vector((.8, .28, 0)), [(0, .020), (.26, .020), (.262, .010), (.50, .010)], 'steel', STEEL)
    for s in (-1, 1):
        section(p, (-w/2+.05, .405, s*(d_/2-.03)), (w/2-.05, .405, s*(d_/2-.03)), 'box', .03, .045, .003, 'steel', STEEL)
    for x in (-w/2+.05, 0, w/2-.05):
        section(p, (x, .405, -d_/2+.045), (x, .405, d_/2-.045), 'box', .03, .045, .003, 'steel', STEEL)
    cushion(p, (.245, .478, 0), (1.20, .10, d_-.05), IDENT, 'vinyl', blue, .07, 11, sag=.006)
    cushion(p, (-.605, .525, 0), (.52, .10, d_-.05), turn(z=-11), 'vinyl', blue, .07, 9)
    cushion(p, (-.64, .605, .0), (.34, .11, .50), turn(z=-11), 'fabric', 'dfe1de', .34, 10)

    def sheet(u, v):                                   # drawn up, and hanging over the side
        x, a = -.06+u*.86, (v-.5)*2
        k = max(-1., min(1., a*1.42))
        over = max(0, abs(a)-.70)/.30
        return (x+.006*math.sin(a*7), .534+.010*math.sin(u*9+a*2)*(1-over)-over*.15+.012*(1-abs(k)), math.copysign(1, a)*(abs(k)*(d_/2-.012)+over*(.018+.010*math.sin(u*23))) if a else 0)
    surface(p, sheet, steps(p, 30, 12, 4), steps(p, 22, 10, 6), 'fabric', 'd3dcdc', .006)
    surface(p, lambda u, v: (-.10+.10*u, .552+.006*math.sin(u*3)-.0, (v-.5)*(d_-.03)), 2, steps(p, 10, 5, 2), 'fabric', 'e4e6e2', .010)
    for s in (-1, 1):
        z = s*.405
        p.pipe([(-.38, .42, z), (-.38, .585, z), (.48, .585, z), (.48, .42, z)], .0115, 'chrome', 'c8ccce', bend=.05)
        for x in (-.16, .05, .26):
            p.cyl((x, .50, z), Y, .006, .16, 'chrome', 'c8ccce', bevel=0)
        for x in (-.38, .48):
            rbox(p, (x, .425, s*.385), (.05, .05, .05), 'plastic', '2b3134', .01, .003)
    for s in (-1, 1):                                  # the trolleys
        z = s*.505
        for x in (.18, .62):
            for q in (-.045, .045):
                caster(p, (x, .072, z+q), .030, 40)
        rbox(p, (.40, .305, z), (.50, .46, .13), 'lacquer', 'cfd5d6', .015, .004)
        t = turn(y=0 if s > 0 else 180)
        for k in range(3):
            y = .165+k*.14
            rbox(p, (.40, y, z+s*.067), (.47, .128, .010), 'lacquer', ('dfe3e2', '2f7f9a', 'dfe3e2')[k], .008, .002, axis='z')
            handle(p, (.40, y+.030, z+s*.072), t @ turn(z=90), .12, .020, .004)
        rbox(p, (.40, .545, z), (.53, .022, .148), 'steel', STEEL, .02, .004)
        p.box((.30, .562, z), (.18, .012, .10), 'steel', 'a4abae', .003)
        for k in range(3):
            bottle(p, (.46+k*.055, .556, z), ('7a4a1e', 'd9dede', '2f7f9a')[k], .10+.02*(k == 1), .018, 'e9e6dc')


def medicine(p):
    """cover 1.43 x .9 x .43: glass doors above drawers, everything labelled; on top the pump and boxes of gloves."""
    w, h, d, white = 1.43, .9, .43, 'cbd2d2'
    p.box((0, .045, 0), (w-.05, .09, d-.06), 'lacquer', '39454b', 0)
    panel(p, (0, .485, d/2-.012), (w, .79), .022, 'lacquer', white, [(w/4, 0, w/2-.05, .72, .004)], IDENT, .004, .002)
    for a, s in (((-w/2+.009, .485, -.01), (.018, .79, d-.02)), ((w/2-.009, .485, -.01), (.018, .79, d-.02)), ((0, .485, -.01), (.018, .79, d-.03)),
                 ((0, .099, -.01), (w, .018, d-.02)), ((0, .871, -.01), (w, .018, d-.02)), ((0, .485, -d/2+.006), (w, .79, .010))):
        p.box(a, s, 'lacquer', white, .002)
    drawers(p, (-w/4, .485, d/2+.004), (w/2-.03, .75), 5, 1, 'lacquer', 'd8dddd')
    drawers(p, (0, .485, -d/2-.004), (w-.04, .75), 1, 4, 'lacquer', 'd8dddd', face=-1)
    for k in range(5):
        p.box((-w/4+.19, .485+(k-2)*.15+.035, d/2+.0128), (.10, .030, .002), 'paper', ('2f7f9a', 'b2261d', '3f8f5a', 'd9a92b', '51626b')[k], 0)
    x0 = w/4
    for y in (.108, .36, .61):                          # what is behind the glass
        if y > .2:
            p.box((x0, y-.005, -.01), (w/2-.05, .008, d-.07), 'gloss', 'a9b6b4', .001)
        for k in range(5):
            x = x0-.26+k*.13
            if (k+int(y*10)) % 3 == 0:
                product(p, (x, y, .05), (.11, .045, .11), IDENT, k, 3)
            elif (k+int(y*10)) % 3 == 1:
                for j in range(2):
                    bottle(p, (x-.024+j*.05, y, .08), ('7a4a1e', 'd9dede', '2c5a78')[(k+j) % 3], .15, .021, 'e9e6dc')
            else:
                p.box((x, y+.055, .04), (.11, .11, .16), 'plastic', 'b9c8cc', .006)
                p.picture('box_care', (x, y+.055, .1206), (.10, .092))
    for s in (-1, 1):
        x = x0+s*.167
        for a, b, l, r in ((0, .355, .32, 0), (0, -.355, .32, 0), (.155, 0, .70, 90), (-.155, 0, .70, 90)):
            section(p, Vector((x+a, .485+b, d/2+.006))-turn(z=r) @ X*l/2, Vector((x+a, .485+b, d/2+.006))+turn(z=r) @ X*l/2, 'box', .012, .024, .001, 'aluminium', 'b9bfc2')
        handle(p, (x-s*.125, .485, d/2+.012), IDENT, .12, .022, .0045)
    p.box((0, h-.011, 0), (w+.012, .022, d+.012), 'steel', STEEL, .005)
    for k in range(3):                                  # gloves, a tissue coming out of each
        x = -.60+k*.17
        p.box((x, h+.05, -.06), (.15, .10, .12), 'paper', ('2f7f9a', 'dfe3e2', '3f8f5a')[k], .002)
        p.picture('box_care', (x, h+.05, .0008), (.10, .09))
        p.box((x, h+.1005, -.06), (.08, .001, .035), 'plastic', '15181a', 0)
        cushion(p, (x, h+.108, -.06), (.05, .035, .025), turn(z=20, y=k*40), 'fabric', 'b9d2e0', .3, 5)
    kidney = [(math.cos(a)*(.085+.02*math.cos(2*a)), math.sin(a)*.05+.02*math.cos(a)**2) for a in [k*TAU/28 for k in range(28)]]
    p.outline(kidney, .030, (-.12, h+.016, .06), turn(x=-90), 'steel', STEEL, .003)
    rbox(p, (.38, h+.115, -.02), (.28, .21, .20), 'plastic', 'c9cfcf', .03, .008, axis='z')
    p.box((.38, h+.125, .081), (.24, .15, .006), 'plastic', '22282b', .003)
    p.picture('panel_heart', (.38, h+.133, .0846), (.19, .127), glow=.9)
    for k in range(4):
        p.lathe((.30+k*.053, h+.058, .084), Z, [(0, .010), (.006, .009), (.007, .0006)], 'plastic', ('58a06a', 'c9cfcf', 'c9cfcf', 'b2261d')[k], 14, caps=False)
    p.pipe([(.28, h+.215, -.02), (.28, h+.255, -.02), (.48, h+.255, -.02), (.48, h+.215, -.02)], .008, 'plastic', '39454b', bend=.02)
    curve(p, [(.52, h+.07, .03), (.60, h+.05, .06), (.64, h+.006, .10), (.55, h+.006, .16), (.45, h+.006, .15)], .004, 'rubber', '3f6f8a')


def desk(p):
    """cover 1.43 x .81 x .67: top on its frame, drawers on wheels, screen on an arm, what is being written."""
    w, h, d = 1.43, .81, .67
    top = h-.08
    slat(p, (-w/2, top-.0125, 0), (w/2, top-.0125, 0), d, .025, 'lacquer', 'cdcfcb', r=.003)
    p.box((0, top-.0125, d/2+.0004), (w-.004, .021, .002), 'oak', 'b8a184', 0, along='x')
    for x in (-w/2+.05, w/2-.05):
        section(p, (x, .022, -d/2+.05), (x, .022, d/2-.05), 'box', .05, .03, .002, 'lacquer', '4a5256')
        section(p, (x, .037, 0), (x, top-.055, 0), 'box', .05, .08, .002, 'lacquer', '4a5256', Z)
        section(p, (x, top-.040, -d/2+.06), (x, top-.040, d/2-.06), 'box', .05, .03, .002, 'lacquer', '4a5256')
        for z in (-d/2+.07, d/2-.07):
            p.lathe((x, 0, z), Y, [(0, .020), (.008, .020)], 'rubber', RUBBER)
    section(p, (-w/2+.075, top-.045, -.10), (w/2-.075, top-.045, -.10), 'box', .04, .03, .002, 'lacquer', '4a5256')
    rbox(p, (0, top*.60, -d/2+.05), (w-.16, .36, .016), 'lacquer', '9aa6aa', .02, .002, axis='z')
    p.box((-.2, top-.085, -d/2+.12), (.8, .05, .10), 'galvanised', 'a4abae', .002)       # the tray of its cables
    rbox(p, (w/2-.31, .355, .02), (.38, .56, .52), 'lacquer', 'b3babb', .012, .003)
    drawers(p, (w/2-.31, .355, .283), (.375, .55), 3, 1, 'lacquer', 'b3babb')
    lock(p, (w/2-.17, .60, .294), IDENT, .008)
    for x in (w/2-.45, w/2-.17):
        for z in (-.19, .23):
            caster(p, (x, .075, z), .030, 30)
    p.lathe((-.12, top, -.27), Y, [(0, .035), (.006, .035), (.010, .018), (.20, .016), (.205, .001)], 'aluminium', '8d9498', caps=False)
    p.pipe([(-.12, top+.19, -.27), (-.12, top+.19, -.17)], .012, 'aluminium', '8d9498')
    monitor(p, (-.12, top-.05+.0, -.14), 'desktop0', IDENT, .58, .345, .8, stand=False)
    keyboard(p, (-.12, top, .13), turn(y=2))
    p.box((.19, top+.001, .13), (.20, .003, .17), 'rubber', '2b3134', 0)
    mouse(p, (.19, top+.003, .13), turn(y=-8))
    papers(p, (.45, top, .09), turn(y=9), 6)
    p.pipe([(.40, top+.022, .02), (.50, top+.022, .15)], .0038, 'plastic', '1f4e8f')
    cup(p, (.58, top, -.17), '2f7f9a', False, 40)
    vase(p, (.36, top, -.22), 2, .42, '2b3134')
    for k in range(4):
        a = k*1.7
        p.pipe([(.36+math.cos(a)*.006, top+.03, -.22+math.sin(a)*.006), (.36+math.cos(a)*.018, top+.19+.01*k, -.22+math.sin(a)*.018)], .0035, 'plastic', ('b2261d', 'd9a92b', '1f4e8f', '2b3134')[k])
    for k in range(3):                                  # trays
        y = top+.004+k*.065
        panel(p, (-.56, y, -.13), (.25, .33), .004, 'plastic', '39454b', [(0, .10, .10, .02)], turn(x=-90), .01, 0)
        for s in (-1, 1):
            p.box((-.56+s*.123, y+.018, -.13), (.004, .034, .33), 'plastic', '39454b', 0)
        papers(p, (-.56, y+.003, -.13), IDENT, 3)
    curve(p, [(-.12, top+.08, -.18), (-.10, top+.04, -.25), (-.08, top-.05, -.30), (-.02, top-.06, -.24)], .004, 'rubber', '1e2022')


def folding(p):
    """A screen of three leaves: cloth gathered between two rods, frame of tube, wheels."""
    for i, a in enumerate((18, -18, 18)):
        c = Vector(((i-1)*.605, 0, 0))
        r = turn(y=a)
        q = lambda x, y, z=0., c=c, r=r: c+r @ Vector((x, y, z))
        p.pipe([q(-.292, .075), q(-.292, 1.70), q(.292, 1.70), q(.292, .075)], .0125, 'chrome', 'c8ccce', bend=.06)
        p.cyl(q(0, .17), r @ X, .010, .575, 'chrome', 'c8ccce', bevel=0)
        for y in (.245, 1.625):
            p.cyl(q(0, y), r @ X, .0055, .575, 'chrome', 'c8ccce', bevel=0)

        def cloth(u, v, q=q, i=i):
            wave = math.sin(u*TAU*8+i)*(.016-.009*abs(math.sin(math.pi*v)))+.004*math.sin(u*TAU*3+v*4)
            return q((u-.5)*.545, 1.655-v*1.44, wave)
        surface(p, cloth, steps(p, 64, 26, 9), steps(p, 8, 4, 1), 'fabric', '9fc3c8', .0025)
        for s in (-1, 1):
            caster(p, q(s*.292, .078), .032, a+30*s)
    for x in (-.31, .31):
        for y in (.45, 1.35):
            p.lathe((x, y, .052 if x < 0 else -.052), Y, [(-.02, .017), (.02, .017)], 'plastic', 'c9cfcf')


def drip(p):
    """A stand on five wheels: base of cast metal, pole in two lengths, hooks, bag, chamber, pump."""
    for i in range(5):
        a = i*TAU/5+.3
        e = Vector((math.cos(a), 0, math.sin(a)))
        p.pipe([Y*.105, e*.12+Y*.102, e*.265+Y*.078], .013, 'aluminium', 'b4babd', bend=.06, thin=.8)
        caster(p, e*.268+Y*.072, .028, math.degrees(-a)+70)
    p.lathe((0, .075, 0), Y, [(0, .040), (.04, .046), (.06, .030), (.10, .019)], 'aluminium', 'b4babd', caps=False)
    p.cyl((0, .62, 0), Y, .0145, 1.02, 'chrome', 'c8ccce', bevel=0)
    p.lathe((0, 1.09, 0), Y, [(0, .015), (.004, .021), (.05, .021), (.056, .012)], 'plastic', '2b3134', caps=False)
    p.pipe([(.018, 1.115, 0), (.045, 1.115, 0)], .004, 'chrome', 'c8ccce')
    p.lathe((.045, 1.115, 0), X, [(0, .014), (.012, .014)], 'plastic', '2b3134', 12)
    p.cyl((0, 1.52, 0), Y, .0095, .80, 'chrome', 'c8ccce', bevel=0)
    for k in range(4):
        t = turn(y=k*90+20)
        p.pipe([Y*1.915, t @ Vector((.075, 1.925, 0)), t @ Vector((.125, 1.905, 0)), t @ Vector((.142, 1.925, 0)), t @ Vector((.138, 1.955, 0))], .0042, 'chrome', 'c8ccce', bend=.02)
    t = turn(y=20)
    q = lambda x, y, z: t @ Vector((x, y, z))
    cushion(p, q(.127, 1.755, 0), (.105, .20, .034), t, 'black_glass', 'cfdcdc', .22, 8)
    p.box(q(.127, 1.858, 0), (.09, .025, .003), 'plastic', 'dfeaea', .001, t)
    p.picture('box_care', q(.127, 1.752, .0182), (.075, .069), t)
    p.lathe(q(.127, 1.655, 0), -Y, [(0, .005), (.02, .005), (.022, .010), (.075, .010), (.085, .004)], 'black_glass', 'cfdcdc', 16)
    curve(p, [q(.127, 1.57, 0), q(.135, 1.45, .02), q(.11, 1.34, .05), Vector((.03, 1.285, .085))], .0024, 'plastic', 'cfdcdc')
    rbox(p, (0, 1.19, .062), (.15, .21, .10), 'plastic', 'c3cbcd', .02, .006)
    p.box((0, 1.20, .1125), (.125, .15, .004), 'plastic', '22282b', .001)
    p.picture('panel_heart', (0, 1.225, .1149), (.105, .070), glow=.9)
    for k in range(3):
        p.box((-.035+k*.035, 1.150, .1155), (.024, .016, .004), 'plastic', ('58a06a', 'c9cfcf', 'b2261d')[k], .002)
    curve(p, [(.03, 1.085, .07), (.08, .98, .10), (.10, .82, .10), (.03, .74, .04), (.02, .70, .018)], .0024, 'plastic', 'cfdcdc')
    curve(p, [(-.03, 1.085, .04), (-.05, .9, .04), (-.02, .5, .022), (-.02, .2, .022)], .004, 'rubber', '1e2022')


# ------------------------------------------------------------------- the homes --
def floor_table(p):
    """cover 1.71 x .57 x 1.14: a low table of walnut with its tea, and four cushions on the floor."""
    for k in range(4):
        z = -.39+(k+.5)*.195
        slat(p, (-.525, .333, z), (.525, .333, z), .194, .028, tint=('6b5140', '654c3b', '725745', '685040')[k], r=.004)
    p.outline(rr(1.07, .80, .03, 4), .010, (0, .315, 0), turn(x=90), 'oak', '5d4636', .003)
    for s in (-1, 1):
        slat(p, (-.42, .285, s*.30), (.42, .285, s*.30), .022, .055, tint='5d4636')
        slat(p, (s*.42, .285, -.29), (s*.42, .285, .29), .022, .055, tint='5d4636')
        for z in (-.30, .30):                          # legs curved like those of a tiger, as they say
            leg = flow([(-.03, .31), (.035, .31), (.045, .24), (.022, .12), (.030, .03), (.055, .0), (.0, .0), (-.010, .10), (-.030, .20)], steps(p, 4, 2, 1))
            p.outline(leg, .048, (s*.44, 0, z), turn(y=0 if s > 0 else 180), 'oak', '5d4636', .006)
    for x, z, c, a in ((-.665, .02, 'b4543c', 4), (.665, .04, '51604a', -3), (.06, .455, 'c7a268', 2), (-.1, -.455, '3f5f74', -4)):
        t = turn(y=a)
        size = (.36, .085, .40) if abs(x) > .5 else (.44, .085, .22)
        cushion(p, (x, .046, z), size, t, 'weave', c, .15, 9, welt='d8cdb4')
        p.lathe((x, .083, z), Y, [(-.002, .012), (.002, .010), (.003, .0006)], 'weave', 'd8cdb4', 12, caps=False)
        p.wrinkle((x, .087, z), .14, .003)
    y = .347
    p.box((0, y+.006, 0), (.44, .012, .30), 'oak', '8a6a4c', .004, along='x')
    for s in (-1, 1):
        p.box((0, y+.016, s*.146), (.44, .014, .008), 'oak', '8a6a4c', .002, along='x')
        p.box((s*.216, y+.016, 0), (.008, .014, .284), 'oak', '8a6a4c', .002, along='z')
    pot_ = [(0, .042), (.004, .048), (.02, .066), (.05, .078), (.08, .070), (.098, .046), (.100, .040)]
    p.lathe((-.06, y+.012, .02), Y, pot_, 'ceramic', '39423f', 40, caps=False)
    p.lathe((-.06, y+.110, .02), Y, [(0, .043), (.006, .040), (.016, .020), (.020, .008), (.026, .011), (.034, .009), (.036, .0006)], 'ceramic', '39423f', 40, caps=False)
    p.pipe([(-.125, y+.05, .02), (-.17, y+.075, .02), (-.19, y+.115, .02)], .012, 'ceramic', '39423f', thin=.6)
    p.pipe([(.0, y+.09, .02), (.045, y+.10, .02), (.05, y+.05, .02), (.012, y+.035, .02)], .0055, 'ceramic', '39423f', bend=.02)
    for x, z in ((.12, -.08), (.13, .07), (-.36, .24), (.36, -.22)):
        t = y+(.012 if abs(x) < .2 else 0)
        p.lathe((x, t, z), Y, [(0, .018), (.006, .020), (.012, .030), (.045, .034), (.046, .0315), (.014, .027), (.012, .0006)], 'ceramic', 'c9c4b4', 32, caps=False)
        p.lathe((x, t, z), Y, [(.036, .0315), (.0365, .0006)], 'gloss', '8f8a3a', 20, caps=False)
    closed_book(p, (.33, y, .16), (.15, .02, .21), turn(y=22), '1f4e5f')


def sideboard(p):
    """cover 1.43 x .9 x .43: with a television, its cable, a lamp of paper, what gathers on it."""
    w, d = 1.43, .43
    p.box((0, .27, -.005), (w-.036, .30, d-.03), 'oak', 'a58a6c', .002, along='x')
    for y in (.108, .428):
        slat(p, (-w/2, y, 0), (w/2, y, 0), d, .022, tint=OAK)
    for s in (-1, 1):
        p.box((s*(w/2-.010), .268, 0), (.020, .30, d-.006), 'oak', OAK, .002, along='y')
        for z in (-.13, .13):
            p.lathe((s*(w/2-.13), .098, z), Vector((s*.12, -1, z*.4)), [(0, .017), (.09, .011), (.098, .010)], 'oak', WALNUT)
    drawers(p, (-.33, .268, d/2-.004), (.70, .29), 2, 2, 'oak', 'b59a7a', 'chrome')
    n = steps(p, 22, 11, 0)
    p.box((.36, .268, d/2-.012), (.66, .286, .006), 'lacquer', '14171a', 0)
    for k in range(n):                                  # a shutter of slats
        p.box((.36-.325+(k+.5)*.65/n, .268, d/2-.003), (.65/n*.66, .284, .012), 'oak', ('b59a7a', 'ab8f70')[k % 2], .002, along='y')
    y = .439
    rbox(p, (-.12, y+.325, -.03), (1.0, .575, .016), 'plastic', '16181a', .006, .002, axis='z')
    rbox(p, (-.12, y+.26, -.046), (.62, .30, .030), 'plastic', '16181a', .03, .008, axis='z')
    p.box((-.12, y+.329, -.0215), (.985, .553, .002), 'gloss', '070809', 0)
    p.box((-.12, y+.042, -.0205), (.05, .004, .002), 'chrome', 'b9bdc0', 0)
    for s in (-1, 1):
        p.pipe([(-.12+s*.36, y+.045, -.03), (-.12+s*.36, y+.006, .085)], .007, 'aluminium', '3a3f42')
        p.pipe([(-.12+s*.36, y+.045, -.03), (-.12+s*.36, y+.006, -.135)], .007, 'aluminium', '3a3f42')
    p.lathe((.54, y, .0), Y, [(0, .05), (.006, .055), (.010, .012), (.03, .008), (.035, .06), (.09, .088), (.16, .092), (.22, .070), (.235, .035), (.232, .033)], 'glow', 'ffe8c4', 36, glow=.35, caps=False)
    for k in range(7 if p.detail == 0 else 0):
        t = .05+k*.026
        p.lathe((.54, y+t, 0), Y, [(-.001, .086 if .07 < t < .19 else .074), (0, .0945 if .07 < t < .19 else .082), (.001, .086 if .07 < t < .19 else .074)], 'glow', 'e2c79c', 36, glow=.2, caps=False)
    closed_book(p, (.33, y, .10), (.15, .024, .20), turn(y=14), '7b2d26')
    closed_book(p, (.33, y+.024, .10), (.14, .018, .19), turn(y=4), 'd8cdb4')
    p.box((.12, y+.009, .13), (.045, .018, .17), 'plastic', '1b1e20', .005, turn(y=24))            # the remote
    for k in range(8 if p.detail == 0 else 0):
        p.box(Vector((.12, y+.0185, .13))+turn(y=24) @ Vector((-.010+(k % 2)*.02, 0, -.05+k//2*.026)), (.010, .002, .010), 'rubber', '6d7478', 0, turn(y=24))
    curve(p, [(-.12, y+.20, -.06), (-.05, y+.08, -.12), (.02, y+.008, -.16), (.10, y-.10, -d/2-.008), (.14, .05, -d/2-.01)], .004, 'rubber', '1e2022')


def kitchen(p):
    """cover 1.43 x .81 x .67: a sink cut into the stone, its tap, the plate, a pot, what is drying."""
    w, h, d = 1.43, .81, .67
    c = 'b9b3a4'
    p.box((0, .05, -.02), (w-.03, .1, d-.10), 'lacquer', '2f3538', 0)
    p.box((0, .43, -.02), (w, .66, d-.07), 'lacquer', c, .003)
    drawers(p, (-.36, .43, d/2-.050), (.69, .65), 1, 2, 'lacquer', c)
    drawers(p, (.36, .43, d/2-.050), (.69, .65), 3, 1, 'lacquer', c)
    panel(p, (0, h-.020, 0), (w, d), .040, 'stone', '5a5c5b', [(-.36, .0, .50, .38, .03)], turn(x=-90), .004, .003)
    # The basin: walls and floor of steel, its drain.
    for a, s in (((-.36, h-.10, -.19), (.50, .17, .003)), ((-.36, h-.10, .19), (.50, .17, .003)), ((-.61, h-.10, 0), (.003, .17, .38)), ((-.11, h-.10, 0), (.003, .17, .38)), ((-.36, h-.185, 0), (.50, .003, .38))):
        p.box(a, s, 'steel', STEEL, 0)
    p.lathe((-.36, h-.1835, 0), Y, [(0, .042), (.002, .040), (.0, .030), (-.004, .028), (-.004, .0006)], 'chrome', 'c8ccce', 28, caps=False)
    p.lathe((-.36, h, -.255), Y, [(0, .027), (.004, .027), (.010, .018), (.05, .017), (.052, .013)], 'chrome', 'c8ccce', caps=False)
    p.pipe([(-.36, h+.04, -.255), (-.36, h+.29, -.255), (-.36, h+.29, -.075), (-.36, h+.21, -.075)], .011, 'chrome', 'c8ccce', bend=.085)
    p.lathe((-.36, h+.21, -.075), -Y, [(0, .011), (.002, .014), (.028, .014), (.030, .010), (.030, .0006)], 'chrome', 'c8ccce', caps=False)
    p.pipe([(-.345, h+.032, -.255), (-.318, h+.036, -.255), (-.27, h+.062, -.245)], .0055, 'chrome', 'c8ccce')
    p.box((-.17, h+.05, -.27), (.055, .10, .035), 'plastic', '7fa6a0', .010)                           # soap
    cushion(p, (-.24, h+.014, -.265), (.09, .030, .055), turn(y=12), 'cork', 'd9a92b', .10, 4)
    # The plate, flush, and a pot of soup on it.
    p.box((.36, h+.002, .0), (.56, .005, .46), 'black_glass', '0c0e0f', .001)
    for x, z, r in ((.23, .09, .085), (.23, -.12, .065), (.49, -.02, .105)):
        p.lathe((x, h+.0046, z), Y, [(0, r), (.0004, r-.0005), (.0004, r-.003), (0, r-.0035)], 'gloss', '6d757a', 40, caps=False)
    p.lathe((.49, h+.005, -.02), Y, [(0, .088), (.004, .098), (.115, .102), (.118, .107), (.121, .104), (.118, .098), (.01, .094)], 'steel', 'b0b6b8', 44, caps=False)
    p.lathe((.49, h+.124, -.02), Y, [(0, .104), (.005, .102), (.018, .070), (.024, .012), (.040, .010), (.044, .018), (.056, .018), (.058, .0006)], 'steel', 'b0b6b8', 44, caps=False)
    for s in (-1, 1):
        p.pipe([(.49+s*.100, h+.095, -.05), (.49+s*.135, h+.098, -.045), (.49+s*.135, h+.098, .005), (.49+s*.100, h+.095, .01)], .0055, 'steel', 'b0b6b8', bend=.02)
    t = turn(y=-35)
    p.lathe((.23, h+.005, .09), Y, [(0, .060), (.004, .070), (.045, .098), (.047, .096), (.008, .066), (.006, .0006)], 'lacquer', '1f2224', 40, caps=False)
    p.pipe([Vector((.23, h+.045, .09))+t @ Vector((0, 0, .095)), Vector((.23, h+.060, .09))+t @ Vector((0, 0, .14)), Vector((.23, h+.068, .09))+t @ Vector((0, 0, .25))], .010, 'plastic', '1b1d1f', bend=.02)
    p.box((.04, h+.012, .14), (.20, .020, .30), 'oak', OAK, .004, turn(y=6), along='z')                 # the board and its knife
    p.outline([(-.09, -.012), (.05, -.012), (.085, .008), (.085, .012), (-.09, .012)], .0018, (.04, h+.0235, .13), turn(x=-90) @ turn(z=70), 'steel', 'c4c9cb', 0)
    bottle(p, (-.02, h, -.27), '3b4a2a', .26, .030, 'd8cdb4')
    bottle(p, (.05, h, -.265), '4a2413', .20, .026, 'b8593a')
    vase(p, (.13, h, -.27), 2, .5, 'c9c4b4')
    for k in range(4):
        a = k*1.6+.4
        p.pipe([(.13, h+.05, -.27), (.13+math.cos(a)*.03, h+.24, -.27+math.sin(a)*.025)], .004, 'oak', OAK)
    p.drip((.20, .75, d/2-.03), .03, .2, .3)
    p.grime((0, .12, d/2-.03), .6, .4)


# ------------------------------------------------------------------ the servers --
def rack(p):
    """.6 x 1.0 x 2.05: frame, mesh door with its handle, machines behind it with their bays, lights and patch cords."""
    p.size = 1024
    w, h, d = .6, 2.05, 1.
    c = '2f363b'
    for x in (-.24, .24):
        for z in (-.42, .42):
            foot(p, (x, 0, z), .05, .025)
    p.box((0, .075, 0), (w-.01, .05, d-.03), 'lacquer', c, .002)
    p.box((0, h-.030, 0), (w-.01, .06, d-.03), 'lacquer', c, .003)
    for s in (-1, 1):
        rbox(p, (s*(w/2-.006), h/2+.02, -.01), (.012, h-.10, d-.06), 'lacquer', '3a4349', .004, .002)
        for y in (.72, 1.38):
            p.seam((s*w/2, y, -d/2+.05), (s*w/2, y, d/2-.06), .005, .003)
        lock(p, (s*w/2, 1.30, .30), turn(y=90*s), .011)
        lock(p, (s*w/2, 1.30, -.32), turn(y=90*s), .011)
        for z in (d/2-.10, -d/2+.10):                    # the rails, square holes and all
            p.box((s*(.238), h/2+.02, z), (.022, h-.14, .020), 'galvanised', 'a4abae', 0)
        p.box((s*(w/2-.0355), 1.05, d/2-.055), (.006, 1.75, .006), 'glow', '46d6ff', 0, glow=1.6)
    p.box((0, h/2+.02, -d/2+.14), (.52, h-.16, .01), 'lacquer', '14171a', 0)
    face, y, k, r = d/2-.085, .125, 0, p.random
    plan = ('ups', 'store', 'store', 'node', 'node', 'gap', 'node', 'node', 'blade', 'node', 'net', 'net', 'gap', 'node', 'store', 'node', 'node', 'gap')
    while y < h-.14:
        kind = plan[k % len(plan)]
        k += 1
        u = {'ups': .133, 'store': .0889, 'node': .0445, 'gap': .0445, 'blade': .222, 'net': .0445}[kind]
        if y+u > h-.08:
            break
        m = y+u/2
        if kind == 'gap':
            p.box((0, m, face-.004), (.47, u-.002, .003), 'lacquer', '1b2024', .0005)
            y += u
            continue
        p.box((0, m, face-.25), (.445, u-.003, .50), 'lacquer', '22282c', .001)
        p.box((0, m, face), (.480, u-.002, .004), 'lacquer', ('22282c', '39424a', '2b3237')[k % 3], .001)
        for s in (-1, 1):
            p.box((s*.222, m, face+.008), (.014, u-.008, .014), 'plastic', '14171a', .003)
        if kind in ('store', 'blade', 'node') and p.detail < 2:
            n, rows = {'store': (4, 3), 'blade': (8, 1), 'node': (8, 1)}[kind]
            wide, tall = .40/n, (u-.008)/rows
            for i in range(n):
                for j in range(rows):
                    x, yy = -.200+(i+.5)*wide, y+.004+(j+.5)*tall
                    if kind == 'node' and i > 5:
                        continue
                    p.box((x, yy, face+.005), (wide-.0025, tall-.002, .008), 'lacquer', '171b1e', .001)
                    if p.detail == 0:
                        p.box((x+wide*.12, yy-tall*.0, face+.0095), (wide*.56, tall*.42 if kind != 'blade' else tall*.7, .0015), 'steel', '4d565b', 0)
                    p.box((x-wide*.36, yy+tall*.22, face+.0098), (.004, .0035, .0012), 'glow', '46d6ff' if (i*7+j*3+k) % 5 else 'ffb03a', 0, glow=4)
            if kind == 'node':
                p.box((.165, m, face+.003), (.05, u*.5, .003), 'lacquer', '0c0e0f', 0)
                p.box((.155, m, face+.0055), (.006, .004, .002), 'glow', '58e08a', 0, glow=5)
        elif kind == 'net':
            for i in range(24 if p.detail == 0 else 8 if p.detail == 1 else 0):
                n = 24 if p.detail == 0 else 8
                x = -.19+(i+.5)*.36/n
                p.box((x, m-.004, face+.003), (.36/n-.0025, .012, .003), 'plastic', '07090a', 0)
                if p.detail == 0:
                    p.box((x, m+.008, face+.003), (.004, .0025, .002), 'glow', '58e08a' if (i*5+k) % 4 else 'ffb03a', 0, glow=4)
                if i % 3 != 1:
                    a = Vector((x, m-.004, face+.004))
                    tint = ('2c6fa8', 'd9a92b', '2f7a4b', 'c9cdcb')[(i//3+k) % 4]
                    out = -1 if i < n/2 else 1
                    curve(p, [a, a+Vector((0, -.004, .030)), a+Vector((out*.02, -.030-.002*(i % 5), .040)), Vector((out*.214, m-.050-.004*(i % 6), face+.030)), Vector((out*.222, m-.14, face+.016))], .0026, 'rubber', tint, 4)
        elif kind == 'ups':
            louvre(p, (-.05, m, face+.006), (.30, u-.03), 7, 'lacquer', '22282c', IDENT, 35, .010, .006, '0c0e0f')
            p.picture('panel_machine', (.165, m+.01, face+.0028), (.075, .05), glow=1.)
        y += u
    # The door: a rim and a mesh of rods; the one behind is of sheet, with its vents.
    z = d/2-.008
    panel(p, (0, h/2+.012, z), (w-.008, h-.045), .024, 'lacquer', c, [(0, 0, w-.080, h-.15, .008)], IDENT, .006, .003)
    if p.detail < 2:
        grille(p, (0, h/2+.012, z), (w-.082, h-.152), IDENT, 40 if p.detail == 0 else 18, 9, .0016, 'lacquer', '1b2024', .002)
    swing(p, (w/2-.022, 1.12, z+.012), IDENT, .13)
    for y in (.30, 1.05, 1.80):
        hinge(p, (-w/2+.006, y, z+.013), Y, .07, .006)
    p.picture('label_server_', (0, h-.047, z+.0126), (.20, .050))
    for s in (-1, 1):
        rbox(p, (s*(w/4-.002), h/2+.012, -d/2+.018), (w/2-.012, h-.05, .022), 'lacquer', c, .005, .002, axis='z')
        louvre(p, (s*(w/4-.002), 1.55, -d/2+.004), (w/2-.09, .55), 13, 'lacquer', c, turn(y=180), 35, .012, .010, '0c0e0f')
        louvre(p, (s*(w/4-.002), .55, -d/2+.004), (w/2-.09, .55), 13, 'lacquer', c, turn(y=180), 35, .012, .010, '0c0e0f')
    swing(p, (.02, 1.07, -d/2+.005), turn(y=180), .12)
    for x in (-.15, .15):                                # brushes on the roof where the cables go in
        p.box((x, h+.001, -.25), (.20, .006, .10), 'rubber', '14171a', .001)


def console(p):
    """cover 2.2 x .81 x .95: where the night shift sits: three screens on a rail, keys, mugs, the notes of the day."""
    w, d, top = 2.2, .95, .70
    p.outline(rr(w, d, .06, steps(p, 5, 2)), .030, (0, top-.015, 0), turn(x=-90), 'lacquer', '4a545c', .004)
    p.outline(rr(w-.004, d-.004, .058, steps(p, 5, 2)), .008, (0, top-.034, 0), turn(x=-90), 'rubber', '1b1e20', 0)
    for x in (-w/2+.10, 0, w/2-.10):
        rbox(p, (x, .345, -.04), (.055, .60, d-.26), 'lacquer', '23282b', .012, .004, axis='x')
        rbox(p, (x, .024, -.02), (.07, .040, d-.10), 'lacquer', '23282b', .02, .006)
        for z in (-.38, .34):
            p.lathe((x, 0, z), Y, [(0, .020), (.006, .020)], 'rubber', RUBBER)
        p.box((x, top-.045, -.02), (.07, .020, d-.16), 'lacquer', '23282b', .002)
    rbox(p, (0, .40, -.20), (w-.26, .46, .016), 'lacquer', '39434a', .02, .002, axis='z')
    for s in (-1, 1):
        louvre(p, (s*.50, .40, -.190), (.5, .20), 7, 'lacquer', '39434a', IDENT, 38, .010, .010, '101416')
    rbox(p, (.52, .24, .02), (.20, .42, .40), 'lacquer', '1b1f22', .01, .004)                          # the machine under it
    p.box((.52, .30, .222), (.17, .28, .006), 'plastic', '14171a', .001)
    p.box((.455, .41, .2255), (.010, .003, .002), 'glow', '46d6ff', 0, glow=4)
    grille(p, (.52, .26, .226), (.15, .16), IDENT, 14, 12, .0012, 'lacquer', '2b3134', 0)
    p.cyl((0, top+.10, -.33), X, .016, w-.35, 'aluminium', '5a646a', bevel=.002)
    for x in (-.80, .80, 0):
        rbox(p, (x, top+.05, -.33), (.05, .10, .06), 'aluminium', '5a646a', .012, .004)
    for i, (x, a) in enumerate(((-.70, 16), (0, 0), (.70, -16))):
        r, c = turn(y=a), Vector((x, top-.04, -.245+abs(x)*.10))
        monitor(p, c, f'screen_console{i}', r, .66, .40, 1.0, stand=False)
        p.pipe([c+r @ Vector((0, .30, -.03)), Vector((x, top+.10, -.33))], .014, 'aluminium', '5a646a')
        curve(p, [c+r @ Vector((.04, .16, -.03)), Vector((x+.06, top+.10, -.35)), Vector((x+.10, top+.02, -.39)), Vector((x+.12, top-.10, -.40))], .004, 'rubber', '17191b')
    for x, a in ((-.42, 6), (.42, -5)):
        keyboard(p, (x, top, .20), turn(y=a), .43)
        mouse(p, (x+.30, top, .21), turn(y=a-6))
    rbox(p, (0, top+.020, .19), (.24, .036, .17), 'lacquer', '2b3237', .012, .004, turn(x=7))        # the board of switches
    for i in range(4):
        for j in range(2):
            p.box(turn(x=7) @ Vector((-.08+i*.052, 0, -.028+j*.052))+Vector((0, top+.044, .19)), (.034, .012, .034), 'glow' if (i, j) in ((0, 0), (2, 1)) else 'plastic', ('58e08a', 'd9a92b', 'b2261d', 'c9cdcb')[(i+j) % 4], .003, turn(x=7), glow=.9 if (i, j) in ((0, 0), (2, 1)) else 0)
    cup(p, (.96, top, .08), 'c9a02c', False, 200, 1.1)
    cup(p, (-.97, top, .20), '3a4349', False, 20, 1.1)
    papers(p, (-.86, top, .30), turn(y=-14), 5)
    closed_book(p, (.90, top, .30), (.15, .022, .21), turn(y=9), '1d2a36')
    curve(p, [(.98, top+.018, -.20), (1.0, top+.10, -.24), (.94, top+.24, -.26), (.86, top+.29, -.16)], .007, 'lacquer', '23282b')     # a lamp
    p.lathe((.98, top, -.20), Y, [(0, .06), (.012, .06), (.018, .02), (.02, .0006)], 'lacquer', '23282b', caps=False)
    p.lathe((.86, top+.295, -.16), Vector((-.3, -1, .3)), [(-.02, .010), (.0, .018), (.05, .048), (.051, .045), (.01, .016), (.012, .0006)], 'lacquer', '23282b', caps=False)


def ups(p):
    """cover 1.05 x .57 x 1.05: batteries in their housing: vents, panel with its reading, breaker, a plate to step on."""
    w, h, d, c = 1.05, .57, 1.05, '39424a'
    for x in (-.42, .42):
        for z in (-.42, .42):
            foot(p, (x, 0, z), .05, .035)
    p.box((0, .065, 0), (w-.06, .035, d-.06), 'lacquer', '1c1f21', .002)
    rbox(p, (0, .310, 0), (w, .455, d), 'lacquer', c, .03, .006)
    rbox(p, (0, h-.016, 0), (w+.012, .032, d+.012), 'lacquer', '2b3237', .035, .006)
    p.outline(rr(w-.10, d-.10, .02, 3), .004, (0, h+.002, 0), turn(x=-90), 'chequer', '7d868a', .001)
    p.bolts([(x, h+.004, z) for x in (-.44, .44) for z in (-.44, 0, .44)], Y, .008)
    for r in (0, 180):
        t = turn(y=r)
        q = lambda x, y, z=0.: t @ Vector((x, y, d/2+z))
        louvre(p, q(-.20, .30, .003), (.50, .30), 10, 'lacquer', c, t, 38, .014, .014, '0c0e0f')
        rbox(p, q(.30, .345, .003), (.28, .23, .012), 'plastic', '1f2427', .012, .003, t, 'z')
        p.picture('panel_machine', q(.30, .372, .0095), (.22, .147), t, glow=.8)
        for k in range(4):
            p.box(q(.225+k*.050, .268, .011), (.034, .018, .006), 'plastic', ('58a06a', 'c9cdcb', 'c9cdcb', 'b2261d')[k], .002, t)
        lock(p, q(.42, .17, .002), t, .012)
        p.picture('label_volt', q(.27, .175, .0022), (.22, .055), t)
        p.seam(q(.10, .10), q(.10, .52), .005, .004)
        p.grime(q(0, .10), .5, .5)
    for r in (90, 270):
        t = turn(y=r)
        for s in (-1, 1):
            handle(p, t @ Vector((s*.30, .40, w/2)), t @ turn(z=90), .16, .035, .007, 'lacquer', '1c1f21')
            p.seam(t @ Vector((s*.02, .10, w/2)), t @ Vector((s*.02, .52, w/2)), .005, .004)
        p.dent(t @ Vector((.2, .25, w/2)), .10, .004)


def cabinet_low(p):
    """cover 2.1 x 1.05 x .33: a low row of boards: three doors to each side, vents, handles, meters."""
    w, h, d, c = 2.1, 1.05, .33, '4a5560'
    p.box((0, .04, 0), (w-.05, .08, d-.05), 'lacquer', '15181a', .001)
    p.box((0, h/2+.025, 0), (w, h-.09, d-.026), 'lacquer', c, .003)
    rbox(p, (0, h-.012, 0), (w+.012, .024, d+.012), 'lacquer', '39434c', .012, .004)
    for r in (0, 180):
        t = turn(y=r)
        q = lambda x, y, z=0.: t @ Vector((x, y, d/2+z))
        for i in range(3):
            x = (i-1)*w/3
            p.box(q(x, h/2+.028, -.012), (w/3-.008, h-.112, .004), 'rubber', '14171a', 0, t)
            rbox(p, q(x, h/2+.028, -.001), (w/3-.010, h-.114, .016), 'lacquer', c, .006, .003, t, 'z')
            louvre(p, q(x, .19, .009), (w/3-.22, .09), 5, 'lacquer', c, t, 38, .010, .010, '101416')
            swing(p, q(x+w/6-.05, h/2+.06, .007), t, .12)
            for y in (.22, .85):
                hinge(p, q(x-w/6+.006, y, .009), Y, .07, .006)
            if i == 1:
                for k in range(3):
                    p.outline(rr(.096, .096, .006), .010, q(x-.12+k*.12, .80, .012), t, 'plastic', '1b1e20', .002)
                    p.picture(('gauge2', 'meter', 'gauge3')[k], q(x-.12+k*.12, .80, .0173), (.082, .082), t)
                for k in range(4):
                    p.lathe(q(x-.12+k*.08, .68, .007), t @ Z, [(0, .013), (.004, .013), (.006, .010), (.012, .009), (.013, .0006)], 'glow', ('58e08a', '58e08a', 'ffb03a', 'ff5040')[k], 16, glow=(1.4, 1.4, .1, .1)[k], caps=False)
                    p.box(q(x-.12+k*.08, .655, .0072), (.045, .010, .0008), 'paper', 'dfe1dd', 0, t)
            else:
                p.picture('label_volt', q(x, .80, .0074), (.28, .07), t)
                plate(p, q(x, .68, .007), (.13, .08), t, 'plate_power')
            p.grime(q(x, .11), .28, .5)
    p.dent((w/2, .5, 0), .08, .004)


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
