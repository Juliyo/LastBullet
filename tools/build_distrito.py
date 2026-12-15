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
                      RUBBER, STONE, TREAD, LIGHT, X, Y, Z, finish, box, shape, beam, cyl, tube, rings, loop, export)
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
hexline(0, 66.5, .5, WHITE)
hexline(0, 65.2, .22, YELLOW)
hexline(0, 20.5, .4, YELLOW)
hexline(0, 45, .3, WHITE, .012, 2.6)
for sector in range(3):
    a = radians(sector*120)
    r = rotation(a)
    u, v = r @ X, r @ Z
    # The base of every squad: its colour, its number and the way out.
    for s in SIDES:
        c = v*53+u*s*26
        box(c+Y*.006, (13, .012, 13), PAINT[sector], 0, r)
        box(c+Y*.013, (12.2, .014, 12.2), DEEP[sector], 0, r)
        digit(c+Y*.03, u, -v, sector+1, 6, WHITE)
        chevron(c-v*8.6, -v, 2.2, PAINT[sector])
    for k in range(6):  # crossing from the block to the tower
        box(v*18.4+u*(k-2.5)*1.5+Y*.014, (.8, .016, 3.4), WHITE, 0, r)
    for s in SIDES:
        box(v*37+u*s*18.6+Y*.012, (.3, .016, 20), PAINT[sector], 0, r)
    # Plaza paving, a lighter field with an inlaid border.
    r = rotation(a+pi/3)
    u, v = r @ X, r @ Z
    box(v*41+Y*.004, (46, .008, 25), PAVER, 0, r)
    for s in SIDES:
        box(v*(41+s*12.4)+Y*.012, (46, .016, .3), GOLD_METAL, 0, r)
        box(v*41+u*s*22.9+Y*.012, (.3, .016, 25), GOLD_METAL, 0, r)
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
    for k in range(12):
        q = p+u*((k+.5)/12-.5)*length
        box(q-v*.36+Y*1.55, (4.6, 1.5, .06), CONCRETE_DARK, 0, r)
        box(q+u*2.9-v*.38+Y*1.6, (.35, 3.1, .10), GUNMETAL, 0, r)
        if k % 3 == 1:
            box(q-v*.40+Y*1.55, (3.2, .24, .04), PAINT[tint], 0, r)
    box(p-Y*2+v*.5, (length, 2.2, .9), GUNMETAL, .08, r)
    box(p-Y*1.4+v*.98, (length-2, .22, .06), NEON[NEUTRAL], 0, r)
for depth, radius, colour in ((-3.2, 66, STEEL), (-7, 60, TOWERS[0]), (-34, 62, STEEL), (-37, 56, TOWERS[2]),
                              (-70, 58, STEEL), (-73, 52, TOWERS[0])):
    hexagon(depth, radius, 3.8 if colour is STEEL else 60 if depth < -70 else 33.6, colour)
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
balcony(8, 12)
balcony(16, 8)
cyl(Y*16.02, Y, 2.6, .03, PAINT[3], 0, 32)
cyl(Y*16.03, Y, 2.2, .03, DEEP[3], 0, 32)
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


def facade(kind, c, w, h, d, angle):
    """A piece of wall: plinth, cladding, cornice and the neon of its owner."""
    r = rotation(radians(angle))
    u, v = r @ X, r @ Z
    p, s = Vector(c), zone(c)
    top = p.y+h
    if kind == 'lintel':
        box(p+Y*h*.5, (w, h, d), DEEP[s], .03, r)
        for k in SIDES:
            box(p+v*k*(d*.5+.02)+Y*(h*.55), (w-.9, .75, .08), INK, 0, r)
            box(p+v*k*(d*.5+.07)+Y*(h*.55), (w-1.4, .16, .05), NEON[s], 0, r)
            box(p+v*k*(d*.5+.02)+Y*.07, (w-.1, .14, .08), STRIPE, 0, r)
        return
    box(p+Y*h*.5, (w, h, d), PLASTER[s], .02, r)
    for k in SIDES:
        f = p+v*k*(d*.5)
        box(f+v*k*.02+Y*.4, (w, .8, .07), CONCRETE_DARK, 0, r)
        box(f+v*k*.03+Y*(h-.28), (w, .34, .08), PAINT[s], 0, r)
        box(f+v*k*.03+Y*(h-.62), (w-.05, .07, .08), NEON[s], 0, r)
        if w < 2.1:
            continue
        # Windows on the wide sections, a service panel on the narrow ones.
        if w > 3.4:
            n = max(1, int(w/3.2))
            for i in range(n):
                q = f+u*((i+.5)/n-.5)*(w-.6)+Y*3.7
                box(q+v*k*.03, (2.2, 2.5, .08), STEEL, 0, r)
                box(q+v*k*.06, (1.9, 2.2, .06), INK, 0, r)
                lit = rng.random()
                for j in range(4):
                    box(q+v*k*.095+Y*(.78-j*.52), (1.7, .34, .02),
                        GLOW if lit > .62 and j != 2 else finish('26394d', 17), 0, r)
                box(q+v*k*.10-Y*1.22, (2.4, .12, .16), CONCRETE, 0, r)
        else:
            box(f+v*k*.03+Y*3, (w-.8, 2.9, .07), DEEP[s], 0, r)
            for j in range(4):
                box(f+v*k*.07+Y*(2.1+j*.5), (w-1.2, .14, .04), GUNMETAL, 0, r)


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


groups = {0: [], 1: [], 2: [], NEUTRAL: []}
for deck in layout.decks:
    if deck[5] not in ('street', 'ring', 'crown'):
        groups[zone(deck[0])].append(lambda d=deck: slab(*d))
for ramp in layout.ramps:
    groups[zone(ramp[3])].append(lambda q=ramp: incline(*q))
for solid in layout.solids:
    kind, c, w, h, d, a = solid
    if kind in ('wall', 'lintel'):
        groups[zone(c)].append(lambda q=solid: facade(*q))
    elif kind in ('pillar', 'crate', 'kiosk'):
        groups[zone(c)].append(lambda f=globals()[kind], q=solid[1:]: f(*q))
for key, name in ((0, 'BlockA'), (1, 'BlockB'), (2, 'BlockC'), (NEUTRAL, 'Plazas')):
    for make in groups[key]:
        make()
    if key != NEUTRAL:
        # A sign on the roof and the number of the block over the terrace.
        r = rotation(radians(key*120))
        u, v = r @ X, r @ Z
        for p, side in ((v*45.98+Y*13.2, 1), (v*32.02+Y*13.6, -1)):
            for dx in (-5.5, ):
                digit(p+u*dx+v*side*.06, u*side, Y, key+1, 1.9, NEON[key])
    save(name)


# ---------------------------------------------------------------- boosters --
for a, b, radius, _ in layout.transits:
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


for ring, (count, radius, low, high) in enumerate(((11, 128, -26, 16), (17, 186, -8, 52), (25, 262, 10, 92))):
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
        p = v*side*(99+i*8)-Y*(22+i*9)
        box(p, (520, 1.6, 9), STEEL, 0, r)
        for lane, colour in ((-2.2, GLOW), (2.2, HOT)):
            for k in range(26):
                box(p+Y*1.1+v*lane+u*(rng.uniform(-250, 250)), (rng.uniform(3, 9), .35, .5), colour, 0, r)
save('Skyline')


# ----------------------------------------------------------- moving pieces --
# Breakable wall. Origin at the centre, 6 x 7 x .5 like its collider.
W, H, D = layout.PANEL
box((0, 0, 0), (W-.16, H-.16, D-.12), DRYWALL, 0)
for s in SIDES:
    box((s*(W*.5-.09), 0, 0), (.18, H, D), ORANGE, 0)
    box((0, s*(H*.5-.09), 0), (W, .18, D), ORANGE, 0)
    for x in (-1.02, 1.02):
        box((x, 0, s*(D*.5-.05)), (.07, H-.4, .03), CONCRETE_DARK, 0)
    for y in (-1.2, 1.2):
        box((0, y, s*(D*.5-.05)), (W-.4, .07, .03), CONCRETE_DARK, 0)
    # The mark of a wall that comes down: a burst of dashes over a stripe.
    box((0, -2.9, s*(D*.5-.04)), (W-.5, .7, .04), STRIPE, 0)
    for i in range(8):
        a = i*pi/4+.2
        q = Matrix.Rotation(a, 3, 'Z')
        box(Vector((0, .1, s*(D*.5-.04)))+q @ X*.72, (.5 if i % 2 else .8, .13, .04), ORANGE, 0, q)
save('Panel')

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

(ROOT / 'build').mkdir(exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'build'/'Distrito.blend'), compress=True)
