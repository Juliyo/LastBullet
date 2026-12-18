"""Build Distrito, a city block on top of a tower at dusk, in Blender 4.5 LTS.

blender -b --factory-startup --python-exit-code 1 --python tools/build_distrito.py
Every solid comes from distrito_layout.py, the same boxes the server collides
with. Anything added here is flush with them or out of reach.
"""
import random
import sys
from pathlib import Path
from math import sin, cos, pi, atan2, degrees, radians, hypot, sqrt
sys.path.insert(0, str(Path(__file__).resolve().parent))

import bpy
from mathutils import Vector, Matrix
import mesh_kit
from mesh_kit import (ROOT, WHITE, CERAMIC, YELLOW, ORANGE, DARK, GUNMETAL, BRIGHT, BLACK, STRIPE, ICE, GLOW, HOT,
                      RUBBER, RUST, STONE, TREAD, LIGHT, X, Y, Z, finish, box, shape, beam, cyl, tube, rings, loop,
                      export)
import distrito_layout as layout

mesh_kit.OUT = layout.OUT
layout.bake()
rng = random.Random(3)

SIDES = (-1, 1)
ASPHALT = finish('4b525c', 21)
PAVER = finish('6f7780', 21)
ROOF = finish('868b90', 21)
CONCRETE = finish('a09c95', 4)
CONCRETE_DARK = finish('6b6b6e', 4)
PLASTER = [finish(c) for c in ('a9c3c8', 'cfa283', 'b3a3c8')]
PAINT = [finish(c) for c in ('1c8fa3', 'd8682c', '7d4fb8')]
DEEP = [finish(c) for c in ('12404c', '5a2c18', '35234f')]
NEON = [finish(c, 6) for c in ('25e0ff', 'ff7a1c', 'b45cff')]
GOLD = finish('ffc23c', 6)
GOLD_METAL = finish('d9a441', 2)
STEEL = finish('39444f', 2)
CHROME = finish('d4d9de', 2)
INK = finish('141a22')
DRYWALL = finish('e3d3b4', 24)
TOWERS = [finish(c, 23) for c in ('2b3850', '3a3346', '24404a', '423a36', '2d2f3c')]
NEUTRAL = 3     # plazas and the tower belong to nobody
PLASTER.append(finish('b9b4a8'))
PAINT.append(finish('c9a13a'))
DEEP.append(finish('39414b'))
NEON.append(GOLD)


def save(name):
    export(name, fit=False, assembled=True)


def rotation(angle):
    return Matrix.Rotation(angle, 3, 'Y')


def zone(p):
    """0..2 for the block of each squad, NEUTRAL elsewhere."""
    a = degrees(atan2(p[0], p[2])) % 360
    s = round(a/120)
    return s % 3 if abs(a-s*120) < 27 and hypot(p[0], p[2]) > 17 else NEUTRAL


def digit(p, right, up, number, size, colour, thickness=.16):
    right, up = right.normalized(), up.normalized()
    basis = Matrix((right, up, right.cross(up))).transposed()
    shapes = {1: 'bc', 2: 'abged', 3: 'abgcd'}
    places = ((0, .46, 0), (.27, .235, 1), (.27, -.235, 1), (0, -.46, 0), (-.27, -.235, 1), (-.27, .235, 1), (0, 0, 0))
    for name, (x, y, vertical) in zip('abcdefg', places):
        if name in shapes[number]:
            c = Vector(p) + right*size*x + up*size*y
            box(c, ((thickness if vertical else .6)*size, (.4 if vertical else thickness)*size, .03), colour, 0, basis)


def chevron(p, forward, size, colour, lift=.02):
    yaw = atan2(forward.x, forward.z)
    r = rotation(yaw)
    for s in SIDES:
        box(Vector(p)+r @ X*(s*size*.34)+Y*lift, (size, .02, size*.28), colour, 0, r @ rotation(s*.78))


def hexagon(y, radius, height, colour, bevel=0):
    cyl(Y*(y-height/2), Y, radius, height, colour, bevel, 6)


def hexline(y, radius, width, colour, lift=.012, dash=0.):
    """A painted line along the six sides."""
    for i in range(6):
        r = rotation(i*pi/3)
        u, v = r @ X, r @ Z
        p = v*(radius*sqrt(3)/2)+Y*(y+lift)
        if not dash:
            box(p, (radius, .016, width), colour, 0, r)
            continue
        n = int(radius/dash/2)
        for k in range(n):
            box(p+u*((k+.5)/n-.5)*radius, (dash, .016, width), colour, 0, r)


# ------------------------------------------------------------------ street --
hexagon(0, layout.RADIUS, 1.4, ASPHALT)
hexagon(-1.4, layout.RADIUS-.5, 1.8, STEEL)
hexline(0, layout.RADIUS-5.5, .5, WHITE)
hexline(0, layout.RADIUS-6.8, .22, YELLOW)
hexline(0, 20.5, .4, YELLOW)
hexline(0, 45, .3, WHITE, .012, 2.6)
for lane, width, colour, dash in ((65.5, .3, WHITE, 0), (70, .3, YELLOW, 2.6), (76.5, .3, WHITE, 0), (123, .3, WHITE, 2.6)):
    hexline(0, lane, width, colour, .012, dash)
for sector in range(3):
    a = radians(sector*120)
    r = rotation(a)
    u, v = r @ X, r @ Z
    # The base of every squad: its colour, its number and the way out.
    for s in SIDES:
        c = v*95+u*s*33.5
        box(c+Y*.006, (13, .012, 13), PAINT[sector], 0, r)
        box(c+Y*.013, (12.2, .014, 12.2), DEEP[sector], 0, r)
        digit(c+Y*.03, u, -v, sector+1, 6, WHITE)
        chevron(c-v*8.6, -v, 2.2, PAINT[sector])
    for k in range(6):  # crossing from the block to the tower
        box(v*18.4+u*(k-2.5)*1.5+Y*.014, (.8, .016, 3.4), WHITE, 0, r)
    for s in SIDES:
        box(v*37+u*s*18.6+Y*.012, (.3, .016, 20), PAINT[sector], 0, r)
    for i in range(5):  # pavement and crossings around the skyscraper
        box(v*62+u*((i-2)*1.6)+Y*.014, (.8, .016, 6), WHITE, 0, r)
    box(v*88+Y*.004, (43, .008, 37), PAVER, 0, r)
    box(v*69.4+Y*.012, (43, .016, .3), PAINT[sector], 0, r)
    for s in SIDES:
        box(v*88+u*s*21.4+Y*.012, (.3, .016, 37), PAINT[sector], 0, r)
        box(v*88+u*s*45+Y*.012, (.3, .016, 30), WHITE, 0, r)
    # Plaza paving, a lighter field with an inlaid border.
    r = rotation(a+pi/3)
    u, v = r @ X, r @ Z
    box(v*41+Y*.004, (46, .008, 25), PAVER, 0, r)
    for s in SIDES:
        box(v*(41+s*12.4)+Y*.012, (46, .016, .3), GOLD_METAL, 0, r)
        box(v*41+u*s*22.9+Y*.012, (.3, .016, 25), GOLD_METAL, 0, r)
    box(v*87+Y*.004, (56, .008, 39), PAVER, 0, r)
    for s in SIDES:
        box(v*(87+s*19.4)+Y*.012, (56, .016, .3), GOLD_METAL, 0, r)
        box(v*87+u*s*27.9+Y*.012, (.3, .016, 39), GOLD_METAL, 0, r)
    for i in range(5):
        box(v*60+u*((i-2)*1.6)+Y*.014, (.8, .016, 6), WHITE, 0, r)
save('Street')

# The parapet and the mechanical floors under the street.
for i in range(6):
    r = rotation(i*pi/3)
    u, v = r @ X, r @ Z
    p = v*(layout.EDGE-.35)
    length = layout.RADIUS-.4
    tint = i//2 if i % 2 == 0 else NEUTRAL
    box(p+Y*1.6, (length, 3.2, .7), CONCRETE, .05, r)
    box(p+Y*3.17, (length, .12, .78), STEEL, 0, r)
    box(p-v*.36+Y*2.75, (length-.5, .10, .05), NEON[tint], 0, r)
    box(p-v*.37+Y*.35, (length, .5, .05), INK, 0, r)
    panels = round(length/6)
    for k in range(panels):
        q = p+u*((k+.5)/panels-.5)*length
        box(q-v*.36+Y*1.55, (4.6, 1.5, .06), CONCRETE_DARK, 0, r)
        box(q+u*2.9-v*.38+Y*1.6, (.35, 3.1, .10), GUNMETAL, 0, r)
        if k % 3 == 1:
            box(q-v*.40+Y*1.55, (3.2, .24, .04), PAINT[tint], 0, r)
    box(p-Y*2+v*.5, (length, 2.2, .9), GUNMETAL, .08, r)
    box(p-Y*1.4+v*.98, (length-2, .22, .06), NEON[NEUTRAL], 0, r)
for depth, inset, colour in ((-3.2, 6, STEEL), (-7, 12, TOWERS[0]), (-34, 10, STEEL), (-37, 16, TOWERS[2]),
                             (-70, 14, STEEL), (-73, 20, TOWERS[0])):
    hexagon(depth, layout.RADIUS-inset, 3.8 if colour is STEEL else 60 if depth < -70 else 33.6, colour)
save('Rim')


# ------------------------------------------------------------------- tower --
def tower(y):
    for i in range(8):
        r = rotation(i*pi/4)
        u, v = r @ X, r @ Z
        box(v*1.9+Y*(y+3.5), (3.08, 7, 3.8), CONCRETE, .06, r)
        box(v*3.78+Y*(y+.35), (3.1, .7, .16), INK, 0, r)
        if i % 2:
            box(v*3.81+Y*(y+3.6), (2.1, 5.4, .06), STEEL, 0, r)
            for k in range(5):
                box(v*3.85+Y*(y+1.5+k), (1.7, .5, .05), GOLD if k % 2 else ICE, 0, r)
        else:
            box(v*3.81+Y*(y+3.5), (.34, 6.4, .10), GOLD, 0, r)
            for s in SIDES:
                box(v*3.81+u*s*.95+Y*(y+3.5), (.9, 6.2, .06), CONCRETE_DARK, 0, r)
    cyl(Y*(y+.1), Y, 4.3, .16, GUNMETAL, .02, 32)
    cyl(Y*(y+6.86), Y, 4.3, .2, GUNMETAL, .02, 32)


def balcony(y, radius):
    hexagon(y, radius, .3, ROOF)
    hexagon(y-.3, radius-.16, .7, STEEL)
    for i in range(6):
        r = rotation(i*pi/3)
        u, v = r @ X, r @ Z
        p = v*(radius*sqrt(3)/2)+Y*y
        box(p-v*.02-Y*.5, (radius-.2, .3, .10), GOLD, 0, r)
        box(p-v*.4+Y*.012, (radius-.5, .016, .4), STRIPE, 0, r)
        tube(v*4.2+Y*(y-4.2), p-v*1.2-Y*.9, .2, GUNMETAL, 10)
        box(v*(radius*.55)-Y*1.03+Y*y, (2.6, .08, .5), LIGHT, 0, r)


tower(0)
tower(8)
tower(16)
balcony(8, 12)
balcony(16, 11)
balcony(24, 8)
cyl(Y*24.02, Y, 2.6, .03, PAINT[3], 0, 32)
cyl(Y*24.03, Y, 2.2, .03, DEEP[3], 0, 32)
save('Tower')


# ------------------------------------------------------------------ blocks --
def slab(c, w, d, h, angle, style):
    r = rotation(radians(angle))
    u, v = r @ X, r @ Z
    p, s = Vector(c), zone(c)
    if style == 'bridge':
        s = NEUTRAL
    box(p-Y*.14, (w, .28, d), ROOF if style != 'bridge' else PAVER, 0, r)
    box(p-Y*(h*.5+.14), (w-.12, h-.28, d-.12), STEEL, 0, r)
    for side in range(4):
        q = r @ rotation(side*pi/2)
        a, b = q @ X, q @ Z
        length, depth = (w, d) if side % 2 == 0 else (d, w)
        e = p+b*depth*.5
        box(e-b*.03-Y*.62, (length-.3, .34, .07), PAINT[s], 0, q)
        box(e-b*.02-Y*.90, (length-.5, .07, .07), NEON[s], 0, q)
        if min(w, d) > 4.5:
            box(e-b*.32+Y*.010, (length-1.1, .014, .22), PAINT[s], 0, q)
    # Ceiling fittings over whoever walks below.
    n = max(1, int(w/9))
    for k in range(n):
        q = p+u*((k+.5)/n-.5)*w-Y*(h+.03)
        box(q, (.7, .10, min(d*.6, 9)), BLACK, 0, r)
        box(q-Y*.06, (.34, .04, min(d*.55, 8.4)), LIGHT, 0, r)


def girders(c, w, d, h, angle):
    """The frame of a floor that breaks. The slabs inside are separate."""
    r = rotation(radians(angle))
    u, v = r @ X, r @ Z
    p, s, B = Vector(c), zone(c), layout.BEAM
    for side in range(4):
        q = r @ rotation(side*pi/2)
        a, b = q @ X, q @ Z
        length, depth = (w, d) if side % 2 == 0 else (d-2*B, w)
        m = p+b*(depth-B)*.5
        box(m-Y*.14, (length, .28, B), ROOF, 0, q)
        box(m-Y*(h*.5+.14), (length-.02, h-.28, B-.06), STEEL, 0, q)
        whole = w if side % 2 == 0 else d
        e = p+b*depth*.5
        box(e-b*.03-Y*.62, (whole-.3, .34, .07), PAINT[s], 0, q)
        box(e-b*.02-Y*.90, (whole-.5, .07, .07), NEON[s], 0, q)
        box(e-b*.32+Y*.010, (whole-1.1, .014, .22), PAINT[s], 0, q)
        box(e-b*(B-.10)+Y*.010, (whole-2*B+.2, .014, .12), STRIPE, 0, q)
        for k in range(int(length/2.2)):
            box(m-Y*(h+.03)+a*((k+.5)/int(length/2.2)-.5)*length, (.16, .08, B-.2), GUNMETAL, 0, q)


def column(c, w, h, d, angle):
    """Steel skeleton that stays up when the walls are gone."""
    r = rotation(radians(angle))
    u, v = r @ X, r @ Z
    p, s = Vector(c), zone(c)
    for k in SIDES:
        box(p+v*k*(d*.5-.07)+Y*h*.5, (w, h, .14), STEEL, 0, r)
    box(p+Y*h*.5, (.22, h, d-.2), GUNMETAL, 0, r)
    for y in (.18, h-.18):
        box(p+Y*y, (w+.12, .36, d+.12), INK, .03, r)
    for k in SIDES:
        box(p+v*k*(d*.5+.005)+Y*2.6, (w-.2, .9, .02), PAINT[s], 0, r)
        box(p+v*k*(d*.5+.01)+Y*3.3, (w-.2, .09, .03), NEON[s], 0, r)


def incline(a, b, width, centre, length, yaw, pitch):
    r = rotation(yaw) @ Matrix.Rotation(pitch, 3, 'X')
    p, s = Vector(centre), zone(centre)
    u, n, v = (r @ axis for axis in (X, Y, Z))
    box(p-n*.12, (width-.16, .74, length-.04), STEEL, 0, r)
    box(p+n*.38, (width, .24, length), PAVER, 0, r)
    for k in SIDES:
        e = p+u*k*(width*.5-.2)
        box(e+n*.508, (.36, .02, length), PAINT[s], 0, r)
        box(p+u*k*(width*.5+.005)-n*.05, (.04, .16, length-.4), NEON[s], 0, r)
    for k in range(int(length/1.5)):
        box(p+v*(-length*.5+.9+k*1.5)+n*.505, (width-.9, .016, .12), INK, 0, r)


def pillar(c, w, h, d, angle):
    r = rotation(radians(angle))
    p, s = Vector(c), zone(c)
    box(p+Y*h*.5, (w-.1, h, d-.1), CONCRETE, .05, r)
    for y, size in ((.35, .7), (h-.3, .6)):
        box(p+Y*y, (w, size, d), STEEL, .04, r)
    box(p+Y*2.6, (w-.02, .5, d-.02), PAINT[s], 0, r)
    for y in (2.25, 2.95):
        box(p+Y*y, (w+.01, .08, d+.01), NEON[s], 0, r)


def crate(c, w, h, d, angle):
    """Freight containers, ribbed, in the colour of the street they are in."""
    r = rotation(radians(angle))
    u, v = r @ X, r @ Z
    p, s = Vector(c), zone(c)
    box(p+Y*h*.5, (w-.14, h-.14, d-.14), PAINT[s], .02, r)
    for x in SIDES:
        for z in SIDES:
            box(p+u*x*(w*.5-.09)+v*z*(d*.5-.09)+Y*h*.5, (.18, h, .18), STEEL, 0, r)
        for y in (.09, h-.09):
            box(p+u*x*(w*.5-.09)+Y*y, (.18, .18, d), STEEL, 0, r)
            box(p+v*x*(d*.5-.09)+Y*y, (w, .18, .18), STEEL, 0, r)
    for side in range(4):
        q = r @ rotation(side*pi/2)
        a, b = q @ X, q @ Z
        length, depth = (w, d) if side % 2 == 0 else (d, w)
        n = max(3, int(length/.42))
        for i in range(n):
            box(p+b*(depth*.5-.05)+a*((i+.5)/n-.5)*(length-.5)+Y*h*.5, (.14, h-.5, .06), DEEP[s], 0, q)
        box(p+b*(depth*.5-.005)+Y*(h*.62), (min(1.1, length*.5), .42, .02), WHITE, 0, q)
    box(p+Y*(h-.01), (w-.5, .03, d-.5), TREAD, 0, r)


def kiosk(c, w, h, d, angle):
    r = rotation(radians(angle))
    p = Vector(c)
    k = rng.randrange(3)
    box(p+Y*h*.5, (w-.16, h, d-.16), INK, .05, r)
    box(p+Y*.3, (w, .6, d), CONCRETE_DARK, 0, r)
    box(p+Y*(h-.25), (w, .5, d), STEEL, .04, r)
    for side in range(4):
        q = r @ rotation(side*pi/2)
        a, b = q @ X, q @ Z
        e = p+b*(w*.5-.06)
        box(e+Y*3.55, (w-.6, .8, .10), NEON[(k+side) % 3], 0, q)
        box(e+b*.02+Y*3.55, (w-1.1, .34, .10), INK, 0, q)
        box(e+Y*1.9, (w-.7, 2, .07), finish('20344a', 17), 0, q)
        for i in range(3):
            box(e+b*.02+a*(i-1)*1.15+Y*1.55, (.8, .9, .06), (GLOW, ICE, HOT)[(i+side) % 3], 0, q)
        for s in SIDES:
            box(p+b*(w*.5-.12)+a*s*(w*.5-.12)+Y*h*.5, (.24, h, .24), GUNMETAL, 0, q)


CAR = [finish(c, 2) for c in ('c8ccd0', '2a4d74', 'a33a2c', 'd9a02c', '20252e', '3f6b58')]
LEAVES = [finish(c, 4) for c in ('3d6b35', '557f34', '2f5a3d')]
GLASS = finish('1c2b3a', 17)


def car(c, w, h, d, angle):
    """Parked, its nose towards +Z."""
    r = rotation(radians(angle))
    u, v = r @ X, r @ Z
    p, paint = Vector(c), rng.choice(CAR)
    box(p+Y*.62, (w-.1, .62, d-.1), paint, .12, r)
    box(p+Y*.34, (w, .22, d-.3), INK, .04, r)
    box(p+Y*1.22-v*.25, (w-.36, .78, d*.52), GLASS, .16, r)
    box(p+Y*1.6-v*.3, (w-.42, .12, d*.42), paint, .05, r)
    for s in SIDES:
        box(p+Y*1.2-v*.25+u*s*(w*.5-.17), (.06, .74, .14), paint, 0, r)
        for z in SIDES:
            cyl(p+Y*.38+v*z*d*.31+u*s*(w*.5-.12), u, .38, .24, BLACK, .04, 18)
            cyl(p+Y*.38+v*z*d*.31+u*s*(w*.5+.005), u, .2, .03, CHROME, 0, 12)
        box(p+v*(d*.5-.04)+u*s*.75+Y*.72, (.46, .16, .06), LIGHT, 0, r)
        box(p-v*(d*.5-.04)+u*s*.75+Y*.76, (.5, .12, .06), HOT, 0, r)
    box(p+v*(d*.5-.03)+Y*.5, (.9, .18, .06), INK, 0, r)


def planter(c, w, h, d, angle):
    r = rotation(radians(angle))
    p, s = Vector(c), zone(c)
    box(p+Y*h*.5, (w, h, d), CONCRETE, .06, r)
    box(p+Y*(h-.16), (w+.01, .1, d+.01), NEON[s], 0, r)
    box(p+Y*(h+.01), (w-.36, .06, d-.36), LEAVES[2], 0, r)
    top = p+Y*(h+rng.uniform(2.6, 3.4))
    tube(p+Y*h, top, .16, RUST, 8)
    for k in range(4):
        a = k*pi/2+rng.uniform(-.4, .4)
        at = top+Vector((cos(a)*.85, rng.uniform(-.3, .5), sin(a)*.85)) if k else top+Y*.8
        size = rng.uniform(1.0, 1.4)
        rings(at, Y, [(-size*.8, size*.45), (-size*.3, size), (size*.35, size*.85), (size*.8, size*.35)],
              LEAVES[rng.randrange(3)], 9)


# One mesh for each side of every street, so that none of them is too big.
BATCHES = [(f'{name}{"ABC"[i]}', i if inner is not None and name in ('Block', 'High') else NEUTRAL, i, inner)
           for name, inner in (('Block', True), ('High', False), ('Plaza', True), ('Market', False)) for i in range(3)]
groups = {name: [] for name, *_ in BATCHES}


def batch(p):
    inner, owner = hypot(p[0], p[2]) < 59, zone(p)
    if owner == NEUTRAL:
        return ('Plaza' if inner else 'Market')+'ABC'[int((degrees(atan2(p[0], p[2])) % 360)//120)]
    return ('Block' if inner else 'High')+'ABC'[owner]


for deck in layout.decks:
    if deck[5] not in ('street', 'ring', 'crown'):
        groups[batch(deck[0])].append(lambda d=deck: girders(*d[:5]) if d[6] else slab(*d[:6]))
for ramp in layout.ramps:
    groups[batch(ramp[3])].append(lambda q=ramp: incline(*q))
for solid in layout.solids:
    kind, c, w, h, d, a = solid
    if kind == 'crate' and c[1] > 1:
        continue    # on a floor that breaks: see Crate0..8
    if kind in ('pillar', 'column', 'crate', 'kiosk', 'car', 'planter'):
        groups[batch(c)].append(lambda f=globals()[kind], q=solid[1:]: f(*q))
for name, key, i, inner in BATCHES:
    for make in groups[name]:
        make()
    if key != NEUTRAL and inner:
        # A sign on the roof and the number of the block over the terrace.
        r = rotation(radians(key*120))
        u, v = r @ X, r @ Z
        for p, side in ((v*45.98+Y*13.2, 1), (v*32.02+Y*13.6, -1)):
            for dx in (-5.5, ):
                digit(p+u*dx+v*side*.06, u*side, Y, key+1, 1.9, NEON[key])
    elif key != NEUTRAL:
        r = rotation(radians(key*120))
        u, v = r @ X, r @ Z
        # The skyscraper ends in a sign that is seen from the whole district.
        for side in SIDES:
            at = v*88+u*side*12.6+Y*46
            for k in SIDES:
                beam(at+v*k*3.4-Y*6, at+v*k*3.4+Y*3.2, .3, .3, STEEL, 0)
            box(at, (.5, 6.4, 8.4), INK, .05, r)
            for y in SIDES:
                box(at+u*side*.27+Y*y*3.1, (.06, .16, 8.2), NEON[key], 0, r)
            digit(at+u*side*.3, v*-side, Y, key+1, 4.6, NEON[key])
        mast = v*101+Y*40
        tube(mast, mast+Y*15, .22, GUNMETAL, 8)
        for k in range(3):
            loop(mast+Y*(6+k*4), Y, .9-k*.2, .07, NEON[key], 20)
        box(mast+Y*15.2, (.5, .5, .5), HOT, 0, r)
    elif not inner:
        # A crane over every building site.
        for r in (rotation(radians(i*120+60)), ):
            u, v = r @ X, r @ Z
            foot = v*105.4-u*9
            for x in SIDES:
                for z in SIDES:
                    beam(foot+u*x*.8+v*z*.8, foot+u*x*.8+v*z*.8+Y*52, .2, .2, YELLOW, 0)
            for k in range(17):
                s = 1 if k % 2 else -1
                for z in SIDES:
                    beam(foot+u*s*.8+v*z*.8+Y*k*3, foot-u*s*.8+v*z*.8+Y*(k*3+3), .11, .11, YELLOW, 0)
                    beam(foot+v*s*.8+u*z*.8+Y*k*3, foot-v*s*.8+u*z*.8+Y*(k*3+3), .11, .11, YELLOW, 0)
            head = foot+Y*53
            box(head+Y*.6, (2.4, 2.2, 2.4), STEEL, .08, r)
            arm = (v*-1+u*.35).normalized()
            for k in SIDES:
                beam(head+Y*1.8+u*k*.6-arm*12, head+Y*1.8+u*k*.6+arm*40, .24, .24, YELLOW, 0)
            beam(head+Y*3.6-arm*2, head+Y*3.6+arm*34, .2, .2, YELLOW, 0)
            for k in range(18):
                beam(head+Y*1.8+arm*(k*2), head+Y*3.6+arm*(k*2+1), .1, .1, YELLOW, 0)
            box(head-arm*10.5+Y*.8, (2.6, 2.4, 2.6), CONCRETE_DARK, .05, r)
            box(head+u*1.7+Y*.2-arm*-.4, (1.4, 2.0, 1.6), GLASS, .05, r)
            hook = head+arm*27
            tube(hook+Y*1.8, hook-Y*7, .05, CHROME, 6)
            box(hook-Y*8.2, (5.5, 1.1, .5), STEEL, 0, r @ rotation(.5))
            box(head+arm*40+Y*2.1, (.5, .5, .5), HOT, 0, r)
    save(name)


# ---------------------------------------------------------------- boosters --
for a, b, radius, _, *zip_line in layout.transits:
    if zip_line:
        continue
    p, target = Vector(layout.nodes[a][0]), Vector(layout.nodes[b][0])
    r = rotation(atan2(target.x-p.x, target.z-p.z))
    u, v = r @ X, r @ Z
    rings(p, Y, [(.005, 2.5), (.07, 2.44), (.13, 2.34), (.14, 2.26)], GUNMETAL, 40)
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
save('Boosters')


# ----------------------------------------------------------------- skyline --
def skyscraper(p, w, d, top, yaw, style):
    r = rotation(yaw)
    u, v = r @ X, r @ Z
    base = -130
    body = TOWERS[style % len(TOWERS)]
    accent = (NEON[0], NEON[1], NEON[2], GOLD, HOT)[rng.randrange(5)]
    steps = 1+style % 3
    y, width, depth = base, w, d
    for i in range(steps):
        h = (top-base)*(.62 if steps > 1 and i == 0 else 1/(steps+.6) if steps > 1 else 1)
        h = min(h, top-y) if i < steps-1 else top-y
        box(p+Y*(y+h*.5), (width, h, depth), body, 0, r)
        box(p+Y*(y+h+.6), (width+1, 1.2, depth+1), STEEL, 0, r)
        if rng.random() < .6:
            box(p+Y*(y+h-.8), (width+.4, .5, depth+.4), accent, 0, r)
        y += h
        width *= .72
        depth *= .72
    kind = rng.random()
    if kind < .45:
        tube(p+Y*top, p+Y*(top+rng.uniform(10, 26)), .5, GUNMETAL, 6)
        box(p+Y*(top+10), (1.5, 1.5, 1.5), HOT, 0, r)
    elif kind < .7:
        box(p+Y*(top+3), (w*.4, 5, d*.4), CONCRETE_DARK, 0, r)
    if rng.random() < .5:
        # A vertical sign on the side that looks at the arena.
        box(p+v*(d*.5+.7)+u*w*.3*rng.choice(SIDES)+Y*(top-26), (3.4, rng.uniform(16, 30), .8), accent, 0, r)
    elif w > 20:
        q = p+v*(d*.5+.6)+Y*(top-rng.uniform(16, 24))
        box(q, (w*.7, 10, .6), INK, 0, r)
        for i in range(4):
            box(q+v*.4+Y*(3.3-i*2.2), (w*rng.uniform(.25, .6), 1.1, .3), accent if i % 2 else WHITE, 0, r)


for ring, (count, radius, low, high) in enumerate(((17, 205, -26, 22), (24, 262, 0, 66), (32, 345, 24, 118))):
    for i in range(count):
        a = (i+rng.uniform(-.22, .22))/count*2*pi+ring*.3
        distance = radius+rng.uniform(-14, 14)
        p = Vector((sin(a)*distance, 0, cos(a)*distance))
        w, d = rng.uniform(17, 31), rng.uniform(17, 31)
        skyscraper(p, w, d, rng.uniform(low, high), a+pi+rng.uniform(-.25, .25), rng.randrange(15))
# Elevated roads between the towers, with their traffic.
for i in range(3):
    r = rotation(i*pi/3+.35)
    u, v = r @ X, r @ Z
    for side in SIDES:
        p = v*side*(172+i*9)-Y*(22+i*9)
        box(p, (640, 1.6, 9), STEEL, 0, r)
        for lane, colour in ((-2.2, GLOW), (2.2, HOT)):
            for k in range(26):
                box(p+Y*1.1+v*lane+u*(rng.uniform(-250, 250)), (rng.uniform(3, 9), .35, .5), colour, 0, r)
save('Skyline')


# ----------------------------------------------------------- moving pieces --
# Vault. On the floor, its door towards +Z.
box(Y*1.35, (2.46, 2.7, 2.46), STEEL, .08)
for y in (.16, 2.54):
    box(Y*y, (2.6, .32, 2.6), INK, .05)
for x in SIDES:
    for z in SIDES:
        box((x*1.18, 1.35, z*1.18), (.26, 2.7, .26), GOLD_METAL, .03)
    box((x*1.25, 1.35, 0), (.06, 1.3, 1.5), INK, 0)
    for i in range(3):
        box((x*1.28, .95+i*.4, 0), (.04, .12, 1.2), GOLD, 0)
front = Vector((0, 1.38, 1.22))
cyl(front, Z, .98, .16, GUNMETAL, .03, 32)
cyl(front+Z*.07, Z, .84, .12, CHROME, .03, 32)
loop(front+Z*.12, Z, .9, .035, GOLD, 32)
for i in range(8):
    q = Matrix.Rotation(i*pi/4, 3, 'Z')
    box(front+q @ X*.68+Z*.13, (.2, .11, .07), GOLD_METAL, 0, q)
for i in range(3):
    q = Matrix.Rotation(i*pi/3, 3, 'Z')
    box(front+Z*.17, (.95, .08, .07), GOLD_METAL, 0, q)
cyl(front+Z*.2, Z, .17, .1, INK, .02, 20)
for x in SIDES:
    box((x*.95, 2.1, 1.25), (.34, .2, .06), HOT, 0)
save('Vault')

# Cash station. Back against the wall, screen towards +Z.
box(Y*1.45, (2.1, 2.9, 1.3), INK, .06)
box(Y*.2, (2.2, .4, 1.4), STEEL, .04)
box(Y*2.75, (2.2, .3, 1.4), STEEL, .04)
for x in SIDES:
    box((x*1.02, 1.45, 0), (.16, 2.7, 1.36), CHROME, .03)
    box((x*1.06, 1.45, .5), (.08, 2.2, .1), ICE, 0)
box((0, 2.05, .66), (1.5, .86, .06), finish('0e3c4c', 6), 0)
for i, w in enumerate((1.2, .7, 1.0)):
    box((-.66+w*.5, 2.3-i*.22, .70), (w, .09, .02), ICE if i else GOLD, 0)
box((0, 1.28, .7), (1.5, .2, .34), CHROME, .03)
box((0, .86, .67), (1.2, .5, .08), BLACK, 0)
box((0, .86, .70), (1.0, .07, .06), GOLD, 0)
box((0, .5, .68), (1.5, .1, .04), STRIPE, 0)
save('Station')

# The loot: an armoured case. Origin at its centre.
box((0, 0, 0), (.84, .62, .66), STEEL, .05)
for x in SIDES:
    for z in SIDES:
        box((x*.36, 0, z*.28), (.16, .70, .16), GOLD_METAL, .02)
    box((x*.43, 0, 0), (.04, .3, .34), GOLD, 0)
for z in SIDES:
    box((0, .02, z*.34), (.42, .34, .05), INK, 0)
    box((0, .02, z*.37), (.30, .22, .03), GOLD, 0)
    box((0, .02, z*.39), (.07, .30, .02), INK, 0)
for y in SIDES:
    box((0, y*.33, 0), (.60, .05, .42), GOLD, 0)
beam((-.2, .42, 0), (.2, .42, 0), .07, .07, CHROME, 0)
save('Cashbox')

# ------------------------------------------------- pieces of the buildings --
# One template for each look, row and owner, at the size of a typical piece.
# The client scales it to the real one and welds the pieces of a wall
# together. Broken edges are separate: they only appear next to a hole.
W, H, D = layout.TILE, layout.STOREY/layout.ROWS, .6


def chunk(style, row, s):
    wall = DRYWALL if style == layout.MARKED else PLASTER[s]
    if style == layout.LINTEL:
        h = layout.STOREY-layout.DOOR
        box((0, 0, 0), (W, h, D), DEEP[s], 0)
        for k in SIDES:
            box((0, .08, k*(D*.5+.02)), (W, .75, .08), INK, 0)
            box((0, .08, k*(D*.5+.07)), (W, .16, .05), NEON[s], 0)
            box((0, .07-h*.5, k*(D*.5+.02)), (W, .14, .08), STRIPE, 0)
        return
    box((0, 0, 0), (W, H, D), wall, 0)
    for k in SIDES:
        f = k*D*.5
        if row == 0:
            box((0, .4-H*.5, f+k*.02), (W, .8, .07), CONCRETE_DARK, 0)
        if row == 2:
            box((0, H*.5-.28, f+k*.03), (W, .34, .08), PAINT[s], 0)
            box((0, H*.5-.62, f+k*.03), (W, .07, .08), NEON[s], 0)
        if style == layout.MARKED:
            # The mark of a wall that comes down easily.
            for x in SIDES:
                box((x*(W*.5-.05), 0, f+k*.01), (.10, H, .04), CONCRETE_DARK, 0)
            if row == 0:
                box((0, .62-H*.5, f+k*.06), (W, .42, .03), STRIPE, 0)
            if row == 1:
                for i in range(8):
                    a = i*pi/4+.2
                    q = Matrix.Rotation(a, 3, 'Z')
                    box(Vector((0, 0, f+k*.01))+q @ X*.62, (.42 if i % 2 else .66, .12, .04), ORANGE, 0, q)
        elif style == layout.WINDOW and row == 1:
            box((0, 0, f+k*.03), (1.86, 2.1, .08), STEEL, 0)
            box((0, 0, f+k*.06), (1.6, 1.84, .06), INK, 0)
            for j in range(4):
                lit = (s+j) % 3 == 0
                box((0, .66-j*.44, f+k*.095), (1.44, .30, .02), GLOW if lit else finish('26394d', 17), 0)
            box((0, -1.08, f+k*.10), (1.95, .12, .16), CONCRETE, 0)
        elif style == layout.PLAIN and row == 1:
            box((0, .05, f+k*.03), (W-.5, 1.7, .07), DEEP[s], 0)
            for j in range(4):
                box((0, .62-j*.4, f+k*.07), (W-.9, .13, .04), GUNMETAL, 0)


NAMES = {layout.PLAIN: 'Plain', layout.WINDOW: 'Window', layout.MARKED: 'Marked'}
for s in range(4):
    for style, name in NAMES.items():
        for row in range(layout.ROWS):
            chunk(style, row, s)
            save(f'{name}{row}{s}')
    chunk(layout.LINTEL, 2, s)
    save(f'Lintel{s}')
    # A slab, its top at +.5. Scaled to about 4.4 x 1 x 4.4.
    S = layout.SLAB
    box((0, .36, 0), (S, .28, S), ROOF, 0)
    box((0, -.14, 0), (S, .72, S), CONCRETE_DARK, 0)
    for x in SIDES:
        box((x*(S*.5-.04), .507, 0), (.08, .016, S), CONCRETE_DARK, 0)
        box((0, .507, x*(S*.5-.04)), (S, .016, .08), CONCRETE_DARK, 0)
        box((x*S*.25, -.53, 0), (.3, .06, S), STEEL, 0)
    box((0, -.53, 0), (.9, .08, S*.62), BLACK, 0)
    box((0, -.58, 0), (.42, .04, S*.54), LIGHT, 0)
    save(f'Slab{s}')

# Torn edge: concrete teeth and bent bars sticking out towards +X from x = 0.
# Runs along Y, one unit long, and gets stretched along the side of the hole.
for kind in range(2):
    rng.seed(40+kind)
    n = 7
    for i in range(n):
        y = (i+.5)/n-.5
        out = rng.uniform(.10, .42)
        half = .5/n*1.15
        d = D*.5-.02
        pts = [(0, y-half, -d), (0, y+half, -d), (0, y+half, d), (0, y-half, d),
               (out, y+rng.uniform(-.03, .03), rng.uniform(-.16, .16))]
        shape([Vector(p) for p in pts], [(0, 1, 2, 3), (0, 4, 1), (1, 4, 2), (2, 4, 3), (3, 4, 0)], CONCRETE, 0)
    for i in range(3):
        y, z = (i-1)*.3+rng.uniform(-.05, .05), rng.choice(SIDES)*.13
        tip = Vector((rng.uniform(.35, .6), y+rng.uniform(-.05, .05), z+rng.uniform(-.15, .15)))
        beam((0, y, z), tip, .045, .045, RUST, 0)
        beam(tip, tip+Vector((.14, rng.uniform(-.07, .07), rng.uniform(-.1, .1))), .04, .04, RUST, 0)
    save(f'Torn{kind}')

# What flies when something breaks.
for kind, colour in enumerate((CONCRETE, DRYWALL, CONCRETE_DARK)):
    rng.seed(70+kind)
    pts = [Vector((x*rng.uniform(.6, 1), y*rng.uniform(.5, 1), z*rng.uniform(.35, .7)))*.5
           for x in SIDES for y in SIDES for z in SIDES]
    shape(pts, [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], colour, 0)
    if kind != 1:
        beam((-.2, .1, .05), (.75, .2, .1), .05, .05, RUST, 0)
        beam((.1, -.5, -.05), (.05, .68, 0), .05, .05, RUST, 0)
    save(f'Rubble{kind}')

# Crates on floors that can break: they fall with them, so they are loose.
number = 0
for kind, c, w, h, d, a in layout.solids:
    if kind == 'crate' and c[1] > 1:
        home, zone_of = zone(c), zone
        zone = lambda _: home
        crate((0, -h*.5, 0), w, h, d, 0)
        zone = zone_of
        save(f'Crate{number}')
        number += 1

# ---------------------------------------------------------------- canisters --
for kind, (body, mark) in enumerate(((finish('c4322a'), GOLD), (finish('e07a1c'), HOT), (finish('6f9a2d'), finish('b8ff4a', 6)))):
    cyl((0, 0, 0), Y, .46, 1.34, body, .05, 20)
    for y in (-.66, -.22, .22, .66):
        cyl((0, y, 0), Y, .50, .09, STEEL, .02, 20)
    cyl((0, .72, 0), Y, .36, .06, INK, 0, 20)
    cyl((.16, .78, .08), Y, .08, .10, BRIGHT, 0, 10)
    cyl((0, 0, 0), Y, .475, .16, mark, 0, 20)
    for i in range(4):
        q = rotation(i*pi/2)
        box(q @ Z*.47+Y*.44, (.34, .30, .03), INK, 0, q)
        if kind == 0:
            for k in range(4):
                t = q @ Matrix.Rotation(k*pi/4, 3, 'Z')
                box(q @ Z*.49+Y*.44, (.24, .04, .02), mark, 0, t)
        else:
            for k in range(3):
                box(q @ (X*((k-1)*.09)+Z*.49)+Y*(.44+(.02 if k == 1 else -.02)), (.05, .2 if k == 1 else .13, .02), mark, 0, q)
    save(f'Barrel{kind}')

# --------------------------------------------------------- figures, trophies --
# What is left of a pilot: a golden helmet over a base in the squad's colour.
for s in range(3):
    cyl((0, .10, 0), Y, .56, .20, INK, .03, 28)
    cyl((0, .22, 0), Y, .50, .06, NEON[s], 0, 28)
    cyl((0, .30, 0), Y, .42, .12, GOLD_METAL, .02, 28)
    rings((0, .34, 0), Y, [(0, .16), (.12, .13), (.22, .20), (.34, .34), (.42, .38)], GOLD_METAL, 24)
    box((0, .84, -.02), (.92, .26, .46), GOLD_METAL, .08)
    for x in SIDES:
        rings((x*.46, .80, 0), X*x, [(-.02, .20), (.10, .19), (.18, .10)], PAINT[s], 16)
    rings((0, 1.0, 0), Y, [(-.06, .2), (.06, .31), (.22, .36), (.38, .33), (.50, .22), (.56, .08)], GOLD_METAL, 24)
    rings((0, 1.18, .10), Y, [(-.11, .24), (0, .30), (.13, .28)], NEON[s], 24)
    box((0, 1.50, -.04), (.07, .12, .5), PAINT[s], .02)
    save(f'Figure{s}')

# ------------------------------------------------------------------ gadgets --
rings((0, 0, 0), Y, [(0, 1.62), (.10, 1.58), (.18, 1.46), (.19, 1.3)], GUNMETAL, 32)
cyl((0, .19, 0), Y, 1.32, .06, finish('1f93a8', 11), 0, 32)
loop((0, .22, 0), Y, 1.36, .05, ICE, 32)
for i in range(6):
    q = rotation(i*pi/3)
    box(q @ Z*1.5+Y*.12, (.5, .12, .2), YELLOW if i % 2 else INK, 0, q)
for i in range(4):
    q = rotation(i*pi/2)
    for x in SIDES:
        box(q @ (Z*.62+X*x*.2)+Y*.235, (.5, .03, .12), WHITE, 0, q @ rotation(x*.7))
save('Trampoline')

cyl((0, .14, 0), Y, .42, .28, STEEL, .04, 16)
cyl((0, .32, 0), Y, .26, .10, ICE, 0, 16)
for i in range(3):
    q = rotation(i*2*pi/3)
    beam(q @ Z*.34+Y*.2, q @ Z*.72+Y*.02, .12, .08, GUNMETAL, 0)
save('Emitter')

for kind, (body, glow) in enumerate(((finish('3d4a36'), HOT), (finish('5a7a2a'), finish('b8ff4a', 6)), (finish('8a2f16'), NEON[1]))):
    cyl((0, 0, 0), Y, .15, .30, body, .04, 14)
    cyl((0, .19, 0), Y, .08, .09, STEEL, 0, 12)
    beam((.05, .22, 0), (.18, .02, 0), .05, .05, BRIGHT, 0)
    cyl((0, 0, 0), Y, .16, .06, glow, 0, 14)
    save(f'Shell{kind}')

rng.seed(9)
rock = [(h, r*rng.uniform(.8, 1.15)) for h, r in ((-.95, .3), (-.6, .85), (-.1, 1.05), (.4, .9), (.8, .5), (1., .2))]
rings((0, 0, 0), Y, rock, finish('2a2322', 4), 9)
rings((0, 0, 0), Vector((.3, 1, .2)), [(h*.9, r*1.03) for h, r in rock[1:4]], HOT, 7)
save('Meteor')

# ------------------------------------------------------------------ cables --
for a, b, radius, flight, *zip_line in layout.transits:
    if not zip_line:
        continue
    p, q = Vector(layout.nodes[a][0]), Vector(layout.nodes[b][0])
    ahead = Vector((q.x-p.x, 0, q.z-p.z)).normalized()
    side = ahead.cross(Y)
    ya = atan2(ahead.x, ahead.z)
    r = rotation(ya)
    top, end = p+Y*4.75, q+Y*4.75
    for at, back in ((p, -1), (q, 1)):
        foot = at+ahead*back*1.15
        for k in SIDES:
            beam(foot+side*k*1.15, at+side*k*.18+Y*5.2+ahead*back*.75, .16, .16, STEEL, 0)
        box(at+Y*5.15+ahead*back*.75, (.7, .34, .5), GOLD_METAL, .03, r)
        box(at+Y*5.15+ahead*back*1.02, (.5, .16, .04), ICE if back < 0 else HOT, 0, r)
    tube(top-ahead*.75+Y*.4, end+ahead*.75+Y*.4, .045, CHROME, 6)
    for i in range(1, int((end-top).length/5)):
        box(top+(end-top)*(i*5/(end-top).length)+Y*.4, (.16, .16, .3), ICE, 0, r)
    loop(p+Y*.06, Y, radius, .05, ICE, 32)
    for i in range(3):
        for k in SIDES:
            box(p+Y*.03+ahead*(i*.5-.5)+side*k*.28, (.66, .03, .16), ICE if i != 1 else WHITE, 0, r @ rotation(k*.6))
save('Cables')

# ------------------------------------------------------------- the audience --
# Six floating stands around the street, full of people, with their screens.
rng.seed(21)
CROWD = [finish(c) for c in ('d8d2c4', '3b4a63', 'a8433a', '2f7f8f', 'c98b3a', '6a4f93', '20252e', 'e0e4e8')]
SKIN = [finish(c) for c in ('e0ac8a', '8d5a3c', 'f0c8a8', '5a3a2a')]
for i in range(6):
    r = rotation(i*pi/3)
    u, v = r @ X, r @ Z
    tint = i//2 if i % 2 == 0 else NEUTRAL
    base = v*(layout.EDGE+7)
    for row in range(8):
        c = base+v*row*1.7+Y*(4.4+row*1.25)
        box(c, (58-row*.6, .35, 1.75), STEEL, 0, r)
        box(c-v*.84-Y*.5, (58-row*.6, .7, .08), CONCRETE_DARK if row % 2 else DEEP[tint], 0, r)
        if row == 0:
            box(c-v*.95+Y*.9, (58, 1.7, .12), INK, 0, r)
            box(c-v*1.02+Y*1.5, (58, .14, .05), NEON[tint], 0, r)
            box(c-v*1.02+Y*.7, (40, .5, .04), PAINT[tint], 0, r)
        x = -27.8+row*.3
        while x < 27.8-row*.3:
            x += rng.uniform(.95, 1.5)
            if rng.random() < .16 or abs(abs(x)-14.5) < 1.1:
                continue    # empty seats and the stairs
            shirt = rng.choice(CROWD) if rng.random() < .5 else PAINT[tint]
            tall = rng.uniform(1.25, 1.75)
            q = c+u*x+Y*.18
            box(q+Y*tall*.4, (.62, tall*.8, .42), shirt, 0, r)
            box(q+Y*(tall*.8+.2), (.34, .40, .34), rng.choice(SKIN), 0, r)
            if rng.random() < .3:
                for k in SIDES:
                    beam(q+u*k*.34+Y*tall*.7, q+u*k*.5+Y*(tall+.75), .14, .14, shirt, 0)
            elif rng.random() < .16:
                box(q+Y*(tall+1.1)-v*.1, (1.1, .5, .05), NEON[rng.choice((tint, NEUTRAL))], 0, r)
    # Structure, engines and the lights over the last row.
    back = base+v*14+Y*13
    box(base+v*6.3+Y*3.4, (56, 1.1, 12.5), GUNMETAL, .1, r)
    box(base+v*6.3+Y*2.8, (40, .12, .7), NEON[tint], 0, r)
    for k in SIDES:
        cyl(base+u*k*22+v*6+Y*2.0, Y, 2.6, 2.2, STEEL, .1, 20)
        cyl(base+u*k*22+v*6+Y*.86, Y, 2.0, .12, ICE, 0, 20)
        beam(back+u*k*28.5-Y*9, back+u*k*28.5+Y*13, .9, .9, STEEL, 0)
    box(back+Y*13, (59, .8, .8), STEEL, 0, r)
    for k in range(9):
        box(back+u*(k-4)*6.4+Y*12.2-v*.4, (2.2, .9, .5), INK, 0, r)
        box(back+u*(k-4)*6.4+Y*12.2-v*.67, (1.9, .6, .05), LIGHT, 0, r)
    if i % 2:
        # Frame of a giant screen; the picture is drawn by the client.
        box(back+Y*5.2-v*.1, (28.8, 9.6, .7), INK, .05, r)
        for k in SIDES:
            box(back+Y*(5.2+k*4.65)-v*.48, (28.8, .16, .08), GOLD, 0, r)
    save(f'Stand{i}')

# A camera drone that never misses a thing.
box((0, 0, 0), (.9, .36, 1.1), INK, .08)
box((0, .2, 0), (.5, .10, .7), PAINT[3], .03)
cyl((0, -.22, .3), Z, .22, .36, STEEL, .03, 16)
cyl((0, -.22, .5), Z, .15, .06, finish('26394d', 17), 0, 16)
box((.32, .02, .56), (.12, .12, .04), HOT, 0)
for x in SIDES:
    for z in SIDES:
        beam((x*.3, .1, z*.3), (x*.95, .16, z*.85), .10, .07, GUNMETAL, 0)
        loop((x*.95, .18, z*.85), Y, .42, .05, STEEL, 18)
        box((x*.95, .18, z*.85), (.74, .02, .07), BRIGHT, 0, rotation(x*z*.6))
save('Drone')

# ----------------------------------------------------------------- weapons --
# Same axes as the 2017 view models: +Z is the muzzle.
cyl((0, .22, 1.9), Z, .16, 2.9, GUNMETAL, .02, 16)
cyl((0, -.10, 1.75), Z, .15, 2.5, BLACK, .02, 16)
cyl((0, .22, 3.36), Z, .20, .18, STEEL, .02, 16)
cyl((0, .22, 3.44), Z, .12, .06, INK, 0, 16)
box((0, .08, .1), (.42, .62, 1.5), DARK, .05)
box((0, .40, .1), (.30, .10, 1.3), STEEL, .02)
for z in range(5):
    box((0, .47, -.35+z*.24), (.18, .07, .12), BLACK, 0)
box((.22, .12, .3), (.03, .24, .62), BLACK, 0)
box((.23, -.06, -.2), (.04, .12, .5), ORANGE, 0)
box((-.23, -.06, -.2), (.04, .12, .5), ORANGE, 0)
box((0, -.12, 1.5), (.40, .36, .92), ORANGE, .06)
for z in range(5):
    box((0, -.12, 1.16+z*.17), (.43, .30, .05), BLACK, 0)
box((0, -.55, -.42), (.26, .80, .36), RUBBER, .05, Matrix.Rotation(.28, 3, 'X'))
box((0, .02, -1.15), (.28, .46, 1.3), DARK, .05)
box((0, -.06, -1.86), (.30, .66, .16), RUBBER, .03)
box((0, .55, 3.1), (.05, .14, .10), HOT, 0)
save('Shotgun')

for i in range(6):
    a = i*pi/3
    cyl((cos(a)*.15, .12+sin(a)*.15, 2.35), Z, .065, 2.5, GUNMETAL, 0, 10)
for z in (1.3, 2.3, 3.45):
    cyl((0, .12, z), Z, .28, .14, STEEL, .02, 20)
box((0, .10, .2), (.62, .74, 1.9), DARK, .06)
cyl((0, .12, 1.16), Z, .33, .34, INK, .03, 20)
box((0, .56, .1), (.18, .12, 1.5), STEEL, .02)
for z in SIDES:
    beam((0, .55, .1+z*.5), (0, .70, .1+z*.46), .12, .12, STEEL, 0)
box((0, .72, .1), (.16, .10, 1.1), RUBBER, .04)
cyl((-.52, -.22, .25), X, .46, .50, PAINT[3], .04, 22)
cyl((-.79, -.22, .25), X, .30, .05, INK, 0, 22)
for i in range(7):
    box((-.30+i*.045, .12+i*.03, .40), (.04, .20, .12), GOLD_METAL, 0)
box((.33, .12, .5), (.04, .30, .8), PAINT[3], 0)
box((0, -.62, -.55), (.26, .84, .36), RUBBER, .05, Matrix.Rotation(.2, 3, 'X'))
box((0, -.44, 1.55), (.24, .62, .30), RUBBER, .05)
box((0, .04, -1.05), (.34, .52, .7), DARK, .05)
box((0, 0, -1.46), (.36, .72, .16), RUBBER, .03)
save('Machine')

(ROOT / 'build').mkdir(exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'build'/'Distrito.blend'), compress=True)
