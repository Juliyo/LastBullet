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
