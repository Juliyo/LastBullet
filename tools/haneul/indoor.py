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
    vase(p, (-.70, h, .05), 0, 1.)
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
    monitor(p, (.95, h+.05, .05), 'panel_till', t @ turn(x=-10), .30, .22, .9, rise=.045)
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


def cafe_set(p, wood=OAK, seats=(OAK, OAK)):
    """cover 1.62 x .81 x .76: a round table on its cast foot, two chairs, what they had."""
    p.lathe((0, .714, 0), Y, [(0, .30), (.004, .335), (.018, .345), (.028, .342), (.030, .336), (.030, .0006)], 'oak', wood, 48, caps=False)
    p.lathe((0, 0, 0), Y, [(.0, .215), (.010, .222), (.018, .218), (.030, .16), (.055, .055), (.075, .034), (.70, .030), (.704, .075), (.714, .080)], 'lacquer', DARK, 40, caps=False)
    for k in range(4):
        a = k*TAU/4+.4
        p.lathe((math.cos(a)*.18, 0, math.sin(a)*.18), Y, [(0, .018), (.008, .018)], 'rubber', RUBBER)
    for s in (-1, 1):
        chair(p, (s*.55, 0, .02*s), 90*s+7, seats[s > 0])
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
    monitor(p, (1.02, h+.03, .04), 'panel_till', t @ turn(x=-10), .27, .21, .9, rise=.05)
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
    vase(p, (.72, h, -.05), 1, .8)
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
def sofa(p, c='3f7f8a', deep='356d77', loose=('d0a02c', 'd8cdb4'), throw='b4543c'):
    """cover 2.2 x .81 x .95: two seats, stuffed, piped at their seams, on a frame of tube."""
    p.size = 1024
    w, h, d = 2.2, .81, .95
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
    cushion(p, (-.72, .60, .06), (.42, .40, .15), turn(x=-24, y=8), 'weave', loose[0], .38, 9, welt=deep)
    cushion(p, (.80, .59, .05), (.38, .36, .14), turn(x=-27, y=-12), 'weave', loose[1], .38, 9)
    # A blanket left over one arm.
    def blanket(u, v):
        x, a = (u-.5)*.30, (v-.5)*2
        k = max(-1, min(1, a*2.1))
        side = max(0, abs(a)-.40)
        return (w/2-.085+math.sin(k*math.pi/2)*(.100+.006*math.sin(u*19)), .622+.012*math.cos(k*math.pi/2)-side*.40, .22+x+.012*math.sin(a*4+u*6))
    surface(p, blanket, steps(p, 14, 7, 2), steps(p, 22, 10, 6), 'weave', throw, .009)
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
def rack(p, first=0, accent='46d6ff'):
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
        p.box((s*(w/2-.0355), 1.05, d/2-.055), (.006, 1.75, .006), 'glow', accent, 0, glow=1.6)
    p.box((0, h/2+.02, -d/2+.14), (.52, h-.16, .01), 'lacquer', '14171a', 0)
    face, y, k, r = d/2-.085, .125, first, p.random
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
    """cover 2.19 x 1.43 x 1.24: a machining centre: sheet housing in panels, sliding door, desk on its arm, tray of chips."""
    p.size = 1024
    w, h, d, white, blue = 2.19, 1.43, 1.24, 'c9cecb', '3d7f8c'
    for x in (-.95, 0, .95):
        for z in (-.48, .48):
            foot(p, (x, 0, z), .07, .045)
    p.box((0, .11, 0), (w-.10, .10, d-.12), 'lacquer', '23282b', .004)
    rbox(p, (0, .61, -.02), (w, .90, d-.04), 'lacquer', white, .03, .005)
    rbox(p, (0, 1.245, -.12), (w, .37, d-.24), 'lacquer', blue, .03, .005)
    z = d/2-.04
    # Its mouth: a frame, the dark within, the spindle with its chuck, and the door half over it.
    p.box((-.28, .88, z+.002), (1.26, .74, .004), 'lacquer', '0d0f10', 0)
    panel(p, (-.28, .88, z+.022), (1.34, .82), .040, 'lacquer', '2b3134', [(0, 0, 1.18, .66, .02)], IDENT, .02, .004)
    p.lathe((-.70, .90, z+.004), Z, [(0, .15), (.012, .15), (.016, .135), (.030, .13), (.032, .04), (.024, .038), (.024, .0006)], 'steel', '8f969a', 40, caps=False)
    for k in range(3):
        a = k*TAU/3+.3
        p.box((-.70+math.cos(a)*.085, .90+math.sin(a)*.085, z+.038), (.075, .032, .020), 'steel', 'b4babd', .003, turn(z=math.degrees(a)))
    p.cyl((-.70, .90, z+.035), Z, .030, .04, 'aluminium', 'c9ced0', bevel=.002)
    panel(p, (.03, .88, z+.052), (.60, .74), .022, 'lacquer', blue, [(-.02, .02, .44, .52, .03)], IDENT, .02, .003)
    p.box((.01, .90, z+.048), (.47, .55, .006), 'black_glass', '22343b', 0)
    p.outline(rr(.47, .55, .035, 4), .003, (.01, .90, z+.0525), IDENT, 'rubber', '15181a', 0)
    handle(p, (.292, .88, z+.063), IDENT, .34, .045, .011, 'chrome', 'c2c7c9')
    for y in (.485, 1.275):
        section(p, (-.96, y, z+.052), (.42, y, z+.052), 'C', .035, .022, .003, 'steel', '9aa0a4')
    for x in (-w/2+.02, .50, w/2-.02):
        p.seam((x, .18, d/2-.04), (x, 1.04, d/2-.04), .004, .003)
    # The desk of its control, on an arm.
    t = turn(y=-10)
    q = lambda x, y, zz=0.: Vector((.80, .99, z+.075))+t @ Vector((x, y, zz))
    p.pipe([(.80, 1.36, .30), (.80, 1.36, z+.05), (.80, 1.24, z+.06)], .025, 'lacquer', '2b3134', bend=.05)
    rbox(p, q(0, 0), (.42, .52, .09), 'lacquer', '39424a', .02, .005, t, 'z')
    panel(p, q(0, .10, .047), (.38, .26), .006, 'plastic', '15181a', [(0, 0, .345, .225, .004)], t, .008, .001)
    p.picture('screen_console0', q(0, .10, .0462), (.34, .22), t, glow=.8)
    for i in range(7):
        for j in range(3):
            k = (i*5+j*3) % 11
            p.box(q(-.15+i*.040, -.075-j*.036, .049), (.030, .026, .010), 'plastic', 'd9a92b' if k == 0 else '2f7a4b' if k == 1 else 'c9cdcb', .003, t)
    p.lathe(q(.165, -.11, .046), t @ Z, [(0, .026), (.006, .026), (.007, .014), (.016, .014), (.018, .023), (.030, .023), (.034, .018), (.034, .0006)], 'plastic', 'b2261d', 26, caps=False)
    p.lathe(q(-.10, -.205, .046), t @ Z, [(0, .036), (.012, .036), (.015, .030), (.015, .0006)], 'aluminium', '9aa0a4', 30, caps=False)
    p.cyl(q(-.082, -.19, .068), t @ Z, .006, .022, 'plastic', '15181a', bevel=.001)
    # The tray for chips, on its wheels, half out.
    panel(p, (-.28, .20, d/2+.03), (1.3, .24), .004, 'steel', '8f969a', (), turn(x=-90), .01, .001)
    for a, s in (((-.28, .245, d/2+.15), (1.3, .09, .004)), ((-.93, .245, d/2+.03), (.004, .09, .24)), ((.37, .245, d/2+.03), (.004, .09, .24))):
        p.box(a, s, 'steel', '8f969a', 0)
    handle(p, (-.28, .25, d/2+.152), turn(z=90), .22, .03, .006, 'steel', '9aa0a4')
    r = p.random
    for k in range((60, 18, 0)[p.detail]):               # curls of steel
        x, zz = -.28+r.uniform(-.58, .58), d/2+.03+r.uniform(-.09, .09)
        a = r.uniform(0, TAU)
        p.pipe([(x+math.cos(a+j*1.3)*.016+j*.004, .206+j*.007, zz+math.sin(a+j*1.3)*.016) for j in range(5)], .0014, 'steel', 'c4c9cb', bend=-1, caps=False)
    for s in (-1, 1):
        louvre(p, (s*(w/2+.002), .60, -.18), (.52, .40), 9, 'lacquer', white, turn(y=90*s), 38, .016, .016)
        lock(p, (s*w/2, .96, .25), turn(y=90*s), .013)
        p.picture('label_volt', (s*(w/2+.0012), .92, -.18), (.24, .06), turn(y=90*s))
    letters(p, '한결', (-.72, 1.25, d/2-.24+.002), .11, .006, IDENT, 'e6e8e4', 0)
    plate(p, (-.05, 1.25, d/2-.2395), (.15, .10), IDENT, 'plate_motor')
    p.lathe((-.92, h, .2), Y, [(0, .032), (.02, .032), (.022, .028)], 'plastic', '22282b', caps=False)     # the three lights
    for k, c in enumerate(('58e08a', 'ffb03a', 'ff5040')):
        p.lathe((-.92, h+.022+k*.045, .2), Y, [(0, .028), (.043, .028), (.044, .026)], 'glow', c, 24, glow=(1.6, .12, .12)[k])
    p.grime((-.28, .5, z), .5, .6)
    p.drip((-.6, .47, z+.06), .05, .2, .5)
    p.dent((w/2, .4, .3), .08, .004)


def crate(p, straps=(-.32, .32), tone=('a08868', '9a8262')):
    """cover 1.24 x 1.24 x 1.24: ply inside a frame of sawn boards, nailed, stencilled, with room for the forks."""
    s = 1.24
    p.size = 1024
    for x in (-.50, 0, .50):
        p.box((x, .045, 0), (.10, .09, s-.02), 'boards', '8d7455', .004, along='z')
    p.box((0, s/2+.045, 0), (s-.062, s-.09, s-.062), 'plywood', 'b8a184', .002)
    for a in (0, 90, 180, 270):
        r, turned = turn(y=a), a in (90, 270)
        e = s/2-.055 if not turned else s/2-.081          # the corners lap over each other
        for x in (-1, 1):
            p.box(r @ Vector((x*e, s/2+.045, s/2-.013)), (.108, s-.09, .026), 'boards', tone[turned], .003, r, along='y')
        for y in (.145, s-.055):
            p.box(r @ Vector((0, y, s/2-.0135)), (2*e-.110, .108, .024), 'boards', ('a58d6c', '9d8565')[y > 1], .003, r, along='x')
        side = 1 if a < 180 else -1
        l = math.hypot(2*e-.108, s-.31)
        p.box(r @ Vector((0, s/2+.045, s/2-.018)), (l-.05, .098, .018), 'boards', '957e60', .003, r @ turn(z=side*math.degrees(math.atan2(s-.31, 2*e-.108))), along='x')
        if p.detail == 0:
            nails = [(x*e+i*.028, y+j*.026) for x in (-1, 1) for y in (.145, s-.055) for i in (-1, 1) for j in (-1, 1)]
            for x, y in nails:
                p.lathe(r @ Vector((x, y, s/2)), r @ Z, [(-.001, .0052), (.0006, .0050), (.0012, .0036), (.0013, .0004)], 'steel', '7d8488', 8, caps=False)
        if not turned:
            p.picture('label_care', r @ Vector((-side*.23, .90, s/2-.0300)), (.42, .105), r)
        else:
            p.picture('label_freight', r @ Vector((side*.24, .92, s/2-.0300)), (.24, .16), r)
        p.grime(r @ Vector((0, .12, s/2)), .5, .6)
    n = 9
    for k in range(n):                                   # the lid, plank by plank
        x = -s/2+(k+.5)*s/n
        p.box((x, s-.011, 0), (s/n-.004, .022, s), 'boards', ('a58d6c', '9a8262', 'a8916f')[k*5 % 3], .003, along='z')
    for z in (-.50, .50):
        p.box((0, s+.009, z), (s-.04, .018, .09), 'boards', '957e60', .003, along='x')
        if p.detail == 0:
            p.bolts([(-s/2+(k+.5)*s/n, s+.018, z) for k in range(n)], Y, .006, 'steel', '7d8488')
    for x in straps:                                     # steel strap, drawn tight
        for a, q, z in (((x, s+.0008, 0), (.019, .0012, s+.002), 0), ((x, s/2+.04, s/2+.0008), (.019, s-.08, .0012), 0), ((x, s/2+.04, -s/2-.0008), (.019, s-.08, .0012), 0)):
            p.box(a, q, 'steel', '5d656a', 0)
        p.box((x, s+.002, .22), (.027, .003, .045), 'steel', '8f969a', .0005)
    p.dent((s/2, .7, .2), .05, .003)


def steel_shelf(p):
    """cover 2.57 x 1.71 x .48: posts with their holes, beams hooked in, decks of ply, what a store keeps."""
    p.size = 1024
    w, h, d, blue, orange = 2.57, 1.71, .48, '2c5f8a', 'c9562a'
    for x in (-w/2+.025, 0, w/2-.025):
        for s in (-1, 1):
            z = s*(d/2-.022)
            section(p, (x, .006, z), (x, h, z), 'C', .05, .04, .0025, 'lacquer', blue, Z*-s)
            p.box((x, .003, z), (.085, .006, .07), 'steel', '8f969a', .001)
            p.bolts([(x+.030, .006, z+s*.018)], Y, .008)
            if p.detail == 0:
                for k in range(26):
                    p.box((x, .08+k*.063, z+s*.0202), (.012, .026, .0012), 'plastic', '0d1114', 0)
        y = .16
        k = 0
        while y < 1.2:                                   # the lacing of the frame
            a, b = (-1, 1) if k % 2 else (1, -1)
            p.beam((x, y, a*(d/2-.04)), (x, y+.42, b*(d/2-.04)), .022, .012, 'lacquer', blue, 0)
            y, k = y+.44, k+1
    for y in (.14, .64, 1.14, 1.62):
        for s in (-1, 1):
            for m in (-1, 1):
                x0, x1 = (.03, w/2-.052) if m > 0 else (-w/2+.052, -.03)
                section(p, (x0, y, s*(d/2-.028)), (x1, y, s*(d/2-.028)), 'box', .035, .075, .002, 'lacquer', orange)
                for x in (x0-.004 if m > 0 else x0-.004, x1+.004):
                    p.box((x, y-.012, s*(d/2-.001)), (.036, .13, .004), 'lacquer', orange, .001)
                    if p.detail == 0:
                        p.bolts([(x, y+.035, s*(d/2+.001))], Z*s, .006)
        for m in (-1, 1):
            p.box((m*(w/4-.002), y+.044, 0), (w/2-.012, .014, d-.05), 'plywood', 'b39265', .001)
    for i, y in enumerate((.14, .64, 1.14)):
        for m in (-1, 1):
            p.picture('label_freight', (m*.9, y, d/2-.0095), (.09, .06))
    r = p.random
    for lv, y in enumerate((.191, .691, 1.191)):
        for m in (-1, 1):
            x, end, k = (-w/2+.07 if m < 0 else .05), (-.05 if m < 0 else w/2-.07), lv*2+(m > 0)
            while x < end-.22:
                b, kind = r.uniform(.26, .38), k % 4
                b = min(b, end-x)
                c = x+b/2
                if kind == 0:
                    t = r.uniform(.20, .32)
                    carton(p, (c, y, 0), (b, t, .36), turn(y=r.uniform(-3, 3)), label=k//4+1)
                    if t < .24:
                        carton(p, (c, y+t+.001, .01), (b*.7, .13, .28), turn(y=r.uniform(-6, 6)), label=0)
                elif kind == 1:
                    tote(p, (c, y, 0), (b, .19, .37), ('2c6fa8', 'c2392b', '3a4448')[(k//4+lv) % 3], k)
                elif kind == 2:
                    for j in range(3):
                        for q in (-.09, .09):
                            tin(p, (x+.055+j*.112, y, q), ('d9dcd9', 'b5281e', '2c6fa8')[(j+lv) % 3], .22)
                    b = .34
                else:
                    for j in range(2):
                        p.lathe((c, y+.055+j*.112, 0), Z, [(-.15, .035), (-.148, .15*.36), (-.145, .054), (-.14, .040), (.14, .040), (.145, .054), (.148, .054), (.15, .035)], 'plastic', ('d9a92b', '2f7a4b')[j], 28)
                        for q in range(steps(p, 7, 4, 0)):
                            p.ring((c, y+.055+j*.112, -.13+q*.26/steps(p, 6, 3, 1)), Z, .044, .015, 'rubber', ('1d1f21', 'b2261d')[j], 14, 4)
                    b = .26
                    c = x+.13
                x += b+r.uniform(.03, .06)
                k += 1
    p.grime((0, .1, d/2), 1.2, .3)


def tin(p, at, tint, h=.26, r=.048):
    """A can of paint or solvent, seamed at both ends, with its label."""
    at = Vector(at)
    p.lathe(at, Y, [(0, r-.003), (.001, r+.0015), (.005, r+.0015), (.006, r), (h-.006, r), (h-.005, r+.0015), (h-.001, r+.0015), (h, r-.002), (h-.004, r-.004), (h-.004, .0006)], 'steel', 'b0b6b8', 20, caps=False)
    p.lathe(at, Y, [(h*.16, r+.0002), (h*.16+.0004, r+.0006), (h*.86, r+.0006), (h*.86+.0004, r+.0002)], 'paper', tint, 20, caps=False)
    p.lathe(at, Y, [(h*.44, r+.0007), (h*.44+.0002, r+.0009), (h*.64, r+.0009), (h*.64+.0002, r+.0007)], 'paper', 'e6e2d6', 20, caps=False)
    p.lathe(at+Y*(h-.004), Y, [(0, .018), (.012, .018), (.014, .015), (.014, .0006)], 'plastic', '1d1f21', 18, caps=False)


def tote(p, at, size, tint, k=0):
    """A box of moulded plastic with its lip and ribs, full of small parts."""
    at, (w, h, d) = Vector(at), size
    a, b = rr(w-.05, d-.05, .02, 3), rr(w-.012, d-.012, .025, 3)
    n = len(a)

    def wall(u, v):
        i = round(u*n) % n
        q = Vector(a[i]).lerp(Vector(b[i]), v)
        return at+Vector((q.x, .002+v*(h-.004), q.y))
    surface(p, wall, n, 2, 'plastic', tint, .003, around=True, soft=None)
    p.box(at+Y*.004, (w-.056, .005, d-.056), 'plastic', tint, 0)
    p.pipe([at+Vector((x*(1+.006/w), h-.004, z*(1+.006/d))) for x, z in b+[b[0]]], .006, 'plastic', tint, bend=-1, caps=False)
    for s in (-1, 1):
        for i in range(steps(p, 4, 2, 0)):
            x = -w*.36+i*w*.72/steps(p, 3, 1, 1)
            p.beam(at+Vector((x*.96, .01, s*(d/2-.024))), at+Vector((x, h-.012, s*(d/2-.006))), .004, .010, 'plastic', tint, 0)
    p.box(at+Vector((0, h*.55, d/2-.0085)), (.11, .05, .003), 'paper', 'eeece4', 0, turn(x=-4))
    p.box(at+Y*h*.70, (w-.035, .02, d-.035), 'gravel', '54585a', 0)
    r = p.random
    for i in range((16, 5, 0)[p.detail]):
        q = at+Vector((r.uniform(-w*.40, w*.40), h*.73+r.uniform(0, .012), r.uniform(-d*.40, d*.40)))
        v = Vector((r.uniform(-1, 1), r.uniform(-.2, .4), r.uniform(-1, 1))).normalized()
        if k % 2:
            p.lathe(q, v, [(0, .009), (.006, .009)], 'galvanised', 'a9aeb2', 6, exact=True)
            p.cyl(q-v*.02, v, .0045, .04, 'galvanised', 'a9aeb2', bevel=0)
        else:
            p.lathe(q, v, [(0, .016), (.018, .016), (.018, .012), (0, .012)], 'cast', '6d757a', 14, closed=True)


def pallet(p, at=(0, 0, 0), size=(1.2, .8)):
    """Three runners, nine blocks, seven boards on top; nails where they meet."""
    a, (w, d), r = Vector(at), size, p.random
    zs = (-d/2+.05, 0, d/2-.05)
    for z in zs:
        p.box(a+Vector((0, .121, z)), (w, .020, .098), 'boards', '9c7a52', .002, along='x')
        for x in (-w/2+.06, 0, w/2-.06):
            p.box(a+Vector((x, .066, z)), (.12, .088, .098), 'boards', ('8d6d49', '84653f')[x == 0], .003, along='x')
        p.box(a+Vector((0, .011, z)), (w, .022, .098), 'boards', '94724b', .002, along='x')
    n = 7
    for k in range(n):
        x = -w/2+.058+k*(w-.116)/(n-1)
        p.box(a+Vector((x, .142, 0)), (.115 if k not in (2, 4) else .098, .021, d), 'boards', ('a5825a', '9b7850', 'ad8a62')[k*2 % 3], .003, turn(y=r.uniform(-.5, .5)), along='z')
        if p.detail == 0:
            for z in zs:
                for s in (-1, 1):
                    p.lathe(a+Vector((x+s*.028, .1525, z+s*.012)), Y, [(-.001, .0046), (.0005, .0044), (.0010, .003), (.0011, .0004)], 'steel', '6d757a', 7, caps=False)


def pallet_goods(p):
    """cover 1.71 x .86 x 1.14: two pallets close together; cartons laid crosswise, tied, half in their film."""
    p.size = 1024
    r = p.random
    for s in (-1, 1):
        x = s*.43
        for q in (-.38, 0, .38):
            for z in (-.51, 0, .51):
                p.box((x+q, .058, z), (.098, .070, .11), 'boards', '8d6d49', .003, along='z')
            p.box((x+q, .011, 0), (.098, .022, 1.14), 'boards', '94724b', .002, along='z')
            p.box((x+q, .102, 0), (.098, .018, 1.14), 'boards', '9c7a52', .002, along='z')
        for k in range(8):
            p.box((x, .122, -.52+k*.1486), (.85, .020, .108), 'boards', ('a5825a', '9b7850', 'ad8a62')[k*2 % 3], .003, along='x')
        for j in range(2):
            for i in range(2):
                for k in range(3):
                    if j and s > 0 and (i, k) == (0, 2):
                        continue                         # one has gone
                    q = Vector((x+(i-.5)*.41, .133+j*.358, (k-1)*.372))
                    front = turn(y=0 if k == 2 else 180 if k == 0 else 90*s)
                    size = (.40, .354, .365) if k != 1 else (.365, .354, .40)
                    carton(p, q, size, front @ turn(y=r.uniform(-1.4, 1.4)), label=(i+k+j) % 3)
        for z in (-.30, .30):                            # straps
            if s < 0:
                p.box((x, .8505, z), (.838, .0012, .014), 'plastic', 'd8d4c4', 0)
                for m in (-1, 1):
                    p.box((x+m*.4185, .49, z), (.0012, .72, .014), 'plastic', 'd8d4c4', 0)
                p.box((x+.1, .853, z), (.03, .004, .02), 'steel', '9aa0a4', .001)

    p.grime((0, .05, .57), 1., .5)


def workbench(p):
    """2.0 x .75 x .9, a vice and the tools of the day on their board; back to the wall."""
    p.size = 1024
    w, h, d, blue = 2., .9, .75, '2c5f8a'
    for k in range(6):
        z = -d/2+(k+.5)*d/6
        slat(p, (-w/2, h-.030, z), (w/2, h-.030, z), d/6-.001, .060, tint=('9c8268', '94795f', 'a48a70')[k % 3], r=.004)
    for x in (-w/2+.08, w/2-.08):
        for z in (-d/2+.08, d/2-.08):
            section(p, (x, .010, z), (x, h-.062, z), 'box', .07, .07, .003, 'lacquer', blue, Z)
            p.box((x, .005, z), (.12, .010, .12), 'lacquer', blue, .002)
            p.bolts([(x+.042, .010, z+.042), (x-.042, .010, z-.042)], Y, .009)
            p.outline([(0, 0), (.12, 0), (0, -.12)], .006, (x+math.copysign(.035, -x), h-.063, z), turn(y=0 if x < 0 else 180), 'lacquer', blue, .001)
        for y in (.18, h-.09):
            section(p, (x, y, -d/2+.115), (x, y, d/2-.115), 'box', .05, .05, .003, 'lacquer', blue)
        p.weld((x, .205, d/2-.115), (x, .155, d/2-.115))
    section(p, (-w/2+.115, h-.09, -d/2+.08), (w/2-.115, h-.09, -d/2+.08), 'box', .05, .05, .003, 'lacquer', blue)
    p.box((0, .214, 0), (w-.10, .018, d-.12), 'plywood', 'b39265', .002)
    p.box((.52, h-.18, .06), (.66, .235, .50), 'lacquer', blue, .004)
    drawers(p, (.52, h-.18, .314), (.64, .22), 2, 2, 'lacquer', '356fa0')
    lock(p, (.52, h-.085, .326), IDENT, .008)
    carton(p, (-.62, .223, .0), (.42, .28, .34), turn(y=5), label=1)
    tote(p, (-.12, .223, .03), (.40, .19, .36), 'c2392b', 1)
    for k in range(3):
        tin(p, (.36+k*.115, .223, .12), ('d9dcd9', 'b5281e', '2c6fa8')[k], .25)
    p.lathe((.80, .223, .05), Y, [(0, .10), (.004, .115), (.22, .13), (.224, .136), (.23, .130), (.02, .110), (.02, .0006)], 'plastic', '2b3134', 30, caps=False)
    vice(p, (-.66, h, d/2-.19))
    # The board: ply full of holes, each tool on its pegs.
    y0, zb = h+.44, -d/2+.018
    p.box((0, y0, zb), (w, .82, .018), 'plywood', 'ab947a', .002)
    for x in (-w/2+.02, w/2-.02):
        p.box((x, y0, zb+.012), (.04, .82, .012), 'boards', '94795f', .002, along='y')
    if p.detail == 0:
        for i in range(24):
            for j in range(9):
                p.lathe((-.92+i*.08, y0-.34+j*.085, zb+.0092), Z, [(0, .0036), (.0003, .0034), (.0003, .0004)], 'plastic', '14110d', 6, caps=False)
    z = zb+.026
    if p.detail < 2:
        for k in range(6):                               # spanners, by size
            spanner(p, (-.84+k*.085, y0+.16-k*.012, z), .30-k*.032)
        for k in range(4):
            screwdriver(p, (-.20+k*.075, y0+.20, z), ('c2392b', 'd9a92b', '2c6fa8', '2b3134')[k], .24-.02*(k % 2))
        hammer(p, (.24, y0+.24, z))
        hammer(p, (.40, y0+.24, z), .85, '2b3134')
        saw(p, (.72, y0+.14, z))
        for k in range(2):
            pliers(p, (-.72+k*.16, y0-.22, z), ('c2392b', '2c6fa8')[k])
        p.lathe((-.28, y0-.20, z+.01), Z, [(-.012, .085), (.012, .085), (.014, .080), (.014, .062), (-.012, .062)], 'gloss', 'd9a92b', 30, closed=True)
        p.lathe((-.10, y0-.20, z+.01), Z, [(-.012, .075), (.012, .075), (.012, .055), (-.012, .055)], 'rubber', '1d1f21', 30, closed=True)
        level = Vector((.36, y0-.10, z))
        section(p, level-X*.30, level+X*.30, 'I', .022, .055, .003, 'lacquer', 'd9a92b')
        p.cyl(level+Vector((0, .008, .010)), X, .006, .04, 'glow', 'c8e04a', bevel=0, glow=.25)
    # The box of the day, with its lid ajar, and what lies about.
    c = Vector((.36, h, -.10))
    p.box(c+Y*.075, (.44, .15, .20), 'lacquer', 'a5281f', .006)
    p.outline([(-.10, 0), (.10, 0), (.10, .03), (.05, .065), (-.05, .065), (-.10, .03)], .442, c+Y*.153, turn(y=90), 'lacquer', 'a5281f', .003)
    p.seam(c+Vector((-.22, .152, .10)), c+Vector((.22, .152, .10)), .005, .004)
    p.pipe([c+Vector((-.11, .215, 0)), c+Vector((-.10, .262, 0)), c+Vector((.10, .262, 0)), c+Vector((.11, .215, 0))], .009, 'steel', '9aa0a4', bend=.03)
    for x in (-.12, .12):
        p.box(c+Vector((x, .145, .103)), (.03, .05, .006), 'chrome', 'b9bdc0', .0015)
    spanner(p, (.02, h+.004, .12), .24, turn(x=-90) @ turn(z=35))
    screwdriver(p, (-.22, h+.014, .16), 'd9a92b', .22, turn(x=-90) @ turn(z=100))
    papers(p, (.76, h, .06), turn(y=-12), 3)
    p.grime((0, h, .1), .8, .3)
    p.dent((.2, h, .3), .05, .003)


def spanner(p, at, l=.26, rot=IDENT):
    """Open at one end, ring at the other; hangs by the ring from `at`."""
    at, r = Vector(at), l*.075
    n = steps(p, 9, 5)
    pts = [(-r*.42, -r*.6)]+[(-r*.40, -l+r*2.2), (-r*1.2, -l+r*1.5), (-r*1.15, -l+r*.45), (-r*.62, -l+r*.1), (-r*.55, -l+r*1.05), (r*.02, -l+r*1.25), (r*.62, -l+r*.95), (r*.62, -l), (r*1.2, -l+r*.6), (r*1.15, -l+r*1.6), (r*.40, -l+r*2.2)]+[(r*.42, -r*.6)]
    p.outline(pts, .005, at, rot, 'chrome', 'b4babd', .001)
    p.lathe(at, rot @ Z, [(-.0035, r), (.0035, r), (.0035, r*.58), (-.0035, r*.58)], 'chrome', 'b4babd', 20, closed=True)


def screwdriver(p, at, tint, l=.24, rot=IDENT):
    at, down = Vector(at), rot @ -Y
    p.lathe(at, down, [(0, .004), (.002, .010), (.015, .0145), (.06, .013), (.085, .0105), (.095, .0125), (.10, .008)], 'gloss', tint, 14)
    p.cyl(at+down*(.10+(l-.10)/2), down, .0034, l-.10, 'chrome', 'c2c7c9', bevel=0)
    p.box(at+down*(l-.004), (.007, .014, .0014), 'steel', '7d8488', 0, rot)


def hammer(p, at, s=1., tint='b2261d'):
    at = Vector(at)
    p.lathe(at-Y*.0, -Y, [(0, .011*s), (.17*s, .011*s), (.19*s, .015*s), (.30*s, .0165*s), (.315*s, .012*s)], 'oak' if s == 1 else 'rubber', 'b08a5a' if s == 1 else tint, 16)
    p.lathe(at+Vector((-.055*s, .010, 0)), X, [(0, .015*s), (.004*s, .0175*s), (.022*s, .0175*s), (.028*s, .013*s), (.045*s, .013*s), (.05*s, .016*s), (.066*s, .016*s), (.085*s, .011*s)], 'steel', '6d757a', 18)
    p.outline([(.0, -.013), (.05, -.004), (.072, -.018), (.060, .010), (.0, .015)], .020*s, at+Vector((.022*s, .010, 0)), IDENT, 'steel', '6d757a', .002)


def pliers(p, at, tint):
    at = Vector(at)
    for s in (-1, 1):
        p.pipe([at+Vector((s*.006, 0, 0)), at+Vector((s*.030, -.05, 0)), at+Vector((s*.030, -.11, 0)), at+Vector((s*.020, -.15, 0))], .0075, 'rubber', tint, bend=.03, thin=.8)
        p.outline([(s*.001, .008), (s*.016, .004), (s*.014, .030), (s*.005, .068), (s*.001, .070)][::s], .010, at, IDENT, 'steel', '8f969a', .001)
    p.lathe(at, Z, [(-.007, .011), (.007, .011), (.009, .008)], 'steel', '8f969a', 16)


def saw(p, at):
    at = Vector(at)
    n = (46, 0, 0)[p.detail]
    teeth = [(-.20+k*.40/max(1, n), -.045-(.004 if k % 2 else 0)) for k in range(n+1)] if n else [(-.20, -.047), (.20, -.047)]
    p.outline(teeth+[(.20, .045), (-.20, -.005)], .0014, at, IDENT, 'steel', 'b0b6b8', 0)
    p.outline(flow([(.18, -.055), (.30, -.050), (.315, .0), (.29, .055), (.20, .058), (.185, .02)], steps(p, 3, 2, 1)), .022, at, IDENT, 'oak', 'a5703f', .004)
    p.outline(rr(.055, .05, .02, 4), .0226, at+Vector((.25, .002, 0)), IDENT, 'plastic', '1b1712', 0)


def vice(p, at):
    """Cast, bolted down: fixed jaw, sliding jaw, screw and its bar."""
    a, c = Vector(at), '3b5a48'
    q = lambda x, y, z: a+Vector((x, y, z))
    p.outline(rr(.17, .19, .04, 4), .018, q(0, .009, 0), turn(x=-90), 'cast', c, .003)
    p.bolts([q(x, .018, z) for x in (-.058, .058) for z in (-.066, .066)], Y, .011)
    p.lathe(q(0, .018, 0), Y, [(0, .066), (.008, .062), (.03, .052), (.036, .052)], 'cast', c, 32, caps=False)
    side = flow([(-.09, .045), (.075, .045), (.085, .075), (.05, .10), (.045, .165), (.015, .168), (-.02, .16), (-.06, .115), (-.10, .10)], steps(p, 4, 2, 1))
    p.outline(side, .085, q(0, 0, 0), turn(y=-90), 'cast', c, .006)
    p.box(q(0, .080, .115), (.052, .045, .20), 'steel', '8f969a', .004)
    p.outline(flow([(.115, .045), (.21, .055), (.215, .10), (.165, .165), (.118, .168), (.110, .10)], steps(p, 4, 2, 1)), .085, q(0, 0, 0), turn(y=-90), 'cast', c, .006)
    for z, s in ((.049, 1), (.112, -1)):
        p.box(q(0, .158, z), (.13, .036, .012), 'steel', '9aa0a4', .001)
        p.screw(q(-.04, .158, z), Z*s)
        p.screw(q(.04, .158, z), Z*s)
    p.cyl(q(0, .080, .235), Z, .013, .06, 'steel', 'a9afb2', bevel=.001)
    p.lathe(q(0, .080, .262), Z, [(0, .020), (.026, .020), (.029, .016)], 'steel', '8f969a', 20)
    p.cyl(q(.02, .080, .276), Vector((1, .35, 0)), .0065, .22, 'steel', 'a9afb2', bevel=0)
    for s in (-1, 1):
        v = Vector((1, .35, 0)).normalized()
        p.lathe(q(.02, .080, .276)+v*s*.108, v*s, [(0, .0065), (.002, .011), (.010, .011), (.013, .006)], 'steel', 'a9afb2', 14)


def drill(p):
    """A pillar drill, 1.75 high: cast base and head, column with its rack, table, chuck, three-armed wheel, belt cover, motor."""
    p.size = 1024
    green, col = '3b6a4a', (0, -.12)
    p.outline(rr(.42, .62, .04, 5), .045, (0, .0225, .05), turn(x=-90), 'cast', green, .005)
    p.outline(rr(.34, .40, .02, 4), .012, (0, .050, .13), turn(x=-90), 'cast', green, .002)
    for x in (-.09, .09):                                 # the slots of its base
        p.box((x, .0555, .15), (.018, .002, .30), 'plastic', '0f1112', 0)
    p.bolts([(x, .045, z) for x in (-.17, .17) for z in (-.21, .31)], Y, .014)
    p.lathe((0, .045, -.12), Y, [(0, .092), (.012, .092), (.03, .072), (.11, .068), (.115, .063), (.115, .050)], 'cast', green, 36, caps=False)
    p.cyl((0, .90, -.12), Y, .046, 1.62, 'steel', 'a9afb2', bevel=.002)
    p.box((.049, .74, -.12), (.014, .98, .020), 'steel', '7d8488', 0)
    for k in range((74, 0, 0)[p.detail]):
        p.box((.0575, .27+k*.0128, -.12), (.004, .0055, .018), 'steel', '6b7276', 0)
    # The table with its bracket, its crank and its slots.
    p.lathe((0, .75, -.12), Y, [(-.055, .068), (-.050, .072), (.050, .072), (.055, .068), (.055, .047)], 'cast', green, 32, caps=False)
    p.outline(flow([(-.05, -.045), (.10, -.030), (.19, -.012), (.19, .012), (-.05, .045)], steps(p, 3, 2, 1)), .06, (0, .765, -.07), turn(y=-90), 'cast', green, .005)
    p.lathe((0, .79, .10), Y, [(-.030, .05), (-.022, .15), (-.018, .172), (.012, .175), (.016, .171), (.016, .022), (-.01, .020), (-.01, .0006)], 'steel', '8f969a', 48, caps=False)
    for k in range(4):
        a = k*TAU/4+TAU/8
        p.box((math.cos(a)*.10, .8065, .10+math.sin(a)*.10), (.10, .0016, .012), 'plastic', '0f1112', 0, turn(y=-math.degrees(a)))
    p.lathe((.072, .73, -.12), X, [(0, .018), (.03, .018), (.032, .008), (.05, .008)], 'steel', '8f969a', 20)
    p.beam((.118, .73, -.12), (.118, .655, -.09), .010, .018, 'steel', '8f969a', .002)
    p.cyl((.148, .655, -.09), X, .010, .055, 'plastic', '1b1d1f', bevel=.003)
    p.pipe([(-.066, .75, -.12), (-.11, .75, -.12), (-.13, .77, -.10)], .006, 'steel', '8f969a', bend=.01)
    # The head.
    head = flow([(-.22, 1.33), (.10, 1.31), (.22, 1.33), (.30, 1.40), (.31, 1.56), (.27, 1.60), (-.22, 1.60), (-.24, 1.56), (-.24, 1.37)], steps(p, 4, 2, 1))
    p.outline(head, .19, (0, 0, 0), turn(y=-90), 'cast', green, .014)
    p.lathe((0, 1.32, -.12), Y, [(-.03, .066), (-.028, .070), (.02, .078)], 'cast', green, 32, caps=False)
    p.lathe((0, 1.34, .16), -Y, [(0, .056), (.03, .056), (.036, .046), (.040, .035)], 'cast', green, 32, caps=False)
    p.cyl((0, 1.245, .16), Y, .031, .13, 'steel', 'b9bec0', bevel=.001)
    p.lathe((0, 1.185, .16), -Y, [(0, .018), (.010, .020), (.012, .030), (.045, .030), (.048, .032), (.062, .032), (.085, .017), (.087, .0006)], 'chrome', 'a9afb2', 28, caps=False)
    if p.detail == 0:
        for k in range(3):
            a = k*TAU/3
            p.lathe((math.cos(a)*.030, 1.160, .16+math.sin(a)*.030), Vector((math.cos(a), 0, math.sin(a))), [(0, .0045), (.0007, .0045), (.0007, .0004)], 'plastic', '0f1112', 10, caps=False)
        for s in (0, math.pi):                            # the bit, twisted
            p.pipe([(math.cos(s+k*.55)*.0030, 1.10-k*.0062, .16+math.sin(s+k*.55)*.0030) for k in range(17)], .0034, 'steel', '6d757a', bend=-1)
    p.cyl((0, 1.055, .16), Y, .0050, .09, 'steel', '6d757a', bevel=0)
    # The wheel that lowers it.
    p.lathe((.095, 1.42, .16), X, [(0, .042), (.018, .042), (.022, .030), (.055, .028), (.060, .022), (.060, .0006)], 'steel', '8f969a', 28, caps=False)
    for k in range(3):
        a = k*TAU/3+.35
        v = Vector((.25, math.sin(a), math.cos(a))).normalized()
        o = Vector((.140, 1.42, .16))
        p.cyl(o+v*.10, v, .0065, .18, 'chrome', 'b9bdc0', bevel=0)
        p.lathe(o+v*.185, v, [(0, .008), (.004, .016), (.018, .020), (.032, .016), (.038, .006), (.0385, .0005)], 'gloss', '15181a', 18, caps=False)
    # Belt cover, motor behind on its plate, switches.
    hood = flow([(-.30, -.10), (-.05, -.135), (.20, -.13), (.31, -.07), (.31, .07), (.20, .13), (-.05, .135), (-.30, .10)], steps(p, 4, 2, 1))
    p.outline(hood, .105, (0, 1.665, .0), turn(x=-90) @ turn(z=-90), 'lacquer', '2b3134', .012)
    p.outline([(x*1.02, y*1.02) for x, y in hood], .006, (0, 1.612, .0), turn(x=-90) @ turn(z=-90), 'lacquer', '2b3134', .001)
    p.lathe((0, 1.717, .11), Y, [(0, .022), (.006, .022), (.008, .011), (.022, .013), (.026, .010), (.026, .0006)], 'plastic', '15181a', 20, caps=False)
    p.picture('sticker_red', (0, 1.7185, -.08), (.09, .09), turn(x=-90))
    p.box((0, 1.47, -.265), (.16, .22, .014), 'steel', '7b8286', .002)
    p.lathe((0, 1.35, -.36), Y, [(0, .050), (.004, .076), (.030, .082), (.034, .080), (.196, .080), (.200, .082), (.224, .078), (.228, .05), (.228, .0006)], 'cast', '39424a', 36, caps=False)
    for k in range(steps(p, 20, 10, 0)):
        a = k*TAU/steps(p, 20, 10)
        p.box((math.cos(a)*.084, 1.465, -.36+math.sin(a)*.084), (.010, .150, .003), 'cast', '39424a', 0, turn(y=-math.degrees(a)))
    p.box((-.095, 1.46, -.36), (.05, .08, .075), 'cast', '39424a', .006)
    p.box((0, 1.47, .3105), (.105, .13, .012), 'plastic', '22282b', .003)
    p.lathe((-.024, 1.49, .317), Z, [(0, .017), (.004, .017), (.005, .013), (.011, .012), (.012, .0006)], 'plastic', '2f8a4b', 20, caps=False)
    p.lathe((.024, 1.49, .317), Z, [(0, .017), (.004, .017), (.005, .015), (.017, .015), (.019, .0006)], 'plastic', 'b2261d', 20, caps=False)
    plate(p, (0, 1.435, .317), (.075, .030), IDENT, 'plate_motor')
    curve(p, [(-.12, 1.44, -.36), (-.15, 1.36, -.33), (-.10, 1.0, -.20), (-.07, .5, -.17), (-.08, .10, -.17), (-.13, .05, -.24)], .005, 'rubber', '15181a')
    p.grime((0, .05, .1), .3, .7)
    p.drip((0, 1.32, .3), .04, .06, .5)


def drum(p, tint='2d5f8c'):
    """A steel barrel of two hundred litres: rolled hoops, chimes, two bungs, its label, what has run down."""
    r = .285
    hoop = lambda y: [(y-.022, r), (y-.012, r+.004), (y, r+.011), (y+.012, r+.004), (y+.022, r)]
    prof = [(.012, r-.020), (.0, r+.002), (.002, r+.007), (.010, r+.007), (.013, r)]+hoop(.30)+hoop(.585)+[(.867, r), (.870, r+.007), (.878, r+.007), (.880, r+.002), (.866, r-.006), (.862, r-.012), (.862, .0006)]
    p.lathe((0, 0, 0), Y, prof, 'lacquer', tint, 56, caps=False)
    for k in range(3):                                    # small ribs under the lid
        p.lathe((0, .820-k*.014, 0), Y, [(-.005, r), (0, r+.0025), (.005, r)], 'lacquer', tint, 48, caps=False)
    for x, s in ((.19, 1.), (-.20, .55)):
        p.lathe((x, .862, 0), Y, [(0, .042*s), (.006, .042*s), (.008, .034*s), (.016, .034*s), (.017, .030*s), (.011, .026*s), (.011, .0006)], 'galvanised', '9aa0a4', 24, caps=False)
        p.box((x, .876, 0), (.050*s, .006, .008), 'galvanised', '9aa0a4', .001)
    p.weld((0, .02, -r), (0, .86, -r), .006)
    n = steps(p, 8, 5, 3)
    for k in range(n):                                    # a label follows the round: a band of paper
        a0, a1 = -.42+.84*k/n, -.42+.84*(k+1)/n
        q = lambda a, y: (math.sin(a)*(r+.0012), y, math.cos(a)*(r+.0012))
        p.plate([q(a0, .355), q(a1, .355), q(a1, .53), q(a0, .53)], 'paper', 'd9c23a' if k in (0, n-1) else 'e6e2d6')
    p.picture('label_freight', (0, .4425, r+.0030), (.10, .0667))
    p.drip((.19, .86, .22), .05, .5, .8, .3)
    p.drip((-.1, .30, r), .04, .22, .5, .9)
    p.rusty((0, .01, r), .2, .8)
    p.dent((.2, .45, .2), .07, .006)
    p.dent((-.24, .18, .15), .05, .004)


def lockers(p):
    """Four, 1.2 x .45 x 1.8: doors with their folded rim, vents pressed in, number, hasp; a padlock on two."""
    p.size = 1024
    w, h, d, c = 1.2, 1.8, .45, '6f8f9c'
    p.box((0, .05, 0), (w-.04, .10, d-.05), 'lacquer', '23292c', .001)
    p.box((0, h/2+.045, -.012), (w, h-.09, d-.024), 'lacquer', '64828e', .002)
    slope = [(-d/2, 0), (d/2, 0), (d/2, .012), (-d/2, .05)]
    p.outline(slope, w, (0, h-.004, 0), turn(y=-90), 'lacquer', c, .001)
    for i in range(4):
        x = -w/2+(i+.5)*w/4
        p.box((x, h/2+.045, d/2-.0115), (w/4-.010, h-.105, .002), 'plastic', '0f1315', 0)
        rbox(p, (x, h/2+.045, d/2), (w/4-.014, h-.112, .020), 'lacquer', c, .004, .002, axis='z')
        for y0 in (1.50, .26):
            for k in range(6):
                louvre_slot(p, (x, y0+k*.026, d/2+.010), .15, c)
        for y in (.30, .95, 1.55):
            hinge(p, (x-w/8+.006, y, d/2+.011), Y, .06, .0045)
        p.outline(rr(.066, .036, .004, 2), .0012, (x, 1.42, d/2+.0106), IDENT, 'aluminium', 'c9ccca', 0)
        letters(p, '가나다라'[i], (x, 1.42, d/2+.0112), .026, .0008, IDENT, '22282b', 0, '22282b')
        rbox(p, (x+.095, .98, d/2+.012), (.046, .13, .008), 'plastic', '22282b', .01, .002, axis='z')
        p.box((x+.095, .985, d/2+.020), (.012, .075, .012), 'chrome', 'b9bdc0', .003)
        p.pipe([(x+.095, .925, d/2+.014), (x+.095, .925, d/2+.030), (x+.095, .910, d/2+.030), (x+.095, .910, d/2+.014)], .0025, 'chrome', 'b9bdc0', bend=.004)
        if i in (0, 2):
            p.pipe([(x+.083, .895, d/2+.026), (x+.083, .918, d/2+.026), (x+.107, .918, d/2+.026), (x+.107, .895, d/2+.026)], .0028, 'chrome', 'c2c7c9', bend=.010)
            rbox(p, (x+.095, .880, d/2+.026), (.038, .034, .014), 'steel', 'b99a52', .006, .002, axis='z')
    p.picture('sticker_red', (-.33, 1.20, d/2+.0106), (.07, .07), turn(z=7))
    p.dent((.18, .6, d/2), .07, .004)
    p.grime((0, .12, d/2), .8, .5)
    p.drip((-.45, 1.5, d/2), .03, .3, .3)


def louvre_slot(p, at, w, tint):
    """One vent pressed out of the sheet: a lip over a dark line."""
    at = Vector(at)
    p.box(at-Y*.004, (w, .006, .0012), 'plastic', '0f1315', 0)
    if p.detail < 2:
        p.outline([(0, 0), (.007, -.006), (.007, -.0075), (0, .009)], w, at+Vector((0, .002, 0)), turn(y=-90), 'lacquer', tint, 0)


# -------------------------------------------------------------- walls and roofs --
def lamp_line(p):
    """A line of light hung from the ceiling: its pivot is up there; 2.4 long."""
    p.lathe((-.9, 0, 0), -Y, [(0, .045), (.018, .045), (.024, .038), (.024, .0006)], 'lacquer', '2b3134', 28, caps=False)
    for x in (-.9, .9):
        p.cyl((x, -.255, 0), Y, .0012, .49, 'steel', STEEL, bevel=0)
        p.lathe((x, 0, 0), -Y, [(0, .011), (.022, .011), (.028, .004)], 'chrome', STEEL, 16)
        p.lathe((x, -.495, 0), Y, [(0, .010), (.022, .009), (.030, .003)], 'chrome', STEEL, 16)
    curve(p, [(-.9, -.02, 0), (-.93, -.12, .012), (-.915, -.30, .015), (-.86, -.45, .010), (-.84, -.496, 0)], .0032, 'rubber', '1b1d1f')
    prof = [(-.036, 0), (.036, 0), (.036, -.068), (.030, -.068), (.030, -.060), (-.030, -.060), (-.030, -.068), (-.036, -.068)]
    p.outline(prof, 2.39, (0, -.497, 0), turn(y=90), 'aluminium', '3a4044', .001)
    for s in (-1, 1):
        p.box((s*1.1975, -.531, 0), (.005, .070, .074), 'plastic', '23282b', .001)
        p.screw((s*1.2, -.515, 0), X*s)
    surface(p, lambda u, v: ((v-.5)*2.38, -.557-.007*math.sin(math.pi*u), (u-.5)*.059), steps(p, 6, 3, 1), 1, 'glow', 'fff1dc', glow=2.2)
    p.lamp((0, -.62, 0), colour=(6.2, 5.3, 4.1), reach=7.)


def pendant(p, prof, inner, shell, tint, y=-1.12, lining='e4dfd0'):
    """Rose, flex, lampholder, a shade with thickness and its bulb."""
    p.lathe((0, 0, 0), -Y, [(0, .052), (.016, .052), (.024, .044), (.026, .012), (.034, .008), (.034, .0006)], shell, tint, 32, caps=False)
    top = y+prof[-1][0]
    curve(p, [(0, -.03, 0), (.004, -.35, .003), (-.003, -.7, 0), (0, top+.055, 0)], .0032, 'rubber', '1b1d1f')
    p.lathe((0, top-.012, 0), Y, [(0, .034), (.020, .034), (.024, .024), (.050, .020), (.060, .008), (.068, .006)], 'chrome', 'b99a52', 28, caps=False)
    p.lathe((0, y, 0), Y, prof, shell, tint, 48, caps=False)
    p.lathe((0, y, 0), Y, inner[::-1], shell, lining, 48, caps=False)
    a, b = prof[0], inner[0]
    p.lathe((0, y, 0), Y, [(b[0], b[1]), (min(a[0], b[0])-.002, (a[1]+b[1])/2), (a[0], a[1])], shell, tint, 48, caps=False)
    p.lathe((0, top-.012, 0), -Y, [(0, .020), (.045, .020), (.047, .015)], 'ceramic', 'd8d4c8', 24, caps=False)
    p.lathe((0, top-.055, 0), -Y, [(0, .014), (.012, .015), (.030, .024), (.055, .032), (.078, .029), (.094, .016), (.098, .0006)], 'glow', 'ffe2b0', 28, glow=3., caps=False)
    p.lamp((0, -1.1, 0), colour=(4.4, 3.0, 1.7), reach=5., cone=.35)


def lamp_pendant(p):
    """A cone of enamelled steel."""
    pendant(p, [(0, .200), (.004, .202), (.020, .198), (.14, .118), (.20, .062), (.225, .046), (.25, .042)], [(.004, .194), (.020, .192), (.138, .114), (.196, .058), (.235, .040)], 'enamel', '2f4b3a')


def lamp_pendant2(p):
    """A dome."""
    n = 9
    out = [(.0, .185), (.004, .187)]+[(.010+math.sin(k/n*math.pi/2)*.175, .185*math.cos(k/n*math.pi/2)**.8+.040*(k/n)) for k in range(n+1)]
    pendant(p, out, [(.004, .180)]+[(y-.004, max(.034, r-.005)) for y, r in out[2:]], 'enamel', '8f3c29')


def lamp_pendant3(p):
    """Turned oak under a collar of brass."""
    pendant(p, [(0, .130), (.004, .134), (.05, .150), (.11, .140), (.17, .100), (.215, .060), (.24, .044)], [(.004, .122), (.05, .140), (.108, .131), (.166, .092), (.225, .038)], 'oak', OAK, lining='c9a878')


def bay(p, tint, cage):
    p.lathe((0, 0, 0), -Y, [(0, .05), (.02, .05), (.026, .04), (.026, .0006)], 'galvanised', GALV, 28, caps=False)
    p.pipe([(0, -.026, 0), (0, -.050, .018), (0, -.074, 0), (0, -.050, -.018), (0, -.026, 0)], .004, 'galvanised', GALV, bend=.012)
    n = steps(p, 12, 6, 1)
    for k in range(n):                                    # its chain
        y = -.074-(k+.5)*.27/n
        l = .27/n*.72
        v = X if k % 2 else Z
        p.pipe([Vector((0, y+l, 0)), Vector((0, y+l*.5, 0))+v*.009, Vector((0, y-l*.5, 0))+v*.009, Vector((0, y-l, 0)), Vector((0, y-l*.5, 0))-v*.009, Vector((0, y+l*.5, 0))-v*.009, Vector((0, y+l, 0))], .0026, 'galvanised', GALV, bend=.006)
    curve(p, [(.02, -.02, 0), (.045, -.15, .01), (.035, -.30, .01), (.02, -.385, 0)], .005, 'rubber', '1b1d1f')
    p.pipe([(0, -.345, .0), (.014, -.362, 0), (0, -.380, 0), (-.014, -.362, 0), (0, -.345, 0)], .005, 'steel', '8f969a', bend=.010)
    p.lathe((0, -.375, 0), -Y, [(0, .020), (.010, .060), (.030, .072), (.150, .074), (.160, .085), (.190, .088), (.192, .05)], 'cast', tint, 36, caps=False)
    for k in range(steps(p, 24, 12, 0)):                  # fins that cool it
        a = k*TAU/steps(p, 24, 12)
        p.outline([(.060, -.40), (.108, -.42), (.128, -.55), (.070, -.555)], .004, (0, 0, 0), turn(y=-math.degrees(a)), 'cast', tint, 0)
    p.lathe((0, -.555, 0), -Y, [(0, .090), (.012, .132), (.030, .168), (.095, .236), (.104, .242), (.108, .240), (.104, .234), (.094, .228), (.032, .160), (.020, .126)], 'aluminium', 'c3c9cc', 52, caps=False)
    p.lathe((0, -.590, 0), -Y, [(0, .160), (.004, .150), (.010, .06), (.012, .0006)], 'glow', 'fff0d8', 44, glow=2.6, caps=False)
    p.lathe((0, -.588, 0), -Y, [(0, .172), (.010, .172), (.012, .158), (.004, .156)], 'plastic', '22282b', 44, caps=False)
    if cage:
        guard(p, (0, -.665, 0), -Y, .236, 5, 6, .0022, .03, 'steel', '8f969a')
    p.lamp((0, -.7, 0), colour=(10., 7.6, 4.8), reach=8.5, cone=.2)


def lamp_bay(p):
    """For high roofs."""
    bay(p, '7d868a', False)


def lamp_bay2(p):
    """The same, with a cage: where things swing about."""
    bay(p, '4a5358', True)


def ceiling_duct(p):
    """A round duct under the slab, 3 m, wound of strip, with a grille; pivot at the ceiling."""
    p.size = 1024
    y, r = -.42, .20
    p.lathe((0, y, 0), X, [(-1.5, r-.002), (-1.5, r), (1.5, r), (1.5, r-.002)], 'galvanised', 'b4babd', 48, caps=False)
    turns, m = 21, steps(p, 20, 0)
    if m:                                                 # the seam that winds round it
        pts = [(-1.44+k*2.88/(turns*m), y+math.cos(k*TAU/m)*(r+.001), math.sin(k*TAU/m)*(r+.001)) for k in range(turns*m+1)]
        p.fine = True
        p.pipe(pts, .0028, 'galvanised', 'a9b0b4', 4, bend=-1, caps=False)
        p.fine = False
    for x in (-1.485, 0, 1.485):                          # joints, with their ring and bolts
        p.lathe((x, y, 0), X, [(-.015, r+.001), (-.014, r+.020), (.014, r+.020), (.015, r+.001)], 'galvanised', '9ba2a6', 48, caps=False)
        p.box((x, y-r-.024, 0), (.030, .026, .040), 'galvanised', '9ba2a6', .002)
        p.bolts([(x, y-r-.024, .020)], Z, .006)
    for x in (-1.1, 1.1):                                 # hangers: a band and its two rods
        n = steps(p, 24, 12, 8)
        surface(p, lambda u, v: (x+(v-.5)*.028, y+math.cos(u*TAU)*(r+.003), math.sin(u*TAU)*(r+.003)), n, 1, 'galvanised', 'c9ced1', .0018, around=True)
        for s in (-1, 1):
            p.box((x, y+.012, s*(r+.018)), (.028, .004, .034), 'galvanised', 'c9ced1', 0)
            p.cyl((x, y/2, s*(r+.022)), Y, .004, -y+.02, 'galvanised', 'a9aeb2', bevel=0)
            p.bolts([(x, y+.018, s*(r+.022))], Y, .007)
            p.box((x, -.004, s*(r+.022)), (.045, .008, .045), 'galvanised', 'a9aeb2', .001)
    t = turn(x=32)                                        # where the air comes out, aslant
    c = Vector((0, y, 0))+t @ Vector((0, 0, r+.012))
    p.box(c-t @ Vector((0, 0, .022)), (.44, .16, .040), 'aluminium', 'a9b0b4', .001, t)
    louvre(p, c+t @ Vector((0, 0, .008)), (.40, .12), 6, 'aluminium', 'c3c9cc', t, 40, .012, .012)
    p.screw(c+t @ Vector((-.21, 0, .012)), t @ Z)
    p.screw(c+t @ Vector((.21, 0, .012)), t @ Z)
    p.dent((.7, y, r), .07, .004)


def sprinklers(p):
    """Pipes along the ceiling, 3 m: the red one with its grooved joints and heads, two of water in their clips."""
    y = -.13
    for z, r, c in ((-.10, .030, 'a5241c'), (.08, .022, 'b9bfc0'), (.17, .022, 'b9bfc0')):
        p.lathe((0, y, z), X, [(-1.5, r), (1.5, r)], 'lacquer' if z < 0 else 'galvanised', c, 24)
    for x in (-1.46, .30):                                # couplings of two halves, bolted
        p.lathe((x, y, -.10), X, [(-.024, .030), (-.024, .041), (-.018, .045), (.018, .045), (.024, .041), (.024, .030)], 'cast', '8f2019', 28, caps=False)
        for s in (-1, 1):
            p.box((x, y+s*.0, -.10+s*.052), (.030, .026, .026), 'cast', '8f2019', .003)
            p.bolts([(x, y+.013, -.10+s*.054)], Y, .007)
    for x in (-1.2, 0, 1.2):                              # hangers: strut, rods, clips
        section(p, (x, y-.052, -.17), (x, y-.052, .22), 'strut', .040, .021, .002, 'galvanised', GALV)
        for z in (-.155, .205):
            p.cyl((x, (y-.06)/2, z), Y, .004, -y+.07, 'galvanised', 'a9aeb2', bevel=0)
            p.bolts([(x, y-.040, z)], Y, .008)
            p.bolts([(x, y-.066, z)], -Y, .008)
            p.box((x, -.003, z), (.04, .006, .04), 'galvanised', 'a9aeb2', .001)
        for z, r in ((-.10, .030), (.08, .022), (.17, .022)):
            saddle(p, (x, y, z), X, r, Y, .012)
    for x in (-.6, .6):                                   # a head: tee, drop, frame, bulb, deflector
        p.lathe((x, y-.022, -.10), -Y, [(0, .027), (.024, .027), (.028, .022), (.060, .013), (.062, .013)], 'cast', '8f2019', 22)
        p.lathe((x, y-.082, -.10), -Y, [(0, .015), (.010, .015)], 'chrome', 'b99a52', 6, exact=True)
        p.lathe((x, y-.092, -.10), -Y, [(0, .010), (.006, .010), (.010, .005)], 'chrome', 'b99a52', 16)
        for s in (-1, 1):
            p.pipe([(x+s*.007, y-.098, -.10), (x+s*.015, y-.110, -.10), (x+s*.015, y-.122, -.10), (x+s*.002, y-.138, -.10)], .0022, 'chrome', 'b99a52', bend=.006)
        p.cyl((x, y-.117, -.10), Y, .0026, .030, 'glow', 'd8301c', bevel=0, glow=.5)
        p.lathe((x, y-.138, -.10), -Y, [(0, .004), (.001, .019), (.002, .019), (.002, .0006)], 'chrome', 'b99a52', 18, caps=False)
    p.box((-.32, y, -.0685), (.16, .030, .001), 'paper', 'e6e2d6', 0)
    p.drip((.30, y, -.06), .02, .03, .5)


def queue(p):
    """The board of the turns, on the wall: case with its vents, rim, screen set back, printer of tickets below."""
    for x in (-.6, .6):
        p.box((x, 0, .006), (.12, .30, .012), 'galvanised', '9aa0a4', .001)
    rbox(p, (0, 0, .040), (1.88, .78, .058), 'plastic', '17191b', .018, .006, axis='z')
    panel(p, (0, 0, .071), (1.90, .80), .012, 'plastic', '101214', [(0, .008, 1.80, .708, .004)], IDENT, .012, .002)
    p.picture('screen_queue', (0, .008, .0694), (1.80, .708), glow=1.5)
    p.box((.86, -.376, .0776), (.008, .004, .001), 'glow', '58e08a', 0, glow=2.)
    for s in (-1, 1):
        for k in range(steps(p, 14, 6, 0)):
            p.box((s*.55-.20+k*.4/steps(p, 13, 5, 1), .3905, .040), (.016, .001, .030), 'plastic', '050606', 0)
    p.pipe([(.4, -.385, .03), (.4, -.42, .03), (.4, -.42, .004)], .006, 'plastic', '22282b', bend=.015)


def directory(p):
    """Standing, two sides: a slab of glass and steel on its base."""
    p.outline(rr(.86, .42, .03, 5), .014, (0, .007, 0), turn(x=-90), 'steel', '8f969a', .003)
    p.bolts([(x, .014, z) for x in (-.38, .38) for z in (-.17, .17)], Y, .008)
    p.box((0, .05, 0), (.70, .08, .09), 'lacquer', '15181a', .002)
    rbox(p, (0, 1.02, 0), (.80, 1.86, .118), 'lacquer', '20292d', .022, .003, axis='y')
    for s in (-1, 1):
        section(p, (s*.394, .10, 0), (s*.394, 1.94, 0), 'box', .014, .140, .002, 'aluminium', '9aa2a6', Z)
    for s in (0, 180):
        t = turn(y=s)
        q = lambda x, y, z=0.: t @ Vector((x, y, .0625+z))
        rbox(p, q(0, 1.02), (.770, 1.83, .008), 'gloss', '0b0d0e', .010, .002, t, 'z')
        p.picture('screen_directory', q(0, 1.12, .0046), (.70, 1.40), t, glow=1.0)
        p.lathe(q(0, 1.89, .004), t @ Z, [(0, .007), (.001, .007), (.0014, .0006)], 'plastic', '22343b', 14, caps=False)
        grille(p, q(0, .22, .006), (.42, .05), t, 30, 3, .0012, 'lacquer', '3a4044', 0)
        letters(p, '하늘', q(0, .33, .0042), .060, .003, t, 'd8dcda', .3)


def poster(p, n):
    """A light box: frame mitred at its corners, the print behind its sheet."""
    a, b = .42, .81
    for s in (-1, 1):
        for l, at, ax in ((2*b, Vector((s*(a-.0165), 0, .017)), Y), (2*a, Vector((0, s*(b-.0165), .017)), X)):
            k = .0165
            u = turn(z=90) if ax is Y else IDENT
            v = -s if ax is Y else s
            p.outline([(-l/2, v*k), (l/2, v*k), (l/2-.033, -v*k), (-l/2+.033, -v*k)][::v], .034, at, u, 'aluminium', '39424a', .0025)
    p.box((0, 0, .010), (.79, 1.57, .012), 'plastic', '22282b', 0)
    p.picture(f'poster{n}', (0, 0, .0175), (.778, 1.557), glow=.25)
    for x in (-.30, .30):
        lock(p, (x, -b+.0165, .034), IDENT, .006)


def poster_a(p): poster(p, 0)
def poster_b(p): poster(p, 1)
def poster_c(p): poster(p, 2)


def clock(p):
    """Case, rim, dial set back, hands of their own, dome of glass."""
    p.lathe((0, 0, 0), Z, [(0, .155), (.004, .166), (.030, .170), (.040, .168), (.044, .160), (.043, .155), (.026, .152)], 'plastic', '22282b', 56, caps=False)
    p.lathe((0, 0, 0), Z, [(.025, .153), (.0255, .0006)], 'paper', 'e6e4dc', 48, caps=False)
    p.fine = True
    for k in range((60, 12, 12)[p.detail]):
        a, big = k*TAU/60*(1 if p.detail == 0 else 5), k % 5 == 0 or p.detail > 0
        l = .026 if big else .010
        p.box((math.sin(a)*(.142-l/2), math.cos(a)*(.142-l/2), .0262), (.0062 if big else .0020, l, .0008), 'plastic', '17191b', 0, turn(z=-math.degrees(a)))
    for a, l, w, z, c in ((304, .080, .0095, .0290, '17191b'), (10, .118, .0066, .0310, '17191b'), (188, .128, .0022, .0330, 'b2261d')):
        v = Vector((math.sin(math.radians(a)), math.cos(math.radians(a)), 0))
        p.box(v*(l/2-.012)+Vector((0, 0, z)), (w, l+.024, .0010), 'lacquer', c, 0, turn(z=-a))
    p.lathe((0, 0, .026), Z, [(0, .008), (.008, .008), (.0092, .006), (.0092, .0006)], 'chrome', 'c8ccd0', 18, caps=False)


def notices(p):
    """Cork in its frame, sheets pinned to it."""
    panel(p, (0, 0, .013), (1.6, .82), .026, 'aluminium', 'a9b0b4', [(0, 0, 1.55, .77, .002)], IDENT, .006, .002)
    p.box((0, 0, .008), (1.56, .78, .012), 'cork', 'b08a5c', 0)
    p.picture('notices', (0, 0, .0146), (1.54, .765))
    if p.detail < 2:                                      # what was put up last, standing off it
        for x, y, a, k in ((-.52, .12, 4, 0), (.10, -.10, -5, 1), (.58, .14, 3, 2)):
            t = turn(z=a)
            surface(p, lambda u, v: Vector((x, y, .0165))+t @ Vector(((u-.5)*.21, (v-.5)*.297, .016*max(0, .45-v)**2*4+.010*max(0, u-.7)**2*4)), 5, 7, 'paper', ('eeece4', 'e8d9a0', 'cfe0dc')[k], 0)
            p.lathe((Vector((x, y, .0168))+t @ Vector((0, .13, 0))), Z, [(0, .003), (.006, .003), (.008, .007), (.014, .006), (.015, .0005)], 'gloss', ('b2261d', '2c6fa8', 'd9a92b')[k], 12, caps=False)


def led(p, n=0):
    """A sign of points of light: case, rim, brackets, its cable."""
    for x in (-.45, .45):
        p.box((x, 0, .006), (.06, .30, .012), 'galvanised', '9aa0a4', .001)
    p.box((0, 0, .040), (1.29, .35, .056), 'lacquer', '1b1e20', .003)
    panel(p, (0, 0, .072), (1.30, .36), .012, 'aluminium', '2b3033', [(0, 0, 1.245, .315, .002)], IDENT, .004, .002)
    p.picture(f'led{n}', (0, 0, .0692), (1.244, .314), glow=2.6)
    curve(p, [(.60, .175, .04), (.62, .21, .03), (.62, .25, .010), (.62, .32, .006)], .005, 'rubber', '1b1d1f')


def led_safe(p): led(p, 0)
def led_server(p): led(p, 1)


def handrail(p):
    """Along a corridor, 2.4 m; back to the wall."""
    p.lathe((0, .95, .075), X, [(-1.2, .012), (-1.196, .019), (-1.188, .022), (1.188, .022), (1.196, .019), (1.2, .012)], 'oak', 'a8794a', 28)
    for x in (-.9, 0, .9):
        p.pipe([(x, .880, .006), (x, .880, .075), (x, .930, .075)], .008, 'steel', STEEL, bend=.028)
        p.lathe((x, .880, 0), Z, [(0, .034), (.006, .034), (.010, .030), (.011, .010)], 'steel', STEEL, 28, caps=False)
        p.box((x, .930, .075), (.060, .005, .028), 'steel', STEEL, .001)
        for a in range(3):
            p.screw((x+math.cos(a*TAU/3+.5)*.022, .880+math.sin(a*TAU/3+.5)*.022, .010), Z)
    p.grime((0, .97, .09), 1.2, .15)


def switchboard(p):
    """Fuses on a wall: box, door ajar over its breakers, lock, tubes that go up."""
    p.box((0, 0, .062), (.50, .72, .124), 'lacquer', 'a9b0ae', .004)
    panel(p, (0, 0, .127), (.50, .72), .012, 'lacquer', 'b3bab8', [(0, .02, .36, .22, .004)], IDENT, .006, .002)
    p.box((0, .02, .1235), (.37, .23, .002), 'plastic', '22282b', 0)
    for y in (.075, -.035):
        for k in range(steps(p, 12, 12, 0)):
            x = -.154+k*.028
            p.box((x, y, .131), (.0265, .082, .018), 'plastic', 'd4d6d2', .001)
            up = (k*7+int(y*100)) % 9 != 0
            p.box((x, y+(.007 if up else -.007), .1435), (.012, .017, .010), 'plastic', '22282b' if up else 'b2261d', .002, turn(x=-18 if up else 18))
    if p.detail == 2:
        p.picture('breakers', (0, .02, .1300), (.34, .085))
    p.picture('label_volt', (0, .26, .1336), (.26, .065))
    p.picture('sheet_form', (.0, -.21, .1336), (.12, .17))
    swing(p, (.205, .02, .133), IDENT, .09)
    for y in (-.26, .26):
        hinge(p, (-.247, y, .134), Y, .05, .005)
    for x in (-.14, 0, .14):
        gland(p, (x, .36, .06), Y, .011, 'galvanised', '9ba1a5')
        p.cyl((x, .68, .06), Y, .012, .60, 'galvanised', GALV, bevel=0)
        for y in (.52, .84):
            saddle(p, (x, y, .06), Y, .012, Z, .012)
    for y in (.52, .84):
        section(p, (-.20, y, .022), (.20, y, .022), 'strut', .041, .041, .002, 'galvanised', GALV)


def bridge_crane(p):
    """The one of the workshop: 17 m between rails, its hoist to one side. Pivot at the rail."""
    l, c, dark = 17., 'd19a14', '39424a'
    p.fine = True
    for z in (-.42, .42):                                 # two girders of plate, ribbed
        p.box((0, .30, z), (l, .60, .014), 'lacquer', c, 0)
        for y in (-.01, .61):
            p.box((0, y, z), (l, .022, .24), 'lacquer', c, .003)
        for k in range(18 if p.detail < 2 else 0):
            for s in (-1, 1):
                p.outline([(0, -.29), (.10, -.29), (.10, .29), (0, .29)], .010, (-l/2+.5+k*(l-1.)/17, .30, z), turn(y=-90*s), 'lacquer', c, 0)
        section(p, (-l/2+.2, .645, z), (l/2-.2, .645, z), 'box', .05, .045, 0, 'steel', '8f969a')
    p.fine = False
    for x in (-l/2+.12, l/2-.12):                         # the carriages at its ends
        p.outline(rr(1.98, .32, .05, 4), .22, (x, .17, 0), turn(y=90), 'lacquer', c, .006)
        for z in (-.72, .72):
            p.lathe((x, .045, z), X, [(-.075, .165), (-.055, .165), (-.050, .14), (.050, .14), (.055, .165), (.075, .165)], 'steel', '7b8286', 36)
            p.lathe((x+math.copysign(.112, x), .10, z), X*math.copysign(1, x), [(0, .075), (.02, .075), (.026, .045), (.04, .04), (.041, .0006)], 'cast', dark, 28, caps=False)
            p.bolts([(x+math.copysign(.132, x), .10+math.sin(a)*.060, z+math.cos(a)*.060) for a in [k*TAU/6 for k in range(6)]], X*math.copysign(1, x), .009)
        for z in (-1., 1.):
            p.lathe((x, .17, z), Z*math.copysign(1, z), [(-.01, .05), (.02, .05), (.03, .042), (.075, .038), (.08, .030)], 'rubber', RUBBER, 24)
        o = Vector((x-math.copysign(.14, x), .30, -.62))
        p.cyl(o-Y*.02, X, .10, .10, 'cast', dark, bevel=.006)
        p.lathe(o-X*math.copysign(.20, x), X, [(-.15, .05), (-.14, .078), (.12, .082), (.15, .070)], 'cast', '2f6f9a', 28)
        p.bolts([(x-math.copysign(.111, x), y, z) for y in (.08, .26) for z in (-.32, .32)], -X*math.copysign(1, x), .016)
    # The hoist: a frame on four wheels, drum with rope, motor, gear, panel.
    h = 3.2
    for z in (-.42, .42):
        section(p, (h-.60, .745, z), (h+.60, .745, z), 'C', .07, .12, .008, 'lacquer', dark)
        for x in (h-.42, h+.42):
            p.lathe((x, .735, z), Z, [(-.045, .085), (-.032, .085), (-.028, .068), (.028, .068), (.032, .085), (.045, .085)], 'steel', '7b8286', 28)
    for x in (h-.60, h+.60):
        section(p, (x, .745, -.46), (x, .745, .46), 'C', .08, .12, .008, 'lacquer', dark)
    drum_ = [(-.40, .19), (-.385, .19), (-.38, .145), (.38, .145), (.385, .19), (.40, .19)]
    p.lathe((h, .98, 0), Z, drum_, 'steel', '7b8286', 40)
    n = steps(p, 22, 0)
    for k in range(n):
        p.ring((h, .98, -.34+k*.68/n), Z, .150, .012, 'steel', '4a4f52', 32, 5)
    for z in (-.43, .43):
        p.outline([(-.20, -.26), (.20, -.26), (.13, .17), (-.13, .17)], .022, (h, .98, z), IDENT, 'lacquer', dark, .003)
    p.lathe((h, .98, .45), Z, [(0, .16), (.10, .16), (.12, .12), (.13, .115)], 'cast', dark, 32)
    p.lathe((h, .98, -.45), -Z, [(0, .12), (.02, .135), (.30, .135), (.31, .125), (.38, .11), (.381, .0006)], 'cast', '2f6f9a', 32, caps=False)
    for k in range(steps(p, 24, 12, 0)):
        a = k*TAU/steps(p, 24, 12)
        p.box((h+math.cos(a)*.140, .98+math.sin(a)*.140, -.61), (.016, .004, .24), 'cast', '2f6f9a', 0, turn(z=math.degrees(a)))
    rbox(p, (h+.48, .97, .10), (.22, .34, .46), 'lacquer', 'b9bfbd', .01, .003)
    p.picture('label_volt', (h+.5906, 1.02, .10), (.30, .075), turn(y=90))
    for x in (-.085, .085):
        for z in (-.05, .05):
            p.pipe([(h+x, .84, z*2), (h+x, -1.30, z)], .0055, 'steel', '4a4f52', caps=False)
    # Block, sheaves, hook with its latch.
    y = -1.38
    for z in (-.062, .062):
        p.outline(flow([(-.13, -.15), (.13, -.15), (.16, .02), (.09, .16), (-.09, .16), (-.16, .02)], steps(p, 3, 2, 1)), .016, (h, y, z), IDENT, 'lacquer', c, .003)
    for z in (-.028, .028):
        p.lathe((h, y+.02, z), Z, [(-.020, .115), (-.014, .115), (0, .095), (.014, .115), (.020, .115)], 'steel', '7b8286', 36)
    p.cyl((h, y+.02, 0), Z, .026, .17, 'steel', '9aa0a4', bevel=.003)
    p.picture('label_danger', (h, y-.08, .0706), (.18, .045))
    p.cyl((h, y-.17, 0), Y, .045, .06, 'steel', '7b8286', bevel=.004)
    p.pipe([(h, y-.19, 0), (h, y-.30, 0), (h+.015, y-.36, 0), (h+.10, y-.44, 0), (h+.05, y-.55, 0), (h-.06, y-.53, 0), (h-.095, y-.45, 0)], .030, 'steel', '8f5a2c', bend=.06, thin=.5)
    p.beam((h+.018, y-.33, 0), (h-.080, y-.44, 0), .012, .018, 'galvanised', 'a9aeb2', .002)
    # Its festoon of cable and the control that hangs from it.
    p.fine = True
    p.cyl((0, .10, .60), X, .010, l-.6, 'galvanised', 'a9aeb2', bevel=0)
    for k in range(9 if p.detail < 2 else 0):
        a, b = h+.3-k*.62, h+.3-(k+1)*.62
        cable(p, (a, .085, .60), (b, .085, .60), .010, .22, 'rubber', '1b1d1f')
    p.fine = False
    curve(p, [(h+.45, .85, .30), (h+.55, .4, .52), (h+.56, -.5, .56), (h+.56, -1.45, .56)], .011, 'rubber', '1b1d1f')
    rbox(p, (h+.56, -1.58, .56), (.075, .28, .06), 'plastic', 'd9a92b', .012, .004)
    for k in range(5):
        p.lathe((h+.56, -1.49-k*.042, .590), Z, [(0, .013), (.004, .013), (.005, .010), (.011, .009), (.012, .0006)], 'plastic', 'b2261d' if k == 0 else '1b1d1f', 16, caps=False)
    for s in (-1, 1):
        p.picture('label_safety', (-2.4, .30, s*.4285), (2.0, .5), IDENT if s > 0 else turn(y=180))
        letters(p, '십톤', (-5.6, .30, s*.4275), .34, .006, IDENT if s > 0 else turn(y=180), '1b1d1f', 0, '1b1d1f')


# -------------------------------------------------------------- on the floor --
def rug(p, field=('6f3a2e', 'b3a58a', '2f3840'), w=2.6, d=1.8):
    """Woven wool, 2.6 x 1.8: a border, bands across, a fringe at its ends, and it never lies quite flat."""
    a, b, c = field
    lie = lambda x, z: .010+.004*math.sin(x*3.1+z*2.)*math.sin(z*4.3+1.)+.012*max(0., (x/w+z/d)-.90)**1.5*4
    def piece(x0, x1, z0, z1, tint, up=0.):
        n, m = max(1, round((x1-x0)/.16*(1, .5, .2)[p.detail])), max(1, round((z1-z0)/.16*(1, .5, .2)[p.detail]))
        surface(p, lambda u, v: (x0+(x1-x0)*v, lie(x0+(x1-x0)*v, z0+(z1-z0)*u)+up, z0+(z1-z0)*u), m, n, 'weave', tint)
    x, z = w/2, d/2
    piece(-x, x, -z, z, a)
    for s in (-1, 1):
        for o, t, tint in ((.07, .05, b), (.15, .018, c)):
            piece(-x+o, x-o, *sorted((s*(z-o), s*(z-o-t))), tint, .0036)
            piece(*sorted((s*(x-o), s*(x-o-t))), -z+o, z-o, tint, .0040)
    for k in range(5):
        at = -x+.42+k*(w-.84)/4
        piece(at-.075, at+.075, -z+.24, z-.24, c if k % 2 else b, .0036)
        if p.detail < 2:
            piece(at-.028, at+.028, -z+.30, z-.30, a, .0066)
    n = (56, 26, 0)[p.detail]
    for s in (-1, 1):                                     # what is left of its warp
        for k in range(n):
            q = -z+.01+(d-.02)*(k+.5)/n
            curve(p, [(s*x, lie(s*x, q), q), (s*(x+.025), .007, q+p.random.uniform(-.006, .006)), (s*(x+.055), .003, q+p.random.uniform(-.012, .012))], .0024, 'weave', 'b9ae94', 3)
    # The edge has thickness.
    for s in (-1, 1):
        p.box((0, .005, s*(z-.002)), (w, .010, .005), 'weave', a, 0)
        p.box((s*(x-.002), .005, 0), (.005, .010, d), 'weave', a, 0)


def rug2(p):
    """The same loom, in the greens of the galleries."""
    rug(p, ('3c4d47', 'aba590', '8a6a3a'))


def mat(p):
    """What takes the dirt at a door: ribs of carpet in a bed of rubber with a bevelled rim, 1.8 x 1."""
    p.outline([(-.90, 0), (.90, 0), (.872, .011), (-.872, .011)], 1., (0, 0, 0), turn(), 'rubber', '1d1f21', 0)
    for s in (-1, 1):
        p.box((0, .0035, s*.50), (1.76, .007, .03), 'rubber', '1d1f21', .002)
    n = (44, 22, 1)[p.detail]
    for k in range(n):
        z = -.46+.92*(k+.5)/n
        p.box((0, .0135, z), (1.72, .006, .92/n*.72), 'fabric', '3a4247' if k % 2 else '30373b', .0012 if p.detail == 0 else 0)

