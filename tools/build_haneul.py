"""Build Haneul, rooftops over the clouds, in Blender 4.5 LTS.

blender -b --factory-startup --python-exit-code 1 --python tools/build_haneul.py
Every solid comes from haneul_layout.py, the same boxes the server collides
with. Anything added here is flush with them or out of reach. The buildings are
not here: the client makes their meshes from the slabs that the server brings
down (src/client/ruins.cpp). What both cities share is in build_distrito.py.
"""
import random
import sys
from pathlib import Path
from math import sin, cos, pi, atan2, hypot
sys.path.insert(0, str(Path(__file__).resolve().parent))

import bpy
from mathutils import Vector, Matrix
import mesh_kit
from mesh_kit import (ROOT, WHITE, YELLOW, GUNMETAL, BRIGHT, BLACK, STRIPE, ICE, GLOW, HOT, RUBBER, RUST, TREAD, LIGHT,
                      X, Y, Z, finish, box, shape, beam, cyl, tube, rings, loop, export)
import haneul_layout as layout

mesh_kit.OUT = layout.OUT
layout.bake()
rng = random.Random(8)
SIDES = (-1, 1)

# Styles 25 to 28 are the daylight ones of the shader: curtain walls, paving,
# planks and lawn.
PAVING = finish('b9bab6', 26)
PAVING_WARM = finish('c4b8a4', 26)
PAVING_DARK = finish('7c8186', 26)
DECKING = finish('9c7148', 27)
LAWN = finish('6d8f48', 28)
CONCRETE = finish('b4b1aa', 4)
CONCRETE_DARK = finish('7f7f7e', 4)
RAW = finish('a39d92', 4)
STEEL = finish('4a535c', 2)
ALU = finish('c3c9cd', 2)
CHROME = finish('d4d9de', 2)
BRONZE = finish('9c7f58', 2)
INK = finish('1b2026')
CREAM = finish('e9e4d8')
SUN = finish('f2b61f')
TIMBER = finish('6e4630', 24)
TIMBER_DARK = finish('3f2a20', 24)
GLASS = finish('3c5766', 17)
WATER = finish('2f6b74', 17)
GLASSES = [finish(c, 25) for c in ('8fb3c2', 'a9bec4', '7c98ab', 'c2c6c1', '93aaa6', 'b8a88f')]
LEAVES = [finish(c, 4) for c in ('4c7c3a', '6a9440', '3b6b42', '8aa24a')]
# In the order of the squads: blue, orange, violet and green.
PAINT = [finish(c) for c in ('1c8fa3', 'd8682c', '7d4fb8', '4c9a3f')]
DEEP = [finish(c) for c in ('12404c', '5a2c18', '35234f', '214a1e')]
NEON = [finish(c, 6) for c in ('25e0ff', 'ff7a1c', 'b45cff', '7bf04a')]
GOLD = finish('ffc23c', 6)
CORNERS = ((-1, -1), (1, -1), (1, 1), (-1, 1))


def save(name):
    export(name, fit=False, assembled=True)


def rotation(angle):
    return Matrix.Rotation(angle, 3, 'Y')


def plate(x0, x1, z0, z1, y, colour, lift=.012):
    """Paint or paving, a finger thick, on a flat surface."""
    box(((x0+x1)/2, y+lift/2, (z0+z1)/2), (x1-x0, lift, z1-z0), colour, 0)


def frame(x0, x1, z0, z1, y, w, colour, lift=.02):
    for z in (z0+w/2, z1-w/2):
        plate(x0, x1, z-w/2, z+w/2, y, colour, lift)
    for x in (x0+w/2, x1-w/2):
        plate(x-w/2, x+w/2, z0+w, z1-w, y, colour, lift)


def digit(p, right, up, number, size, colour, thickness=.16):
    right, up = right.normalized(), up.normalized()
    basis = Matrix((right, up, right.cross(up))).transposed()
    shapes = {1: 'bc', 2: 'abged', 3: 'abgcd', 4: 'fgbc'}
    places = ((0, .46, 0), (.27, .235, 1), (.27, -.235, 1), (0, -.46, 0), (-.27, -.235, 1), (-.27, .235, 1), (0, 0, 0))
    for name, (x, y, vertical) in zip('abcdefg', places):
        if name in shapes[number]:
            c = Vector(p) + right*size*x + up*size*y
            box(c, ((thickness if vertical else .6)*size, (.4 if vertical else thickness)*size, .012), colour, 0, basis)


def chevron(p, forward, size, colour, lift=.026):
    r = rotation(atan2(forward.x, forward.z))
    for s in SIDES:
        box(Vector(p)+r @ X*(s*size*.34)+Y*lift, (size, .012, size*.28), colour, 0, r @ rotation(s*.78))


def hangul(p, right, up, size, depth, colour):
    """HA-NEUL, in letters made of bars. Two blocks, 1 x 1 each, side by side."""
    out = right.cross(up)
    basis = Matrix((right, up, out)).transposed()

    def bar(x, y, w, h):
        box(p+right*x*size+up*y*size, (w*size, h*size, depth), colour, 0, basis)

    def ring(x, y, r):
        v, f, n = [], [], 28
        for k in range(n):
            a = 2*pi*k/n
            for radius, z in ((r, -.5), (r, .5), (r-.10, .5), (r-.10, -.5)):
                v.append(p+(right*(x+cos(a)*radius)+up*(y+sin(a)*radius))*size+out*z*depth)
        for k in range(n):
            a, b = k*4, (k+1) % n*4
            f += [(a+i, a+(i+1) % 4, b+(i+1) % 4, b+i) for i in range(4)]
        shape(v, f, colour)
    # ㅎ + ㅏ
    bar(-.72, .42, .22, .10)
    bar(-.72, .25, .5, .10)
    ring(-.72, -.12, .24)
    bar(-.30, .02, .10, 1.0)
    bar(-.19, .05, .16, .10)
    # ㄴ + ㅡ + ㄹ
    bar(.34, .37, .10, .28)
    bar(.58, .26, .58, .10)
    bar(.60, .04, .86, .10)
    for k in range(3):
        bar(.60, -.12-k*.16, .58, .08)
    bar(.85, -.20, .08, .16)
    bar(.35, -.36, .08, .16)


def merged(name, parts, limit=60000):
    """Runs the parts, saving a new mesh whenever this one is nearly full."""
    count = 0
    for part in parts:
        part()
        size = sum(len(f)*4 for _, f, _ in mesh_kit.groups.values())
        if size > limit*.52:
            save(f'{name}{count}')
            count += 1
    if mesh_kit.groups:
        save(f'{name}{count}')
        count += 1
    # The client asks for them by name (Renderer::drawCity).
    assert count == dict(Ground=1, Decor=8)[name], (name, count)


# ------------------------------------------------------------------ podiums --
def building(x0, x1, z0, z1, thick, style):
    """The roof that is played on, and the skyscraper under it down to the clouds.
    Where it meets another roof the two are one."""
    def joined(axis, across):
        for a, b, c, d in layout.roofs:
            if (a, b, c, d) == (x0, x1, z0, z1):
                continue
            if axis == 'x' and a <= across <= b and min(d, z1)-max(c, z0) > 8 or \
                    axis == 'z' and c <= across <= d and min(b, x1)-max(a, x0) > 8:
                return True
        return False
    west, east, north, south = joined('x', x0), joined('x', x1), joined('z', z0), joined('z', z1)

    def block(inset, y, h, colour, bevel=0):
        a, b = x0+(0 if west else inset), x1-(0 if east else inset)
        c, d = z0+(0 if north else inset), z1-(0 if south else inset)
        box(((a+b)/2, y, (c+d)/2), (b-a, h, d-c), colour, bevel)
    block(0, -thick/2, thick, CONCRETE)
    block(-.25, -thick+.45, .5, ALU)
    block(-.12, -.5, .34, SUN if style % 3 == 0 else CREAM)
    block(2.5, -thick-2, 4, STEEL)
    block(1.2, -thick-4-58, 116, GLASSES[style % len(GLASSES)])
    for y in (-26, -52):
        block(.8, y, 2.2, CREAM)
    for side, lo, hi, across in ((west, z0, z1, x0+1.1), (east, z0, z1, x1-1.1), (north, x0, x1, z0+1.1), (south, x0, x1, z1-1.1)):
        if side:
            continue
        n = max(2, round((hi-lo)/11))
        for k in range(n+1):
            t = lo+1.2+(hi-lo-2.4)*k/n
            box((across, -65, t) if lo == z0 and hi == z1 else (t, -65, across), (.7, 122, .7), CREAM if style % 2 else ALU, 0)


def patch(x0, x1, z0, z1, colour, border=None, wide=.6):
    """A field of paving with its border."""
    plate(x0, x1, z0, z1, 0, colour, .018)
    if border:
        frame(x0, x1, z0, z1, 0, wide, border, .024)


COURTS = finish('3f7f86', 26), finish('d87438', 26)


def paving():
    for g in layout.NORTH:
        plate(*g, 0, PAVING)
    for g in layout.WEST[:1]:
        plate(*g, 0, LAWN)
    for g in layout.WEST[1:]+layout.STREET:
        plate(*g, 0, PAVING_WARM)
    for g in layout.MIDDLE:
        plate(*g, 0, RAW)
    plate(*layout.EAST[0], 0, LAWN)
    plate(*layout.EAST[1], 0, PAVING_WARM)
    for g in layout.SOUTH:
        plate(*g, 0, PAVING)
    for g in layout.PRESS:
        plate(*g, 0, PAVING_DARK)
    # The market street, with the stripes of a crossing and a warm middle.
    patch(-78, 50, -112, -99, PAVING_WARM, PAVING_DARK)
    for k in range(9):
        plate(-1+k*2, k*2, -98.4, -94.4, 0, WHITE, .026)
    patch(-40, -18, -166, -120, DECKING, PAVING_DARK)
    patch(-54, 38, -186.6, -171, PAVING_WARM, SUN, .4)
    # Paths through the gardens.
    patch(-104, -67, -70, -31, PAVING_WARM)
    for x0, x1, z0, z1 in ((-154, -104, -45, -40), (-126, -121, -74, -45), (-136, -131, -40, -10), (-104, -58, -31, -25),
                           (-67, -58, -74, -31), (-98, -60, -76, -71), (-90, -85, -25, -9)):
        plate(x0, x1, z0, z1, 0, PAVING, .02)
    patch(-152, -140, -60, -47, DECKING, TIMBER_DARK, .3)
    patch(-57, -31, -57, -15, DECKING, PAVING_DARK)
    patch(-98, -70, -90, -78, PAVING, SUN, .3)
    # The works.
    patch(1, 49, -68, -24, CONCRETE, STRIPE, .5)
    for k in range(12):
        x, z = rng.uniform(-28, 44), rng.choice((rng.uniform(-90, -72), rng.uniform(-24, -16)))
        plate(x, x+rng.uniform(4, 7), z, z+.35, 0, CONCRETE_DARK, .016)
    # The park: decking around the glasshouse, and paths.
    patch(95, 133, -153, -123, DECKING, PAVING_DARK)
    for x0, x1, z0, z1 in ((81, 151, -105, -101), (80, 95, -131, -126), (111, 116, -123, -105), (133, 151, -134, -129), (131, 151, -123, -105)):
        plate(x0, x1, z0, z1, 0, PAVING, .02)
    # Around the hotel, a drive.
    patch(92, 150, -90, -32, PAVING, PAVING_DARK, .8)
    patch(76, 90, -98, -12, PAVING_DARK, SUN, .3)
    for k in range(8):
        chevron((83, 0, -90+k*2.4), Vector((0, 0, 1)), 1., SUN)
    patch(111, 131, -70, -52, COURTS[0], WHITE, .24)
    # The freight yard has its own court, for whoever has time to play.
    patch(-41, 1, 11, 57, PAVING_DARK, SUN, .4)
    for k in range(9):
        plate(10+k*5, 10.4+k*5, 12, 20, 0, WHITE, .02)
    x0, x1, z0, z1 = 17, 44, 24, 50
    patch(x0, x1, z0, z1, COURTS[0], WHITE, .24)
    plate(x0+.3, x1-.3, 36.9, 37.1, 0, WHITE, .026)
    loop((30.5, .02, 37), Y, 3, .06, WHITE, 36)
    for a, t in ((z0, 1), (z1, -1)):
        plate(26.5, 34.5, *sorted((a+t*.24, a+t*7)), 0, COURTS[1], .022)
        frame(26.5, 34.5, *sorted((a+t*.24, a+t*7)), 0, .2, WHITE, .028)
    patch(62, 106, 12, 48, PAVING_WARM, PAVING_DARK)
    # The yard of the press.
    patch(-44, -2, 128, 186, RAW, SUN, .3)
    for k in range(8):
        plate(-42+k*5, -39.4+k*5, 144.8, 145.4, 0, SUN, .026)
    patch(0, 50, 134, 180, PAVING, SUN, .4)


def bases():
    """The number of each squad, on the ground where it starts."""
    facing = ((0, 1), (-1, 0), (0, -1), (1, 0))      # towards the middle of the map
    for squad, ((x, z), (fx, fz)) in enumerate(zip(layout.HOMES, facing)):
        ahead = Vector((fx, 0, fz))
        size = 9
        plate(x-size/2, x+size/2, z-size/2+(4 if squad == 0 else 0), z+size/2, 0, PAINT[squad], .03)
        plate(x-size/2+.4, x+size/2-.4, z-size/2+(4.4 if squad == 0 else .4), z+size/2-.4, 0, DEEP[squad], .036)
        digit((x, .042, z+(2 if squad == 0 else 0)), ahead.cross(Y), ahead, squad+1, size*(.34 if squad == 0 else .55), WHITE)


def bridges():
    for x0, x1, z0, z1, thick in layout.fixed:
        if thick > 2:
            continue
        cx, cz, w, d = (x0+x1)/2, (z0+z1)/2, x1-x0, z1-z0
        axis, side = (Z, X) if d > w else (X, Z)
        length, width = max(w, d), min(w, d)
        p = Vector((cx, 0, cz))
        turn = rotation(0 if axis is Z else pi/2)
        box(p-Y*thick/2, (w, thick, d), ALU, 0)
        box(p+Y*.008, (width-.8, .016, length), DECKING if width < 24 else PAVING, 0, turn)
        for s in SIDES:
            box(p+side*s*(width/2-.2)+Y*.012, (.4, .024, length), STRIPE, 0, turn)
            box(p+side*s*(width/2+.02)-Y*.4, (.08, .5, length), SUN, 0, turn)
        if (x0, x1, z0, z1) in layout.STONES:
            # A platform on one leg, with the arms that hold it.
            box(p-Y*60, (2.4, 116, 2.4), CONCRETE_DARK, 0)
            for a in SIDES:
                for b in SIDES:
                    beam(p-Y*7, p+X*a*w*.42+Z*b*d*.42-Y*thick, .5, .5, STEEL, 0)
            continue
        if width > 24:              # the avenue: lanes, and arches below
            for k in range(int(length/6)):
                box(p+axis*((k+.5)*6-length/2)+Y*.018, (.3, .02, 3), WHITE, 0, turn)
            for s in SIDES:
                box(p+side*s*(width/2-5)+Y*.018, (.24, .02, length), SUN, 0, turn)
        for t in (-1, 1) if length < 40 else (-1, 0, 1):
            for s in SIDES:
                beam(p+side*s*(width/2-.5)+axis*t*length/2-Y*7, p+side*s*(width/2-1)+axis*(t*length/2-(t or .5)*length*.3)-Y*1.4, .6, .6, STEEL, 0)
        if length > 40:
            for t in (-.17, .17):
                box(p+axis*t*length-Y*60, (width*.5, 117, 3), CONCRETE_DARK, 0, turn)
        for k in range(int(length/3)):
            box(p+axis*((k+.5)/int(length/3)-.5)*length-Y*(thick+.2), (width-.4, .4, .3), STEEL, 0, turn)


def parapets():
    for x0, z0, x1, z1 in layout.rails:
        a, b = Vector((x0, 0, z0)), Vector((x1, 0, z1))
        c, length = (a+b)/2, (b-a).length
        r = rotation(0 if abs(x1-x0) > abs(z1-z0) else pi/2)
        box(c+Y*.55, (length+.4, 1.1, .34), CONCRETE, .02, r)
        box(c+Y*1.2, (length+.4, .2, .4), ALU, .03, r)
        n = max(1, round(length/4.2))
        for k in range(n):
            q = c+r @ X*((k+.5)/n-.5)*length
            for s in SIDES:
                box(q+r @ Z*s*.172+Y*.6, (length/n-.5, .62, .02), CREAM, 0, r)


merged('Ground', [paving, bases]+[lambda g=g, i=i: building(*g, i) for i, g in enumerate(layout.fixed) if g[4] > 2]+[bridges])


# --------------------------------------------------- what stands on the ground --
def crate(c, w, h, d, turn):
    """Freight containers; on the site and at the depot."""
    p = Vector(c)
    paint = rng.choice(((SUN, finish('b98612')), (CREAM, finish('b7b2a4')), (finish('3f7f86'), finish('2a5a60')),
                        (finish('c8553a'), finish('8c3a28'))))
    box(p+Y*h*.5, (w-.14, h-.14, d-.14), paint[0], .02)
    for x in SIDES:
        for z in SIDES:
            box(p+X*x*(w*.5-.09)+Z*z*(d*.5-.09)+Y*h*.5, (.18, h, .18), STEEL, 0)
        for y in (.09, h-.09):
            box(p+X*x*(w*.5-.09)+Y*y, (.18, .18, d), STEEL, 0)
            box(p+Z*x*(d*.5-.09)+Y*y, (w, .18, .18), STEEL, 0)
    for side in range(4):
        q = rotation(side*pi/2)
        a, b = q @ X, q @ Z
        length, depth = (w, d) if side % 2 == 0 else (d, w)
        n = max(3, int(length/.42))
        for i in range(n):
            box(p+b*(depth*.5-.05)+a*((i+.5)/n-.5)*(length-.5)+Y*h*.5, (.14, h-.5, .06), paint[1], 0, q)
    box(p+Y*(h-.01), (w-.5, .02, d-.5), TREAD, 0)


def freight(c, w, h, d, turn):
    """One container, or two on top of each other."""
    if h < 4:
        crate(c, w, h, d, turn)
        return
    crate(c, w, h/2, d, turn)
    crate((c[0], c[1]+h/2, c[2]), w, h/2, d, turn)


def hedge(c, w, h, d, turn):
    """Clipped, in a trough, higher than anybody."""
    p = Vector(c)
    along, across = (X, Z) if w > d else (Z, X)
    length, depth = max(w, d), min(w, d)
    r = rotation(0 if w > d else pi/2)
    box(p+Y*.4, (length, .8, depth), CREAM, .05, r)
    box(p+Y*.1, (length+.01, .2, depth+.01), BRONZE, 0, r)
    box(p+Y*(h/2+.36), (length-.3, h-.8, depth-.34), LEAVES[2], .16, r)
    n = int(length*h/1.5)
    for k in range(n):          # it is made of leaves after all
        s = rng.choice(SIDES)
        q = p+along*rng.uniform(-.47, .47)*(length-.8)+across*s*(depth/2-.3)+Y*rng.uniform(1.1, h-.5)
        rings(q, across*s, [(-.2, .7), (.06, .56), (.2, .22)], rng.choice(LEAVES[:3]), 6)
    for k in range(int(length/1.4)):
        q = p+along*((k+.5)/int(length/1.4)-.5)*(length-.8)+Y*(h-.26)
        rings(q, Y, [(-.2, .9), (.1, .74), (.24, .3)], rng.choice(LEAVES), 7)


def neighbour(c, w, h, d, style):
    """One of the skyscrapers that stand in the way: only its shaft is solid."""
    p = Vector((c[0], 0, c[2]))
    top = c[1]+h/2
    body, trim = GLASSES[style % len(GLASSES)], (CREAM, ALU, CONCRETE)[style % 3]
    box(p+Y*(top-140)/2, (w-1, top+140, d-1), body, 0)
    for y in range(-24, int(top)-3, 16):
        box(p+Y*y, (w-.3, .9, d-.3), trim, 0)
    box(p+Y*(top-.6), (w, 1.2, d), trim, 0)
    box(p+Y*(top+1.6), (w*.5, 3.2, d*.44), CONCRETE, .05)
    for axis, length, depth in ((X, w, d), (Z, d, w)):
        out = Z if axis is X else X
        r = rotation(0 if axis is X else pi/2)
        n = max(2, round(length/7))
        for s in SIDES:
            for k in range(n+1):
                box(p+axis*(k/n-.5)*(length-.8)+out*s*(depth/2-.3)+Y*(top-140)/2, (.6, top+140, .6), trim, 0, r)
            if length > 18:         # a lit sign on each long side
                at = p+out*s*(depth/2+.1)+axis*s*length*.22+Y*(top-11)
                q = rotation(atan2((out*s).x, (out*s).z))
                box(at, (4.6, 15, .5), PAINT[(style+(s > 0)) % 4], 0, q)
                for m in range(3):
                    box(at+out*s*.28+Y*(4.4-m*4.2), (2.8, .5, .1), WHITE, 0, q)
                    box(at+out*s*.28+Y*(3.2-m*4.2)+(q @ X)*(.6 if m % 2 else -.6), (.5, 1.7, .1), WHITE, 0, q)


def kiosk(c, w, h, d, turn):
    p = Vector(c)
    box(p+Y*h*.5, (w-.3, h-.2, d-.3), CREAM, .04)
    box(p+Y*.25, (w, .5, d), CONCRETE_DARK, .02)
    box(p+Y*(h-.18), (w, .36, d), TIMBER, .04)
    for side in range(4):
        q = rotation(side*pi/2)
        a, b = q @ X, q @ Z
        length, depth = (w, d) if side % 2 == 0 else (d, w)
        e = p+b*(depth*.5-.08)
        box(e+Y*1.95, (length-1, 1.9, .08), GLASS, 0, q)
        box(e+Y*3.35, (length-.5, .7, .1), SUN if side % 2 else INK, 0, q)
        for i in range(3):
            box(e+b*.05+a*(i-1)*(length-1.6)/3+Y*3.35, (.5, .34, .02), CREAM, 0, q)
        for i in range(4):
            box(e+b*.03+a*((i/3-.5)*(length-1))+Y*1.95, (.09, 1.9, .06), BRONZE, 0, q)


def leaves(at, size, seed):
    pick = random.Random(seed)
    for k in range(7):
        a = k*2.4
        p = at+Vector((cos(a)*size*.5*(k > 0), pick.uniform(-.1, .35)*size, sin(a)*size*.5*(k > 0)))
        r = size*pick.uniform(.4, .62)
        rings(p, Vector((pick.uniform(-.3, .3), 1, pick.uniform(-.3, .3))),
              [(-r*.8, r*.45), (-r*.3, r), (r*.35, r*.85), (r*.8, r*.35)], pick.choice(LEAVES), 8)


def planter(c, w, h, d, turn):
    p = Vector(c)
    box(p+Y*(h*.5), (w, h, d), CREAM, .05)
    box(p+Y*.09, (w+.01, .18, d+.01), BRONZE, 0)
    box(p+Y*(h+.004), (w-.4, .02, d-.4), LEAVES[2], 0)
    n = int(max(w, d)/1.1)
    for k in range(n):          # low plants, nothing that hides anybody
        t = ((k+.5)/n-.5)*(max(w, d)-.8)
        q = p+(X if w > d else Z)*t+(Z if w > d else X)*rng.uniform(-.5, .5)*(min(w, d)-1.2)+Y*(h+.1)
        s = rng.uniform(.28, .5)
        rings(q, Y, [(-.1, s*.7), (.12, s), (.34, s*.4)], rng.choice(LEAVES), 7)


def bench(c, w, h, d, turn):
    """A shelter wall with a bench on both sides."""
    p = Vector(c)
    along, across = (X, Z) if w > d else (Z, X)
    length, depth = max(w, d), min(w, d)
    r = rotation(0 if w > d else pi/2)
    box(p+Y*h/2, (length, h, .3), CREAM, .03, r)
    box(p+Y*(h-.09), (length, .18, depth), TIMBER, .03, r)
    for s in SIDES:
        box(p+across*s*(depth/2-.36)+Y*.62, (length-.2, .16, .7), TIMBER, .02, r)
        for k in SIDES:
            box(p+across*s*(depth/2-.36)+along*k*(length/2-.5)+Y*.27, (.2, .54, .6), STEEL, 0, r)
            box(p+across*s*(depth/2-.08)+along*k*(length/2-.08)+Y*h/2, (.14, h, .14), BRONZE, 0, r)
        box(p+across*s*.17+Y*1.5, (length*.62, .8, .03), SUN if s > 0 else finish('3f7f86'), 0, r)


def hvac(c, w, h, d, turn):
    """A cooling unit: louvres all around, fans on top, on a pair of beams."""
    p = Vector(c)
    box(p+Y*.12, (w-.3, .24, d-.3), STEEL, 0)
    box(p+Y*(h/2+.1), (w-.1, h-.2, d-.1), finish('cfd2cf'), .04)
    box(p+Y*(h-.06), (w, .12, d), ALU, .02)
    for side in range(4):
        q = rotation(side*pi/2)
        a, b = q @ X, q @ Z
        length, depth = (w, d) if side % 2 == 0 else (d, w)
        e = p+b*(depth*.5-.045)
        n = max(1, round(length/2.6))
        for i in range(n):
            m = e+a*((i+.5)/n-.5)*(length-.4)
            wide = (length-.4)/n-.3
            if (i+side) % 3 == 2:
                box(m+Y*(h*.55), (wide, h*.62, .04), CONCRETE_DARK, 0, q)
                box(m+b*.03+a*wide*.32+Y*(h*.55), (.1, .5, .05), SUN, 0, q)
                continue
            box(m+Y*(h*.55), (wide, h*.66, .03), INK, 0, q)
            for k in range(int(h*.62/.24)):
                box(m+b*.025+Y*(h*.25+k*.24), (wide, .1, .05), ALU, 0, q)
    across = max(1, round(w/2.7)), max(1, round(d/2.7))
    for i in range(across[0]):
        for j in range(across[1]):
            q = p+X*((i+.5)/across[0]-.5)*(w-.3)+Z*((j+.5)/across[1]-.5)*(d-.3)+Y*(h-.004)
            r = min(w/across[0], d/across[1])*.4
            cyl(q, Y, r, .02, INK, 0, 20)
            for k in range(3):
                box(q+Y*.006, (r*1.9, .012, .16), STEEL, 0, rotation(k*pi/3))
    if h > 4:
        box(p+Y*h*.92, (w+.01, .26, d+.01), SUN, 0)


def tank(c, w, h, d, turn):
    p = Vector(c)
    for x in SIDES:
        for z in SIDES:
            beam(p+X*x*(w/2-.2)+Z*z*(d/2-.2), p+X*x*(w/2-.5)+Z*z*(d/2-.5)+Y*1.7, .24, .24, STEEL, 0)
    box(p+Y*1.6, (w-.4, .2, d-.4), STEEL, 0)
    cyl(p+Y*(1.7+(h-2.3)/2), Y, w/2-.06, h-2.3, CREAM, .04, 28)
    for y in (2.1, 3.4, h-1):
        loop(p+Y*y, Y, w/2-.06, .05, ALU, 28)
    rings(p+Y*(h-.62), Y, [(0, w/2), (.12, w/2), (.6, .3)], finish('3f7f86'), 28)
    cyl(p+Y*3.4, Y, w/2-.03, .7, SUN, 0, 28)
    tube(p+X*(w/2-.3), p+X*(w/2-.3)+Y*1.7, .13, ALU, 8)


def lantern(c, w, h, d, turn):
    """A stone lantern of a garden."""
    p = Vector(c)
    stone = finish('a8a69c', 4)
    box(p+Y*.2, (w, .4, d), stone, .06)
    cyl(p+Y*1.05, Y, .32, 1.4, stone, .04, 8)
    box(p+Y*1.85, (w*.72, .24, d*.72), stone, .05)
    box(p+Y*2.35, (w*.46, .8, d*.46), GLOW, 0)
    for x in SIDES:
        for z in SIDES:
            box(p+X*x*w*.25+Z*z*d*.25+Y*2.35, (.16, .8, .16), stone, 0)
    v = [p+Vector((x*w/2, 2.75, z*d/2)) for x, z in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    v += [p+Vector((x*w*.12, 3.3, z*d*.12)) for x, z in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    shape(v, [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], stone, .04)
    cyl(p+Y*(h-.18), Y, .16, .36, stone, .03, 8)


def pier(x, z):
    """What holds a walkway up over the void."""
    box((x, -1.6, z), (2, 3.2, 2), CONCRETE, .06)
    box((x, -.16, z), (2.06, .2, 2.06), SUN, 0)
    box((x, -55, z), (1.7, 104, 1.7), CONCRETE_DARK, 0)
    for y in range(-14, -80, -16):
        box((x, y, z), (2.2, .5, 2.2), ALU, 0)


def boosters():
    for a, b, radius, _, *line in layout.transits:
        if line:
            continue
        p, target = Vector(layout.nodes[a][0]), Vector(layout.nodes[b][0])
        r = rotation(atan2(target.x-p.x, target.z-p.z))
        u, v = r @ X, r @ Z
        rings(p, Y, [(.005, 2.5), (.07, 2.44), (.13, 2.34), (.14, 2.26)], ALU, 40)
        cyl(p+Y*.155, Y, 2.25, .05, BLACK, 0, 40)
        cyl(p+Y*.18, Y, 1.9, .03, finish('1f93a8', 11), 0, 40)
        cyl(p+Y*.2, Y, 1.72, .03, STEEL, 0, 40)
        loop(p+Y*.19, Y, 2.1, .05, ICE, 40)
        for i in range(12):
            q = rotation(i*pi/6)
            box(p+q @ Z*2.34+Y*.11, (.7, .11, .28), YELLOW if i % 2 else INK, 0, q)
        for i in range(3):
            for s in SIDES:
                box(p+Y*.23+v*(i*.7-.5)+u*s*.5, (1.15, .04, .26), ICE if i != 1 else WHITE, 0, r @ rotation(s*.57))


def crane():
    """In the pit beside the skyscraper, and over it."""
    foot = Vector((-11, -40, -57))
    tall = 122
    for x in SIDES:
        for z in SIDES:
            beam(foot+X*x*.95+Z*z*.95-Y*30, foot+X*x*.95+Z*z*.95+Y*tall, .26, .26, SUN, 0)
    for k in range(int(tall/3)):
        s = 1 if k % 2 else -1
        for z in SIDES:
            beam(foot+X*s*.95+Z*z*.95+Y*k*3, foot-X*s*.95+Z*z*.95+Y*(k*3+3), .13, .13, SUN, 0)
            beam(foot+Z*s*.95+X*z*.95+Y*k*3, foot-Z*s*.95+X*z*.95+Y*(k*3+3), .13, .13, SUN, 0)
    head = foot+Y*(tall+1)
    arm = Vector((.93, 0, .36)).normalized()
    side = arm.cross(Y)
    r = rotation(atan2(arm.x, arm.z))
    box(head+Y*.6, (2.8, 2.6, 2.8), STEEL, .08, r)
    for k in SIDES:
        beam(head+Y*1.8+side*k*.8-arm*20, head+Y*1.8+side*k*.8+arm*70, .3, .3, SUN, 0)
    beam(head+Y*4.2-arm*2, head+Y*4.2+arm*64, .26, .26, SUN, 0)
    for k in range(33):
        for s in SIDES:
            beam(head+Y*1.8+arm*(k*2)+side*s*.8, head+Y*4.2+arm*(k*2+1), .12, .12, SUN, 0)
    beam(head+Y*2.8, head+Y*14, .6, .6, SUN, 0)
    beam(head+Y*14, head+Y*4.2+arm*48, .1, .1, STEEL, 0)
    beam(head+Y*14, head+Y*1.8-arm*18, .1, .1, STEEL, 0)
    box(head-arm*17+Y*.2, (3.4, 4, 4.4), CONCRETE_DARK, .05, r)
    box(head+side*2.3+Y*.2+arm*.6, (1.8, 2.4, 2), GLASS, .05, r)
    hook = head+arm*56
    tube(hook+Y*1.8, hook-Y*14, .06, CHROME, 6)
    box(hook-Y*15, (8, .5, .5), STEEL, 0, r @ rotation(.5))
    box(hook-Y*18, (7.4, .5, 3), CREAM, 0, r @ rotation(.5))
    for k in SIDES:
        beam(hook-Y*14, hook-Y*17.8+(r @ rotation(.5)) @ X*k*3.2, .06, .06, CHROME, 0)


def shaft(c, w, h, d):
    """The skyscraper under the site: glass below, bare floors and nets above."""
    p = Vector((c[0], 0, c[2]))
    box(p+Y*(h/2-.02), (w-.8, h-.04, d-.8), GLASSES[2], 0)
    box(p+Y*(h-.42), (w, .8, d), RAW, 0)
    for y in (6.4, 14.4, 22.4, 30.4, 38.4):
        box(p+Y*y, (w-.1, .8, d-.1), CONCRETE, 0)
    for axis, length, depth in ((X, w, d), (Z, d, w)):
        out = Z if axis is X else X
        r = rotation(0 if axis is X else pi/2)
        n = round(length/7.3)
        for s in SIDES:
            for k in range(n+1):
                box(p+axis*(k/n-.5)*(length-1.2)+out*s*(depth/2-.5)+Y*h/2, (1.1, h-.8, .9), CONCRETE if k % 2 else CONCRETE_DARK, 0, r)
            q = p+out*s*(depth/2-.26)
            for k in range(n):      # nets over the last two floors, a shut lobby below
                t = axis*((k+.5)/n-.5)*(length-1.2)
                if (k+(s > 0)) % 3:
                    box(q+t+Y*(34.6 if k % 2 else 42.8), (length/n-1.2, 6.6, .06), (finish('d8682c'), finish('3f7f86'))[(k+(s > 0)) % 2], 0, r)
                box(q+t+Y*2.9, (length/n-1.3, 5.6, .12), GLASS if k % 3 else STEEL, 0, r)
                box(q+t+Y*5.5, (length/n-1.3, .5, .16), SUN, 0, r)
            at = p+out*s*(depth/2-.12)+Y*26.6
            box(at, (17, 6.6, .2), INK, 0, r)
            hangul(at+out*s*.14, axis*(s if axis is X else -s), Y, 5.4, .1, GOLD)


makers = dict(crate=freight, hedge=hedge, kiosk=kiosk, planter=planter, bench=bench, hvac=hvac, tank=tank, lantern=lantern)
merged('Decor', [parapets, boosters, crane]+[lambda b=b: shaft(b[1], *b[2]) for b in layout.boxes if b[0] == 'shaft']+[lambda s=s: makers[s[0]](*s[1:]) for s in layout.solids] +
       [lambda q=q: pier(*q) for q in layout.pylons] +
       [lambda b=b, i=i: neighbour(b[1], *b[2], i+2) for i, b in enumerate(b for b in layout.boxes if b[0] == 'neighbour')])


# ----------------------------------------------------------------- skyline --
def skyscraper(p, w, d, top, yaw, style):
    r = rotation(yaw)
    u, v = r @ X, r @ Z
    body = GLASSES[style % len(GLASSES)]
    trim = (CREAM, ALU, CONCRETE)[style % 3]
    base, kind = -140, style % 5
    if kind == 0:               # a slab with a crown
        box(p+Y*(top+base)/2, (w, top-base, d), body, 0, r)
        for s in SIDES:
            box(p+u*s*w*.5+Y*(top+base+5)/2, (1.2, top-base+5, d+1), trim, 0, r)
        box(p+Y*(top+.6), (w, 1.2, d+1), trim, 0, r)
    elif kind == 1:             # set back twice
        for k, (share, height) in enumerate(((1, .74), (.8, .9), (.58, 1))):
            h = base+(top-base)*height
            box(p+Y*(h+base)/2, (w*share, h-base, d*share), body, 0, r)
            box(p+Y*(h+.4), (w*share+.8, .8, d*share+.8), trim, 0, r)
    elif kind == 2:             # round
        cyl(p+Y*(top+base)/2, Y, w*.52, top-base, body, 0, 28)
        cyl(p+Y*(top+.8), Y, w*.54, 1.6, trim, 0, 28)
        cyl(p+Y*(top+3), Y, w*.3, 3.4, CONCRETE, 0, 20)
    elif kind == 3:             # fins from top to bottom
        box(p+Y*(top+base)/2, (w, top-base, d), body, 0, r)
        for k in range(7):
            for s in SIDES:
                box(p+u*(k/6-.5)*w+v*s*d*.5+Y*(top+base+2)/2, (.6, top-base+2, 1.2), trim, 0, r)
    else:                       # two slabs of different heights
        box(p-u*w*.22+Y*(top+base)/2, (w*.56, top-base, d), body, 0, r)
        box(p+u*w*.26+Y*(top-16+base)/2, (w*.5, top-16-base, d*.84), GLASSES[(style+2) % 6], 0, r)
        box(p-u*w*.22+Y*(top+.5), (w*.56+.7, 1, d+.7), trim, 0, r)
        box(p+u*w*.26+Y*(top-15.5), (w*.5+.7, 1, d*.84+.7), trim, 0, r)
    roof = rng.random()
    if kind not in (1, 2) and roof < .5:
        box(p+Y*(top+3), (w*.36, 5, d*.4), CONCRETE, 0, r)
        for k in range(3):
            box(p+u*(k-1)*w*.2+v*d*.32+Y*(top+2), (w*.12, 2.6, d*.14), ALU, 0, r)
    elif roof > .72:
        tube(p+Y*top, p+Y*(top+rng.uniform(12, 24)), .4, ALU, 6)


near = [(-206, -96, 30, 34, 16), (-204, 18, 28, 34, 30), (-196, 92, 34, 30, 8), (212, -60, 30, 34, 24), (206, 42, 34, 34, 40),
        (188, 130, 30, 30, 4), (-96, -214, 34, 28, 20), (92, -226, 32, 28, 34), (-128, 178, 34, 30, 22), (112, 206, 32, 30, 30),
        (0, -246, 28, 24, 34), (0, 258, 32, 24, 30)]
for i, (x, z, w, d, top) in enumerate(near):
    skyscraper(Vector((x, 0, z)), w, d, top, 0, i+1)
    # Banners and lit signs on the side that looks at the arena.
    face = Vector((-1 if x > 0 else 1, 0, 0)) if abs(x) > 150 else Vector((0, 0, -1 if z > 0 else 1))
    across, half = (d, w/2) if abs(x) > 150 else (w, d/2)
    r = rotation(atan2(face.x, face.z))
    for k, s in enumerate(SIDES):
        at = Vector((x, top-13-4*k, z))+face*(half+1)+r @ X*s*across*.3
        box(at, (4.4, 18-5*k, .5), (SUN, PAINT[0], PAINT[1], PAINT[2], CREAM)[(i+2*k) % 5], 0, r)
        for n in range(4-k):
            box(at+face*.3+Y*(5.4-k*2-n*3.4), (2.6, .5, .2), INK if (i+2*k) % 5 in (0, 4) else WHITE, 0, r)
            box(at+face*.3+Y*(4.4-k*2-n*3.4)+r @ X*.6*(1 if n % 2 else -1), (.5, 1.6, .2), INK if (i+2*k) % 5 in (0, 4) else WHITE, 0, r)
for ring, (count, radius, low, high) in enumerate(((20, 300, -20, 50), (28, 375, 0, 100), (34, 470, 20, 165))):
    for i in range(count):
        a = (i+rng.uniform(-.22, .22))/count*2*pi+ring*.3
        reach = radius+rng.uniform(-16, 16)
        skyscraper(Vector((sin(a)*reach, 0, cos(a)*reach)), rng.uniform(19, 34), rng.uniform(19, 34), rng.uniform(low, high),
                   a+pi+rng.uniform(-.25, .25), rng.randrange(30))
# The name of the place, on the towers north and south.
for x, z, top, s in ((0, -246+12.6, 34, 1), (0, 258-12.6, 30, -1)):
    face = X*s
    box((x, top+7.5, z), (26, 15, .5), INK, 0)
    for k in SIDES:
        box((x+k*10, top+1, z-s*.6), (.6, 14, .6), STEEL, 0)
    hangul(Vector((x, top+7.6, z+s*.5)), face, Y, 11, .5, GOLD)
# A tower on a hill, far away, as the city has.
hill = Vector((-330, -70, -400))
rings(hill, Y, [(-60, 170), (20, 130), (70, 70), (96, 26)], finish('7f9a72', 4), 22)
cyl(hill+Y*130, Y, 4.5, 80, CREAM, 0, 16)
cyl(hill+Y*168, Y, 13, 12, CREAM, .5, 24)
cyl(hill+Y*176, Y, 9, 6, GLASS, 0, 24)
tube(hill+Y*178, hill+Y*236, 1.2, finish('c8553a'), 8)
save('Skyline')


# ------------------------------------------------------------- the audience --
# A floating stand behind each corner, in the colour of the squad that starts
# there. Built at the origin, looking towards -Z: the client places them.
CROWD = [finish(c) for c in ('d8d2c4', '3b4a63', 'a8433a', '2f7f8f', 'c98b3a', '6a4f93', '20252e', 'e0e4e8')]
SKIN = [finish(c) for c in ('e0ac8a', '8d5a3c', 'f0c8a8', '5a3a2a')]
for squad in range(4):
    rng.seed(21+squad)
    for row in range(8):
        c = Z*row*1.7+Y*(4.4+row*1.25)
        box(c, (58-row*.6, .35, 1.75), CREAM, 0)
        box(c-Z*.84-Y*.5, (58-row*.6, .7, .08), CONCRETE_DARK if row % 2 else PAINT[squad], 0)
        if row == 0:
            box(c-Z*.95+Y*.9, (58, 1.7, .12), CREAM, 0)
            box(c-Z*1.02+Y*1.5, (58, .14, .05), SUN, 0)
            box(c-Z*1.02+Y*.7, (40, .5, .04), PAINT[squad], 0)
        x = -27.8+row*.3
        while x < 27.8-row*.3:
            x += rng.uniform(.95, 1.5)
            if rng.random() < .16 or abs(abs(x)-14.5) < 1.1:
                continue    # empty seats and the stairs
            shirt = rng.choice(CROWD) if rng.random() < .45 else PAINT[squad]
            tall = rng.uniform(1.25, 1.75)
            q = c+X*x+Y*.18
            box(q+Y*tall*.4, (.62, tall*.8, .42), shirt, 0)
            box(q+Y*(tall*.8+.2), (.34, .40, .34), rng.choice(SKIN), 0)
            if rng.random() < .3:
                for k in SIDES:
                    beam(q+X*k*.34+Y*tall*.7, q+X*k*.5+Y*(tall+.75), .14, .14, shirt, 0)
            elif rng.random() < .16:
                box(q+Y*(tall+1.1)-Z*.1, (1.1, .5, .05), rng.choice((PAINT[squad], SUN)), 0)
    back = Z*14+Y*13
    box(Z*6.3+Y*3.4, (56, 1.1, 12.5), ALU, .1)
    box(Z*6.3+Y*2.8, (40, .12, .7), NEON[squad], 0)
    for k in SIDES:
        cyl(X*k*22+Z*6+Y*2.0, Y, 2.6, 2.2, STEEL, .1, 20)
        cyl(X*k*22+Z*6+Y*.86, Y, 2.0, .12, ICE, 0, 20)
        beam(back+X*k*28.5-Y*9, back+X*k*28.5+Y*13, .9, .9, ALU, 0)
    box(back+Y*13, (59, .8, .8), ALU, 0)
    # Frame of a giant screen; the picture is drawn by the client.
    box(back+Y*5.2-Z*.1, (28.8, 9.6, .7), INK, .05)
    for k in SIDES:
        box(back+Y*(5.2+k*4.65)-Z*.48, (28.8, .16, .08), SUN, 0)
        # Banners at both sides of it.
        box(back+X*k*21.4+Y*4.6, (9, 12, .2), PAINT[squad], 0)
        box(back+X*k*21.4+Y*4.6-Z*.12, (8, 11, .04), DEEP[squad], 0)
        digit(back+X*k*21.4+Y*4.8-Z*.2, X*-1, Y, squad+1, 6, WHITE)
    save(f'Stand{squad}')

# --------------------------------------------------- the figure of the fourth --
s = 3
cyl((0, .10, 0), Y, .56, .20, PAINT[s], .03, 28)
cyl((0, .22, 0), Y, .50, .06, NEON[s], 0, 28)
cyl((0, .30, 0), Y, .42, .12, PAINT[s], .02, 28)
rings((0, .34, 0), Y, [(0, .16), (.12, .13), (.22, .20), (.34, .34), (.42, .38)], PAINT[s], 24)
box((0, .84, -.02), (.92, .26, .46), PAINT[s], .08)
for x in SIDES:
    rings((x*.46, .80, 0), X*x, [(-.02, .20), (.10, .19), (.18, .10)], NEON[s], 16)
rings((0, 1.0, 0), Y, [(-.06, .2), (.06, .31), (.22, .36), (.38, .33), (.50, .22), (.56, .08)], PAINT[s], 24)
rings((0, 1.18, .10), Y, [(-.11, .24), (0, .30), (.13, .28)], NEON[s], 24)
box((0, 1.50, -.04), (.07, .12, .5), NEON[s], .02)
save('Figure3')

# ------------------------------------------------------------------ cables --
# Each one on its own: it is gone when what holds it falls.
for number, (a, b, radius, flight, *line) in enumerate(layout.transits):
    if not line:
        continue
    p, q = Vector(layout.nodes[a][0]), Vector(layout.nodes[b][0])
    ahead = Vector((q.x-p.x, 0, q.z-p.z)).normalized()
    side = ahead.cross(Y)
    r = rotation(atan2(ahead.x, ahead.z))
    if line[0] == 'rope':
        # A davit over the edge of the roof, and a thick rope with knots.
        head = Vector((p.x, q.y+3.4, p.z))
        foot = Vector(q)-ahead*1.2
        for k in SIDES:
            beam(foot+side*k*.6, head+side*k*.12+Y*.2, .14, .14, STEEL, 0)
        box(head+Y*.25, (.5, .5, .5), SUN, .03, r)
        tube(head, Vector((p.x, p.y+.35, p.z)), .09, finish('c9a46a', 3), 8)
        for i in range(1, int((head.y-p.y)/1.6)):
            cyl(Vector((p.x, head.y-i*1.6, p.z)), Y, .16, .14, finish('a8834e', 3), 0, 10)
    else:
        top, end = p+Y*4.75, q+Y*4.75
        for at, back in ((p, -1), (q, 1)):
            foot = at+ahead*back*1.15
            for k in SIDES:
                beam(foot+side*k*1.15, at+side*k*.18+Y*5.2+ahead*back*.75, .16, .16, STEEL, 0)
            box(at+Y*5.15+ahead*back*.75, (.7, .34, .5), SUN, .03, r)
        tube(top-ahead*.75+Y*.4, end+ahead*.75+Y*.4, .05, INK, 6)
        for i in range(1, int((end-top).length/5)):
            box(top+(end-top)*(i*5/(end-top).length)+Y*.4, (.16, .16, .3), SUN, 0, r)
        for i in range(3):
            for k in SIDES:
                box(p+Y*.03+ahead*(i*.5-.5)+side*k*.28, (.66, .03, .16), ICE if i != 1 else WHITE, 0, r @ rotation(k*.6))
    loop(p+Y*.06, Y, radius, .05, ICE, 32)
    save(f'Cable{number}')

(ROOT / 'build').mkdir(exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'build'/'Haneul.blend'), compress=True)
