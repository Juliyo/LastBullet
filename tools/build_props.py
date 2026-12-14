"""Rebuild Landing's GLB kit with Blender 4.5 LTS, with no external add-ons.

    blender -b --factory-startup --python-exit-code 1 --python tools/build_props.py

Coordinates below are local to the 2017 OBJs (+Y up). The outer bounds and
pivot of each export are fitted to the corresponding original. The blend file
in build/ is an editable contact sheet. No Blender dependency at game time.
"""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import bpy
from math import sin, cos, pi
from mathutils import Vector, Matrix
from mesh_kit import (ROOT, WHITE, CERAMIC, TEAL, BLUE, YELLOW, ORANGE, RED, DARK,
                      GUNMETAL, BRIGHT, BLACK, STONE, STRIPE, ICE, GLOW, HOT, PANEL,
                      LABEL, RUST, TREAD, RUBBER, PAD, LIGHT, ARMOUR, LENS, STATUS,
                      X, Y, Z, finish, box, shape, beam, cyl, tube, rings, loop, elbow,
                      decal, prism_x, bolt, export)
from pilot_kit import hands, leg_kit, soft, curve, loft, WEAVE, SOFT, LEATHER, PALM, WEBBING, COATED


def drum():
    # Rolled ribs, a recessed lid and two threaded plugs on the grey/yellow drum.
    rings((0,0,0), Y, [(-1.46,.92), (-1.36,.98), (-.64,.98),(-.58,1), (-.5,.98),
          (.5,.98),(.58,1),(.64,.98),(1.36,.98),(1.46,.92)], CERAMIC, 48, .013)
    for s in (-1, 1):
        for h in (.56, 1.41):
            cyl((0,s*h,0), Y, 1.028, .148, YELLOW, .023, 48)
            cyl((0,s*(h-.086),0), Y, 1.002, .028, GUNMETAL, .005, 48)
        cyl((0,1.486*s,0), Y, .952, .078, GUNMETAL, .02, 48)
        cyl((0,1.525*s,0), Y, .863, .021, CERAMIC, .008, 48)
        loop((0,1.537*s,0), Y, .711, .018, BRIGHT, 48)
        for z, r in [(.545,.129),(-.532,.078)]:
            cyl((0,1.56*s,z), Y, r*1.25, .048, DARK)
            cyl((0,1.59*s,z), Y, r, .05, BRIGHT, .009, 8)
            box((0,1.617*s,z), (r*1.1,.008,.024), BLACK, 0)
    for i in range(4):
        rot = Matrix.Rotation(i*pi/2, 3, 'Y')
        box(rot @ (.989*Z), (.41,.374,.024), DARK, .007, rot)
        decal(rot @ (1.003*Z), rot @ (.38*X), .346*Y, LABEL, (.504,.069,.616,.151))
        for p in (-1, 1):
            box(rot @ (1.004*Z + p*.215*Y), (.316,.023,.012), WHITE, 0, rot)
    export('Barril')


def divider():
    # A segmented Jersey barrier, still the same stepped profile as Barrera.
    contour = [(-.73,-.398),(-.425,-.398),(-.06,-.162),(.72,-.162),
               (.72,.162),(-.06,.162),(-.425,.398),(-.73,.398)]
    prism_x(0, 2.92, contour, STONE, .045)
    for s in (-1, 1):
        box((.94*s,-.69,0), (.44,.168,.825), RUBBER, .024)
        box((1.36*s,.443,0), (.149,.345,.359), YELLOW, .009)
        for z in (-1, 1):
            box((0,.435,.169*z), (2.31,.172,.022), STRIPE, .006)
            for x in (-.97, .97):
                cyl((x,.118,.165*z), Z, .043, .022, DARK, .006, 12)
    export('Barrera')


def fence():
    box((0,.08,0), (.317,1.22,3.04), STONE, .042)
    for y in (-1.374,-.568,.704,1.489):
        box((0,y,0), (.303,.155,3.083), GUNMETAL, .034)
    for y in (-1.15,-.807):
        box((0,y,0), (.22,.23,3.03), CERAMIC)
    for s in (-1,1):
        box((0,.085,1.455*s), (.452,2.973,.145), YELLOW, .028)
        box((0,-1.452,1.348*s), (.485,.289,.339), YELLOW)
        for side in (-1, 1):
            for h in (-1.1,.57,1.375):
                bolt((.226*side,h,1.455*s), X*side,.043)
            box((.165*side,0,1.164*s), (.032,.768,.026), GUNMETAL, .004)
            box((.166*side,.085,.751*s), (.046,.106,.581), WHITE, .005)
    export('valla')

def container():
    # Green lid, cast sides, black/yellow corners and the original sticker.
    box((0,-.076,0), (6.59,3.027,3.733), STONE, .106)
    box((0,1.399,0), (6.72,.18,3.84), BLACK, .048)
    box((0,1.584,0), (6.878,.24,3.989), TEAL, .075)
    box((0,1.695,0), (6.343,.066,3.472), BLUE, .025)
    for i in range(-4, 5):
        box((i*.68,1.734,0), (.22,.082,3.184), TEAL, .029)
    for y in (-1.47,-.54,1.202):
        box((0,y,0), (6.712,.136,3.844), GUNMETAL, .02)
    for s in (-1, 1):
        box((0,.318,1.875*s), (5.79,1.33,.047), CERAMIC, .016)
        decal((-.543*s,.186,1.904*s), 3.2*s*X, 1.24*Y, LABEL, (.074,.774,.76,.974))
        for x in (-2.742,2.742):
            for h in (-.232,.877):
                bolt((x,h,s*1.911), Z*s,.066)
        for t in (-1, 1):
            box((s*3.198,-.029,t*1.802), (.406,3.064,.323), DARK, .036)
            box((s*3.193,.011,t*1.969), (.340,2.661,.036), STRIPE, .012)
            box((s*3.408,.011,t*1.807), (.039,2.661,.281), STRIPE, .012)
            box((s*3.166,-1.543,t*1.752), (.469,.318,.424), GUNMETAL, .05)
        for z in (-.681,.681):
            box((s*3.29,-1.109,z), (.194,.35,.869), BLACK, .041)
            box((s*3.313,-.926,z), (.204,.057,.886), BRIGHT, .016)
        box((s*3.337,.319,0), (.109,.881,2.549), DARK, .039)
        box((s*3.396,.323,0), (.014,.726,2.423), CERAMIC, .002)
        for j in range(13):
            box((s*3.416,.344,.14*(j-4)), (.018,.49,.043 if j%3 else .096), BLACK, .002)
        box((s*3.417,.34,-.911), (.018,.457,.346), ORANGE, .004)
    export('contenedor')


def screen():
    # The display faces local -X. UV bounds are inside Pantalla2_Diffuse's
    # illuminated island, keeping the spiral designed for LastBullet.
    box((.124,0,0), (.234,2.653,4.418), BLACK, .072)
    box((-.01,0,0), (.334,3.583,5.483), DARK, .128)
    box((-.139,0,0), (.154,3.304,5.238), GUNMETAL, .058)
    box((-.176,0,0), (.125,3.146,5.036), BLACK, .044)
    decal((-.242,.021,0), 2.933*Y, -4.884*Z, PANEL, (.011,.014,.261,.432))
    for sign in (-1, 1):
        for y in (-1, 1):
            bolt((-.18,1.632*y,2.57*sign), -X, .047)
        box((-.109,0,2.701*sign), (.213,1.634,.074), BLACK, .021)
        box((-.192,0,2.683*sign), (.049,.814,.064), ICE, .009)
        for j in range(6):
            box((-.19,1.714,sign*(1.448+j*.154)), (.02,.063,.078), BLACK, .003)
    for i in range(3):
        box((-.19,-1.717,2.25-i*.196), (.023,.049,.132), ICE if not i else BRIGHT, .005)
    export('Pantalla')


def conduits():
    # Bent copper return with flange pairs and bolted wall shoes.
    bore, bend = .232, .424
    for px, pz in ((-1.446,-1.75),(1.455,1.745)):
        cyl((px,-.645,pz), Y,.341,.116, GUNMETAL,.021,28)
        cyl((px,-.448,pz), Y,bore,.329,RUST,.01,28)
        loop((px,-.41,pz),Y,.251,.038,GUNMETAL,24)
        for j in range(6):
            offset = (.307*cos(j*pi/3),0,.307*sin(j*pi/3))
            bolt(Vector((px,-.58,pz))+Vector(offset), Y,.026)
    elbow((-1.446,-.289,-1.75+bend), -Z,Y,bend,bore,RUST)
    h = -.289 + bend
    tube((-1.446,h,-1.75+bend),(-1.446,h,1.745-bend),bore,RUST,32)
    elbow((-1.446+bend,h,1.745-bend), -X,Z,bend,bore,RUST)
    tube((-1.446+bend,h,1.745),(1.455-bend,h,1.745),bore,RUST,32)
    elbow((1.455-bend,-.289,1.745),Y,X,bend,bore,RUST)
    for center, axis in [((-1.446,h,z),Z) for z in (-1.22,-.514,.943)] + [
                         ((x,h,1.745),X) for x in (-.933,.53)]:
        c = Vector(center)
        cyl(c,axis,.292,.195,GUNMETAL,.018)
        cyl(c,axis,.301,.138,RUST,.017)
        loop(c+.089*axis,axis,.286,.018,BRIGHT,24)
    export('Pipe')


def extinguisher():
    rings((0,0,0), Y, [(-3.99,.856),(-3.84,1.1),(-3.51,1.212),(1.21,1.212),
                        (1.51,1.15),(1.84,.93),(2.09,.472),(2.19,.31)], RED, 36, .038)
    cyl((0,2.484,0), Y,.322,.721, GUNMETAL)
    cyl((0,2.13,0), Y,.436,.136, BLACK)
    box((0,3.014,.86), (.514,.277,2.618), BLACK,.082)
    beam((0,3.08,-.551),(0,3.981,1.82), .521,.205,RED,.06)
    cyl((-.399,2.778,0), X,.461,.283, DARK,.047)
    cyl((-.563,2.778,0), X,.36,.069, WHITE)
    beam((-.605,2.778,0),(-.605,3.04,.138), .048,.048,RED)
    for y in (-3.86,-2.61,1.15):
        cyl((0,y,0), Y,1.267,.192,BLACK,.035,32)
    box((0,-.721,-1.19), (1.241,2.711,.164),BLACK,.043)
    box((0,-.721,1.19), (1.241,2.711,.164),BLACK,.043)
    for sign in (-1, 1):
        box((sign*1.149,-.823,0), (.199,2.667,1.34),RED,.056)
        decal((sign*1.258,-.73,0), -sign*1.29*Z, 2.43*Y, LABEL,(.453,.571,.65,.945))
        tube((0,2.613,0),(0,2.31,2.12*sign),.111,BLACK)
        tube((0,2.31,2.12*sign),(0,-2.466,2.12*sign),.111,BLACK)
        tube((0,-2.466,2.12*sign),(0,-3.88,0),.111,BLACK)
    export('Extintor')

def forklift():
    # The orange counterweight is at -Z and the long forks point along +Z.
    prism_x(0, 2.67, [(-2.516,-3.69),(-1.025,-3.739),(-.628,-3.422),
              (-.625,-1.899),(-1.53,-1.441),(-1.55,1.262),(-2.5,1.385)], ORANGE, .14)
    box((0,-2.36,-1.143), (2.628,.496,4.82), DARK, .085)
    box((0,-.441,-2.711), (2.33,.342,1.692), BLACK, .127)
    box((0,-.526,-1.871), (1.318,.391,1.237), RUBBER, .146)
    box((0,.079,-2.414), (1.358,1.374,.335), RUBBER, .116, Matrix.Rotation(.107,3,'X'))
    box((0,.839,-2.511), (.894,.381,.258), RUBBER, .095)
    box((0,-.69,.559), (2.013,.632,.644), DARK,.132)
    box((0,-1.706,-3.693), (2.279,.681,.166), DARK,.067)
    for i in range(-2,3):
        box((0,-1.706+.113*i,-3.787), (1.596,.043,.045), BLACK,.006)
    # Instrument console, seat rails and controls.
    column = Vector((0,.87,-.487)).normalized()
    tube((-.377,-.817,.458),(-.377,.19,-.107),.092,BLACK)
    hub = Vector((-.377,.19,-.107))
    loop(hub, column,.43,.045,BLACK,28)
    for turn in (0,2*pi/3,4*pi/3):
        tube(hub, hub+Matrix.Rotation(turn,3,column) @ (.421*X),.023,GUNMETAL,10)
    cyl(hub,column,.138,.101,DARK)
    for i in range(3):
        tube((.651,-1.508,-.963+i*.248),(.644,-.03,-.83+i*.248),.029,BRIGHT,12)
        cyl((.644,-.01,-.83+i*.248),Y,.068,.174,ORANGE if i == 0 else BLACK,.026,12)
    box((0,2.526,-1.169), (2.781,.225,3.322), CERAMIC,.083)
    box((0,2.656,-1.169), (2.526,.099,3.056), GUNMETAL,.032)
    for i in range(-3,4):
        box((i*.316,2.725,-1.169), (.14,.062,2.761), DARK,.018)
    cyl((.786,2.825,-2.257),Y,.217,.177,DARK)
    cyl((.786,3.015,-2.257),Y,.158,.24,HOT,.055)
    for s in (-1,1):
        for z,r in [(-2.701,.659),(.407,.786)]:
            y = -3.09+r
            wheel = Vector((s*1.243,y,z))
            rings(wheel, X, [(-.268,.8*r),(-.2,.965*r),(-.155,r),(.155,r),(.2,.965*r),(.268,.8*r)],
                  TREAD, 36)
            cyl(wheel + X*s*.249, X,.607*r,.096,GUNMETAL,.027,32)
            cyl(wheel + X*s*.296, X,.482*r,.067,BLACK,.019,32)
            cyl(wheel + X*s*.328, X,.267*r,.109,ORANGE,.025)
            for i in range(6):
                bolt(wheel+X*s*.335+.378*r*Vector((0,sin(i*pi/3),cos(i*pi/3))), X*s,.044)
            box((1.233*s,y+r+.128,z), (.415,.158,r*2.35), DARK,.06)
        box((s*1.312,-1.803,-1.19), (.271,.174,1.099), BLACK,.036)
        box((s*1.416,-1.804,-1.19), (.083,.119,1.037), STRIPE,.021)
        box((s*.979,-1.282,-3.749), (.398,.186,.098), HOT,.034)
        beam((s*1.137,-.658,-2.87),(s*1.051,2.507,-2.51),.235,.218,CERAMIC,.041)
        beam((s*1.137,-1.669,.623),(s*1.051,2.507,.278),.204,.236,CERAMIC,.04)
        box((s*1.071,2.392,.515), (.473,.285,.351), DARK,.052)
        box((s*1.071,2.392,.707), (.383,.185,.064), LIGHT,.022)
        box((s*.91,-1.394,1.399), (.704,1.347,.391), ORANGE,.103)
        for x in (1.115, .715):
            box((s*x,.013,1.585), (.175,5.941,.226), DARK,.023)
        box((s*.906,.023,1.622), (.224,5.742,.074), GUNMETAL,.018)
        cyl((s*.923,-1.43,1.725),Y,.114,2.65,DARK)
        cyl((s*.923,1.306,1.725),Y,.071,2.961,BRIGHT)
        box((s*.753,-1.799,1.967), (.259,2.093,.138), GUNMETAL,.027)
        prism_x(s*.753,.298,[(-2.903,1.871),(-2.742,1.871),(-2.743,3.181),(-2.84,3.83),
                              (-2.89,3.83)],ORANGE,.018)
        box((s*1.333,-.991,-2.575), (.051,.378,1.344), DARK,.017)
        for stripe in range(3):
            box((s*1.366,-.989,-3.02+stripe*.194),(.022,.251,.091),WHITE,.006,
                Matrix.Rotation(.463,3,'X'))
    for y in (-2.453,-1.782,-1.054,2.806):
        box((0,y,1.832), (2.444,.213,.216), GUNMETAL,.034)
    for i in range(-3,4):
        box((i*.276,-1.693,1.812), (.062,1.434,.097), DARK,.01)
    export('Torito')


def reservoir():
    # Rounded industrial dome with the twin risers beside it.
    p = Vector((3.407,0,0))
    profile = [(-6.02,7.595),(-5.528,7.967),(-2.364,7.967)]
    profile += [(-2.36+4.409*sin(i*pi/26), 2.635+5.33*cos(i*pi/26)) for i in range(1,14)]
    rings(p,Y,profile,BLUE,56)
    cyl(p+Y*3.888,Y,2.655,4.222,GUNMETAL,.124,48)
    cyl(p+Y*5.844,Y,2.775,.284,BLACK,.046,48)
    for y, r in [(-5.522,7.974),(-2.386,7.942),(1.975,3.124),(2.411,2.685),(5.173,2.699)]:
        loop(p+Y*y,Y,r,.137,GUNMETAL,48)
    for i in range(24):
        rot = Matrix.Rotation(i*pi/12, 3, 'Y')
        box(p + rot @ Vector((0,-3.666,7.987)), (.251,3.968,.268),GUNMETAL,.041,rot)
        box(p + rot @ Vector((0,3.447,2.695)), (.236,1.857,.183),DARK,.03,rot)
        box(p + rot @ Vector((0,4.671,2.69)), (.31,.112,.129),GLOW,.012,rot)
        if i%4 == 0:
            box(p + rot @ Vector((0,-2.81,7.965)), (1.56,.471,.152),STRIPE,.036,rot)
    for z in (-1.161,1.161):
        tube((-7.55,-6,z),(-7.55,1.486,z),.653,RUST,24)
        elbow((-8.8,1.486,z),X,Y,1.25,.653,RUST)
        tube((-8.8,2.736,z),(-11.36,2.736,z),.653,RUST,24)
        for y in (-4.65,.917):
            cyl((-7.55,y,z),Y,.812,.395,GUNMETAL,.065)
        cyl((-11.21,2.736,z),X,.816,.279,DARK,.056)
    export('TanqueGas')

def lamps():
    # The tripod stands near the central staircase.
    for j in range(3):
        spoke = Matrix.Rotation(2*pi*j/3,3,'Y') @ Z
        tube((0,-2.066,.524), spoke*2.114+Vector((0,-3.783,.524)),.092,BRIGHT)
        box(spoke*2.122+Vector((0,-3.836,.524)), (.365,.153,.391),BLACK)
    cyl((0,-.415,.524),Y,.149,4.989,GUNMETAL,.013)
    cyl((0,.042,.524),Y,.216,.584,YELLOW)
    box((0,1.974,.52),(3.36,.213,.252),GUNMETAL)
    for s in (-1,1):
        for h in (1.919,3.349):
            p = Vector((1.133*s,h,.62+(h-2)*.24))
            rot = Matrix.Rotation(-.247,3,'X') @ Matrix.Rotation(-.115*s,3,'Y')
            box(p,(1.669,.985,.577),DARK,.105,rot)
            box(p+rot @ (.303*Z),(1.482,.847,.138),YELLOW,.045,rot)
            box(p+rot @ (.378*Z),(1.341,.723,.049),BLACK,.015,rot)
            for i in (-1,0,1):
                box(p+rot @ Vector((0,i*.214,.423)), (1.244,.143,.067),LIGHT,.021,rot)
            for j in range(-4,5):
                box(p+rot @ Vector((.154*j,0,-.32)), (.055,.75,.115),GUNMETAL,.015,rot)
        beam((s*1.031,1.781,.557),(s*1.031,3.357,1.018),.21,.244,BLACK)
    export('Luz')

    box((2.196,1.227,0),(.612,1.8,2.1),GUNMETAL,.071)
    box((.815,1.683,0),(2.627,.539,.685),DARK,.092)
    p = Vector((-.939,0,0))
    cyl(p+1.285*Y,Y,1.569,.651,CERAMIC,.123,36)
    cyl(p+.861*Y,Y,1.64,.258,DARK,.056,36)
    cyl(p+.521*Y,Y,1.469,.434,LIGHT,.054,36)
    rings(p,Y,[(-2.187,.154),(-1.706,.834),(-.593,1.302),(.196,1.441)],GUNMETAL,32)
    cyl(p+.209*Y,Y,1.559,.221,DARK,.026,36)
    loop(p-.45*Y,Y,1.299,.073,ICE)
    export('LuzTecho')


def platform():
    rings((0,0,0),Y,[(-.2,1.52),(-.131,1.561),(.11,1.281),(.165,1.111)],GUNMETAL,48,.017)
    cyl((0,.165,0),Y,1.158,.048,BLACK,.017,48)
    cyl((0,.188,0),Y,.861,.031,TEAL,.009,48)
    loop((0,.212,0),Y,.933,.031,PAD,48)
    loop((0,-.109,0),Y,1.545,.025,PAD,48)
    for i in range(12):
        rot = Matrix.Rotation(i*pi/6,3,'Y')
        box(rot @ Vector((0,.081,1.29)),(.394,.107,.166),CERAMIC,.024,rot)
        box(rot @ Vector((0,.137,1.29)),(.249,.028,.058),PAD,.006,rot)
    export('platform')

# Rigid additions follow the original baked animation. The contact frames and
# the indices of the interpolated triangle corners are in Renderer::drawSkinned.


def visor():
    # A continuous, high-resolution shell underneath the rigid crown.
    loft((0.,0.,.04),[(-13.86,3.98,5.1),(-12.2,6.51,7.79),(-8.63,9.76,10.45),
        (-3.,11.41,12.24),(2.2,11.67,12.61),(6.61,10.64,11.89),
        (10.56,8.48,9.25),(12.48,5.32,6.36),(13.37,2.4,2.3),(13.51,.1,.1)],DARK,42,4)
    loft((0.,0.,.33),[(4.9,11.6,12.38),(7.7,10.83,11.79),(10.85,8.43,9.44),
        (12.74,5.49,6.83),(13.67,2.19,3.07),(13.92,.1,.1)],COATED,42,4)
    loft((0.,0.,.19),[(-20.,6.05,6.98),(-14.63,6.55,7.73),(-8.,7.14,8.23)],SOFT,24,3)
    # A wraparound polycarbonate shield follows the old blue helmet. Taper
    # the lens towards the earpieces, with a dark seal and a two-piece brow.
    def band(y0, y1, depth, width, colour, arc=1.18, taper=.18, n=24):
        pts = []
        for i in range(n+1):
            t = i/n * 2 - 1
            a = arc*t
            for y, r in [(y0, 0), (y0, width), (y1, width), (y1, 0)]:
                h = (y-(y1+y0)/2) * (1.-t*t*t*t*t*t*t*t*taper) + (y1+y0)/2
                d = depth + r - .022*h*h
                pts.append((sin(a)*d*.89-.15, h+.5*t*t, -cos(a)*d))
        faces = [(4*i+j, 4*i+(j+1)%4, 4*(i+1)+(j+1)%4, 4*(i+1)+j)
                 for i in range(n) for j in range(4)]
        faces += [(0, 1, 2, 3), (4*n, 4*n+3, 4*n+2, 4*n+1)]
        shape(pts,faces,colour)
    band(-4.6, 6.6, 10.1, 4.25, BLACK)
    band(-4.3, 6.1, 14., .77, GUNMETAL)
    band(-3.9, 5.2, 14.15, .95, LENS)
    band(4., 4.33, 15.03, .15, ICE, .96)
    band(-4.3, -3.68, 14.83, .4, BLACK)
    band(4.79, 5.46, 14.8, .53, DARK)
    # A segmented crown and instruments on the lower lip.
    for s in (-1, 1):
        prism_x(3.62*s, 4.74, [(6.4,-12.1), (10.4,-9.6), (12.72,-4.1),
                (12.95,3.8), (9.,8.9), (7.2,6.6), (7.5,-8.)], DARK, .63)
        box((3.62*s,11.28,-7.37),(2.65,.83,4.99),ARMOUR,.28,Matrix.Rotation(-.41,3,'X'))
        for i in range(3):
            a=s*(.39+i*.087)
            box((-.15+14.95*sin(a),-2.85,-14.95*cos(a)),(.63,.35,.47),
                ICE if i<2 else WHITE,.055,Matrix.Rotation(-a,3,'Y'))
    band(5.3, 6.85, 13., 2.4, ARMOUR, 1.15)
    band(-5.4, -4.1, 12.5, 2.56, DARK, 1.17)
    # Centre air intake and ridged cheek plates.
    prism_x(-.14, 7.3, [(-12,-7),(-11.1,-13),(-6.3,-14.5),(-4.1,-13.7),(-6,-8)], DARK, .63)
    for h in range(3):
        box((-.14,-7.-1.4*h,-14.09+.34*h),(4.9-h*.49,.78,.9), BLACK, .21, Matrix.Rotation(.25,3,'X'))
    for s in [-1,1]:
        prism_x(7.7*s, 4.9, [(-11,-9),(-5,-12),(-3,-8),(-1,1),(-7,1)], ARMOUR, .68)
        cyl((11.05*s,-.62,.31),X,4.81,3.54,BLACK,.55)
        cyl((12.83*s,-.62,.31),X,3.91,.92,ARMOUR,.28)
        cyl((13.26*s,-.62,.31),X,2.77,.5,GUNMETAL,.15)
        cyl((13.58*s,-.62,.31),X,1.92,.34,DARK,.08)
        cyl((13.77*s,-.62,.31),X,.79,.22,STATUS,.04)
        for k in range(2):
            box((s*10.4,-5.7-k*1.6,-5.6),(1,.72,3.1),BLACK,.13)
        box((6.3*s,.64,10.8),(3.8,6.6,2.5),DARK,.57)
    box((0,1.1,11.44),(12.,3.8,3.9),BLACK,.77)
    box((0,1.15,13.53),(8.5,.9,.36),STATUS,.15)
    export('Visor', False)


def pack():
    # Torso, shoulder sockets and a flexible waist. The end rings stay inside
    # their neighbours throughout both the animation and the physics poses.
    loft((0.,0.,-9.6),[(-25.,10.4,8.81),(-22.,12.98,9.49),(-17.,13.34,9.95),
          (-12.,13.24,10.39),(-7.,14.21,11.25),(1.54,16.33,12.59),
          (7.4,17.92,12.07),(12.,18.87,10.89),(15.6,17.57,9.1),
          (18.71,12.91,7.2),(21.1,6.45,6.37)],WEAVE,36,3)
    for s in (-1,1):
        soft((16.7*s,10.22,-9.6),(8.2,8.14,8.91),SOFT)
        for j in range(3):
            box((s*(13.56-.41*j), -5.15-j*3.6,-10.),(3.21,2.88,12.81),
                DARK,.91,Matrix.Rotation(-s*.14,3,'Z'))
    prism_x(0,14.22,[(6.,-19.85),(7.1,-22.77),(14.6,-18.68),
                     (16.71,-14.19),(10.5,-12.6),(4.1,-15.86)],DARK,1.16)
    box((0.,11.1,-20.56),(8.24,3.9,1.71),GUNMETAL,.5,Matrix.Rotation(-.51,3,'X'))
    box((0.,11.1,-21.6),(5.76,.7,.62),ICE,.193,Matrix.Rotation(-.51,3,'X'))
    # Short ridged life-support pack, shoulder blades and clipped front plates.
    box((0,2.2,3.4),(21.2,28.5,8.5),BLACK,2.4)
    box((0,3.7,7.5),(16.4,22.,4.7),DARK,1.7)
    box((0,8.3,10.),(10.2,5.4,1.8),GUNMETAL,.83)
    box((0,8.3,11.),(8.7,3.6,.64),BLACK,.28)
    for k in range(4):
        box((k*1.9-2.85,8.3,11.35),(1.24,2.31,.28),STATUS,.11)
    for k in range(5):
        box((0,3.7-k*1.53,9.94),(8.3,.88,1.05),BLACK,.29,Matrix.Rotation(.28,3,'X'))
    box((0,-7.2,7.7),(12.3,4.1,2.64),ARMOUR,.77)
    for s in (-1,1):
        box((s*8.15,4.32,7.8),(3.5,22.5,4.9),ARMOUR,.8)
        box((s*8.15,-3.59,10.1),(2.3,3.5,.94),GUNMETAL,.28)
        cyl((s*8.15,-3.6,10.65),Z,.65,.36,BLACK,.075,8)
        box((s*9.5,12,2.45),(9.7,12.,7.6),DARK,1.8,Matrix.Rotation(s*-.28,3,'Z'))
        box((s*9.9,14,4.25),(6.1,6.9,4.21),ARMOUR,.74,Matrix.Rotation(s*-.28,3,'Z'))
        box((s*6,2.2,-19.8),(11.3,12.6,6.),DARK,1.1,Matrix.Rotation(s*-.16,3,'Z'))
        box((s*6,2.7,-22.3),(9.4,10.9,3.6),ARMOUR,1.,Matrix.Rotation(s*-.16,3,'Z'))
        box((s*6,4.1,-24.19),(5.5,1.02,.52),STATUS,.17,Matrix.Rotation(s*-.16,3,'Z'))
    box((0,-6.8,-20.3),(20.5,3.7,5.),BLACK,.95)
    # Separate overlapping abdominal plates and fluted collar.
    for j in range(3):
        h = -9.14 - j*4.64
        depth = -20.55 + j*.69
        box((0,h,depth),(19.9-j,5.08,5.6),RUBBER,.91,Matrix.Rotation(-.115,3,'X'))
        box((0,h+.3,depth-2.57),(12.97-j,2.88,1.3),DARK,.45,Matrix.Rotation(-.115,3,'X'))
        for s in (-1,1):
            box((s*(9.53-j*.5),h,depth+1.6),(5.4,4.56,6.7),ARMOUR,.65,
                Matrix.Rotation(s*-.46,3,'Y'))
    for s in (-1,1):
        beam((s*9,8.35,-19.8),(s*10.4,18.3,-13.21),4.72,5.13,DARK,.81)
        beam((s*9.18,7.77,-22.1),(s*10.49,15.92,-16.43),2.61,1.68,GUNMETAL,.43)
        beam((s*10.4,18.3,-13.21),(s*11.05,19.5,-1.7),4.84,4.18,BLACK,.74)
        for i in range(3):
            box((s*6.4, .58+1.26*i,-24.29),(5.6,.39,.39),DARK,.06,Matrix.Rotation(s*-.16,3,'Z'))
    rings((.14,17.4,-9.5),Y,[(-2.,8.7),(.7,10.),(2.51,9.12),(2.89,8.)],RUBBER,28,.26)
    loop((.14,19.04,-9.5),Y,9.4,.51,GUNMETAL)
    export('Pack', False)


def belt():
    loft((0,0,-9.6),[(-16.1,9.29,6.11),(-13.41,13.94,9.4),(-8.4,15.98,11.37),
        (-3.04,15.61,11.71),(3.1,14.82,10.98),(8.26,13.38,10.5),
        (13.77,12.67,10.12)],SOFT,32,3)
    for s in (-1,1):
        soft((7.35*s,-8.2,-9.67),(8.69,9.31,9.27),SOFT)
    box((0,0,-9.6),(29.9,6.8,24.7),BLACK,2.55)
    box((0,.15,-21.6),(8.5,6.2,3.6),GUNMETAL,.8)
    box((0,.15,-23.4),(6.,3.8,.46),DARK,.13)
    for s in (-1,1):
        box((15.*s,-.45,-6.9),(5.3,9.2,9.95),DARK,.89)
        box((15.51*s,1.48,-6.9),(5.37,4.14,10.),GUNMETAL,.47)
        box((18.22*s,.21,-6.9),(.59,3.,2.8),BLACK,.14)
        box((11.45*s,-.45,-19.23),(6.3,8.23,6.95),DARK,.52)
        box((11.45*s,2.22,-19.31),(6.68,3.19,7.54),RUBBER,.53)
        box((11.45*s,.67,-23.21),(1.84,3.77,.62),GUNMETAL,.24)
        for i in range(2):
            box(((3.7+6.6*i)*s,.0,1.22),(5.74,7.37,5.66),DARK,.57)
            box(((3.7+6.6*i)*s,1.4,3.38),(5.82,3.44,2.61),RUBBER,.36)
    export('Belt', False)

def knee():
    # The shin runs down from the original knee pivot to the boot.
    loft((0,0,0),[(-39.46,3.2,3.3),(-37.,4.67,4.73),(-31.,4.97,5.12),
         (-26.5,5.42,5.69),(-21.,5.94,6.75,.71),(-15.27,6.29,7.37,.84),
         (-10.,6.37,7.13,.63),(-5.3,6.14,6.4),(-1.1,5.93,5.75),
         (2.78,5.23,5.26),(5.76,1.8,1.73)],WEAVE)
    for y,r in [(-31.,5.46),(-24.,6.13),(-9.,6.83)]:
        cyl((0,y,.27),Y,r,2.04,SOFT,.33,24)
    prism_x(0,8.46,[(-28.,-3.1),(-27.06,-6.37),(-12.42,-7.3),(-7.19,-5.41),
                    (-9.8,-1.7),(-25.5,-1.86)],COATED,.81)
    box((0,-18.78,-6.68),(3.29,15.03,1.3),DARK,.49,Matrix.Rotation(-.053,3,'X'))
    box((0,-16.97,-7.38),(1.28,7.36,.51),GUNMETAL,.17,Matrix.Rotation(-.053,3,'X'))
    # Tapered pad with flexible bellows at the articulation.
    prism_x(0,11.9,[(-5.3,-4.2),(-2.2,-7.7),(3.8,-7.5),(7.5,-4),(6.,.4),(-4.2,.4)],BLACK,.91)
    prism_x(0,10.6,[(-4.7,-6.8),(-1.5,-9.2),(3.6,-8.8),(6.1,-6.7),(4.5,-4.),(-3.2,-4.)],GUNMETAL,.68)
    box((0,1.3,-9.05),(8.7,4.76,.95),DARK,.3,Matrix.Rotation(.09,3,'X'))
    for i in (-1,0,1):
        box((i*2.15,1.3,-9.45),(1.2,2.77,.64),ARMOUR,.17,Matrix.Rotation(-.31,3,'Z'))
    for s in (-1,1):
        cyl((6.2*s,1.25,-3.12),X,2.4,.83,ARMOUR,.25,12)
        cyl((6.66*s,1.25,-3.12),X,1.35,.49,BLACK,.18,12)
    export('Knee', False)


def shoulder():
    # Origin six centimetres above the upper arm midpoint.
    loft((0,0,0),[(-22.14,1.9,2.16),(-20.41,4.76,4.82),(-17.72,5.77,5.91),
         (-14.6,5.93,6.16),(-12.41,6.59,6.86),(-7.12,6.94,7.22),
         (-4.2,6.91,7.43),(1.9,7.25,7.79),(5.92,7.83,7.91),
         (8.61,7.04,7.71),(11.3,5.36,5.81),(13.71,.42,.49)],WEAVE)
    for j in range(3):
        loop((0,-15.83+j*1.04,0),Y,5.86+j*.19,.48,SOFT)
    rings((0,-8.27,0),Y,[(-2.,6.81),(-1.3,7.62),(1.42,7.57),(1.9,7.14)],COATED,28,.21)
    box((7.03,-5.7,.29),(2.83,9.92,8.69),DARK,1.02,Matrix.Rotation(-.085,3,'Z'))
    box((8.44,-5.48,.29),(.75,7.3,6.93),ARMOUR,.28)
    for j in range(3):
        box((8.87,-6.84+1.5*j,.21),(.28,.65,4.1),BLACK,.105,Matrix.Rotation(.25,3,'X'))
    # Overlapping arcs keep their rounded silhouette on a moving arm.
    rings((0,4,.9),Y,[(-4.,7.14),(.7,7.99),(3.7,7.23),(5.5,5.55),(6.5,3.54),(6.7,.1)],DARK,20,.29)
    rings((0,4,.9),Y,[(-2.,7.93),(-.39,8.35),(1.6,8.3),(2.3,7.8)],ARMOUR,20,.22)
    rings((0,4,.9),Y,[(-5.8,6.9),(-4.55,7.76),(-3.8,7.8)],GUNMETAL,20,.18)
    for s in (-1,1):
        cyl((s*7.9,4.66,.94),X,3.91,.73,BLACK,.21,8)
        cyl((s*8.33,4.66,.94),X,2.95,.36,GUNMETAL,.16,8)
        cyl((s*8.59,4.66,.94),X,1.94,.26,DARK,.08,8)
        box((s*8.77,4.66,.94),(.31,.77,2.88),STATUS,.07)
    export('Shoulder', False)


def bracer():
    # Sleeve origin on the centre of the wrist. Local Y follows the forearm,
    # local +X faces outwards even across the two jump and death animations.
    centre = (0,0,0)
    soft((0,20.72,0),(5.89,6.78,6.02),SOFT)
    cyl((0,18.05,0),Y,6.17,2.4,WEAVE,.41,28)
    rings(centre,Y,[(-2.2,3.76),(-1.6,4.57),(2.17,4.93),(6.1,5.89),
                    (9.67,6.6),(14.36,6.87),(17.36,6.39),(18.1,5.85)],RUBBER,24,.24)
    rings(centre,Y,[(-1.2,4.54),(-.95,4.96),(.54,5.08),(.81,4.96)],GUNMETAL,24,.1)
    rings(centre,Y,[(2.82,5.26),(3.45,5.91),(6.36,6.42),(9.46,6.96),
                    (13.77,7.14),(14.34,6.78)],DARK,20,.17)
    for j in range(2):
        loop((0,.95+j*.86,0),Y,5.03+j*.1,.24,BLACK,24)
        loop((0,15.11+j*.88,0),Y,6.86-j*.18,.33,GUNMETAL if j else BLACK,24)
    for s in (-1,1):
        box((.09,9.1,s*6.49),(5.93,9.1,1.88),ARMOUR,.56,Matrix.Rotation(s*.1,3,'X'))
        for j in range(3):
            box((.3,10.72-j*1.59,s*(7.56-j*.157)),(3.4,.66,.33),DARK,.1,
                Matrix.Rotation(s*.1,3,'X') @ Matrix.Rotation(.25,3,'Z'))
    # Backlit, protected wrist terminal.
    rotation = Matrix.Rotation(-.105,3,'Z')
    box((6.41,8.64,0),(2.91,10.78,8.07),GUNMETAL,1.,rotation)
    box((7.73,8.56,0),(.93,9.11,6.92),BLACK,.34,rotation)
    box((8.09,8.52,0),(.57,7.44,5.52),BLUE,.19,rotation)
    for k in range(5):
        h=6.01+k*1.18
        box((8.42+(h-8.5)*.105,h,-.72),(.18,.67,2.72),STATUS if k<4 else DARK,.043,rotation)
    box((8.42,8.54,1.57),(.24,5.52,.47),ICE,.071,rotation)
    for h in (4.1,13.21):
        for s in (-1,1):
            cyl((7.81+(h-8.5)*.105,h,s*3.1),X,.38,.38,BRIGHT,.076,8)
    export('Bracer', False)

# The following pieces are visual dressing in *world* space. Keep the depth of
# sill profiles inside the non-walkable wall margin. Leave openings, stairs,
# signs and sensors clear; nothing here contributes a collider.
AMBER = finish('ff952f', 6)
BEACON = finish('ff3119', 11)


def cornice(start, end, normal, top, colour, base=None):
    a, b = Vector(start), Vector(end)
    run = (b-a).normalized()
    length = (b-a).length
    rot = Matrix([run, Y, normal]).transposed()
    def panel(u, y, d, w, h, depth, c, r=.01):
        box(a+run*u+Y*y+normal*d,(w,h,depth),c,r,rot)
    # Rain gutter, cap and cable raceway.
    panel(length*.5,top-.12,-.26,length,.42,1.22,DARK,.056)
    panel(length*.5,top-.07,.355,length-.07,.12,.052,GUNMETAL)
    panel(length*.5,top-.67,.025,length-.04,.48,.19,BLACK,.027)
    panel(length*.5,top-.64,.118,length-.08,.15,.117,GUNMETAL)
    if base is not None:
        panel(length*.5,base+.24,.01,length-.05,.49,.22,DARK,.045)
        panel(length*.5,base+.405,.114,length-.15,.077,.045,GUNMETAL)
    bays = max(1, round(length/6.2))
    stride = (length-.4)/bays
    for i in range(bays+1):
        u = .2 + i*stride
        panel(u,top-.485,.17,.28,1.04,.4,GUNMETAL,.05)
        if i < bays:
            panel(u+stride*.5,top-.646,.211,stride*.57,.065,.037,colour,0)
        if i%2 == 0:
            panel(u,top+.33,-.286,.22,.52,.34,DARK,.043)
            panel(u,top+.52,-.286,.24,.14,.36,AMBER,.021)
        if base is not None and .36 < u < length-.36:
            panel(u,base+.68,.024,.35,1.35,.17,GUNMETAL)
            for k in (-1,1):
                panel(u+.54*k,base+.237,.13,.43,.089,.056,colour,0)


def station():
    # Site A, upper lip over the row of monitors, and the west gallery.
    cornice((82.245,0,-53.7),(82.245,0,-29.52),-X,14.89,ICE,3.664)
    cornice((82.205,0,-29.36),(82.205,0,-15.31),-X,19.85,ICE,3.664)
    cornice((57.19,0,-52.014),(82.19,0,-52.014),Z,16.79,ICE,3.664)
    cornice((38.006,0,-41.73),(38.006,0,-17.38),X,14.89,ICE,3.664)
    cornice((48.38,0,-53.18),(56.83,0,-53.18),Z,14.89,ICE)
    # Three flexible vertical cable runs bracket the control panels.
    for x,z,d in [(82.24,-41.47,-X),(82.24,-31.79,-X),(69.07,-52.,Z)]:
        across = Y.cross(d)
        mount = Matrix([across,Y,d]).transposed()
        pt = Vector((x,0,z))
        box(pt+Y*8.98+d*.036,(.56,10.48,.21),BLACK,.048,mount)
        for k in [-1,1]:
            cyl(pt+Y*8.96+d*.17+across*k*.134,Y,.097,10.3,GUNMETAL,.01,12)
        for y in (4.38,7.27,12.38,13.68):
            box(pt+Y*y+d*.19,(.78,.41,.38),DARK,.043,mount)
            box(pt+Y*y+d*.394,(.39,.097,.04),YELLOW,.009,mount)
    export('Gallery', False)

    # Over the loading bay and central service corridor.
    cornice((95.90,0,-95.86),(95.90,0,-62.25),-X,21.615,AMBER,4.935)
    cornice((57.91,0,-62.20),(95.85,0,-62.20),-Z,21.30,AMBER,4.935)
    cornice((57.91,0,-54.50),(95.85,0,-54.50),Z,21.095,AMBER)
    cornice((76.87,0,-95.90),(95.86,0,-95.90),Z,21.68,AMBER,4.935)
    cornice((21.39,0,-83.),(31.52,0,-83.),Z,14.97,ICE,3.7)
    cornice((21.30,0,-82.89),(21.30,0,-67.37),X,14.96,ICE,3.7)
    export('Cargo', False)

    # Outer curve and lane to CT.
    cornice((5.69,0,-71.96),(5.69,0,-42.31),X,18.74,AMBER)
    cornice((6.33,0,-38.7),(6.33,0,-16.52),X,18.58,AMBER)
    cornice((18.64,0,-39.42),(18.64,0,-17.31),-X,14.91,AMBER)
    cornice((5.79,0,-72.01),(19.13,0,-72.01),Z,18.69,AMBER)
    cornice((21.48,0,-19.17),(35.94,0,-19.17),-Z,20.83,ICE)
    cornice((23.35,0,-44.0),(37.92,0,-44.0),-Z,14.9,ICE,3.7)
    export('Access', False)

def outskirts():
    # Beyond the play space. Keep the two planets and the gas tanks as the
    # dominant silhouettes. A dark service deck closes subpixel floor gaps.
    box((50,-3.93,-51),(105,1.3,101),BLACK,0)

    def aerial(x,z,h,s):
        p = Vector((x,h,z))
        r = 2.4*s
        cyl(p-h*.5*Y,Y,r,h+2,DARK,.08,12)
        for dy,dr,t,col in [(1.3,1.13,2.1,ARMOUR_NEUTRAL),(.37,1.2,.25,AMBER),
                            (-2.4,1.27,1.35,GUNMETAL),(-3.62,1.14,.28,BLACK),
                            (-4.2,1.26,.83,ARMOUR_NEUTRAL),(-10,1.22,1.9,DARK)]:
            cyl(p+dy*Y,Y,r*dr,t,col,.028,16)
        for i in range(10):
            a=i*pi/5
            edge=Vector((cos(a),0,sin(a)))
            box(p+edge*r*1.011-1.42*Y,(.39,3.8,.51),DARK,0,Matrix.Rotation(-a,3,'Y'))
            box(p+edge*r*1.096-.61*Y,(.101,.79,.19),ICE,0,Matrix.Rotation(-a,3,'Y'))
        for dx,dz in [(-1,-1),(-1,1),(1,-1),(1,1)]:
            base = p+Vector((dx*r*.65,0,dz*r*.65))
            tube(base,base+8*Y,.163,GUNMETAL,10)
            for k in range(3):
                y=2*k+1.5
                beam(base+y*Y,base+Vector((-dx*r*1.3, 1.97, 0))+y*Y,.127,.144,DARK,0)
                beam(base+y*Y,base+Vector((0, 1.97, -dz*r*1.3))+y*Y,.127,.144,DARK,0)
        cyl(p+8.13*Y,Y,r*1.13,.53,DARK,.032,12)
        cyl(p+8.48*Y,Y,r*1.04,.18,ARMOUR_NEUTRAL,0,12)
        for dx,dz,dh in [(0,0,8.2),(1.2,-.8,4.7),(-1.,1.,3.3)]:
            a=p+Vector((dx,8.51,dz))
            cyl(a+Y*dh*.5,Y,.142,dh,GUNMETAL,0,10)
            cyl(a+Y*dh*.25,Y,.32,dh*.52,ARMOUR_NEUTRAL,.038,10)
            cyl(a+Y*dh,Y,.208,.49,BEACON,.053,10)
        # Parabolic receiver, with feed and three supporting struts.
        axis = Vector((.59 if x<50 else -.86,.68,.573)).normalized()
        a=p+Y*5.31+axis*(r+1.65)
        cyl(a-axis*1.63,axis,.56,4.33,DARK,.05,12)
        rings(a,axis,[(-.33,.22),(-.29,.89),(-.16,1.62),(.31,2.54),(.87,3.42),
                       (.98,3.42),(.38,2.48),(-.06,1.53),(-.12,.84)],ARMOUR_NEUTRAL,24,closed=True)
        for i in range(3):
            offset=Matrix.Rotation(i*2*pi/3,3,axis)@axis.cross(Y).normalized()
            tube(a+axis*.82+offset*3.23,a+axis*3.1,.063,DARK,8)
        cyl(a+axis*3.,axis,.34,1.1,GUNMETAL,.091,10)
        cyl(a+axis*3.56,axis,.21,.23,BEACON,0,10)

    ARMOUR_NEUTRAL = finish('99a4b1')
    for args in [(111,-82,28,1.28),(15,-111,23,.78),(-15,-21,23,1.04),(52,14,24,.87)]:
        aerial(*args)
    export('Relays', False)


def collectors():
    # Sun-tracking photovoltaic wings on the ocean-facing side of the station.
    for index,(x,y,z,angle,tilt) in enumerate([(114,26,-2,-.32,-.49),(-17,28,-76,.67,-.39),(74,29,-112,-.29,-.62)]):
        p = Vector((x,y,z))
        rot = Matrix.Rotation(angle,3,'Y')@Matrix.Rotation(tilt,3,'X')
        cyl(p-Y*y*.5,Y,.91,y+2,GUNMETAL,.08,12)
        cyl(p+Y*.1,Y,1.5,4.9,DARK,.29,10)
        cyl(p+Y*2.56,Y,1.12,.28,AMBER,.07,12)
        for s in (-1,1):
            box(p+rot@(s*10.4*X),(21.2,.68,1.08),DARK,.03,rot)
            for i in range(3):
                ctr=p+rot@(s*(4.93+6.39*i)*X)
                box(ctr,(6.27,9.72,.29),BRIGHT,.053,rot)
                for side in (-1,1):
                    box(ctr+rot@(side*.173*Z),(6.03,9.46,.065),finish('193363',16),0,rot)
                box(ctr,(.21,9.63,.457),GUNMETAL,0,rot)
                box(ctr,(6.15,.236,.453),GUNMETAL,0,rot)
                for sign in (-1,1):
                    box(ctr+rot@(sign*4.68*Y+s*2.94*X),(.39,.39,.61),BEACON,0,rot)
    export('Solar', False)

def ferry():
    # Orbital tug with clamp-on freight modules. The bright white navigation
    # windows, orange straps and cool work lights repeat the landing pad.
    glass = finish('143757',17)
    ion = finish('74d9ff',12)
    sand = finish('c3986b',2)
    box((0,1.3,-1.7),(3.8,2.4,24.),DARK,.5)
    box((0,2.41,-2.16),(3.05,.72,21.5),WHITE,.26)
    for i in range(-2,3):
        box((0,2.8,i*3.-1.),(3.41,.4,1.82),GUNMETAL,.13)
    # Faceted flight deck distinguished from the removable cargo pods.
    prism_x(0,5.78,[(-2.2,8.7),(-1.6,14.4),(.77,16.3),
                 (3.3,12.41),(3.3,8.18),(-.28,7.77)],WHITE,.57)
    prism_x(0,5.07,[(1.26,15.92),(2.87,13.43),(3.01,11.02),(1.54,10.15)],glass,.22)
    box((0,-.8,14.84),(4.55,.61,1.07),DARK,.21)
    box((0,-2.06,9.87),(4.22,1.49,4.7),GUNMETAL,.47)
    for j in range(4):
        z = -7.09 + 4.12*j
        box((0,-.68,z),(6.13,5.59,3.98),CERAMIC if j%2 else WHITE,.4)
        box((0,-3.39,z),(5.49,.74,3.42),GUNMETAL,.19)
        box((0,-.67,z+.98),(6.24,5.63,.65),ORANGE,.08)
        for s in (-1,1):
            box((s*3.018,-.63,z-.39),(.25,4.03,1.62),DARK,.05)
            for k in range(3):
                box((s*3.19,k*.79-1.11,z-.39),(.11,.42,1.39),GUNMETAL,.04)
            box((s*2.08,-3.79,z),(.44,.12,2.12),GUNMETAL,.035)
            box((s*2.08,-3.86,z),(.22,.06,1.86),ICE,.015)
    for s in (-1,1):
        # Wraparound windows, rails, proximity lamps.
        box((s*2.83,1.18,11.95),(.29,1.79,4.92),glass,.086)
        for i in range(4):
            box((s*3.01,1.27,10.24+i*1.1),(.14,.55,.69),LIGHT,.043)
        box((s*2.43,-1.46,12.29),(.71,1.,3.63),ORANGE,.29)
        box((s*2.47,-1.36,14.11),(.51,.32,.16),LIGHT,.04)
        box((s*2.09,2.86,8.64),(.94,1.52,2.14),DARK,.18)
        cyl((s*2.09,4.68,8.93),Y,.11,3.36,GUNMETAL,.021,10)
        cyl((s*2.09,6.43,8.93),Y,.22,.37,BEACON,.053,10)
        # Trussed engine nacelles.
        box((s*3.42,.84,-11.43),(8.44,2.23,3.68),GUNMETAL,.33)
        beam((s*1.83,-1.4,-12.63),(s*6.92,.1,-10.51),1.22,1.41,DARK,.08)
        x = s*6.34
        rings((x,.2,-10.74),Z,[(-3.9,1.9),(-3.1,2.5),(-1.76,2.83),
              (3.8,2.77),(5.32,2.46),(6.3,1.1)],CERAMIC,16,.21)
        rings((x,.2,-10.74),Z,[(-5.4,2.31),(-4.89,2.49),(-3.43,2.54),
                                (-2.82,2.34),(-1.86,2.5)],BLACK,16,.094)
        for z,r,h,c in [(-9.,2.83,1.42,ORANGE),(-7.2,2.84,.39,DARK),
                        (-15.36,2.57,.51,GUNMETAL),(-16.16,1.78,.53,ion),
                        (-16.45,1.08,.41,WHITE)]:
            cyl((x,.2,z),Z,r,h,c,.063,20)
        box((s*8.92,.88,-10.42),(1.,1.02,6.43),DARK,.16)
        box((s*9.39,.86,-10.38),(.21,.32,4.83),ICE,.064)
        prism_x(x,.65,[(1.31,-8.6),(5.79,-13.6),(6.17,-17.28),(1.87,-14.5)],WHITE,.19)
        box((x,5.78,-15.86),(.77,.74,2.67),ORANGE,.09)
        cyl((x,6.38,-16.78),Y,.32,.51,BEACON,.04,10)
        cyl((s*4.62,-.07,1.22),Z,1.14,8.81,sand,.29,16)
        for z in (-3.18,-1.12,3.63,5.47):
            cyl((s*4.62,-.07,z),Z,1.25,.46,BLACK,.055,16)
        # Short photovoltaic fins.
        box((s*6.05,1.71,2.19),(8.66,.53,.77),DARK,.12)
        for j in range(2):
            c = (s*(8.18+3.99*j),2.02,2.03)
            box(c,(3.94,.39,6.76),GUNMETAL,.069)
            for side in (-1,1):
                box(Vector(c)+side*.21*Y,(3.61,.12,6.44),finish('224274',16),0)
        box((s*13.98,2.01,2.04),(.37,.57,6.88),WHITE,.083)
        box((s*14.19,2.01,5.2),(.33,.56,.58),BEACON,.047)
    export('Ferry', False)


def glove():
    # The supporting glove is drawn at first-person scale. The forearm has
    # a flexible inner seal, outer shell and a separate sliding cuff.
    wrist = Vector((4.,-1.6,-5.7))
    axis = Vector((.59,-.355,-.726)).normalized()
    orient = Y.rotation_difference(axis).to_matrix()
    def local(q):
        return wrist + orient @ Vector(q)

    rings(wrist,axis,[(-2.,3.21),(1.,4.18),(6.,4.94),(11.,5.42),(19.,6.41),
                        (24.,6.59),(31.,5.9),(42.,5.24)],RUBBER,28,.32)
    rings(wrist,axis,[(4.,5.16),(5.5,5.62),(11.3,6.21),(17.65,6.73),
                        (19.8,6.44)],DARK,20,.17)
    for k in range(3):
        loop(local((0,.63+1.12*k,0)),axis,4.12+k*.201,.345,BLACK)
    for y,r,h,c in [(4.76,5.62,1.21,GUNMETAL),(6.13,5.81,.59,BLUE),
                    (7.21,6.,1.26,ARMOUR),(16.55,6.88,2.4,ARMOUR),
                    (18.79,6.76,1.56,BLACK),(19.8,6.66,.53,GUNMETAL)]:
        cyl(local((0,y,0)),axis,r,h,c,.13)
    for j in range(8):
        rot = orient @ Matrix.Rotation(j*pi/4,3,'Y')
        def panel(off, size, c, bevel):
            box(wrist + rot @ Vector(off),size,c,bevel,rot @ Matrix.Rotation(.092,3,'X'))
        panel((0,11.67,6.07),(4.13,7.44,1.73),GUNMETAL,.49)
        panel((0,11.72,6.89),(3.04,5.73,.54),DARK,.19)
        for k in range(3):
            panel((0,10.07+1.58*k,7.09+.142*k),(1.83,.47,.21),
                  ICE if j%3==0 else BLACK,.066)
    # Broad palm and tendons between the fabric of the wrist and the hand.
    soft((2.58,-.06,-.88),(3.68,3.54,5.8),PALM,Matrix.Rotation(-.26,3,'Y'))
    soft((4.54,.7,-1.59),(2.36,3.03,4.52),LEATHER,Matrix.Rotation(-.27,3,'Y'))
    soft((4.14,-.94,-4.06),(3.91,3.9,3.96),SOFT)
    for i in range(4):
        z=3.28-2.24*i
        end=-3.85+(.04,-.23,-.04,.69)[i]
        rad=1.19-i*.052
        curve([(3.73,-.28,z-.31,rad*1.35),(1.94,-.44,z,rad*1.07),
               (-1.35,-.67,z+.21,rad),(end,.19,z+.16,rad*.96),
               (end-.51,2.38,z,rad*.91),(end-.41,4.41-i*.36,z-.3,rad*.88),
               (end+.28,5.48-i*.46,z-.42,rad*.5),(end+.59,5.65-i*.47,z-.67,.18)])
        soft((2.06,-1.45,z),(1.79,1.08,1.07),LEATHER)
        box((1.87,-2.36,z),(2.23,.57,1.51),DARK,.2)
    # Opposed thumb. Each padding seam follows the joint, leaving a continuous
    # curved silhouette where the glove runs across the edge of the screen.
    curve([(4.3,.02,-3.47,2.48),(5.14,2.11,-2.46,2.11),(5.38,4.9,-1.17,1.98),
           (5.03,6.53,1.11,1.71),(4.36,7.36,3.24,1.54),(3.81,7.68,4.71,1.32),
           (3.4,7.61,5.36,.91),(3.24,7.47,5.72,.24)],LEATHER,5,20)
    soft((6.83,3.71,-1.78),(1.03,1.93,1.67),DARK, Matrix.Rotation(.47,3,'X'))
    soft((6.21,6.81,1.38),(.64,1.46,1.92),RUBBER,Matrix.Rotation(-.57,3,'X'))
    curve([(5.19,7.52,4.3,.113),(6.,6.81,2.65,.12),(6.74,5.7,.1,.132),
           (6.97,4.3,-1.93,.117),(6.6,2.81,-3.23,.08)],WEBBING,3,7)
    box((6.64,.02,-1.),(.83,3.89,5.14),DARK,.26,Matrix.Rotation(-.19,3,'Y'))
    for k in range(3):
        box((7.12-.19*k,.59,-2.53+k*1.12),(.39,1.89,.51),ARMOUR,.12,Matrix.Rotation(-.3,3,'X'))
    export('Glove', False)


def charge():
    # One universal energy cell is used for all resupply pads in Arsenal.
    box((0,0,0),(.95,.63,.61),DARK,.084)
    for s in (-1,1):
        box((0,0,s*.305),(.81,.43,.075),BLACK,.029)
        for k in (-1,0,1):
            box((.166*k,0,s*.352),(.098,.271,.022),ICE,.01,Matrix.Rotation(-.31,3,'Z'))
        box((s*.44,0,0),(.12,.69,.685),CERAMIC,.046)
        box((s*.508,0,0),(.04,.44,.49),GUNMETAL,.013)
        for k in (-1,0,1):
            box((s*.531,.099*k,0),(.018,.051,.35),BLACK,0)
        box((0,s*.32,0),(.4,.07,.29),BLUE,.025)
        box((0,s*.364,0),(.27,.025,.095),ICE,.012)
    export('Charge', False)


drum()
divider()
fence()
container()
screen()
conduits()
extinguisher()
forklift()
reservoir()
lamps()
platform()
visor()
pack()
belt()
knee()
shoulder()
bracer()
glove()
hands()
leg_kit()
station()
outskirts()
collectors()
charge()
ferry()
# Open in a material-colour view showing the full collection.
for screen_area in bpy.context.screen.areas:
    if screen_area.type == 'VIEW_3D':
        space = screen_area.spaces.active
        space.shading.color_type = 'MATERIAL'
        space.shading.show_cavity = True
        space.shading.cavity_type = 'BOTH'
        space.overlay.show_overlays = False
        space.region_3d.view_distance = 63.
        space.region_3d.view_location = (0.,0.,3.2)
        space.region_3d.view_rotation = Matrix.Rotation(.76,3,'X').to_quaternion()
        space.region_3d.view_perspective = 'ORTHO'
(ROOT / 'build').mkdir(exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT / 'build' / 'Landing.blend'), compress=True)
