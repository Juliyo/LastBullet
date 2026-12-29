"""The works: what a stalled tower keeps on its last floor. Metres."""
import math
from kit import IDENT, Prop, turn, facing, Vector, X, Y, Z
from parts import *
from indoor import pallet

YELLOW, RED, GALV, FORM, STEEL_ = 'dcae12', 'b2261d', 'b9bfc2', 'a5793f', 'b6bcbf'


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


def coupler(p, at, axis, r=.024):
    """A swivel clamp: two shells, their bolt."""
    at, axis = Vector(at), Vector(axis).normalized()
    p.lathe(at, axis, [(-.024, r+.001), (-.022, r+.007), (.022, r+.007), (.024, r+.001)], 'galvanised', '8f969a', 16, caps=False)
    side = axis.orthogonal().normalized()
    p.box(at+side*(r+.014), (.024, .024, .030), 'galvanised', '8f969a', .002, facing(axis))
    p.bolts([at+side*(r+.026)], side, .008)


def scaffold(p):
    """One bay, 2.4 x 1.1 x 2.0: standards on their jacks, ledgers, braces with clamps, decks with their hooks, toe boards."""
    p.size = 1024
    tube_ = lambda a, b, r=.024, c=GALV: p.cyl((Vector(a)+Vector(b))/2, Vector(b)-Vector(a), r, (Vector(b)-Vector(a)).length, 'galvanised', c, bevel=0)
    for x in (-1.2, 1.2):
        for z in (-.5, .5):
            tube_((x, .13, z), (x, 2.05, z))
            p.box((x, .005, z), (.15, .010, .15), 'steel', '8f969a', .001)
            p.cyl((x, .10, z), Y, .017, .19, 'galvanised', '9aa0a4', bevel=0)
            for k in range(steps(p, 12, 0)):
                p.ring((x, .03+k*.009, z), Y, .017, .0028, 'galvanised', '8f969a', 14, 4)
            p.lathe((x, .135, z), Y, [(-.012, .020), (-.010, .032), (.010, .032), (.012, .020)], 'cast', '8f969a', 14, caps=False)
            for s in (-1, 1):
                p.box((x+s*.05, .135, z), (.055, .014, .012), 'cast', '8f969a', .002)
            p.lathe((x, 2.05, z), Y, [(0, .024), (.0, .019), (.06, .019), (.064, .015)], 'galvanised', '8f969a', 18)
            for y in (.35, 1.05, 1.95):                    # the rosettes where everything hooks
                p.lathe((x, y-.05, z), Y, [(-.004, .024), (-.004, .058), (.004, .058), (.004, .024)], 'galvanised', 'a1a8ac', 20, caps=False)
        for y in (.35, 1.05, 1.95):
            tube_((x, y, -.47), (x, y, .47), .021)
            for z in (-.462, .462):
                p.box((x, y-.012, z), (.030, .075, .05), 'cast', '8f969a', .004)
                p.box((x, y-.02, z), (.008, .13, .016), 'steel', '7b8286', .001)
    for s in (-1, 1):
        z = s*.5
        for y in (.35, 1.95):
            tube_((-1.165, y, z), (1.165, y, z), .021)
        for a, b in ((.35, 1.88), (1.88, .35)):
            tube_((-1.17, a, z+s*.045), (1.17, b, z+s*.045), .017, 'a9b0b4')
            coupler(p, (-1.17, a, z+s*.045), Vector((2.34, b-a, 0)), .017)
            coupler(p, (1.17, b, z+s*.045), Vector((2.34, b-a, 0)), .017)
    for i in range(3):                                     # decks of steel, pressed with holes
        z = -.31+i*.31
        p.box((0, 1.998, z), (2.34, .004, .30), 'chequer', '9ba2a6', 0)
        for s in (-1, 1):
            p.box((0, 1.972, z+s*.1485), (2.34, .056, .003), 'galvanised', 'a9b0b4', 0)
            for q in (-.09, .09):
                p.pipe([(s*1.15, 1.985, z+q), (s*1.195, 1.985, z+q), (s*1.222, 1.965, z+q)], .009, 'cast', '8f969a', bend=.02)
        p.seam((-1.1, 2.0, z), (1.1, 2.0, z), .006, .003)
    for s in (-1, 1):
        p.box((0, 2.075, s*.468), (2.36, .15, .025), 'boards', 'b08a5c', .003, along='x')
        for x in (-1.12, 1.12):
            p.box((x, 2.075, s*.484), (.05, .17, .004), 'galvanised', '9ba2a6', 0)
    p.rusty((-1.2, .1, .5), .06, .7)
    p.rusty((1.2, 1.0, -.5), .05, .5)


def rebar(p):
    """What is left out of a column to go on with it: .8 square, 1.1 m high: ribbed bars, stirrups, tying wire, caps."""
    r = p.random
    tops = []
    for i in range(12):
        a = i % 4
        t = (-.27, 0, .27)[i//4]
        x, z = ((t, .27), (.27, t), (-t, -.27), (-.27, -t))[a]
        q = Vector((x+r.uniform(-.05, .05), r.uniform(.95, 1.25), z+r.uniform(-.05, .05)))
        pts = [Vector((x, -.05, z)), Vector((x+r.uniform(-.01, .01), .6, z+r.uniform(-.01, .01))), q]
        p.pipe(pts, .0125, 'rust', '7a5240', bend=.12)
        if p.detail == 0:
            for k in range(30):                            # its ribs, aslant
                u = .02+k*.018
                c = pts[0].lerp(pts[1], (u+.05)/.65)
                p.lathe(c, Vector((.35*(-1)**k, 1, .2)), [(-.0018, .0125), (0, .0148), (.0018, .0125)], 'rust', '7a5240', 8, caps=False)
        tops.append((q, (pts[2]-pts[1]).normalized()))
    for k, (q, v) in enumerate(tops):
        if k % 4 != 3:
            p.lathe(q-v*.028, v, [(0, .017), (.030, .017), (.030, .030), (.038, .031), (.046, .022), (.048, .0006)], 'plastic', 'e0601c', 16, caps=False)
    for j, y in enumerate((.10, .24, .38, .52)):
        q = [(-.287, y, -.10), (-.287, y, .287), (.287, y, .287), (.287, y+.004, -.287), (-.287, y+.008, -.287), (-.287, y+.010, -.02)]
        p.pipe(q, .0055, 'rust', '6e4a38', bend=.035)
        p.pipe([(-.287, y+.010, -.24), (-.23, y+.012, -.20)], .0055, 'rust', '6e4a38')
        if p.detail == 0:
            for x, z in ((-.27, .27), (.27, .27), (.27, -.27), (-.27, -.27)):
                p.pipe([(x-.018, y-.006, z), (x, y+.012, z+.018), (x+.018, y+.002, z), (x+.030, y+.016, z+.014)], .0012, 'steel', '4a4f52', bend=-1, caps=False)


def strut(p, h=2.95):
    """Holds a slab up while it sets: outer and inner tube, thread, collar with its arms, pin on a chain."""
    for y in (.004, h-.004):
        p.box((0, y, 0), (.15, .008, .15), 'steel', '8f969a', .001)
        if p.detail == 0:
            for x in (-.05, .05):
                for z in (-.05, .05):
                    p.lathe((x, y+(.0041 if y < 1 else -.0041), z), Y if y < 1 else -Y, [(0, .008), (.0003, .0078), (.0003, .0004)], 'plastic', '0f1112', 10, caps=False)
    j = h*.56
    p.lathe((0, 0, 0), Y, [(.008, .030), (j, .030), (j, .024)], 'lacquer', RED, 28, caps=False)
    p.weld((.031, .010, 0), (-.031, .010, 0), .008)
    p.cyl((0, (j+h)/2-.05, 0), Y, .0225, h-j+.10, 'galvanised', GALV, bevel=0)
    for k in range(steps(p, 20, 0)):                       # thread
        p.ring((0, j-.21+k*.0105, 0), Y, .0305, .0035, 'steel', '9aa0a4', 24, 4)
    p.lathe((0, j-.045, 0), Y, [(-.020, .032), (-.018, .046), (.018, .046), (.020, .032)], 'cast', '8f969a', 24, caps=False)
    for s in (-1, 1):
        p.pipe([(s*.04, j-.045, 0), (s*.10, j-.045, 0), (s*.12, j-.030, 0)], .008, 'cast', '8f969a', bend=.02)
    for k in range(steps(p, 9, 4, 0)):                     # holes for the pin
        y = j+.10+k*.115
        if y < h-.1:
            for s in (-1, 1):
                p.lathe((0, y, s*.0222), Z*s, [(0, .0085), (.0008, .0083), (.0008, .0004)], 'plastic', '0f1112', 12, caps=False)
    y = j+.022
    p.pipe([(-.052, y, 0), (.060, y, 0), (.078, y-.02, 0), (.078, y-.075, 0)], .0065, 'galvanised', 'a1a8ac', bend=.015)
    curve(p, [(.078, y-.07, .004), (.075, y-.16, .02), (.045, y-.17, .025), (.031, y-.12, .006)], .0016, 'steel', '7b8286')
    p.dent((.03, .6, 0), .03, .003)
    p.drip((.02, j, .02), .02, .4, .5, .6)


def fence(p):
    """A barrier, 2.0 x 1.1, on feet of recycled rubber: tube bent at its corners, mesh welded in, a board tied on, a lamp."""
    for x in (-.92, .92):
        foot_ = flow([(-.28, .0), (.28, .0), (.275, .035), (.20, .075), (-.20, .075), (-.275, .035)], steps(p, 3, 2, 1))
        p.outline(foot_, .15, (x, 0, 0), turn(y=90), 'rubber', '2b2d2f', .006)
        for z in (-.18, .18):
            p.lathe((x, .066, z), Y, [(0, .024), (.0105, .024), (.0105, .0006)], 'plastic', '0f1112', 14, caps=False)
    p.pipe([(-.92, .03, 0), (-.92, 1.08, 0), (.92, 1.08, 0), (.92, .03, 0)], .019, 'lacquer', YELLOW, bend=.09)
    p.cyl((0, .22, 0), X, .0145, 1.81, 'lacquer', YELLOW, bevel=0)
    p.fine = True
    for k in range(steps(p, 17, 9, 5)):
        x = -.80+k*1.6/(steps(p, 17, 9, 5)-1)
        p.cyl((x, .645, 0), Y, .0042, .84, 'lacquer', YELLOW, bevel=0)
    for y in (.43, .64, .85):
        p.cyl((0, y, .006), X, .0042, 1.80, 'lacquer', YELLOW, bevel=0)
    p.fine = False
    for y in (.30, .96):                                   # hooks to the next one
        p.pipe([(.94, y, 0), (.975, y, 0), (.99, y, .012), (.99, y-.05, .012)], .006, 'steel', '8f969a', bend=.012)
    p.outline(rr(1.2, .30, .02, 4), .004, (0, .80, .016), IDENT, 'aluminium', 'c3c9cb', .001)
    p.picture('label_works_', (0, .80, .0185), (1.17, .28))
    p.picture('label_works_', (0, .80, .0135), (1.17, .28), turn(y=180))
    for x in (-.55, .55):
        for y in (.70, .90):
            p.pipe([(x-.01, y, .019), (x+.012, y, .019), (x+.012, y, -.008), (x-.01, y, -.008), (x-.01, y, .019)], .0018, 'plastic', '15181a', bend=.004)
    c = Vector((.70, 1.10, 0))
    p.box(c+Y*.035, (.10, .09, .055), 'plastic', '23282b', .008)
    p.lathe(c+Vector((0, .135, -.022)), Z, [(0, .060), (.006, .066), (.038, .066), (.044, .060), (.050, .035), (.051, .0006)], 'glow', 'f08a1c', 32, glow=.5, caps=False)
    p.dent((-.4, 1.08, .02), .05, .004)
    p.rusty((-.92, .10, .02), .05, .6)
    p.grime((0, .22, 0), .9, .4)


def bag(p, at, size, rot, tint, seed=0, printed=False):
    """A sack that has settled: full in the middle, thin at its sewn ends."""
    at, (w, h, d) = Vector(at), size

    def skin(u, v):
        a = u*TAU
        ca, sa = math.cos(a), math.sin(a)
        x, z = math.copysign(abs(ca)**.26, ca)*w/2, math.copysign(abs(sa)**.26, sa)*d/2
        b = (v-.5)*math.pi
        edge = max(0., math.cos(b))**.24
        crease = .0030*math.sin(a*11+seed)*math.cos(b)+.0030*math.sin(x*34+z*13+seed*2)*math.sin(b)+.0022*math.sin(z*47-x*21+seed)*math.sin(b)
        return at+rot @ Vector((x*edge, math.copysign(abs(math.sin(b))**.62, b)*h/2*(1-.34*(abs(x)*2/w)**5)*(1-.16*(abs(z)*2/d)**6)+crease, z*edge))
    surface(p, skin, steps(p, 36, 20, 12), steps(p, 10, 7, 4), 'paper', tint, around=True)
    if not printed:
        return

    def over(x, z):                                       # the height of its back there
        e = min(1., ((abs(x)*2/w)**7.69+(abs(z)*2/d)**7.69)**(1/7.69))
        s = math.sqrt(max(0., 1-e**(2/.24)))
        crease = (.0030*math.sin(x*34+z*13+seed*2)+.0022*math.sin(z*47-x*21+seed))*s
        return s**.62*h/2*(1-.34*(abs(x)*2/w)**5)*(1-.16*(abs(z)*2/d)**6)+crease+.0016
    for x0, x1, z0, z1, ink in ((-.36, .36, -.94, .30, '2c6f7a'), (-.36, .36, .34, .42, '2b3134'), (-.36, .36, .46, .94, 'a5432a'), (-.22, .22, -.50, -.30, tint), (-.14, .14, -.20, -.08, tint)):
        up = .0010 if ink == tint else 0
        surface(p, lambda u, v: at+rot @ Vector(((x0+(x1-x0)*v)*w, over((x0+(x1-x0)*v)*w, (z0+(z1-z0)*u)*d*.5)+up, (z0+(z1-z0)*u)*d*.5)), steps(p, 10, 6, 3), steps(p, 6, 4, 2), 'paper', ink)


def cement(p):
    """Forty bags on a pallet, some gone; one has burst."""
    p.size = 1024
    pallet(p)
    r = p.random
    for j in range(5):
        for i in range(6 if j < 4 else 3):
            x, z = -.39+(i % 3)*.39, -.2+(i//3)*.40
            q = Vector((x+r.uniform(-.015, .015), .212+j*.112, z+r.uniform(-.015, .015)))
            a = turn(y=r.uniform(-4, 4)+90*(j % 2)*0)
            bag(p, q, (.385, .122, .405), a, r.choice(('b9ad95', 'b0a48b', 'a79b83')), i*3+j, j == 4 or (j == 3 and i > 2))
    n = steps(p, 22, 12, 7)
    surface(p, lambda u, v: (.52+math.cos(u*TAU)*(.03+.20*v)*(1+.12*math.sin(u*17)), max(.0, .055*(1-v)**1.4)+.002, .47+math.sin(u*TAU)*(.02+.12*v)*(1+.12*math.sin(u*11))), n, 4, 'plaster', 'a9a69f', around=True)


def mixer(p):
    """A small concrete mixer: drum with its ring gear and paddles, yoke, motor in its box, tilting wheel, two tyres."""
    p.size = 1024
    tilt = turn(z=28)
    ax = tilt @ Y
    c = Vector((0, .84, 0))
    for s in (-1, 1):
        p.pipe([(-.47, .03, s*.33), (-.10, .60, s*.40), (.05, .74, s*.40)], .021, 'lacquer', YELLOW, bend=.08)
        p.pipe([(.44, .20, s*.33), (.10, .62, s*.40)], .021, 'lacquer', YELLOW)
        p.box((-.47, .014, s*.33), (.12, .028, .09), 'lacquer', YELLOW, .004)
        wheel(p, (.45, .19, s*.38), .19, .075)
        p.box((.02, .74, s*.405), (.11, .12, .045), 'cast', '3a4044', .010)
        p.cyl((.02, .77, s*.44), Z, .028, .05, 'steel', '8f969a', bevel=.003)
    p.cyl((.45, .19, 0), Z, .016, .70, 'steel', '7b8286', bevel=0)
    p.cyl((-.44, .075, 0), Z, .017, .66, 'lacquer', YELLOW, bevel=0)
    p.cyl((-.21, .43, 0), Z, .017, .72, 'lacquer', YELLOW, bevel=0)
    out = [(-.42, .10), (-.42, .17), (-.36, .25), (-.16, .355), (-.02, .372), (.10, .365), (.40, .225), (.43, .228), (.445, .240), (.455, .232), (.450, .214)]
    p.lathe(c, ax, out, 'lacquer', 'b05a22', 52, caps=False)
    p.lathe(c, ax, [(.450, .214), (.40, .212), (.10, .352), (-.02, .358), (-.16, .342), (-.35, .24), (-.40, .16), (-.40, .0006)], 'concrete', '8f8c85', 44, caps=False)
    p.lathe(c+ax*-.02, ax, [(-.030, .372), (-.028, .392), (.028, .392), (.030, .372)], 'cast', '3a4044', 52, caps=False)
    for k in range(steps(p, 60, 0)):                       # its teeth
        a = k*TAU/60
        p.box(c+tilt @ Vector((math.cos(a)*.397, -.02, math.sin(a)*.397)), (.016, .054, .020), 'cast', '3a4044', 0, tilt @ turn(y=-math.degrees(a)))
    for k in range(3):                                     # paddles
        t = tilt @ turn(y=k*120+20)
        p.box(c+t @ Vector((.26, .06, 0)), (.13, .30, .006), 'cast', '8a7f72', .001, t @ turn(z=22, y=25))
    p.lathe(c+ax*-.43, -ax, [(0, .09), (.03, .09), (.036, .06), (.07, .05), (.071, .0006)], 'cast', '3a4044', 28, caps=False)
    rbox(p, (-.40, .60, 0), (.26, .40, .30), 'lacquer', YELLOW, .03, .008)
    louvre(p, (-.532, .52, 0), (.20, .16), 6, 'lacquer', YELLOW, turn(y=-90), 38, .012, .010)
    p.box((-.40, .70, .1505), (.10, .07, .012), 'plastic', '22282b', .003)
    for s, t in ((-1, '2f8a4b'), (1, 'b2261d')):
        p.lathe((-.40+s*.022, .70, .156), Z, [(0, .015), (.008, .014), (.009, .0006)], 'plastic', t, 16, caps=False)
    p.picture('label_danger', (-.40, .52, .1512), (.18, .045))
    p.cyl((-.21, .60, 0), X, .022, .16, 'steel', '7b8286', bevel=0)
    o = Vector((.02, .77, .50))                            # the wheel that tips it
    p.ring(o, Z, .20, .013, 'lacquer', RED, 44, 10)
    p.lathe(o, Z, [(-.03, .032), (.015, .032), (.020, .022), (.020, .0006)], 'cast', '3a4044', 24, caps=False)
    for k in range(4):
        a = k*TAU/4+.4
        p.cyl(o+Vector((math.cos(a)*.112, math.sin(a)*.112, 0)), Vector((math.cos(a), math.sin(a), 0)), .008, .17, 'lacquer', RED, bevel=0)
    curve(p, [(-.44, .41, .10), (-.50, .20, .16), (-.62, .02, .22), (-.70, .012, .05), (-.60, .012, -.08)], .006, 'rubber', '1b1d1f')
    p.drip(c+ax*.44+Vector((0, 0, .20)), .10, .4, .8)
    p.grime((-.40, .42, 0), .3, .7)
    p.rusty(c+ax*-.36+Vector((0, 0, .24)), .16, .6)
    p.rusty(c+Vector((.2, .1, .33)), .08, .5)
    p.drip(c+ax*.44+Vector((-.1, 0, -.20)), .10, .4, .8)


def wheel(p, at, r, w, tint='a9b0b2', axis=Z):
    """A tyre with its tread and side wall, on a pressed rim with holes."""
    at = Vector(at)
    p.lathe(at, axis, [(-w*.34, r*.56), (-w*.50, r*.66), (-w*.50, r*.84), (-w*.36, r*.97), (0, r), (w*.36, r*.97), (w*.50, r*.84), (w*.50, r*.66), (w*.34, r*.56)], 'rubber', '26282a', 40, caps=False)
    f = facing(axis)
    for k in range(steps(p, 26, 0)):
        a = k*TAU/26
        for s in (-1, 1):
            p.box(at+f @ Vector((math.cos(a+s*.06)*r*.982, s*w*.22, math.sin(a+s*.06)*r*.982)), (.012, w*.40, r*.13), 'rubber', '26282a', 0, f @ turn(y=-math.degrees(a+s*.06)))
    p.lathe(at, axis, [(-w*.42, r*.58), (-w*.38, r*.54), (-w*.10, r*.50), (-w*.06, r*.22), (-w*.30, r*.18), (-w*.55, r*.17), (-w*.56, r*.10), (w*.56, r*.10), (w*.55, r*.17), (w*.30, r*.18), (w*.06, r*.22), (w*.10, r*.50), (w*.38, r*.54), (w*.42, r*.58)], 'lacquer', tint, 32, caps=False)
    if p.detail == 0:
        for s in (-1, 1):
            for k in range(5):
                a = k*TAU/5
                p.lathe(at+f @ Vector((math.cos(a)*r*.36, s*w*.085, math.sin(a)*r*.36)), axis*s, [(0, r*.07), (.001, r*.069), (.001, .0004)], 'plastic', '101214', 12, caps=False)


def generator(p):
    """1.9 x .9 x 1.15, soundproofed: skid with slots for the forks, doors with seals and locks, grilles, desk, exhaust, lifting eye."""
    p.size = 1024
    green, dark = '3f6f49', '23292c'
    for s in (-1, 1):
        section(p, (-.975, .075, s*.40), (.975, .075, s*.40), 'C', .10, .15, .006, 'lacquer', dark, Y)
        for x in (-.36, .36):
            p.box((x, .080, s*.4535), (.20, .075, .004), 'plastic', '090a0b', 0)
    for x in (-.93, .93):
        section(p, (x, .075, -.40), (x, .075, .40), 'C', .08, .14, .006, 'lacquer', dark, Y)
    p.box((0, .155, 0), (1.94, .012, .90), 'lacquer', dark, .001)
    body = [(-.93, .165), (.93, .165), (.93, 1.05), (.87, 1.13), (-.87, 1.13), (-.93, 1.05)]
    p.outline(body, .84, (0, 0, 0), IDENT, 'lacquer', green, .010)
    for s in (-1, 1):
        t = turn(y=0 if s > 0 else 180)
        q = lambda x, y, z=0.: t @ Vector((x, y, .42+z))
        for i in range(2):
            x = -.44+i*.88
            p.box(q(x, .615, .001), (.84, .86, .003), 'rubber', '101214', 0, t)
            panel(p, q(x, .615, .012), (.825, .845), .020, 'lacquer', green, [(-.06, -.12, .50, .40, .01)] if i == 0 else [], t, .025, .004)
            swing(p, q(x+.355, .68, .022), t, .12)
            for y in (.30, .93):
                hinge(p, q(x-.405, y, .022), Y, .08, .008)
        louvre(p, q(-.50, .495, .010), (.49, .39), 10, 'lacquer', '35603e', t, 40, .022, .0, '0b0d0e')
        p.picture('label_volt', q(.36, .93, .0224), (.34, .085), t)
        p.picture('sticker_red', q(.16, .80, .0224), (.11, .11), t)
        plate(p, q(.42, .40, .022), (.16, .10), t, 'plate_power')
        p.grime(q(0, .2, .01), 1., .7)
        p.drip(q(-.5, .30, .02), .2, .10, .7)
        p.drip(q(.8, 1.05, .0), .03, .5, .5, .6)
    e = turn(y=90)
    q = lambda x, y, z=0.: e @ Vector((x, y, .93+z))
    panel(p, q(0, .74, .010), (.60, .50), .020, 'lacquer', dark, [(0, .03, .50, .36, .012)], e, .02, .003)   # the desk, behind its window
    p.box(q(0, .77, .003), (.50, .36, .004), 'plastic', '39424a', 0, e)
    p.picture('panel_machine', q(-.09, .83, .0058), (.26, .173), e, glow=.8)
    for k in range(2):
        p.picture(f'gauge{k+1}', q(.15, .87-k*.12, .0060), (.095, .095), e)
        p.lathe(q(.15, .87-k*.12, .005), e @ Z, [(0, .052), (.006, .052), (.007, .047), (.002, .046)], 'chrome', 'b9bdc0', 28, caps=False)
    for k in range(5):
        p.lathe(q(-.20+k*.055, .665, .005), e @ Z, [(0, .013), (.005, .013), (.007, .009), (.012, .009), (.013, .0006)], 'plastic', ('58a06a', 'd9a92b', 'c9cdcb', 'c9cdcb', 'b2261d')[k], 16, caps=False)
    for k in range(4):                                      # sockets with their lids
        x = -.225+k*.15
        rbox(p, q(x, .38, .018), (.10, .12, .036), 'plastic', ('2c6fa8', '2c6fa8', 'b2261d', 'b2261d')[k], .012, .004, e, 'z')
        p.lathe(q(x, .375, .036), e @ Vector((0, .25, 1)), [(0, .036), (.018, .034), (.024, .028), (.025, .0006)], 'plastic', '1f2427', 24, caps=False)
    a = [q(-.225, .37, .07), q(-.225, .30, .13), q(-.20, .10, .17), q(-.10, .012, .20), q(.12, .012, .24), q(.26, .012, .16)]
    curve(p, a, .012, 'rubber', '1b1d1f')
    louvre(p, (-.931, .66, 0), (.62, .60), 12, 'lacquer', '35603e', turn(y=-90), 40, .022, .018, '0b0d0e')
    p.lathe((-.62, 1.13, .2), Y, [(0, .075), (.006, .075), (.010, .046), (.11, .046), (.11, .040), (.10, .038)], 'rust', '7d6253', 28, caps=False)
    p.outline(rr(.12, .12, .058, 5), .004, (-.605, 1.262, .2), turn(z=24) @ turn(x=90), 'rust', '7d6253', .001)
    p.box((-.665, 1.243, .2), (.012, .03, .03), 'rust', '7d6253', .001)
    p.box((0, 1.136, 0), (.26, .012, .14), 'steel', '7b8286', .002)
    p.bolts([(x, 1.142, z) for x in (-.10, .10) for z in (-.045, .045)], Y, .012)
    p.pipe([(-.05, 1.14, 0), (-.05, 1.20, 0), (.05, 1.20, 0), (.05, 1.14, 0)], .013, 'steel', '8f969a', bend=.05)
    p.lathe((.62, 1.13, -.2), Y, [(0, .05), (.010, .05), (.014, .042), (.034, .042), (.038, .036), (.038, .0006)], 'plastic', '15181a', 26, caps=False)
    p.rusty((-.62, 1.13, .2), .12, .7)
    p.dent((.45, .5, .44), .10, .005)


def site_hut(p):
    """A cabin, 4.8 x 2.3 x 2.5: frame of folded steel with cast corners, trapezoid sheet, door with its step, window behind bars, lamp, cooler."""
    p.size = 1024
    w, h, d, blue, white = 4.8, 2.5, 2.3, '2c5f8a', 'c9cdc9'
    p.box((0, h/2, 0), (w-.16, h-.30, d-.16), 'lacquer', white, 0)

    def ribs(n, span, tall, y, at, rot):                   # sheet folded into ribs
        q, pitch = [], span/n
        for k in range(n):
            x = -span/2+k*pitch
            q += [(x, 0), (x+pitch*.42, 0), (x+pitch*.54, .028), (x+pitch*.88, .028)]
        q += [(span/2, 0), (span/2, -.004), (-span/2, -.004)]
        p.outline(q, tall, at, rot @ turn(x=90) @ turn(z=0), 'lacquer', white, 0)
    door, win = (-1.86, -.84), (-.05, 1.55)
    k = steps(p, 1, 1, 0)
    if k:
        z = d/2-.080
        for a, b, y0, y1 in ((-w/2+.14, door[0], .18, h-.16), (door[1], win[0], .18, h-.16), (win[1], w/2-.14, .18, h-.16), (win[0], win[1], .18, .93), (win[0], win[1], 1.97, h-.16)):
            ribs(max(1, round((b-a)/.19)), b-a, y1-y0, 0, ((a+b)/2, (y0+y1)/2, z), IDENT)
        ribs(23, w-.28, h-.34, 0, (0, h/2+.01, -z), turn(y=180))
        for s in (-1, 1):
            ribs(11, d-.28, h-.34, 0, (s*(w/2-.08), h/2+.01, 0), turn(y=90*s))
    for x in (-w/2+.07, w/2-.07):
        for z in (-d/2+.07, d/2-.07):
            p.box((x, h/2, z), (.14, h-.24, .14), 'lacquer', blue, .008)
            for y in (.06, h-.06):                         # the castings it is lifted by
                p.box((x, y, z), (.17, .12, .17), 'cast', '2a5377', .010)
                for m, r in ((X*math.copysign(1, x), 90), (Z*math.copysign(1, z), 0)):
                    p.outline(rr(.045, .075, .022, 5), .003, Vector((x, y, z))+m*.0852, facing(m) @ turn(x=-90), 'plastic', '0b0d0e', 0)
    for y, t in ((.085, .17), (h-.085, .17)):
        for z in (-d/2+.055, d/2-.055):
            section(p, (-w/2+.15, y, z), (w/2-.15, y, z), 'C', .10, t, .006, 'lacquer', blue, Y, 0)
            p.box((0, y, z), (w-.30, t-.012, .096), 'lacquer', blue, .004)
        for x in (-w/2+.055, w/2-.055):
            p.box((x, y, 0), (.10, t-.012, d-.30), 'lacquer', blue, .004)
    p.box((0, h-.02, 0), (w-.2, .02, d-.2), 'lacquer', 'b0b6b5', 0)
    z = d/2-.045
    panel(p, (-1.35, 1.185, z), (1.02, 2.03), .075, 'lacquer', 'b9bfbf', [(0, -.01, .90, 1.93, .004)], IDENT, 0, .004)
    p.box((-1.35, 1.18, z-.010), (.89, 1.92, .05), 'lacquer', 'cfd3d0', .004)
    panel(p, (-1.35, 1.70, z+.0165), (.50, .50), .012, 'plastic', '22282b', [(0, 0, .43, .43, .01)], IDENT, .02, .002)
    p.box((-1.35, 1.70, z+.0155), (.44, .44, .003), 'black_glass', '22343b', 0)
    louvre(p, (-1.35, .42, z+.019), (.50, .20), 7, 'lacquer', 'b9bfbf', IDENT, 38, .012, .012)
    for y in (.45, 1.18, 1.92):
        hinge(p, (-1.80, y, z+.040), Y, .10, .010)
    p.box((-1.00, 1.12, z+.018), (.045, .21, .010), 'steel', STEEL_, .003)
    p.pipe([(-1.00, 1.15, z+.02), (-1.00, 1.15, z+.065), (-1.12, 1.15, z+.065)], .009, 'steel', STEEL_, bend=.014)
    lock(p, (-1.00, 1.06, z+.023), IDENT, .012)
    panel(p, (.75, 1.45, z), (1.60, 1.04), .075, 'lacquer', 'b9bfbf', [(-.385, 0, .72, .92, .004), (.385, 0, .72, .92, .004)], IDENT, 0, .004)
    for s in (-1, 1):
        panel(p, (.75+s*.385, 1.45, z+.004), (.715, .915), .028, 'plastic', 'd6d8d4', [(0, 0, .62, .82, .004)], IDENT, 0, .003)
        p.box((.75+s*.385, 1.45, z), (.63, .83, .006), 'black_glass', '2b4048', 0)
        p.box((.75+s*.385, 1.10, z-.012), (.62, .02, .004), 'fabric', 'd8d2c2', 0)
    p.box((.75, .915, z+.055), (1.66, .020, .085), 'aluminium', 'b4babd', .003, turn(x=6))
    for k in range(9):                                     # bars
        p.cyl((.75-.72+k*.18, 1.45, z+.062), Y, .0065, 1.02, 'lacquer', blue, bevel=0)
    for y in (1.00, 1.45, 1.90):
        p.box((.75, y, z+.062), (1.56, .025, .006), 'lacquer', blue, .001)
    p.box((.75, 2.17, d/2-.040), (1.50, .30, .008), 'aluminium', 'c3c9cb', .001)
    p.picture('label_safety', (.75, 2.17, d/2-.0355), (1.48, .29))
    p.box((-1.35, 2.300, d/2+.02), (.30, .03, .05), 'plastic', '22282b', .004)
    p.box((-1.35, 2.275, d/2+.028), (.26, .025, .06), 'glow', 'fff0d8', .006, glow=1.)
    for k in range(2):                                     # step of grating
        p.box((-1.35, .10-.0+k*0, d/2+.16), (.90, .025, .28), 'chequer', '8c9498', .002)
    for s in (-1, 1):
        p.outline([(0, 0), (.30, 0), (.30, .09), (0, .09)], .006, (-1.35+s*.45, 0, d/2+.02), turn(y=-90), 'galvanised', 'a9b0b4', 0)
    c = Vector((w/2+.12, 1.75, .30))                       # the cooler at its end
    for s in (-1, 1):
        section(p, c+Vector((-.14, -.30, s*.24)), c+Vector((.18, -.30, s*.24)), 'L', .04, .04, .004, 'galvanised', GALV)
    rbox(p, c, (.26, .56, .78), 'lacquer', 'cfd3d0', .02, .005)
    e = turn(y=90)
    p.lathe(c+Vector((.129, 0, .10)), X, [(0, .235), (.004, .235), (.006, .225), (-.03, .21), (-.03, .0006)], 'plastic', '15181a', 40, caps=False)
    fan(p, c+Vector((.108, 0, .10)), X, .19, 5)
    guard(p, c+Vector((.134, 0, .10)), X, .23, 8, 6)
    curve(p, [c+Vector((-.05, -.20, .40)), c+Vector((-.06, -.35, .43)), c+Vector((-.14, -.45, .42))], .012, 'rubber', 'c9cdcb')
    p.drip((-w/2+.07, h-.12, d/2), .05, 1.2, .6, .8)
    p.drip((w/2-.07, .9, d/2), .05, .6, .5, .8)
    p.grime((0, .15, d/2), 2., .7)
    p.dent((w/2-.6, .7, d/2-.05), .14, .010)


def drum_cable(p):
    """A cable reel on its side rims: planks held by staves, bolts through, cable in layers, its end tied down."""
    c = Vector((0, .55, 0))
    n = 7
    for s in (-1, 1):
        for k in range(n):                                 # a disc cut out of planks
            x0, x1 = -.55+k*1.1/n+.0015, -.55+(k+1)*1.1/n-.0015
            m = steps(p, 6, 3, 2)
            top = [(x0+(x1-x0)*i/m, math.sqrt(max(0, .55**2-(x0+(x1-x0)*i/m)**2))) for i in range(m+1)]
            p.outline([(x, -y) for x, y in top]+[(x, y) for x, y in top[::-1]], .030, c+Z*s*.375, turn(z=90 if s > 0 else 78), 'boards', ('a5825a', '99774f', 'ad8a62')[k*2 % 3], .002)
        for q in (-.26, .26):
            t = turn(z=0 if s > 0 else -12)
            p.box(c+t @ Vector((q, 0, s*.400)), (.13, .80, .022), 'boards', '94724b', .003, t, along='y')
            if p.detail == 0:
                p.bolts([c+t @ Vector((q+a, b, s*.411)) for a in (-.035, .035) for b in (-.33, -.15, .0, .15, .33)], Z*s, .008, 'steel', '7d8488')
        p.lathe(c+Z*s*.390, Z*s, [(0, .075), (.010, .075), (.012, .055), (-.06, .050)], 'steel', '7b8286', 28, caps=False)
        for k in range(3):
            a = k*TAU/3+.4
            p.bolts([c+Vector((math.cos(a)*.17, math.sin(a)*.17, s*.411))], Z*s, .016, 'steel', '8f969a')
    p.cyl(c, Z, .20, .70, 'boards', '8d6d49', bevel=0)
    m = steps(p, 21, 9, 3)
    for k in range(m):
        z = -.345+(k+.5)*.69/m
        w = .69/m
        p.ring(c+Z*z, Z, .395-(.017 if k in (0, 1, m-1) else 0), w*.56, 'rubber', '202326', steps(p, 44, 26, 14), steps(p, 7, 5, 4))
    p.cyl(c, Z, .375, .68, 'rubber', '17191b', bevel=0)
    curve(p, [c+Vector((.10, .395, .20)), c+Vector((.30, .34, .24)), c+Vector((.44, .10, .30)), c+Vector((.50, -.20, .32)), c+Vector((.52, -.46, .30)), c+Vector((.56, -.53, .20)), c+Vector((.55, -.535, .05))], .0165, 'rubber', '202326')
    p.lathe(c+Vector((.55, -.535, .05)), Vector((-.01, 0, -.15)), [(0, .0165), (.0005, .012), (.02, .012), (.02, .0006)], 'chrome', 'c07a45', 16, caps=False)
    p.picture('label_freight', c+Vector((0, .20, .4125)), (.15, .10))


def formwork(p):
    """Panels stacked flat: 2.4 x 1.2: ply faced in resin, its battens, clamps on top, crusts of concrete."""
    p.size = 1024
    r = p.random
    for k in range(7):
        q = Vector((r.uniform(-.05, .05), .066+k*.075, r.uniform(-.04, .04)))
        a = turn(y=r.uniform(-2.5, 2.5))
        p.box(q, (2.4, .021, 1.2), 'plywood', ('8d5a34', 'a5793f', '7a4a2c')[k % 3], .0015, a)
        for z in (-.5, 0, .5):
            p.box(q-Y*.035+a @ Vector((0, 0, z)), (2.4, .046, .07), 'boards', ('c2a06a', 'b4935f', 'bd9a66')[(k+int(z*2)) % 3], .003, a, along='x')
        for z in (-1, 1):                                  # its edge, painted
            p.box(q+a @ Vector((0, 0, z*.6004)), (2.396, .017, .001), 'lacquer', 'd9a92b' if k % 2 else 'b2261d', 0, a)
        if p.detail == 0:
            for x in (-.9, 0, .9):
                p.lathe(q+a @ Vector((x, .0106, -.25)), Y, [(0, .013), (.0004, .0125), (.0004, .0004)], 'plastic', '14110d', 12, caps=False)
    y = .066+6*.075+.0106
    for k in range(3):                                     # clamps left on it
        t, c = turn(y=(20, 74, -30)[k]), Vector((-.7+k*.62, y+.012, (.1, -.2, .18)[k]))
        section(p, c-t @ X*.28, c+t @ X*.28, 'C', .024, .044, .004, 'galvanised', '8f969a')
        for s in (-1, 1):
            p.box(c+t @ Vector((s*.25, .006, .05)), (.045, .030, .13), 'cast', 'b2261d' if k != 1 else '8f969a', .004, t)
        p.lathe(c+t @ Vector((.25, .0, .12)), t @ Z, [(0, .010), (.09, .010)], 'galvanised', 'a9aeb2', 12)
        p.lathe(c+t @ Vector((.25, .0, .185)), t @ Z, [(0, .026), (.012, .026), (.016, .018)], 'galvanised', 'a9aeb2', 6, exact=True)
    for k in range((22, 8, 0)[p.detail]):                  # crusts
        x, z, s = r.uniform(-1.1, 1.1), r.uniform(-.5, .5), r.uniform(.012, .05)
        p.lathe((x, y-.0005, z), Y, [(0, s), (.004, s*.8), (.007, s*.3), (.007, .0006)], 'concrete', 'a5a29a', 7, caps=False)


def tubes(p):
    """A stack of pipes held by chocks, 3 m: with their sockets, caps on some, strapped."""
    p.size = 1024
    for x in (-1., 1.):
        p.box((x, .045, 0), (.10, .09, 1.1), 'boards', '9c7a52', .004, along='z')
        for s in (-1, 1):
            p.outline([(0, 0), (.13, 0), (.02, .13), (0, .13)], .09, (x, .09, s*.52), turn(y=90 if s > 0 else -90), 'boards', '8d6d49', .003)
    n, r, tops = 4, .108, []
    y, k = .09, n
    while k > 1:
        for i in range(k):
            z = (i-(k-1)/2)*.222
            e = p.random.uniform(-.05, .05)
            flip = 1 if (i+k) % 2 else -1
            t = ('b8622a', 'b05c26', 'bd692f')[(i*2+k) % 3]
            c = Vector((e, y+r, z))
            p.lathe(c, X*flip, [(-1.5, r-.010), (-1.5, r), (1.34, r), (1.352, r+.008), (1.40, r+.014), (1.44, r+.008), (1.5, r+.008), (1.5, r-.003), (1.36, r-.004), (1.34, r-.010)], 'plastic', t, 40, caps=False)
            p.lathe(c, X*flip, [(1.34, r-.010), (.9, r-.010), (.9, .0006)], 'plastic', '3a1f10', 24, caps=False)
            p.lathe(c, X*flip, [(-.9, .0006), (-.9, r-.010), (-1.5, r-.010)], 'plastic', '3a1f10', 24, caps=False)
            if (i*3+k) % 4 == 1:
                p.lathe(c, X*-flip, [(1.47, r+.001), (1.47, r+.004), (1.512, r+.004), (1.516, r-.004), (1.508, r-.02), (1.508, .0006)], 'plastic', '2c6fa8', 32, caps=False)
            if i == k-1 and p.detail < 2:
                p.box(c+Vector((.2, 0, r+.0003)), (.34, .024, .0008), 'paper', 'e6e2d6', 0)
            tops.append((c, k))
        y += .193
        k -= 1
    for x in (-.62, .62):                                  # straps
        q = [Vector((x, .09, -.445)), Vector((x, .20, -.448)), Vector((x, .09+.386+r*1.6, -.21)), Vector((x, .09+.386+r*2+.003, -.10)), Vector((x, .09+.386+r*2+.003, .10)), Vector((x, .09+.386+r*1.6, .21)), Vector((x, .20, .448)), Vector((x, .09, .445))]
        for a, b in zip(q, q[1:]):
            p.beam(a, b, .025, .0016, 'fabric', 'd97a1c', 0)
        p.box((x, .09+.386+r*2+.010, .03), (.05, .016, .09), 'steel', '7b8286', .003)
    p.grime((0, .1, .4), 1.2, .6)


def barrow(p):
    """A pressed tray with rolled lip, frame of one bent tube, stays, tyre, grips, and mortar gone hard."""
    p.size = 1024
    green, m = '3f7448', steps(p, 6, 3, 2)
    lo, hi = rr(.62, .42, .10, m), rr(.94, .64, .15, m)
    n = len(lo)

    def tray(u, v):
        i = round(u*n) % n
        a, b = lo[i], hi[i]
        k = v**.85
        x = a[0]+(b[0]-a[0])*k+(.0 if a[0] < 0 else .02*k)
        return (x, .30+.285*v-.02*(a[0] > .2)*(1-v), a[1]+(b[1]-a[1])*k)
    surface(p, tray, n, 4, 'lacquer', green, .003, around=True)
    p.outline(lo, .003, (0, .300, 0), turn(x=-90), 'lacquer', green, 0)
    p.pipe([Vector(tray(i/n, 1.)) for i in range(n)]+[Vector(tray(0, 1.))], .009, 'lacquer', green, bend=-1, caps=False)
    r = p.random
    ph = r.uniform(0, 6)
    inner = [(x*1.17, z*1.17) for x, z in lo]
    surface(p, lambda u, v: (inner[round(u*n) % n][0]*v+.01, .435+.035*(1-v)**1.2+.010*math.sin(u*TAU*3+v*7+ph)*v*(1-v)*4, inner[round(u*n) % n][1]*v), n, 5, 'concrete', '9d9a92', around=True)
    for s in (-1, 1):                                      # one tube, from grip to axle and back
        p.pipe([(-1.02, .575, s*.285), (-.62, .455, s*.275), (-.30, .275, s*.22), (.30, .262, s*.16), (.64, .19, s*.075)], .0165, 'lacquer', '4a5256', bend=.12)
        p.lathe((-.98, .563, s*.284), Vector((-1, .30, .025*s)), [(0, .0175), (.004, .023), (.12, .024), (.135, .026), (.142, .020), (.143, .0006)], 'rubber', '1d1f21', 20, caps=False)
        p.pipe([(-.44, .345, s*.245), (-.46, .02, s*.27), (-.36, .015, s*.27), (-.12, .268, s*.20)], .0135, 'lacquer', '4a5256', bend=.035)
        p.pipe([(.64, .19, s*.075), (.60, .30, s*.10), (.40, .47, s*.16)], .009, 'lacquer', '4a5256', bend=.05)
        p.bolts([(x, .312, s*.15) for x in (-.18, .18)], Y, .010)
        p.box((.64, .19, s*.075), (.05, .05, .010), 'steel', '7b8286', .003)
    p.pipe([(-.45, .10, -.262), (-.45, .10, .262)], .010, 'lacquer', '4a5256')
    p.cyl((.64, .19, 0), Z, .010, .18, 'steel', '8f969a', bevel=0)
    wheel(p, (.64, .19, 0), .19, .085)
    p.drip((.1, .585, .32), .10, .22, .9)
    p.drip((-.2, .585, -.32), .08, .20, .9)
    p.rusty((-.3, .30, .2), .10, .7)
    p.rusty((.3, .33, -.2), .12, .8)
    p.dent((.1, .45, .27), .08, .006)
    p.dent((-.25, .47, -.28), .06, .005)


def flood(p):
    """Lights on a tripod: legs with their brace, telescoping mast, collars, two heads with fins, visor and cable."""
    p.lathe((0, .60, 0), Y, [(0, .026), (.0, .034), (.06, .034), (.062, .026)], 'cast', '3a4044', 22, caps=False)
    for i in range(3):
        a = i*TAU/3+.5
        e = Vector((math.cos(a), 0, math.sin(a)))
        for s in (-1, 1):
            v = Vector((-e.z, 0, e.x))*s*.016
            p.pipe([e*.035+Y*.96+v, e*.56+Y*.03+v*.6], .0095, 'lacquer', YELLOW)
        p.beam(e*.03+Y*.63, e*.315+Y*.50, .008, .020, 'steel', '8f969a', .001)
        p.lathe(e*.575+Y*0, Y, [(0, .026), (.018, .026), (.034, .016), (.036, .0006)], 'rubber', '1d1f21', 18, caps=False)
        p.bolts([e*.315+Y*.50+Vector((-e.z, 0, e.x))*.012], Vector((-e.z, 0, e.x)), .007)
    p.lathe((0, .98, 0), Y, [(-.03, .024), (-.028, .040), (.028, .040), (.030, .024)], 'cast', '3a4044', 22, caps=False)
    p.cyl((0, .93, 0), Y, .019, .98, 'lacquer', YELLOW, bevel=.001)
    p.cyl((0, 1.63, 0), Y, .0145, .46, 'steel', 'a9afb2', bevel=0)
    p.lathe((0, 1.42, 0), Y, [(-.028, .019), (-.026, .027), (.026, .027), (.028, .016)], 'cast', '3a4044', 20, caps=False)
    p.cyl((.036, 1.42, 0), X, .005, .045, 'steel', '8f969a', bevel=0)
    p.lathe((.056, 1.42, 0), X, [(0, .008), (.004, .018), (.014, .018), (.018, .010)], 'plastic', '1b1d1f', 7, exact=True)
    section(p, (-.45, 1.86, 0), (.45, 1.86, 0), 'box', .035, .035, .002, 'lacquer', YELLOW)
    p.box((0, 1.85, 0), (.07, .08, .055), 'cast', '3a4044', .004)
    t = turn(x=14)
    for x in (-.24, .24):
        c = Vector((x, 2.0, .055))
        q = lambda a, b, z: c+t @ Vector((a, b, z))
        p.pipe([q(-.185, 0, 0), q(-.185, -.10, -.02), Vector((x-.10, 1.882, 0)), Vector((x+.10, 1.882, 0)), q(.185, -.10, -.02), q(.185, 0, 0)], .007, 'steel', '7b8286', bend=.025, thin=.6)
        rbox(p, c, (.35, .25, .050), 'cast', '2b3134', .02, .005, t, 'z')
        for k in range(steps(p, 15, 8, 0)):
            p.box(q(-.150+k*.300/steps(p, 14, 7, 1), 0, -.040), (.004, .21, .034), 'cast', '2b3134', 0, t)
        panel(p, q(0, 0, .028), (.35, .25), .010, 'cast', '2b3134', [(0, 0, .30, .20, .012)], t, .02, .002)
        p.box(q(0, 0, .0262), (.302, .202, .002), 'glow', 'fff0d8', 0, t, glow=1.6)
        for i in range(5 if p.detail == 0 else 0):         # the grid of its lenses
            p.box(q(-.10+i*.05, 0, .0276), (.0025, .20, .001), 'plastic', 'b9b2a4', 0, t)
        for i in range(3 if p.detail == 0 else 0):
            p.box(q(0, -.05+i*.05, .0277), (.30, .0025, .001), 'plastic', 'b9b2a4', 0, t)
        for s in (-1, 1):
            p.lathe(q(s*.176, 0, 0), t @ (X*s), [(0, .014), (.010, .014), (.012, .022), (.026, .022), (.028, .016)], 'plastic', '1b1d1f', 14)
        gland(p, q(.0, -.05, -.030), t @ -Z, .007)
        curve(p, [q(0, -.05, -.05), q(0, -.12, -.085), Vector((x*.5, 1.80, -.05)), Vector((x*.12, 1.72, -.022))], .0045, 'rubber', '1b1d1f')
    curve(p, [(.0, 1.72, -.022), (.03, 1.45, -.034), (-.02, 1.10, -.045), (.02, .72, -.05), (.05, .30, -.12), (.16, .012, -.24), (.35, .010, -.22), (.42, .010, .02)], .0055, 'rubber', '1b1d1f')
    p.lamp((0, 1.97, .2), (0, -.35, 1), (16., 12.6, 8.2), 11., .5)


def debris_net(p):
    """A lattice of orange plastic between two posts: 2.4 x 1.1; it sags where nothing holds it, tied with wire."""
    for x in (-1.2, 1.2):
        section(p, (x, .02, 0), (x, 1.14, 0), 'box', .045, .045, .003, 'lacquer', '4a5256', Z)
        p.box((x, .010, 0), (.30, .020, .30), 'cast', '5d6468', .004)
        p.lathe((x, 1.14, 0), Y, [(0, .024), (.012, .026), (.022, .020), (.026, .0006)], 'plastic', 'e0601c', 4, caps=False)
        p.outline([(0, 0), (.09, 0), (0, .10)], .006, (x, .020, .022), turn(y=-90), 'lacquer', '4a5256', 0)
    for y in (.17, 1.05):
        cable(p, (-1.18, y+.02, .024), (1.18, y+.02, .024), .0028, .045, 'steel', '7b8286')
    sag = lambda x, y: (-.045*(1-(x/1.18)**2)*(.4+.6*y/1.1), .026+.045*math.sin(x*2.1+.6)*math.sin(y*2.4)*(1-(x/1.18)**4))

    def strip(a, b, w, across):
        n = steps(p, 18, 9, 4) if across else steps(p, 8, 4, 2)

        def f(u, v):
            x, y = a[0]+(b[0]-a[0])*u, a[1]+(b[1]-a[1])*u
            dy, z = sag(x, y)
            return (x+(0 if across else (v-.5)*w), y+dy+((v-.5)*w if across else 0), z)
        surface(p, f, n, 1, 'plastic', 'd9601f', .0022, soft=None, fine=True)
    rows, cols = steps(p, 9, 9, 5), steps(p, 25, 25, 13)
    for k in range(rows):
        y = .16+k*.90/(rows-1)
        strip((-1.18, y), (1.18, y), .030 if k in (0, rows-1) else .017, True)
    for k in range(cols):
        x = -1.17+k*2.34/(cols-1)
        strip((x, .15), (x, 1.07), .015, False)
    for x in (-1.2, 1.2):
        for y in (.20, .62, 1.02):
            p.pipe([(x-.03, y, .028), (x+.028, y+.01, .026), (x+.028, y+.012, -.026), (x-.028, y+.01, -.026), (x-.03, y, .028)], .0018, 'steel', '9aa0a4', bend=.006, caps=False)


def buckets(p):
    """Three: ribs under the lip, wire handle with its grip, mortar inside, a trowel in one, a float leaning."""
    for i, (x, z, c, a) in enumerate(((-.18, 0, '2b3134', 30), (.16, .1, '2b3134', -50), (.05, -.24, 'cfd3d0', 80))):
        o = Vector((x, 0, z))
        p.lathe(o, Y, [(.004, .100), (.0, .106), (.006, .110), (.225, .139), (.226, .150), (.231, .150), (.232, .140), (.250, .142), (.251, .152), (.256, .152), (.257, .143), (.285, .147), (.287, .156), (.300, .156), (.302, .150), (.296, .143), (.02, .105), (.02, .0006)], 'plastic', c, 44, caps=False)
        full = (.20, .14, .24)[i]
        rim = .105+.038*(full-.02)/.276
        n = steps(p, 24, 14, 8)
        surface(p, lambda u, v: o+Vector((math.cos(u*TAU)*rim*v, full+.018*(1-v)*math.sin(i+2)+.006*math.sin(u*TAU*3+v*5)*v*(1-v)*4, math.sin(u*TAU)*rim*v)), n, 4, 'concrete' if i < 2 else 'gloss', ('9a968c', '8f8c85', '6d7f86')[i], around=True)
        t = turn(y=a)
        q = lambda u, v, w: o+t @ Vector((u, v, w))
        for s in (-1, 1):
            p.lathe(q(s*.146, .262, 0), t @ (X*s), [(0, .016), (.010, .014), (.014, .006)], 'plastic', c, 14)
        pts = [q(math.cos(b)*.157, .262-.085*math.sin(b)*.35, math.sin(b)*.157) for b in [math.pi*k/12 for k in range(13)]]
        p.pipe(pts, .0021, 'galvanised', 'a9aeb2', bend=-1, caps=False)
        p.pipe(pts[5:8], .0085, 'plastic', '1b1d1f', bend=-1)
        p.drip(o+Vector((.1, .30, .11)), .05, .18, .9)
    e, t = Vector((-.18, .215, .0)), turn(z=58, y=25)
    p.outline([(0, -.05), (.13, 0), (0, .05)], .0016, e, t @ turn(x=90), 'steel', '9aa0a4', 0)
    p.pipe([e+t @ Vector((.0, 0, 0)), e+t @ Vector((-.03, .035, 0)), e+t @ Vector((-.05, .035, 0))], .004, 'steel', '8f969a', bend=.01)
    p.lathe(e+t @ Vector((-.045, .035, 0)), t @ -X, [(0, .009), (.02, .013), (.07, .015), (.11, .012), (.115, .0006)], 'oak', 'a5703f', 16, caps=False)
