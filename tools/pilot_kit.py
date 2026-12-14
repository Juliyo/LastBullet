"""Smooth organic surfaces and the 15-piece pilot kit, in original pilot cm."""
from math import sin, cos, pi
from mathutils import Vector, Matrix
from mesh_kit import (X, Y, Z, ARMOUR, BLACK, GUNMETAL, BRIGHT, DARK, RUBBER, WHITE,
                      ICE, STATUS, BLUE, ORANGE, YELLOW, finish, box, cyl, beam, loop,
                      rings, prism_x, shape, export)

WEAVE = finish('2d3b4b', 18)
SOFT = finish('1f2935', 18)
LEATHER = finish('26303d', 19)
PALM = finish('171c24', 19)
WEBBING = finish('424b59', 18)
COATED = finish('afc4ce', 20)


def smooth_path(values, steps):
    """Catmull-Rom in both centre and radius, with end tangent extension."""
    pts = [Vector(v) for v in values]
    pts = [2*pts[0]-pts[1], *pts, 2*pts[-1]-pts[-2]]
    for a,b,c,d in zip(pts,pts[1:],pts[2:],pts[3:]):
        for i in range(steps):
            t = i/steps
            yield .5*(2*b + (-a+c)*t + (2*a-5*b+4*c-d)*t*t + (-a+3*b-3*c+d)*t*t*t)
    yield pts[-2]


def skin(layers, color):
    n = len(layers[0])
    faces = []
    for j in range(len(layers)-1):
        for i in range(n):
            a = j*n+i
            b = j*n+(i+1)%n
            faces.append((a,b,b+n,a+n))
    faces += [list(range(n)), list(range((len(layers)-1)*n,len(layers)*n))]
    shape([v for row in layers for v in row], faces, color, -1)


def loft(origin, profile, color, sides=28, steps=3, orientation=Matrix.Identity(3)):
    """Elliptical cross sections, with an optional front/back offset."""
    origin = Vector(origin)
    layers = []
    for y,rx,rz,dz in smooth_path([(*q,0) if len(q)==3 else q for q in profile],steps):
        layers.append([origin+orientation @ Vector((max(.035,rx)*cos(i*2*pi/sides),y,
                       dz+max(.035,rz)*sin(i*2*pi/sides))) for i in range(sides)])
    skin(layers,color)


def soft(origin, dims, color, rot=Matrix.Identity(3)):
    a,b,c = dims
    loft(origin,[(b*sin(pi*(j/12-.5)), a*cos(pi*(j/12-.5)), c*cos(pi*(j/12-.5)))
                 for j in range(13)],color,20,1,rot)


def curve(knots, color=LEATHER, resolution=4, sides=14):
    """A finger or a flexible seal, swept along its centreline. Parallel
    transport prevents the cross sections turning inside out on a tight curl."""
    knots = list(smooth_path(knots,resolution))
    centres = [Vector(q[:3]) for q in knots]
    normal = None
    layers = []
    for i,(_,_,_,r) in enumerate(knots):
        axis = (centres[min(i+1,len(knots)-1)]-centres[max(i-1,0)]).normalized()
        if normal is None:
            normal = Z if abs(axis.z)<.87 else X
        normal = (normal - axis*normal.dot(axis)).normalized()
        bitangent = axis.cross(normal)
        layers.append([centres[i]+max(.035,r)*(cos(j*2*pi/sides)*normal+sin(j*2*pi/sides)*bitangent)
                       for j in range(sides)])
    skin(layers,color)


def hands():
    # Open supporting palm. Index, middle, ring and little finger have
    # staggered bases, different phalanx lengths, independent curled tips.
    soft((0,-.96,.79),(4.78,3.35,7.88),LEATHER,Matrix.Rotation(-.144,3,'X'))
    soft((0,-.29,6.52),(4.04,3.46,4.29),SOFT)
    soft((.64,.32,-1.02),(3.8,1.56,5.81),PALM)
    for i,(x,reach,bend) in enumerate([(-2.87,11.38,.22),(-.54,12.54,.48),
                                        (1.72,11.51,.7),(3.82,9.95,1.02)]):
        r = 1.24-i*.064
        curve([(x*.78,-1.61,-2.,r*1.35),(x,-1.51,-5.34,r*1.07),
               (x+.26,-.97,-reach+2.94,r),(x+.54,.31,-reach+.37,r*.954),
               (x+.83,2.25+bend,-reach,r*.91),(x+1.06,4.03,-reach+1.22,r*.84),
               (x+1.21,4.61,-reach+2.11,r*.53),(x+1.24,4.67,-reach+2.55,.14)])
        soft((x,-2.36,-5.05),(1.05,.82,1.35),DARK)
    curve([(-1.83,-.82,4.33,2.71),(-3.75,.54,1.54,2.08),(-4.83,2.82,-.36,1.68),
           (-5.06,4.36,-2.54,1.48),(-4.08,5.36,-4.13,1.21),(-3.31,5.48,-4.78,.32)])
    soft((-5.1,2.68,-.65),(1.24,1.74,2.41),DARK,Matrix.Rotation(-.49,3,'X'))
    box((0,-3.78,1.14),(6.47,1.32,5.16),DARK,.5)
    for j in range(3):
        box((-1.73+j*1.73,-4.41,1.14),(.91,.42,3.33),COATED,.13,Matrix.Rotation(.25,3,'Y'))
    export('HandL',False)

    # Curled right hand with the thumb crossing above the knuckles.
    soft((2.02,.04,.16),(3.23,5.75,7.82),LEATHER)
    soft((0,-.11,6.19),(3.68,3.86,4.69),SOFT)
    for i,(y,r,z) in enumerate([(4.24,1.29,-10.9),(1.63,1.34,-10.04),
                                (-.92,1.25,-9.54),(-3.29,1.14,-8.7)]):
        curve([(2.,y*.86,-1.,r*1.46),(2.38,y,-5.1,r*1.17),(1.55,y-.21,z+1.7,r),
               (-.22,y-.31,z,r*.96),(-2.64,y-.34,z+.09,r*.91),
               (-4.2,y-.26,z+2.57,r*.77),(-4.17,y-.25,z+3.46,.18)])
        soft((3.19,y,-4.17),(.97,1.16,1.53),DARK)
    curve([(.58,2.49,4.91,2.26),(-1.56,4.52,3.34,2.15),(-3.56,5.26,.15,1.71),
           (-4.38,4.23,-3.08,1.42),(-4.67,3.07,-5.2,.92),(-4.6,2.81,-5.81,.17)])
    box((4.63,.19,.53),(1.47,7.87,6.48),DARK,.55)
    for j in range(3):
        box((5.33,-1.76+j*1.93,.44),(.42,1.06,4.27),COATED,.138,Matrix.Rotation(.22,3,'X'))
    export('HandR',False)



def leg_kit():
    # Nominal length 40 cm. The two end seals overlap the hip and knee caps.
    loft((0,0,0),[(-24.4,.74,.7),(-22.8,4.81,5.08),(-19.1,5.82,6.17),
                  (-14.4,6.13,6.54),(-10.2,6.59,7.17),(-7.31,7.06,7.78),
                  (-3.,7.14,8.15),(3.,7.62,8.79),(10.,7.98,9.34),(16.,7.74,9.51),
                  (20.2,7.24,8.64),(24.,5.46,6.27),(26.,1.4,1.9)],WEAVE)
    for j in range(3):
        loop((0,-15.8+j*1.52,0),Y,6.12+j*.23,.47,SOFT)
    for y,r in [(-9.,6.94),(6.4,8.14)]:
        loft((0,y,0),[(-1.85,r-.77,r+.82),(-1.56,r,r+1.36),
            (1.39,r,r+1.44),(1.83,r-.74,r+.67)],PALM,26,2)
    prism_x(0,10.36,[(-8.,-6.84),(-6.48,-9.13),(2.6,-10.07),(10.7,-8.6),
                     (11.4,-5.7),(1.,-5.3)],COATED,.91)
    box((0,-.17,-9.67),(7.54,10.97,1.64),DARK,.61,Matrix.Rotation(-.079,3,'X'))
    for i in range(3):
        box((0,1.6*i-3.63,-10.29-.11*i),(5.45,.65,.38),WEBBING,.133,Matrix.Rotation(.1,3,'Z'))
    for s in (-1,1):
        # Narrow seams on both sides, nothing protrudes between the thighs.
        curve([(s*5.2,-11.89,3.8,.22),(s*5.97,-4.,4.7,.25),
               (s*6.71,7.36,5.17,.23),(s*5.47,17.4,6.82,.18)],COATED,4,8)
    export('Thigh',False)

    # Sole, flex grooves, armoured toecap and the bellows at the ankle.
    loft((0,0,0),[(-4.83,5.56,11.31,-.34),(-3.3,5.62,11.84,-.63),
        (.22,5.7,11.64,-.38),(2.01,5.47,10.72,.47),(3.49,5.33,8.81,2.38),
        (6.14,5.24,6.91,4.24),(9.7,5.22,5.64,4.96),(12.47,4.76,4.74,5.06)],LEATHER)
    box((0,-4.14,-.38),(11.79,2.26,23.14),PALM,.82)
    for i in range(7):
        box((0,-5.16,-9.94+i*3.23),(11.69,.99,2.43),RUBBER,.25)
    box((0,-1.74,-8.64),(11.39,4.1,7.92),DARK,1.46,Matrix.Rotation(-.19,3,'X'))
    box((0,-2.62,-12.49),(7.94,.97,.56),ARMOUR,.16)
    box((0,.87,10.15),(10.54,7.22,2.86),DARK,1.01)
    for j in range(3):
        box((0,2.32+j*1.69,-5.53+1.68*j),(9.31,1.21,2.14),WEBBING,.43,Matrix.Rotation(-.41,3,'X'))
    for i in range(3):
        loop((0,8.46+i*1.28,5.14),Y,5.75-i*.288,.68,SOFT)
    export('Boot',False)
