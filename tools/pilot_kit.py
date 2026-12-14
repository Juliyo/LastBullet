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
    # Wrap the thigh instead of cutting through the rising quadriceps.
    # A chamfered lip stands proud even over the upper strap.
    contours = [(-8.88,5.17,7.63),(-7.93,6.27,9.33),(-5.3,6.49,9.92),
                (5.74,7.34,11.02),(10.33,6.77,11.44),(11.79,5.88,10.72)]
    rows = []
    for y,half,d in contours:
        rows.append([(u*half,y,-d + .044*(u*half)**2) for u in (-1.,-.66,-.33,0.,.33,.66,1.)] +
                    [(half*.85,y,-4.58),(-half*.85,y,-4.58)])
    n = len(rows[0])
    faces = [(r*n+i,r*n+(i+1)%n,(r+1)*n+(i+1)%n,(r+1)*n+i)
             for r in range(len(rows)-1) for i in range(n)]
    faces += [list(range(n)), list(range((len(rows)-1)*n,len(rows)*n))]
    shape([v for row in rows for v in row],faces,COATED,.45)
    rot = Matrix.Rotation(-.095,3,'X')
    box((0,.57,-10.54),(8.64,12.88,1.84),DARK,.68,rot)
    box((0,1.88,-11.39),(6.36,6.19,.67),GUNMETAL,.25,rot)
    for i in range(3):
        box((0,1.41*i+.3,-11.7-.13*i),(4.68,.64,.41),PALM,.133,rot)
    box((0,-3.17,-11.1),(4.92,1.14,.42),ARMOUR,.13,rot)
    for s in (-1,1):
        cyl((s*4.74,8.52,-10.44),Z,.58,.64,GUNMETAL,.12,10)
        beam((s*6.4,-8.12,-2.61),(s*7.61,8.37,-2.95),1.83,4.03,DARK,.5)
    box((0,.46,8.08),(9.36,7.09,2.77),SOFT,.91,Matrix.Rotation(.095,3,'X'))
    for i in range(3):
        box((0,i*1.72-1.42,9.28+i*.16),(6.92,.68,.77),GUNMETAL,.19)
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
