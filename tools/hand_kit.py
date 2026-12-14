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


def mirror_x():
    """Turn the pending right hand into a left hand. Export recomputes normals."""
    for verts, _, _ in mesh_kit.groups.values():
        for i, (x, y, z) in enumerate(verts):
            verts[i] = (-x, y, z)


def fp_hands():
    hand(True)
    export('HandGrip', False)
    hand(False)
    mirror_x()
    export('HandHold', False)


if __name__ == '__main__':
    fp_hands()
