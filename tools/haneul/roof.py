"""What stands on the roofs: air, water, power and aerials. All in metres."""
import math
from kit import Prop, turn, facing, Vector, X, Y, Z

WHITE, CREAM, GREY, STEEL, DARK, GALV = 'e4e4de', 'd8d3c4', '9aa0a2', 'aab0b4', '2c3033', 'c2c8cb'


def louvres(p, at, size, count, mat, tint, rot=turn(), tilt=38, depth=.05, back='202427'):
    """A framed set of slats in the plane x, y of `rot`."""
    at, (w, h) = Vector(at), size
    p.box(at-rot @ Vector((0, 0, depth*.7)), (w, h, .01), 'plastic', back, 0, rot)
    if p.detail == 2:
        count //= 3
    for i in range(count):
        y = -h/2+(i+.5)*h/count
        p.box(at+rot @ Vector((0, y, 0)), (w, .008, h/count*1.15), mat, tint, 0, rot @ turn(x=tilt))
    for s in (-1, 1):
        p.box(at+rot @ Vector((s*w/2, 0, 0)), (.03, h+.03, depth), mat, tint, .004, rot)
        p.box(at+rot @ Vector((0, s*h/2, 0)), (w+.03, .03, depth), mat, tint, .004, rot)


def fan(p, at, axis, r, tint=GREY, blades=5, guard=True):
    """A fan in its throat, with the wire guard in front."""
    at, axis = Vector(at), Vector(axis).normalized()
    f = facing(axis)
    p.lathe(at-axis*.06, axis, [(-.09, r*.96), (.03, r*.98), (.06, r*1.07), (.045, r*1.07), (.0, r*.99)], 'plastic', DARK, 32, caps=False)
    p.cyl(at-axis*.135, axis, r*.97, .01, 'plastic', '141618', 32, 0)
    p.cyl(at-axis*.06, axis, r*.24, .07, 'plastic', '33383b', 16)
    for i in range(blades if p.detail < 2 else 0):
        a = i*2*math.pi/blades
        d = f @ Vector((math.cos(a), 0, math.sin(a)))
        frame = facing(d) @ turn(y=34)
        p.box(at-axis*.065+d*r*.58, (r*.55, r*.74, .008), 'plastic', '454c50', .003, frame)
    if guard and p.detail == 0:
        for k in range(1, 8):
            p.ring(at, axis, r*k/7.2, .0028, 'aluminium', tint, 32, 4)
        for i in range(8):
            a = i*math.pi/8
            d = f @ Vector((math.cos(a), 0, math.sin(a)))
            p.beam(at-d*r*1.02+axis*.004, at+d*r*1.02+axis*.004, .005, .005, 'aluminium', tint, 0)
        p.cyl(at+axis*.006, axis, r*.16, .008, 'plastic', tint, 20)


def condenser(p, fans=1, tint=WHITE):
    """A wall-hung kind of air conditioner, on its concrete feet."""
    w, d, h = .94, .36, .74 if fans == 1 else 1.36
    for s in (-1, 1):
        p.box((s*.32, .05, 0), (.14, .10, .46), 'concrete', 'a9a69e', .012)
        p.box((s*.32, .115, 0), (.05, .03, .42), 'galvanised', GALV, .003)
        p.bolts([(s*.32, .135, z) for z in (-.17, .17)], Y)
    b = .13
    p.box((0, b+h/2, 0), (w, h, d), 'lacquer', tint, .018)
    p.box((0, b+h+.006, 0), (w+.012, .014, d+.012), 'lacquer', tint, .005)
    p.box((.335, b+h/2, d/2+.002), (.235, h-.05, .008), 'lacquer', tint, .004)
    for i in range(fans):
        fan(p, (-.12, b+.37+i*.62, d/2+.018), Z, .265)
    louvres(p, (0, b+h/2, -d/2-.006), (w*.86, h*.84), 22 if fans == 1 else 38, 'aluminium', '8c9296', turn(y=180), 25, .02, '30363a')
    louvres(p, (-w/2-.004, b+h/2, 0), (d*.7, h*.8), 14, 'aluminium', '8c9296', turn(y=-90), 25, .02, '30363a')
    # The side where the copper comes out, under its cover.
    p.box((w/2+.03, b+.17, .02), (.07, .24, .2), 'lacquer', tint, .012)
    p.box((w/2+.004, b+h*.62, .08), (.012, .12, .09), 'plastic', DARK, .004)
    for s, r in ((-1, .021), (1, .015)):
        p.pipe([(w/2+.05, b+.16, .02+s*.035), (w/2+.15, b+.16, .02+s*.035), (w/2+.15, .06, .02+s*.035), (w/2+.15, .06, -.5)], r, 'plastic', 'c9c6ba', 10, .05)
    p.pipe([(w/2+.02, b+h*.6, .08), (w/2+.10, b+h*.55, .08), (w/2+.12, b+.3, .06), (w/2+.12, .05, -.1), (w/2+.12, .05, -.5)], .008, 'rubber', '24272a', 6, .08)
    p.box((.335, b+h-.13, d/2+.0075), (.13, .035, .002), 'plastic', '2a6f9e', 0)
    p.box((.335, b+h-.30, d/2+.0075), (.10, .13, .002), 'plastic', 'f1f1ec', 0)
    if p.detail == 0:
        for k in range(6):
            p.box((.335, b+h-.25-.018*k, d/2+.009), (.075, .004, .001), 'plastic', '5a6064', 0)
        p.bolts([(x, y, d/2+.006) for x in (.235, .435) for y in (b+.04, b+h-.04)], Z, .006)
    for s in (-1, 1):
        p.box((s*.36, b-.004, 0), (.09, .012, d+.05), 'lacquer', tint, .003)


def condenser2(p):
    condenser(p, 2)


AMBER = 'd9a11c'


def chiller(p):
    """The large one of the cooling yard: a V of coils under three fans, on a steel frame."""
    w, d = 4.2, 2.1
    for z in (-1, 1):
        p.box((0, .20, z*(d/2-.08)), (w, .16, .1), 'lacquer', '4c5458', .006)
        for x in (-1.9, -.65, .65, 1.9):
            p.box((x, .06, z*(d/2-.08)), (.22, .12, .24), 'concrete', 'a4a199', .012)
            p.cyl((x, .125, z*(d/2-.08)), Y, .05, .03, 'rubber', '1c1e20', 12)
    p.box((0, .30, 0), (w-.02, .05, d-.02), 'chequer', '8d9498', 0)
    for x in (-w/2+.05, -w/2+1.42, w/2-1.42, w/2-.05):
        for z in (-1, 1):
            p.box((x, 1.17, z*(d/2-.05)), (.08, 1.7, .08), 'lacquer', AMBER, .008)
    for i, x in enumerate((-1.37, 0, 1.37)):
        for s in (-1, 1):
            # Each coil leans outwards; behind it, the fins.
            r = turn(x=s*17)
            c = Vector((x, 1.18, s*.62))
            p.box(c, (1.3, 1.52, .07), 'aluminium', '777d80', .004, r)
            if p.detail < 2:
                for k in range(34 if p.detail == 0 else 12):
                    p.box(c+r @ Vector(((k+.5)/(34 if p.detail == 0 else 12)*1.24-.62, 0, s*.038)), (.008, 1.46, .012), 'aluminium', '4a5054', 0, r)
            for k in range(5 if p.detail == 0 else 0):
                p.pipe([c+r @ Vector((-.67, .6-k*.3, 0)), c+r @ Vector((-.71, .6-k*.3, 0)), c+r @ Vector((-.71, .45-k*.3, 0)), c+r @ Vector((-.67, .45-k*.3, 0))], .011, 'rust', 'b87a50', 6, .03)
        fan(p, (x, 2.16, 0), Y, .56, 'c9cdcc', 6)
    p.box((0, 2.05, 0), (w, .14, d), 'lacquer', AMBER, .012)
    for x in (-1.37, 0, 1.37):
        p.lathe((x, 2.13, 0), Y, [(-.02, .60), (.10, .60), (.13, .63), (.13, .575), (-.02, .575)], 'lacquer', '3a4043', 36, caps=False, closed=True)
    # Compressors and the shell of the exchanger, seen under the coils.
    for x in (-1.0, .1):
        p.lathe((x, .72, .12), Y, [(-.38, .17), (-.36, .19), (.26, .19), (.34, .13), (.36, .05)], 'lacquer', '23282b', 20)
        p.pipe([(x, 1.06, .12), (x, 1.24, .12), (x+.42, 1.24, .12), (x+.42, .9, -.24)], .035, 'rust', 'b0744c', 10, .12)
    p.cyl((-.2, .62, -.30), X, .19, 2.9, 'rubber', '2b2f31', 20, .02)
    p.box((w/2+.13, 1.12, 0), (.26, 1.62, 1.1), 'lacquer', AMBER, .014)
    p.box((w/2+.265, 1.12, 0), (.012, 1.5, .98), 'lacquer', AMBER, .004)
    for y in (.6, 1.6):
        p.box((w/2+.28, y, .42), (.02, .1, .035), 'chrome', 'c0c4c6', .004)
    p.box((w/2+.275, 1.52, -.12), (.006, .22, .34), 'black_glass', '1b2a30', .002)
    p.box((w/2+.277, 1.56, -.05), (.006, .03, .12), 'glow', '58e08a', 0, glow=1.5)
    p.box((w/2+.274, 1.05, -.12), (.004, .20, .20), 'plastic', 'f2c21a', .001)
    for z in (-.45, .45):
        p.pipe([(-w/2+.4, .55, z*.6), (-w/2-.12, .55, z*.6), (-w/2-.12, .55, z)], .075, 'aluminium', 'b6bcc0', 14, .16)
        p.cyl((-w/2-.12, .55, z*1.12), Z, .125, .03, 'steel', '9aa0a4', 20)
        p.ring((-w/2-.12, .88, z*.8), Y, .085, .012, 'lacquer', 'b2261d', 20)
        p.cyl((-w/2-.12, .72, z*.8), Y, .014, .32, 'chrome', 'b9bdc0', 8)


def blower(p):
    """A centrifugal fan: the snail, its motor and the belt under a guard."""
    p.box((0, .07, 0), (2.1, .14, 1.5), 'concrete', 'a29f97', .015)
    for z in (-.5, .5):
        p.box((0, .20, z), (1.9, .12, .1), 'lacquer', '3d4a50', .005)
    # The casing is a spiral.
    n, pts = 40 if p.detail == 0 else 20 if p.detail == 1 else 12, []
    for i in range(n+1):
        a = -math.pi/2+i/n*2*math.pi*.80
        r = .52+.26*i/n
        pts.append((math.cos(a)*r, math.sin(a)*r+1.02))
    pts.append((pts[-1][0], 1.92))
    pts.append((pts[-1][0]+.62, 1.92))
    pts = [(-x, y) for x, y in pts]
    c, w = '2f8f8a', .62
    p.outline(pts, w, (0, .06, .12), turn(), 'lacquer', c, .008)
    p.outline([(x*1.03, (y-1.02)*1.03+1.02) for x, y in pts], .035, (0, .06, .12+w/2), turn(), 'lacquer', c, .006)
    p.outline([(x*1.03, (y-1.02)*1.03+1.02) for x, y in pts], .035, (0, .06, .12-w/2), turn(), 'lacquer', c, .006)
    top = pts[-2]
    p.box((top[0]-.31, 2.0, .12), (.74, .05, w+.1), 'galvanised', GALV, .004)
    p.lathe((0, 1.08, .12+w/2), Z, [(0, .40), (.10, .36), (.16, .43), (.16, .40), (.10, .33), (0, .34)], 'galvanised', GALV, 32, closed=True)
    if p.detail < 2:
        for k in range(1, 6 if p.detail == 0 else 3):
            p.ring((0, 1.08, .12+w/2+.155), Z, .40*k/(5.6 if p.detail == 0 else 3), .004, 'aluminium', 'aab0b2', 28, 4)
        for k in range(4):
            a = k*math.pi/4
            v = Vector((math.cos(a), math.sin(a), 0))*.41
            p.beam(Vector((0, 1.08, .12+w/2+.16))-v, Vector((0, 1.08, .12+w/2+.16))+v, .008, .008, 'aluminium', 'aab0b2', 0)
    p.cyl((0, 1.08, -.38), Z, .03, .5, 'steel', '8f9599', 12)
    p.box((.35, .72, -.62), (1.25, .34, .13), 'lacquer', 'd8a01c', .03, turn(z=-32))
    p.cyl((.78, .47, -.28), Z, .15, .44, 'lacquer', '4d5a60', 20, .012)
    for k in range(18 if p.detail == 0 else 0):
        a = k*2*math.pi/18
        p.box((.78+math.cos(a)*.155, .47+math.sin(a)*.155, -.28), (.022, .008, .38), 'lacquer', '4d5a60', 0, turn(z=math.degrees(a)))
    p.box((.78, .28, -.28), (.36, .05, .36), 'lacquer', '3d4a50', .004)
    p.box((.80, .64, -.2), (.13, .1, .12), 'lacquer', '4d5a60', .008)


def duct(p, length=2.4, w=.8, h=.7):
    """Sheet metal with its flanges and the creases that stiffen it."""
    p.box((0, h/2, 0), (length, h, w), 'galvanised', GALV, .004)
    for x in ([-length/2+.02, length/2-.02] if p.detail == 2 else [-length/2+.02, 0, length/2-.02]):
        p.box((x, h/2, 0), (.035, h+.07, w+.07), 'galvanised', 'aeb5b8', .003)
    if p.detail == 0:
        for x0 in (-length/4, length/4):
            for s in (-1, 1):
                for k in (-1, 1):
                    p.beam((x0-length/4+.06, h/2-k*(h/2-.05), s*(w/2+.001)), (x0+length/4-.06, h/2+k*(h/2-.05), s*(w/2+.001)), .012, .008, 'galvanised', GALV, .002)
        for x in (-length/2+.02, 0, length/2-.02):
            p.bolts([(x+.02, h+.035-.018, z) for z in (-w/2, w/2)]+[(x+.02, .02, z) for z in (-w/2, w/2)], X, .012)


def duct_leg(p):
    for z in (-.46, .46):
        p.box((0, .03, z), (.2, .06, .2), 'rubber', '2a2d2f', .01)
        p.box((0, .34, z), (.045, .6, .045), 'galvanised', 'a9b0b3', .003)
        p.box((0, .067, z), (.14, .012, .14), 'galvanised', 'a9b0b3', .002)
    p.box((0, .62, 0), (.06, .05, 1.06), 'galvanised', 'a9b0b3', .003)
    p.beam((0, .16, -.44), (0, .58, .44), .035, .006, 'galvanised', 'a9b0b3', 0)


def duct_elbow(p):
    """From running along x to coming down through the roof."""
    r, w, h, n = .18, .8, .7, (8, 4, 2)[p.detail]
    pts = [Vector((-.6, h/2, 0))]+[Vector((-.0+math.sin(a)*(r+h/2), h/2-(r+h/2)+math.cos(a)*(r+h/2), 0)) for a in [i*math.pi/2/n for i in range(n+1)]]
    pts.append(pts[-1]-Y*.75)
    p.pipe(pts, .1, 'galvanised', GALV, square=(w, h), bend=.02)
    e = pts[-1]
    p.box((-.59, h/2, 0), (.035, h+.07, w+.07), 'galvanised', 'aeb5b8', .003)
    p.box((.0, h/2, 0), (.035, h+.07, w+.07), 'galvanised', 'aeb5b8', .003)
    p.box((e.x, e.y+.62, 0), (h+.07, .035, w+.07), 'galvanised', 'aeb5b8', .003)


def duct_mouth(p):
    """The end of a duct: a hood with louvres against the rain."""
    p.box((0, .45, 0), (.7, .9, 1.0), 'galvanised', GALV, .006)
    p.outline([(-.40, .88), (.62, .88), (.62, .94), (-.40, 1.04)], 1.1, (0, 0, 0), turn(), 'galvanised', 'b4bbbe', .004)
    louvres(p, (.36, .46, 0), (.92, .8), 9, 'aluminium', 'b9bfc2', turn(y=90), 40, .06)
    p.box((-.37, .37, 0), (.035, .78, .88), 'galvanised', 'aeb5b8', .003)


def turbine(p):
    """A wind extractor on its little concrete hut."""
    p.box((0, .42, 0), (.95, .84, .95), 'plaster', 'd2cec2', .015)
    p.box((0, .87, 0), (1.12, .09, 1.12), 'concrete', 'aaa69c', .012)
    for r in (0, 90):
        louvres(p, turn(y=r) @ Vector((0, .5, .485)), (.5, .34), 6, 'aluminium', 'aeb4b7', turn(y=r), 40, .03)
    p.lathe((0, .92, 0), Y, [(0, .29), (.05, .29), (.07, .25), (.22, .25), (.22, .22), (.07, .22)], 'aluminium', 'bfc5c8', 28, closed=True)
    n = 24 if p.detail == 0 else 12 if p.detail == 1 else 0
    prof = [(-.19, .20), (-.13, .29), (0, .335), (.13, .29), (.20, .17)]
    if p.detail:
        p.lathe((0, 1.33, 0), Y, prof, 'aluminium', 'c3c9cc', 18)
    else:
        p.lathe((0, 1.33, 0), Y, [(h, r*.72) for h, r in prof], 'aluminium', '70777b', 18)
    for i in range(n if p.detail == 0 else 0):
        a = i*2*math.pi/n
        v, f = [], []
        for j, (h, r) in enumerate(prof):
            for k, dr in ((0, 0), (1, .06)):
                b = a+k*.30
                v.append(Vector((math.cos(b)*(r-(1-k)*.03), 1.33+h, math.sin(b)*(r-(1-k)*.03))))
            if j:
                f.append((2*j-2, 2*j-1, 2*j+1, 2*j))
        m = len(v)
        v += [q*1.0+Vector((-math.sin(a), 0, math.cos(a)))*.004 for q in v]
        f += [tuple(reversed([q+m for q in t])) for t in f]
        p.shape(v, f, 'aluminium', 'd2d7d9', 0, 0)
    p.cyl((0, 1.545, 0), Y, .18, .025, 'aluminium', 'c9ced1', 24, .006)
    p.cyl((0, 1.57, 0), Y, .05, .03, 'aluminium', 'a9afb2', 12)


def tank(p):
    """The water tank of every roof there: plastic, ribbed, on a steel stand."""
    c = 'd9a92b'
    for x in (-.62, .62):
        for z in (-.62, .62):
            p.box((x, .25, z), (.08, .5, .08), 'lacquer', '6f787c', .005)
            p.box((x, .02, z), (.2, .04, .2), 'galvanised', 'a9b0b3', .003)
    for s in (-.62, .62):
        p.box((0, .5, s), (1.42, .08, .08), 'lacquer', '6f787c', .005)
        p.box((s, .5, 0), (.08, .08, 1.42), 'lacquer', '6f787c', .005)
    p.box((0, .555, 0), (1.5, .03, 1.5), 'chequer', '868d90', .003)
    prof = [(0, .78), (.03, .82)]
    for k in range(5):
        y = .08+k*.27
        prof += [(y, .82), (y+.18, .82), (y+.205, .79), (y+.245, .79)]
    prof += [(1.45, .82), (1.52, .80), (1.72, .48), (1.76, .30)]
    p.lathe((0, .57, 0), Y, prof, 'plastic', c, 40)
    p.lathe((0, 2.31, 0), Y, [(0, .30), (.02, .33), (.09, .33), (.12, .30), (.14, .1)], 'plastic', 'b8871c', 28)
    p.pipe([(.80, .75, 0), (.98, .75, 0), (.98, .12, 0), (1.35, .12, 0)], .032, 'galvanised', 'b4babd', 10)
    p.pipe([(.70, 1.98, .3), (.98, 1.98, .3), (.98, .06, .3), (1.35, .06, .3)], .026, 'plastic', '8f9698', 10)
    p.ring((.98, .52, 0), X, .05, .008, 'lacquer', 'a8221b', 16)
    for x in (-.86,):
        for z in (-.18, .18):
            p.beam((x, .0, z), (x, 2.05, z), .03, .03, 'galvanised', 'b4babd', 0)
        for k in range(7):
            p.cyl((x, .25+k*.28, 0), Z, .012, .36, 'galvanised', 'b4babd', 8, 0)


def antenna(p):
    """A mast with its aerials, guyed to the roof."""
    p.box((0, .1, 0), (.6, .2, .6), 'concrete', 'a5a29a', .015)
    p.lathe((0, .2, 0), Y, [(0, .035), (3.2, .03), (3.2, .022), (5.6, .018)], 'galvanised', 'bcc2c5', 12)
    for i in range(3):
        a = i*2*math.pi/3+.4
        q = Vector((math.cos(a)*1.5, .05, math.sin(a)*1.5))
        p.beam((0, 3.3, 0), q, .006, .006, 'galvanised', 'a5abae', 0)
        p.box(q-Y*.01, (.16, .08, .16), 'concrete', 'a5a29a', .008)
    for y, a, size in ((5.5, 20, 1.), (4.7, 65, .8)):
        r = turn(y=a)
        p.beam(Vector((0, y, 0))-r @ X*.35, Vector((0, y, 0))+r @ X*1.0*size, .022, .022, 'aluminium', 'c4cacc', 0)
        for k in range(9):
            x = -.3+k*.145*size
            l = .62-.035*k
            p.cyl(Vector((0, y+.012, 0))+r @ (X*x), r @ Z, .006, l*size, 'aluminium', 'c4cacc', 6, 0)
    p.cyl((0, 5.95, 0), Y, .008, .5, 'aluminium', 'c4cacc', 8, 0)
    p.box((.06, 1.5, 0), (.12, .28, .2), 'plastic', 'c8cac6', .01)
    p.pipe([(.03, 4.6, .02), (.05, 3, .02), (.05, 1.66, .03)], .007, 'rubber', '1e2022', 6)


def dish(p, r=.55):
    p.box((0, .05, 0), (.5, .1, .5), 'concrete', 'a5a29a', .012)
    p.cyl((0, .45, 0), Y, .035, .75, 'galvanised', 'bcc2c5', 14)
    f = facing(Vector((.0, .72, 1)).normalized())
    c = Vector((0, .98, .16))
    prof = [(-.0+(k/6)**2*r*.36, max(.02, r*k/6)) for k in range(7)]
    p.lathe(c, f @ Y, prof+[(h-.012, q) for h, q in reversed(prof)], 'lacquer', 'dcdcd6', 36, closed=True)
    p.beam((0, .8, 0), c+f @ Vector((0, -.02, 0)), .06, .06, 'galvanised', 'a5abae')
    tip = c+f @ Vector((0, r*.95, r*.12))
    for a in (90, 210, 330):
        q = c+f @ Vector((math.cos(math.radians(a))*r*.9, r*.29, math.sin(math.radians(a))*r*.9))
        p.beam(q, tip, .012, .012, 'galvanised', 'bcc2c5', 0)
    p.cyl(tip, f @ Y, .032, .12, 'plastic', 'e6e6e0', 14)


def pipes(p, length=3.):
    """Three insulated lines and a conduit on low supports."""
    for x in (-length/2+.35, length/2-.35):
        p.box((x, .04, 0), (.14, .08, 1.0), 'rubber', '2a2d2f', .01)
        p.box((x, .105, 0), (.05, .05, .98), 'galvanised', 'aab1b4', .003)
        for z, r in ((-.34, .085), (-.08, .085), (.16, .06)):
            if p.detail == 0:
                p.ring((x, .13+r, z), X, r+.004, .005, 'galvanised', 'aab1b4', 20, 4)
    for z, r, m, c in ((-.34, .085, 'aluminium', 'c3c9cb'), (-.08, .085, 'aluminium', 'c3c9cb'), (.16, .06, 'lacquer', '2c7a4b')):
        p.cyl((0, .13+r, z), X, r, length, m, c, 18, 0)
        for x in ((-1.0, 0, 1.0) if p.detail == 0 else ()):
            p.cyl((x*length/3, .13+r, z), X, r+.003, .03, m, 'a4abae' if m == 'aluminium' else c, 18, 0)
    p.cyl((0, .155, .34), X, .022, length, 'galvanised', 'b4babd', 10, 0)
    p.cyl((0, .15, .42), X, .017, length, 'galvanised', 'b4babd', 10, 0)


def pipes_bend(p):
    """The same lines turning up at the end of the run, into a wall."""
    for z, r, m, c in ((-.34, .085, 'aluminium', 'c3c9cb'), (-.08, .085, 'aluminium', 'c3c9cb'), (.16, .06, 'lacquer', '2c7a4b')):
        x = .3+(z+.34)*.0
        p.pipe([(-.6, .13+r, z), (x, .13+r, z), (x, 1.1+z*.4, z), (x+.62, 1.1+z*.4, z)], r, m, c, 16, .22)
        p.cyl((x+.60, 1.1+z*.4, z), X, r+.05, .03, 'galvanised', 'aab1b4', 20)
    for z, r in ((.34, .022), (.42, .017)):
        p.pipe([(-.6, .13+r, z), (.3, .13+r, z), (.3, .9, z), (.92, .9, z)], r, 'galvanised', 'b4babd', 10, .1)
    p.box((.3, .7, .02), (.05, .05, .95), 'galvanised', 'aab1b4', .003)


def valve(p):
    """A pair of flanged valves in the line."""
    for z in (-.34, -.08):
        p.cyl((0, .215, z), X, .10, .3, 'lacquer', '24606e', 18, .012)
        for x in (-.17, .17):
            p.cyl((x, .215, z), X, .145, .028, 'steel', '8f969a', 22)
            if p.detail == 0:
                p.bolts([Vector((x+.02, .215, z))+Vector((0, math.cos(a), math.sin(a)))*.12 for a in [i*math.pi/3 for i in range(6)]], X, .013)
        p.cyl((0, .36, z), Y, .035, .22, 'lacquer', '24606e', 12)
        p.cyl((0, .53, z), Y, .012, .16, 'chrome', 'b9bdc0', 8)
        p.ring((0, .56, z), Y, .10, .011, 'lacquer', 'b2261d', 20)
        for a in (0, 60, 120):
            v = turn(y=a) @ X*.1
            p.beam(Vector((0, .56, z))-v, Vector((0, .56, z))+v, .012, .012, 'lacquer', 'b2261d', 0)


def railing(p, length=2.4):
    """Tube, with a kick plate: closes edges without hiding them."""
    n = 2
    for i in range(n+1):
        x = -length/2+i*length/n
        if i == n and p.detail < 3:
            x -= 0
        p.cyl((x, .55, 0), Y, .022, 1.1, 'galvanised', 'ccd1d3', 12, 0)
        p.box((x, .006, 0), (.13, .012, .13), 'galvanised', 'b4babd', .002)
        p.bolts([(x+a, .014, b) for a in (-.045, .045) for b in (-.045, .045)], Y, .009)
    for y, r in ((1.1, .025), (.62, .017)):
        p.cyl((0, y, 0), X, r, length, 'galvanised', 'ccd1d3', 12, 0)
    p.box((0, .09, 0), (length, .12, .006), 'galvanised', 'c0c6c8', 0)


def screen(p, length=2.4, h=2.):
    """Aluminium louvres that hide the machines from the street."""
    for x in (-length/2+.04, length/2-.04):
        p.box((x, h/2, 0), (.08, h, .1), 'lacquer', 'c9cdcb', .005)
        p.box((x, .01, 0), (.2, .02, .24), 'galvanised', 'aab1b4', .002)
        p.beam((x, h*.72, -.05), (x, .03, -.62), .045, .045, 'galvanised', 'aab1b4')
    n = (15, 15, 8)[p.detail]
    for k in range(n):
        p.box((0, .14+(k+.5)*(h-.18)/n, 0), (length-.16, .012, (h-.18)/n*1.1), 'lacquer', 'd4d8d6', .003 if p.detail == 0 else 0, turn(x=48))


def solar(p):
    """Two panels leaning on their rack."""
    r = turn(x=-26)
    c = Vector((0, .62, 0))
    for i in (-1, 1):
        q = c+r @ Vector((i*.53, 0, 0))
        p.box(q, (1.02, .035, 1.68), 'aluminium', 'c3c8ca', .004, r)
        p.box(q+r @ Vector((0, .019, 0)), (.98, .004, 1.64), 'black_glass', '16233c', 0, r)
        if p.detail == 0:
            for k in range(1, 6):
                p.box(q+r @ Vector((-.49+k*.98/6, .0215, 0)), (.006, .001, 1.62), 'aluminium', '8c97a4', 0, r)
            for k in range(1, 10):
                p.box(q+r @ Vector((0, .0215, -.82+k*.164)), (.97, .001, .004), 'aluminium', '8c97a4', 0, r)
    for x in (-.8, .8):
        a, b = c+r @ Vector((x, -.04, -.8)), c+r @ Vector((x, -.04, .8))
        p.beam(a, b, .05, .05, 'galvanised', 'b4babd')
        for q in (a, b):
            if q.y > .12:
                p.beam((q.x, .05, q.z*.92), q, .045, .045, 'galvanised', 'b4babd')
            p.box((q.x, .04, q.z*.92), (.3, .08, .3), 'concrete', 'a5a29a', .01)


def cabinet(p, w=.8, h=1.75, d=.38, tint='b9bfbd'):
    """An electrical cabinet, with its warning and its conduits."""
    p.box((0, .06, 0), (w+.04, .12, d+.04), 'concrete', 'a5a29a', .01)
    p.box((0, .12+h/2, 0), (w, h, d), 'lacquer', tint, .01)
    p.box((0, .12+h+.02, .02), (w+.08, .04, d+.1), 'lacquer', tint, .008)
    for s in (-1, 1):
        p.box((s*w/4, .12+h/2, d/2+.008), (w/2-.02, h-.08, .018), 'lacquer', tint, .005)
        for y in (.35, 1., 1.55):
            p.cyl((s*(w/2-.012), .12+y, d/2+.012), Y, .009, .07, 'chrome', 'a9aeb0', 8)
        louvres(p, (s*w/4, .12+h-.22, d/2+.02), (w/2-.12, .12), 5, 'lacquer', tint, turn(), 40, .012, '2c3134')
    p.box((.035, .12+h*.5, d/2+.028), (.03, .16, .03), 'chrome', 'b4b8ba', .006)
    p.outline([(0, .1), (.09, -.06), (-.09, -.06)], .003, (-w/4, .12+h*.66, d/2+.02), turn(), 'plastic', 'f0bd12', 0)
    p.outline([(.012, .06), (-.028, .0), (-.004, .0), (-.014, -.045), (.03, .015), (.006, .015)], .003, (-w/4, .12+h*.665, d/2+.022), turn(), 'plastic', '16181a', 0)
    for x, l in ((-.22, .9), (-.12, .9), (.18, .9)):
        p.pipe([(x, .12+h, -.05), (x, .12+h+.18, -.05), (x, .12+h+.18, -d/2-.1)], .02, 'galvanised', 'b4babd', 10, .06)


def hatch(p):
    """The curb and the lid of a way up for the caretakers."""
    p.box((0, .2, 0), (1.2, .4, 1.2), 'plaster', 'd2cec2', .015)
    p.box((0, .42, 0), (1.3, .06, 1.3), 'galvanised', GALV, .008)
    p.box((0, .47, 0), (1.12, .05, 1.12), 'chequer', '9aa1a4', .006)
    for x in (-.4, .4):
        p.box((x, .48, -.6), (.12, .05, .1), 'steel', '8f969a', .006)
    p.pipe([(-.16, .5, .42), (-.16, .56, .42), (.16, .56, .42), (.16, .5, .42)], .012, 'chrome', 'b4b8ba', 8, .03)


def tray(p, length=3.):
    """A ladder of cables: on the roof it lies on blocks, inside it hangs."""
    for z in (-.2, .2):
        p.box((0, .05, z), (length, .1, .012), 'galvanised', 'b9bfc2', .002)
    for k in range(10 if p.detail < 2 else 0):
        p.box((-length/2+(k+.5)*length/10, .015, 0), (.03, .02, .4), 'galvanised', 'b9bfc2', 0)
    if p.detail == 2:
        p.box((0, .02, 0), (length, .02, .4), 'galvanised', '6a7074', 0)
    for z, r, c in ((-.14, .024, '1d1f21'), (-.085, .02, '1d1f21'), (-.04, .02, '243c78'), (.01, .024, '1d1f21'), (.065, .022, 'b4531f'), (.12, .026, '1d1f21')):
        n = 5 if p.detail == 0 else 2
        p.pipe([(-length/2+k*length/n, .03+r+p.random.uniform(0, .01), z+(p.random.uniform(-.012, .012) if 0 < k < n else 0)) for k in range(n+1)], r, 'rubber', c, 8, .2)


def coping(p, length=2.4):
    """The metal cap of a parapet or of an edge."""
    p.box((0, .02, 0), (length-.008, .04, .5), 'aluminium', 'aeb4b6', .006)
    p.box((0, -.03, .245), (length-.008, .10, .012), 'aluminium', 'aeb4b6', .002)
    p.box((length/2, .024, 0), (.09, .038, .504), 'aluminium', '9aa1a4', .003)
