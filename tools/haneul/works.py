"""The works: what a stalled tower keeps on its last floor. Metres."""
import math
from kit import IDENT, Prop, turn, facing, Vector, X, Y, Z
from parts import *
from indoor import pallet

YELLOW, RED, GALV, FORM = 'dcae12', 'b2261d', 'b9bfc2', 'a5793f'


def crane(p):
    """A tower crane of 32 m: mast of bolted sections with its ladder, slewing ring, cab, jib with trolley."""
    s, high, c, dark = .8, 30., YELLOW, '4a5256'
    fine = p.detail < 2
    p.fine = p.detail == 0          # what is too long for a map of its own keeps only its material

    def lattice(a, b, frame, half, n, w=.14, brace=.035, chords='box', gusset=True):
        """Four chords from a to b, braced with tube on their four sides."""
        a, b = Vector(a), Vector(b)
        x, y = frame
        corners = [x*i*half[0]+y*j*half[1] for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for q in corners:
            section(p, a+q, b+q, 'box', w, w, .012, 'lacquer', c, y)
        for k in range(n):
            u, v = a.lerp(b, k/n), a.lerp(b, (k+1)/n)
            for i in range(4):
                q, r = corners[i], corners[(i+1) % 4]
                if k % 2:
                    q, r = r, q
                p.pipe([u+q, v+r], brace, 'lacquer', c, caps=False)
                if fine:
                    p.pipe([v+q, v+r], brace*.9, 'lacquer', c, caps=False)
                if gusset and p.detail == 0:
                    out = (q+r).normalized()
                    f = along(v+q, v+r, (b-a)) @ turn(y=90)
                    p.box(v+q+(r-q).normalized()*w*.75+out*0, (w*1.6, w*1.5, .014), 'lacquer', c, .002, f)
    # The foot: a cross of beams on its slab, anchored, with ballast.
    p.box((0, .3, 0), (3.4, .6, 3.4), 'concrete', 'a5a29a', .03)
    for i in range(4):
        q = Vector((((-1, -1), (1, -1), (1, 1), (-1, 1))[i][0]*s, 0, ((-1, -1), (1, -1), (1, 1), (-1, 1))[i][1]*s))
        p.box(q+Y*.625, (.52, .05, .52), 'steel', '7b8286', .004)
        p.bolts([q+Vector((x, .655, z)) for x in (-.2, .2) for z in (-.2, .2)], Y, .024)
        for a in (0, 90):
            p.outline([(-.24, 0), (.24, 0), (.08, .30), (-.08, .30)], .016, q+Y*.65, turn(y=a), 'lacquer', c, .002)
    n = int(high/1.5) if fine else 9
    lattice((0, .65, 0), (0, high, 0), (X, Z), (s, s), n)
    for k in range(1, 7 if fine else 1):              # the joints between sections, with their pins
        y = .65+(high-.65)*k/7
        for x in (-s, s):
            for z in (-s, s):
                p.box((x, y, z), (.20, .34, .20), 'lacquer', c, .006)
                p.bolts([(x+m*.105, y+t*.09, z) for m in (-1, 1) for t in (-1, 1)], X, .022)
    if p.detail == 0:                                 # ladder with its hoops and its landings
        for x in (-.2, .2):
            p.pipe([(x, .7, -.55), (x, high, -.55)], .018, 'galvanised', 'b4babd')
        for k in range(int((high-1)/.32)):
            p.pipe([(-.2, .9+k*.32, -.55), (.2, .9+k*.32, -.55)], .011, 'galvanised', 'b4babd', caps=False)
        for k in range(1, 5):
            y = .65+k*(high-.65)/5
            panel(p, (0, y, .12), (1.36, 1.05), .02, 'chequer', '8c9498', (), turn(x=-90))
    # The slewing ring, its motors, the head.
    p.cyl((0, high+.12, 0), Y, 1.08, .20, 'lacquer', dark, bevel=.015)
    p.lathe((0, high+.29, 0), Y, [(-.07, .96), (-.07, 1.02), (.07, 1.02), (.07, .96)], 'steel', '7b8286')
    for k in range(48 if p.detail == 0 else 0):
        a = k*TAU/48
        p.box((math.cos(a)*1.035, high+.29, math.sin(a)*1.035), (.05, .11, .05), 'steel', '6b7276', 0, turn(y=-math.degrees(a)))
    p.cyl((0, high+.44, 0), Y, 1.12, .16, 'lacquer', dark, bevel=.015)
    for a in (.9, 3.4):
        v = Vector((math.cos(a)*1.22, high+.62, math.sin(a)*1.22))
        p.cyl(v, Y, .13, .55, 'lacquer', '2f6f9a', bevel=.015)
        p.cyl(v+Y*.33, Y, .10, .10, 'lacquer', '2f6f9a', bevel=.01)
        p.cyl(v-Y*.36, Y, .10, .18, 'steel', '7b8286', bevel=.006)
    top = high+.6
    lattice((0, top, 0), (0, top+5.4, 0), (X, Z), (.55, .55), 4)
    # The cab: frame, sloping glass, seat and levers within, wiper, cooler, rails.
    m = Vector((1.35, top+1.05, 1.25))
    white = 'e2dfd5'
    p.box(m-Y*.90, (1.5, .08, 1.2), 'lacquer', dark, .01)
    p.box(m+Y*.92, (1.58, .07, 1.28), 'lacquer', white, .02)
    p.box(m+Vector((-.72, 0, 0)), (.06, 1.8, 1.2), 'lacquer', white, .01)
    for z in (-.57, .57):
        p.box(m+Vector((-.38, 0, z)), (.70, 1.8, .06), 'lacquer', white, .01)
        section(p, m+Vector((.72, -.88, z)), m+Vector((.72, .90, z)), 'box', .06, .06, .004, 'lacquer', white, X)
        p.box(m+Vector((.34, -.62, z)), (.72, .50, .05), 'lacquer', white, .008)
        p.box(m+Vector((.34, .26, z)), (.70, 1.22, .012), 'black_glass', '2a3d44', 0)
    p.box(m+Vector((.735, .20, 0)), (.012, 1.36, 1.08), 'black_glass', '2a3d44', 0)
    p.box(m+Vector((.735, -.70, 0)), (.05, .36, 1.14), 'lacquer', c, .008)
    p.beam(m+Vector((.75, -.42, .1)), m+Vector((.75, .25, .35)), .018, .010, 'plastic', DARK, .001)
    rbox(p, m+Vector((-.35, 1.10, 0)), (.62, .28, .70), 'lacquer', white, .03, .004)
    louvre(p, m+Vector((-.35, 1.10, .352)), (.46, .18), 6, 'lacquer', white, IDENT, 36, .014, .012)
    cushion(p, m+Vector((-.25, -.42, 0)), (.50, .14, .50), IDENT, 'vinyl', '24282b')
    cushion(p, m+Vector((-.48, -.02, 0)), (.14, .70, .48), IDENT, 'vinyl', '24282b')
    for z in (-.62, .62):
        p.pipe([m+Vector((.70, .95, z)), m+Vector((.70, 1.15, z)), m+Vector((-.70, 1.15, z)), m+Vector((-.70, .95, z))], .014, 'lacquer', c)
    p.beam((.55, top+.12, 1.25), (2.1, top+.12, 1.25), .12, .10, 'lacquer', dark, .006)
    p.beam((.8, top+.12, .4), (.8, top+.12, 1.85), .12, .10, 'lacquer', dark, .006)
    # Jib and counter jib, with a walkway, rails, winch and its rope, blocks.
    lattice((1.0, top+1.9, 0), (30., top+1.9, 0), (Y, Z), (.55, .55), 20 if fine else 9, .10, .028)
    lattice((-1.0, top+1.9, 0), (-10.5, top+1.9, 0), (Y, Z), (.42, .55), 7 if fine else 4, .10, .028)
    if fine:
        p.box((-5.6, top+2.36, 0), (9.4, .03, .9), 'chequer', '8c9498', 0)
        for z in (-.56, .56):
            for y in (.55, 1.05):
                p.pipe([(-10.3, top+2.32+y, z), (-1.1, top+2.32+y, z)], .017, 'lacquer', c)
            for k in range(8):
                p.pipe([(-10.3+k*1.31, top+2.32, z), (-10.3+k*1.31, top+3.37, z)], .017, 'lacquer', c)
    p.cyl((-5.6, top+2.75, 0), Z, .26, .66, 'steel', '5d6468')
    for z in (-.34, .34):
        p.cyl((-5.6, top+2.75, z), Z, .38, .03, 'lacquer', dark, bevel=.004)
    for k in range(steps(p, 14, 0)):
        p.ring((-5.6, top+2.75, -.29+k*.045), Z, .265, .022, 'steel', '4a4f52', 24, 5)
    p.box((-4.7, top+2.68, 0), (.7, .5, .5), 'lacquer', '2f6f9a', .02)
    rbox(p, (-3.4, top+2.92, .1), (.9, 1.05, .5), 'lacquer', white, .02, .004)
    p.picture('warn_volt', (-3.4, top+3.05, .352), (.28, .28))
    for k in range(3):
        x = -9.6+k*.62
        p.outline([(-.27, -1.2), (.27, -1.2), (.27, 1.0), (.17, 1.2), (-.17, 1.2), (-.27, 1.0)], 1.3, (x, top+.9, 0), IDENT, 'concrete', '97948c', .02)
        for z in (-.35, .35):
            p.ring((x, top+2.12, z), X, .07, .014, 'steel', '6d757a')
        p.picture('label_care', (x, top+.7, .653), (.46, .115))
    peak = Vector((0, top+5.4, 0))
    p.box(peak, (.5, .5, .9), 'lacquer', c, .02)
    p.cyl(peak+Y*.1, Z, .22, .16, 'steel', '6d757a', bevel=.01)
    for x, y in ((13., 2.45), (24., 2.45), (-9.4, 2.35)):
        for z in (-.22, .22):
            p.pipe([peak+Z*z, Vector((x, top+y, z))], .024, 'steel', '6d757a')
        p.box((x, top+y-.02, 0), (.30, .16, .62), 'lacquer', c, .01)
        p.cyl((x, top+y+.02, 0), Z, .05, .66, 'galvanised', 'a9aeb2', bevel=.004)
    p.cyl(peak+Y*.42, Y, .03, .4, 'steel', '6d757a')
    p.lathe(peak+Y*.60, Y, [(0, .06), (.12, .06), (.17, .03), (.18, .001)], 'glow', 'e0341c', glow=1.2, caps=False)
    # Trolley, ropes, block and hook.
    t = Vector((17., top+1.25, 0))
    for z in (-.62, .62):
        section(p, t+Vector((-.65, 0, z)), t+Vector((.65, 0, z)), 'C', .08, .16, .010, 'lacquer', dark)
        for x in (-.5, .5):
            p.cyl(t+Vector((x, .10, z*.94)), Z, .09, .05, 'steel', '7b8286', bevel=.006)
    for x in (-.6, .6):
        section(p, t+Vector((x, 0, -.62)), t+Vector((x, 0, .62)), 'C', .08, .14, .010, 'lacquer', dark)
    for z in (-.2, .2):
        p.lathe(t+Vector((0, .04, z)), Z, [(-.04, .20), (-.03, .20), (0, .165), (.03, .20), (.04, .20)], 'steel', '6d757a')
        for x in (-.16, .16):
            p.pipe([t+Vector((x, .04, z)), Vector((17.+x, top-8.9, z*.6))], .012, 'steel', '4a4f52', caps=False)
    h = Vector((17., top-9.1, 0))
    for z in (-.17, .17):
        p.outline([(-.27, -.32), (.27, -.32), (.30, .10), (.16, .36), (-.16, .36), (-.30, .10)], .03, h+Z*z, IDENT, 'lacquer', c, .006)
        p.picture('label_danger', h+Vector((0, -.12, z+.016*(1 if z > 0 else -1))), (.42, .105), IDENT if z > 0 else turn(y=180))
    for z in (-.08, .08):
        p.lathe(h+Vector((0, .10, z)), Z, [(-.035, .20), (-.028, .20), (0, .17), (.028, .20), (.035, .20)], 'steel', '6d757a')
    p.cyl(h+Y*.10, Z, .04, .42, 'galvanised', 'a9aeb2', bevel=.004)
    p.cyl(h-Y*.38, Y, .06, .16, 'steel', '6d757a', bevel=.006)
    k = h-Y*.46
    p.pipe([k, k-Y*.22, k+Vector((.02, -.40, 0)), k+Vector((.22, -.56, 0)), k+Vector((.10, -.80, 0)), k+Vector((-.16, -.74, 0)), k+Vector((-.21, -.56, 0))], .058, 'steel', '6d757a', bend=.14, thin=.45)
    p.beam(k+Vector((.03, -.26, 0)), k+Vector((-.19, -.54, 0)), .02, .03, 'galvanised', 'a9aeb2', .003)
    p.box((4.6, top+1.9, .60), (6.1, 1.06, .02), 'lacquer', 'e8e6de', .004)
    p.box((4.6, top+1.9, -.60), (6.1, 1.06, .02), 'lacquer', 'e8e6de', .004)
    p.picture('name_works', (4.6, top+1.9, .612), (6., 1.0))
    p.picture('name_works', (4.6, top+1.9, -.612), (6., 1.0), turn(y=180))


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
