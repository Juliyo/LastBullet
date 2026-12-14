"""Build the Vértice orbital transfer station in Blender 4.5 LTS.

blender -b --factory-startup --python-exit-code 1 --python tools/build_vertice.py
The game and the editable Blender file use the exact box layout of the server.
"""
import sys
from pathlib import Path
from math import sin, cos, pi, ceil, atan2
sys.path.insert(0, str(Path(__file__).resolve().parent))

import bpy
from mathutils import Vector, Matrix
import mesh_kit
from mesh_kit import (ROOT, WHITE, CERAMIC, TEAL, BLUE, YELLOW, ORANGE, DARK,
                      GUNMETAL, BRIGHT, BLACK, STRIPE, ICE, GLOW, HOT, RUBBER,
                      LIGHT, X, Y, Z, finish, box, shape, beam, cyl, tube,
                      rings, loop, export)
import vertice_layout as layout
from vertice_layout import SIDES

mesh_kit.OUT = layout.OUT
layout.bake()

PEARL = finish('d8dfe0')
DEEP = finish('182736')
STEEL = finish('293948', 2)
BRONZE = finish('bf8652', 2)
CHROME = finish('e1e4eb', 2)
AMBER = finish('ff9738', 6)
MINT = finish('34ffeb', 6)
VIOLET = finish('ca68ff', 6)
PULSE = finish('8445ea', 11)
COPPER = finish('d86830')
PEACOCK = finish('12848d')
JACKET = finish('112438', 17)
COPING = finish('445264')
STRATA = [PEACOCK, COPPER, WHITE, finish('bd4239'), YELLOW]
LUMEN = [MINT, AMBER, ICE, HOT, GLOW]
DECK = [finish(c, 21) for c in ('788990', 'b2babf', '98abb6', 'bfc5c9', 'c5bbae')]


def save(name):
    export(name, fit=False, assembled=True)


def rotation(angle):
    return Matrix.Rotation(angle, 3, 'Y')


def plate(p, v, h, depth, width, colour, bevel=0):
    """Stripe along v, p is centre on the surface."""
    v = Vector(v)
    box(Vector(p)+Y*h, (width, depth, v.length), colour, bevel, rotation(atan2(v.x, v.z)))


def digits(p, lateral, up, number, size, colour, thickness=.12):
    """Flat industrial wayfinding, stencil gaps deliberately left at the joints."""
    lat, up = lateral.normalized(), up.normalized()
    normal = lat.cross(up)
    basis = Matrix((lat, up, normal)).transposed()
    for i, segments in enumerate(('abcdef', ('bc', 'abged', 'abgcd', 'fgbc', 'afgcd')[number-1])):
        for j, (x, y, vertical) in enumerate(((0,.46,0),(.27,.235,1),(.27,-.235,1),
                                               (0,-.46,0),(-.27,-.235,1),(-.27,.235,1),(0,0,0))):
            if 'abcdefg'[j] not in segments:
                continue
            c = Vector(p) + lat*size*((i-.5)*.8+x) + up*size*y
            box(c, ((thickness if vertical else .47)*size,
                    (.365 if vertical else thickness)*size, .018), colour, 0, basis)


def vertex(p, lateral, up, size, colour):
    """The forked V on the reactor, terminal fascia and carrier tails."""
    p = Vector(p)
    for s in SIDES:
        for i in range(2):
            a = p + up*(.25-i*.25)*size + lateral*s*(.42-i*.16)*size
            b = p + up*(-.18-i*.25)*size + lateral*s*.045*size
            axis = (b-a).normalized()
            n = lateral.cross(up)
            rot = Matrix((axis, n.cross(axis), n)).transposed()
            box((a+b)*.5, ((b-a).length, size*.096, .022), colour, 0, rot)


def platform(x, y, z, w, d, h):
    level = y//8
    p = Vector((x, y, z))
    style = STRATA[level]
    box(p-Y*(h*.5+.15), (w-.14, h-.30, d-.14), DEEP, .097)
    box(p-Y*.18, (w, .36, d), DECK[level], .041)
    box(p-Y*(h-.13), (w-.38,.24,d-.38), COPING, .064)
    # Recessed strip lights, armoured corners and a dashed marking set into
    # a strip of contrast paint along the walkable lip.
    for side in range(4):
        r = rotation(pi*side/2)
        u, v = r @ X, r @ Z
        length, across = (w, d) if side%2==0 else (d, w)
        edge = p+v*across*.5
        box(edge-v*.095-Y*.62, (length-.29,.48,.21), style, .044,r)
        box(edge-v*.05-Y*.96, (length-.49,.09,.16), LUMEN[level], 0,r)
        box(edge-v*.21+Y*.006, (length-.53,.012,.16), STEEL, 0,r)
        box(edge-v*.52+Y*.008, (length-1.09,.016,.28), style, 0,r)
        count = max(1, round(length/5))
        for i in range(count):
            off = u*length*((i+.5)/count-.5)
            box(edge+off-v*.10-Y*.69, (1.24,.64,.34), CERAMIC,.044,r)
            box(edge+off-v*.10-Y*.69, (.94,.325,.37), STEEL,0,r)
            box(edge+off-v*.10-Y*.695, (.79,.103,.38), LUMEN[level],0,r)
            for s in SIDES:
                box(edge+off+u*(s*.38)-v*.52+Y*.02,(.12,.011,.255),WHITE,0,r)
        if length>=18:
            for s in SIDES:
                box(edge+u*(length*.5-1.17)*s-v*.52+Y*.018,(1.13,.013,.26),STRIPE,0,r)
        if y>=8 and min(w,d)>12:
            for s in SIDES:
                pos = edge + u*(length*.5-2.7)*s - v*1.95
                box(pos+Y*.009, (2.65,.018,1.88), DARK, .001,r)
                digits(pos+Y*.035,u,-v,level+1,1.24,WHITE)
    # Service lighting also gives pilots on the lower decks an overhead cue.
    if y:
        for s in SIDES:
            q = p+X*s*(w*.5-2)-Y*h
            box(q, (1,.26,d*.69),BLACK,.048)
            box(q-Y*.144, (.48,.045,d*.64),LIGHT,0)
            for i in SIDES:
                box(q+Z*(i*d*.21)-Y*.14,(.87,.12,.19),GUNMETAL,0)


def inclined(centre, length, width, yaw, pitch):
    r = rotation(yaw) @ Matrix.Rotation(pitch, 3, 'X')
    p = Vector(centre)
    u, n, v = (r @ axis for axis in (X, Y, Z))
    box(p-n*.10,(width-.18,.8,length-.06),DARK,.084,r)
    box(p+n*.4,(width,.20,length),DECK[1],.036,r)
    for s in SIDES:
        c = p+u*s*(width*.5-.24)
        box(c-n*.12,(.62,.68,length-.05),COPPER,.074,r)
        box(c+n*.505,(.36,.018,length-.05),STEEL,0,r)
        box(c+n*.523,(.108,.019,length-.36),GLOW,0,r)
        box(c-u*s*.59+n*.512,(.11,.02,length-.05),WHITE,0,r)
        for t in range(int(length/2.2)):
            q = c+v*(-length*.5+1.6+t*2.2)
            box(q+u*s*.32-n*.2,(.046,.36,.78),AMBER,0,r)
            box(q-u*s*.34+n*.52,(.21,.021,.41),DEEP,0,r)
    for j in range(3):
        q = p+v*(j-1)*1.44+n*.528
        for s in SIDES:
            m = r @ rotation(-s*.95)
            box(q+u*(s*.59), (1.48,.018,.235), WHITE,0,m)


def railings():
    for x, y, z, length, along in layout.rails:
        r = rotation(0 if along else pi/2)
        p, u = Vector((x,y,z)), r @ X
        box(p+Y*.27,(length,.54,.42), DARK,.052,r)
        box(p+Y*.65,(length-.07,.29,.26), STRATA[y//8],.032,r)
        box(p+Y*1.45,(length,.20,.32), CERAMIC,.041,r)
        box(p+Y*1.327,(length-.2,.064,.30), LUMEN[y//8],0,r)
        box(p+Y*1.04,(length,.09,.16), STEEL,0,r)
        count = ceil(length/4.5)
        for i in range(count+1):
            q = p+u*((length-.4)*(i/count-.5))
            box(q+Y*.782,(.27,1.56,.5),GUNMETAL,.03,r)
            box(q+Y*1.31,(.205,.34,.54),YELLOW,0,r)
            box(q+Y*.32,(.32,.42,.55),WHITE,0,r)
            box(q+Y*1.54,(.18,.06,.36),LIGHT,0,r)


for i, deck in enumerate(layout.decks):
    platform(*deck)
    if i == 2:
        save('Crown')
    elif i == 6 or i == len(layout.decks)-1:
        save('West' if i == 6 else 'East')
for ramp in layout.ramps:
    inclined(*ramp)
save('Switchbacks')
railings()
save('Perimeter')


def bunker(x, y, z, w, h, d, kind):
    tall = kind == 'lift'
    colour = STRATA[y//8] if not tall else CERAMIC
    p = Vector((x,y,z))
    box(p+Y*h*.5, (w-.26,h,d-.26), STEEL,.159)
    for level in (.16,h-.18):
        box(p+Y*level, (w,.32,d), RUBBER,.064)
    for a in range(4):
        r = rotation(pi*a/2)
        u, v = r @ X, r @ Z
        span, depth = (w,d) if a%2==0 else (d,w)
        q = p+v*(depth*.5-.124)
        sections = max(1, round(h/6))
        height = (h-.68)/sections
        for j in range(sections):
            c = q+Y*(.34+height*(j+.5))
            box(c,(span-.44,height-.04,.228),colour,.072,r)
            if tall:
                box(c+v*.112,(span-.97,height*.79,.09),BLUE,.029,r)
                box(c+v*.16,(span-1.11,height*.66,.08),JACKET,0,r)
                box(c+v*.204-Y*(height*.275),(span-1.35,.105,.032),ICE,0,r)
                if span>4.5:
                    digits(c+v*.219+Y*.12,u,Y,min(5,j+1),height*.39,WHITE)
                else:
                    vertex(c+v*.218,u,Y,2,ICE)
            elif span > 3.2:
                # A cutout for the light diffuser and a black sill.
                box(c+v*.11,(span-.94,height*.62,.097),PEARL,.032,r)
                box(c+v*.169+Y*height*.11,(span-1.1,height*.23,.041),BLACK,0,r)
                box(c+v*.193+Y*height*.11,(span*.4,.089,.036),LUMEN[y//8],0,r)
                for s in SIDES:
                    box(c+u*s*(span*.5-.86)+v*.162-Y*height*.173,
                        (.31,height*.13,.026),STRIPE,0,r)
            else:
                box(c+v*.11,(span*.46,height*.82,.095),DEEP,0,r)
                box(c+v*.165,(span*.152,height*.64,.034),AMBER,0,r)
        box(q+u*(span*.5-.20)+Y*h*.5,(.315,h-.05,.34),GUNMETAL,.043,r)
        if kind != 'shield':
            for j in range(5):
                box(q+u*(span*.5-.20)+Y*(h-.55-j*.18)+v*.184,(.24,.088,.032),BLACK,0,r)
    if kind == 'relay':
        box(p+Y*(h-.035),(w-.6,.112,d-.6),COPPER,.03)
        for t in range(4):
            box(p+Y*(h+.029)+Z*((t-1.5)*.49),(w-.99,.035,.28),DARK,0)


for i, cover in enumerate(layout.covers):
    bunker(*cover)
    if (i+1) % (len(layout.covers)//2) == 0:
        save('ArmourW' if i < len(layout.covers)-1 else 'ArmourE')


def core(floor, height, radius):
    # Exposed superconducting column, earthed with octagonal ceramic clamps.
    p = Y*floor
    rings(p, Y, [(0, radius),(.55,radius),(.75,radius*.92),(1.2,radius*.84),
                 (height-1.2,radius*.84),(height-.65,radius),(height,radius)], STEEL, 48)
    cyl(p+Y*height*.5,Y,radius*.868,height-3.1,finish('14739e',22),0,64)
    for y in (.8, 1.53, height-1.53, height-.8):
        cyl(p+Y*y,Y,radius*.965,.38,PEARL,.038,32)
        cyl(p+Y*(y+.17),Y,radius*.966,.088,ICE,0,48)
    for i in range(8):
        r = rotation(pi*i/4)
        v, u = r @ Z, r @ X
        q = p+v*(radius*.91)+Y*height*.5
        box(q,(.56,height,.55),COPING,.045,r)
        box(q+v*.27,(.19,height-.45,.11),MINT,0,r)
        for s in SIDES:
            box(q+v*.064+u*(s*.38),(.14,height-.76,.22),BRONZE,0,r)
            box(q+v*.21+Y*(s*(height*.5-2.6)),(.9,1.8,.52),CERAMIC,.067,r)
            box(q+v*.492+Y*(s*(height*.5-2.62)),(.54,1.07,.05),DEEP,0,r)
        if i%2 == 0:
            box(q+v*.2,(1.98,3.8,.42),PEARL,.12,r)
            box(q+v*.41,(1.68,3.41,.077),DEEP,.028,r)
            digits(q+v*.462+Y*.61,u,Y,floor//8+1,1.04,WHITE)
            vertex(q+v*.462-Y*.62,u,Y,1.17,AMBER)


core(0,14.4,4.65)
core(16,14.4,3.35)
save('Core')

# One dynamical slice instanced at both heights. The rotating mass stays
# within the reactor envelope and never sweeps through a player.
for i in range(16):
    r = rotation(pi*i/8)
    u, v = r @ X, r @ Z
    q = v*.992
    box(q,(.357,.106,.08),BLACK,.016,r)
    box(q+v*.043,(.344,.062,.025),BRONZE if i%2 else WHITE,.007,r)
    box(q+v*.059,(.182,.022,.009),MINT if i%2 else GLOW,0,r)
    for s in SIDES:
        box(q+Y*.083*s,(.29,.029,.068),CHROME,0,r)
save('Rotor')


def pad(location, target, flight):
    p = Vector(location)
    r = rotation(atan2(target[0]-p.x,target[2]-p.z))
    u, v = r @ X, r @ Z
    colour = MINT if flight else VIOLET
    rings(p,Y,[(.005,2.52),(.071,2.46),(.133,2.36),(.142,2.28)],GUNMETAL,48)
    cyl(p+Y*.158,Y,2.27,.048,BLACK,0,48)
    cyl(p+Y*.184,Y,1.94,.027,PEACOCK if flight else PULSE,0,48)
    cyl(p+Y*.205,Y,1.77,.029,STEEL,0,48)
    loop(p+Y*.196,Y,2.128,.054,colour,48)
    for i in range(16):
        turn = rotation(i*pi/8)
        out = turn @ Z
        c = p+out*2.35+Y*.116
        box(c,(.632,.109,.276),CERAMIC if i%2 else COPPER,.022,turn)
        box(c+Y*.067,(.34,.04,.119),DEEP,0,turn)
        box(c+Y*.092,(.23,.017,.087),colour,0,turn)
    if flight:
        for i in range(3):
            c = p+Y*.242+v*(i*.7-.49)
            for s in SIDES:
                box(c+u*s*.51,(1.19,.041,.27),colour if i!=1 else WHITE,0,r @ rotation(s*.57))
        for s in SIDES:
            box(p+Y*.238+u*s*1.41,(.11,.031,1.26),GLOW,0,r)
    else:
        loop(p+Y*.243,Y,1.38,.043,colour)
        loop(p+Y*.231,Y,.51,.027,colour)
        # Split arch. Enough clearance around the entire trigger for a
        # running capsule even at the sides of the receiving circle.
        for s in SIDES:
            q = p+X*s*2.48
            box(q+Y*.48,(.69,.96,1.26),BLACK,.093)
            box(q+Y*2.26,(.51,4.34,.79),CERAMIC,.065)
            box(q+Y*2.6,(.35,3.75,.87),DARK,.032)
            box(q+Y*2.55-X*s*.268,(.15,3.93,.84),VIOLET,.032)
            for i in range(4):
                box(q+Y*(1.25+i*.82),(.31,.41,.92),PULSE,0)
            a = q+Y*4.22
            b = p+X*s*1.61+Y*5.42
            beam(a,b,.51,.81,CHROME,.037)
            beam(a-X*s*.23,b-X*s*.23,.136,.84,VIOLET,0)
        box(p+Y*5.40,(3.56,.54,.84),DEEP,.038)
        box(p+Y*5.17,(3.2,.17,.89),VIOLET,.029)
        for i in range(3):
            box(p+Y*5.47+X*(i-1)*.52,(.39,.17,.87),WHITE,0)
        c = Vector(target)
        loop(c+Y*.058,Y,1.79,.037,colour)
        for i in range(8):
            m = rotation(i*pi/4)
            box(c + (m @ Z)*1.57+Y*.041,(.58,.082,.14),PULSE,0,m)


for is_gate in (False,True):
    for a,b,_,flight in layout.transits:
        if bool(flight) != is_gate:
            pad(layout.nodes[a][0],layout.nodes[b][0],flight)
    save('Portals' if is_gate else 'Boosters')


# Huge photovoltaic collectors frame the arena beyond its perimeter. Their
# mounts and rotating docking collar are below the play space.
for side in range(4):
    r = rotation(side*pi/2)
    u, v = r @ X, r @ Z
    c = v*38.1 - Y*4.4
    box(c, (71,3.8,1.4),GUNMETAL,.13,r)
    for i in range(-3,4):
        q = c+u*(i*10)+v*.84
        box(q,(9.28,3.43,1.4),PEARL,.16,r)
        box(q+v*.78,(7.9,1.86,.42),BLACK,0,r)
        for k in range(-2,3):
            box(q+u*(1.44*k)+v+Y*.1,(1.19,.67,.092),GLOW if (k+i)%3 else JACKET,0,r)
        beam(q-Y*1.77,q-v*12-Y*11,1.6,1.6,STEEL,0)
        box(q-v*5-Y*11,(7,2.1,10),COPING,.08,r)
cyl(-Y*15,Y,34,4,DEEP,.14,48)
for h, radius, colour in ((-17.35,31,BRONZE),(-18,30,ICE),(-19,26,WHITE),(-22,19,STEEL)):
    cyl(Y*h,Y,radius,1 if h!=-18 else .37,colour,0,48)
save('Hull')

for i in range(6):
    r = rotation(pi/6+i*pi/3)
    v, u = r @ Z, r @ X
    q = v*(92+(i%3)*16)+Y*(-19+(i%2)*18)
    tube(q-Y*35,q+Y*43,1.56,STEEL)
    cyl(q+Y*40,Y,2.1,4.7,CERAMIC,.18)
    cyl(q+Y*42.3,Y,2.18,.4,HOT,0,16)
    tube(q+Y*41,q+Y*51,.28,BRIGHT)
    for j in range(3):
        c = q+Y*(j*17.4-11)
        box(c,(5.5,12.41,5),PEARL,.27,r)
        for s in SIDES:
            box(c+Y*(s*4.56),(5.7,.54,5.25),COPPER,0,r)
            for k in (0,1):
                anchor = c+u*s*(4.4+k*13.4)
                box(anchor+u*s*5,(13,.92,.92),COPING,0,r)
                panel = r @ Matrix.Rotation(.25+.26*((i+j)%3),3,'X')
                post = anchor+u*s*5.7
                box(post,(12.54,16.28,.25),BRIGHT,.09,panel)
                box(post,(12.12,15.92,.34),finish('1c3854',16),0,panel)
                for k in (-1,0,1):
                    box(post+u*k*3.1,(.22,16,.47),BRONZE,0,panel)
        for s in SIDES:
            box(c+Y*1.7*s,(5.57,.82,5.1),JACKET,0,r)
            box(c+Y*1.3*s,(5.63,.18,5.16),GLOW,0,r)
    for j in range(9):
        tube(q+Y*(j*4-18)+u*2.7,q+Y*(j*4-14)-u*2.7,.083,WHITE,6)
save('Sails')

# The Blender scene keeps all batches at their in-game positions, including
# instances of the one moving assembly.
rotor = bpy.data.objects['Rotor']
rotor.scale = (4.65,)*3
rotor.location.z = 7.2
second = bpy.data.objects.new('Rotor upper', None)
bpy.context.scene.collection.objects.link(second)
second.location.z = 23.2
second.scale = (3.35,)*3
for child in rotor.children:
    other = child.copy()
    other.parent = second
    bpy.context.scene.collection.objects.link(other)
for area in bpy.context.screen.areas:
    if area.type == 'VIEW_3D':
        space = area.spaces.active
        space.shading.color_type = 'MATERIAL'
        space.shading.show_cavity = True
        space.shading.cavity_type = 'BOTH'
        space.overlay.show_overlays = False
        space.region_3d.view_distance = 114.
        space.region_3d.view_location = (0.,0.,12.)
        space.region_3d.view_rotation = (Matrix.Rotation(.591,3,'Z') @ Matrix.Rotation(1.02,3,'X')).to_quaternion()
        space.region_3d.view_perspective = 'ORTHO'
(ROOT / 'build').mkdir(exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'build'/'Vertice.blend'),compress=True)
