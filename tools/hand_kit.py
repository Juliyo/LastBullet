"""First person gloves that really hold the weapons, in centimetres.

    blender -b --factory-startup --python-exit-code 1 --python tools/hand_kit.py

Each hand closes around a vertical grip of radius GRIP whose top centre is
the origin, in the view model frame: +X screen left, +Y up, +Z towards the
muzzle. The game places that origin on each weapon's grip or foregrip.

HandGrip: right hand, index finger on the trigger, thumb over the left side.
HandHold: left hand, every finger closed, mirrored from the same construction.
Both carry a sleeve and the pilot's bracer down to the edge of the screen.
"""
import sys
from pathlib import Path
from math import sin, cos, radians, degrees, asin, sqrt, ceil
sys.path.insert(0, str(Path(__file__).resolve().parent))
import bpy
from mathutils import Vector, Matrix
import mesh_kit
from mesh_kit import (ARMOUR, BLACK, GUNMETAL, DARK, RUBBER, ICE, BLUE, box, rings, loop, cyl, export)
from pilot_kit import soft, LEATHER, PALM, SOFT, WEBBING, COATED

GRIP = 1.75  # grip radius

# Surface radius over element radius of a metaball chain spaced at 0.4 of
# the element radius, by stiffness (measured in Blender 4.5, threshold 0.6).
CHAIN = {2: .664, 4: .735, 8: .79}


def around(y, angle, reach):
    """A point at `reach` from the grip axis. 0 degrees faces the muzzle, 90 the left."""
    a = radians(angle)
    return Vector((reach * sin(a), y, reach * cos(a)))


class Flesh:
    """One metaball family: every element melts into a single closed surface,
    so fingers grow out of the palm without seams, like a moulded glove."""

    def __init__(self, resolution=.13):
        self.mb = bpy.data.metaballs.new('flesh')
        self.mb.resolution = resolution
        self.mb.render_resolution = resolution
        self.mb.threshold = .6

    def ball(self, p, radius, stiffness=4):
        e = self.mb.elements.new()
        e.type = 'BALL'
        e.co = (p[0], -p[2], p[1])  # Y-up script frame to Blender
        e.radius = radius / CHAIN[stiffness]
        e.stiffness = stiffness

    def limb(self, joints, stiffness=4):
        """A tapered chain through (point, surface radius) joints."""
        for (a, ra), (b, rb) in zip(joints, joints[1:]):
            step = .4 * min(ra, rb) / CHAIN[stiffness]
            n = max(1, ceil((b - a).length / step))
            for i in range(n):
                t = i / n
                self.ball(a.lerp(b, t), ra + (rb - ra) * t, stiffness)
        self.ball(*joints[-1], stiffness)

    def bake(self, tint, faces=9000):
        """Polygonise, thin to about `faces` triangles and queue for export,
        all smooth, with a colour per face from tint(centre)."""
        holder = bpy.data.objects.new('flesh', self.mb)
        bpy.context.scene.collection.objects.link(holder)
        depsgraph = bpy.context.evaluated_depsgraph_get()
        mesh = bpy.data.meshes.new_from_object(holder.evaluated_get(depsgraph))
        thin = bpy.data.objects.new('flesh_mesh', mesh)
        bpy.context.scene.collection.objects.link(thin)
        decimate = thin.modifiers.new('thin', 'DECIMATE')
        decimate.ratio = min(1., faces / max(1, len(mesh.polygons) * 2))
        depsgraph = bpy.context.evaluated_depsgraph_get()
        result = thin.evaluated_get(depsgraph).to_mesh()
        verts, polys, info = mesh_kit.groups.setdefault(-1., ([], [], []))
        start = len(verts)
        verts.extend(tuple(v.co) for v in result.vertices)  # already Blender Z-up
        for poly in result.polygons:
            c = poly.center
            polys.append([start + i for i in poly.vertices])
            info.append((tint(Vector((c.x, c.z, -c.y))), None))
        thin.evaluated_get(depsgraph).to_mesh_clear()
        for obj in (thin, holder):
            bpy.data.objects.remove(obj)


def wrap(y, start, lengths, radii, drop=.12):
    """Joints of a finger closed around the grip: the knuckle at `start`
    degrees, then each phalanx a straight chord whose middle rests on the
    grip, the joints standing proud of it as on a real closed hand."""
    joints = []
    angle = start
    contact = lambda r: GRIP + r * .97
    for k, length in enumerate(lengths):
        r = (radii[k] + radii[k + 1]) * .5
        rho = sqrt(contact(r) ** 2 + (length * .5) ** 2)
        if k == 0:
            joints.append((around(y, angle, rho + .25), radii[0]))
        angle += degrees(2 * asin(length * .5 / rho))
        joints.append((around(y - drop * (k + 1), angle, rho), radii[k + 1]))
    return joints


def hand(trigger):
    """Right hand on a vertical grip. The palm hugs the right and rear of the
    grip, four fingers wrap the front strap, the thumb crosses the back."""
    flesh = Flesh()
    # Palm: a curved pad from the knuckles round to the web of the thumb.
    for a in (-78, -100, -122, -144, -166):
        for y in (-1.0, -2.6, -4.2, -5.7):
            flesh.ball(around(y, a, GRIP + 1.05), 1.15, 2)
    for a in (-120, -150):                                # heel, into the wrist
        flesh.ball(around(-6.9, a, GRIP + 1.15), 1.25, 2)
    flesh.limb([(around(-6.4, -135, GRIP + 1.2), 1.6), (Vector((-GRIP - 1.3, -7.8, -2.6)), 2.0)], 2)
    flesh.limb([(around(-5.4, -168, GRIP + 1.2), 1.35), (around(-2.9, 172, GRIP + 1.1), 1.15)], 2)  # thenar
    # Fingers: phalanx lengths and radii of a gloved hand, in centimetres.
    fingers = [(-2.25, -76, (4.6, 2.9, 2.4), (.98, .9, .82, .7)),
               (-4.15, -82, (4.3, 2.7, 2.3), (.94, .86, .78, .67)),
               (-5.9, -90, (3.6, 2.2, 2.0), (.84, .77, .7, .6))]
    if trigger:
        # The index lies along the frame and curls onto the trigger.
        flesh.limb([(around(-.5, -100, GRIP + 1.3), .97), (Vector((-2.35, -.45, 3.3)), .88),
                    (Vector((-.65, -.95, 4.4)), .8), (Vector((.4, -1.95, 3.75)), .66)])
    else:
        fingers.insert(0, (-.45, -74, (4.4, 2.6, 2.2), (.97, .88, .8, .68)))
    for y, start, lengths, radii in fingers:
        flesh.limb(wrap(y, start, lengths, radii))
    # Knuckles raised under the glove, and the tendons fanning to the wrist.
    for y, start, *_ in fingers + ([(-.5, -100)] if trigger else []):
        knuckle = around(y, start - 6, GRIP + 1.75)
        flesh.ball(knuckle, .62, 8)
        flesh.limb([(knuckle, .42), (around(-6.2, -128, GRIP + 1.75), .5)], 8)
    contact = lambda c: (c.x ** 2 + c.z ** 2) ** .5 < GRIP + .5 and c.y > -7
    flesh.bake(lambda c: PALM if contact(c) else LEATHER)
    # The thumb is its own surface: a crease where it leaves the palm.
    thumb = Flesh()
    thumb.limb([(around(-3.6, -172, GRIP + 1.3), 1.15), (around(-1.6, 168, GRIP + 1.05), 1.02),
                (around(-1.25, 128, GRIP + .98), .93), (around(-1.35, 96, GRIP + .9), .82)])
    thumb.bake(lambda c: PALM if contact(c) else LEATHER, 2500)
    # Wrist cuff and the sleeve, leaving the screen at the bottom corner.
    wrist = Vector((-GRIP - 1.3, -7.6, -2.6))
    axis = Vector((-.28, -.62, -.73)).normalized()
    sleeve(wrist, axis)


def sleeve(wrist, axis):
    rings(wrist, axis, [(-2.2, 3.05), (.5, 3.55), (5., 4.1), (11., 4.6), (19., 5.25),
                        (27., 5.6), (40., 5.9)], RUBBER, 28, .3)
    rings(wrist, axis, [(1.2, 3.95), (2.6, 4.35), (8.4, 4.95), (13.6, 5.35), (15.4, 5.1)], DARK, 24, .16)
    orient = Vector((0, 1, 0)).rotation_difference(axis).to_matrix()
    for k in range(3):
        loop(wrist + axis * (.2 + .95 * k), axis, 3.25 + .17 * k, .3, BLACK)
    for y, r, h, c in ((2.0, 4.42, 1.0, GUNMETAL), (3.1, 4.6, .45, BLUE), (12.9, 5.55, 1.9, ARMOUR),
                       (14.8, 5.45, 1.1, BLACK)):
        cyl(wrist + axis * y, axis, r, h, c, .12)
    for j in range(6):
        rot = orient @ Matrix.Rotation(j * 1.0472, 3, 'Y')
        box(wrist + rot @ Vector((0, 8.3, 5.05)), (3.6, 6.4, 1.3), GUNMETAL, .42, rot)
        for k in range(3):
            box(wrist + rot @ Vector((0, 6.6 + 1.4 * k, 5.78)), (1.6, .42, .2), ICE if j % 3 == 0 else BLACK, .06, rot)


def blob(flesh, origin, axes, rot=Matrix.Identity(3), stiffness=2):
    """An ellipsoidal mass (semi-axes in the rotated frame) for palms and heels."""
    e = flesh.mb.elements.new()
    e.type = 'ELLIPSOID'
    e.co = (origin[0], -origin[2], origin[1])
    e.radius = 1.
    e.stiffness = stiffness
    single = {2: .574, 4: .69, 8: .78}[stiffness]  # surface over radius of one element
    e.size_x, e.size_y, e.size_z = (a / single for a in (axes[0], axes[2], axes[1]))
    # The element frame follows the script frame: x, then script z and y as Blender y and z.
    swap = Matrix(((1, 0, 0), (0, 0, -1), (0, 1, 0)))
    e.rotation = (swap @ rot @ swap.transposed()).to_quaternion()


def strand(flesh, knots, stiffness=8):
    """A finger along Catmull-Rom knots (x, y, z, radius) from the pilot kit."""
    from pilot_kit import smooth_path
    flesh.limb([(Vector(q[:3]), max(.16, q[3])) for q in smooth_path(knots, 3)], stiffness)


def pilot_hands():
    """Third person hands in pilot centimetres, on the frames that the
    animated markers drive (see client/pilot.cpp): the same palm, finger and
    thumb paths as the 2017 fitted kit, now one moulded surface each."""
    # Left: open supporting palm, fingers reaching along -Z, tips curled to +Y.
    flesh = Flesh(.2)
    blob(flesh, (0, -.96, .79), (4.6, 3.1, 7.6), Matrix.Rotation(-.144, 3, 'X'))
    blob(flesh, (0, -.29, 6.52), (3.9, 3.3, 4.1))
    blob(flesh, (.64, .32, -1.02), (3.6, 1.5, 5.6))
    for i, (x, reach, bend) in enumerate([(-2.87, 11.38, .22), (-.54, 12.54, .48),
                                          (1.72, 11.51, .7), (3.82, 9.95, 1.02)]):
        r = 1.24 - i * .064
        strand(flesh, [(x * .78, -1.61, -2., r * 1.3), (x, -1.51, -5.34, r * 1.05),
                       (x + .26, -.97, -reach + 2.94, r), (x + .54, .31, -reach + .37, r * .95),
                       (x + .83, 2.25 + bend, -reach, r * .9), (x + 1.06, 4.03, -reach + 1.22, r * .84),
                       (x + 1.21, 4.61, -reach + 2.11, r * .62), (x + 1.24, 4.67, -reach + 2.4, r * .5)])
        flesh.ball((x, -2.25, -5.05), .78, 8)                     # knuckle
    flesh.bake(lambda c: LEATHER, 7000)
    thumb = Flesh(.2)
    strand(thumb, [(-1.83, -.82, 4.33, 2.4), (-3.75, .54, 1.54, 1.95), (-4.83, 2.82, -.36, 1.62),
                   (-5.06, 4.36, -2.54, 1.44), (-4.08, 5.36, -4.13, 1.18), (-3.5, 5.46, -4.6, .9)])
    thumb.bake(lambda c: LEATHER, 2000)
    box((0, -3.78, 1.14), (6.47, 1.32, 5.16), DARK, .5)
    for j in range(3):
        box((-1.73 + j * 1.73, -4.41, 1.14), (.91, .42, 3.33), COATED, .13, Matrix.Rotation(.25, 3, 'Y'))
    export('HandL', False)

    # Right: closed on the weapon, fingers curling to -X, thumb across the top.
    flesh = Flesh(.2)
    blob(flesh, (2.02, .04, .16), (3.1, 5.5, 7.5))
    blob(flesh, (0, -.11, 6.19), (3.5, 3.7, 4.5))
    for i, (y, r, z) in enumerate([(4.24, 1.29, -10.9), (1.63, 1.34, -10.04),
                                   (-.92, 1.25, -9.54), (-3.29, 1.14, -8.7)]):
        strand(flesh, [(2., y * .86, -1., r * 1.4), (2.38, y, -5.1, r * 1.12), (1.55, y - .21, z + 1.7, r),
                       (-.22, y - .31, z, r * .95), (-2.64, y - .34, z + .09, r * .9),
                       (-4.2, y - .26, z + 2.57, r * .76), (-4.2, y - .25, z + 3.2, r * .55)])
        flesh.ball((3.05, y, -4.17), .8, 8)                       # knuckle
    flesh.bake(lambda c: LEATHER, 7000)
    thumb = Flesh(.2)
    strand(thumb, [(.58, 2.49, 4.91, 2.1), (-1.56, 4.52, 3.34, 2.0), (-3.56, 5.26, .15, 1.65),
                   (-4.38, 4.23, -3.08, 1.38), (-4.67, 3.07, -5.2, .98), (-4.62, 2.9, -5.6, .72)])
    thumb.bake(lambda c: LEATHER, 2000)
    box((4.63, .19, .53), (1.47, 7.87, 6.48), DARK, .55)
    for j in range(3):
        box((5.33, -1.76 + j * 1.93, .44), (.42, 1.06, 4.27), COATED, .138, Matrix.Rotation(.22, 3, 'X'))
    export('HandR', False)


def mirror_x():
    """Turn the pending right hand into a left hand. Export recomputes normals."""
    for verts, _, _ in mesh_kit.groups.values():
        for i, (x, y, z) in enumerate(verts):
            verts[i] = (-x, y, z)


def fp_sleeve():
    # The imported gloves have wrist bones. Aim each forearm independently
    # from that joint so that the bracer stays attached during interactions.
    sleeve(Vector((0, 0, 0)), Vector((0, -1, 0)))
    export('Sleeve', False)


def fp_hands():
    fp_sleeve()
    hand(True)
    export('HandGrip', False)
    hand(False)
    mirror_x()
    export('HandHold', False)


if __name__ == '__main__':
    fp_hands()
    pilot_hands()
