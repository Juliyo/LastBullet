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
from math import sin, cos, radians
sys.path.insert(0, str(Path(__file__).resolve().parent))
from mathutils import Vector, Matrix
import mesh_kit
from mesh_kit import (ARMOUR, BLACK, GUNMETAL, DARK, RUBBER, ICE, BLUE, box, rings, loop, cyl, export)
from pilot_kit import soft, curve, LEATHER, PALM, SOFT, WEBBING, COATED

GRIP = 1.75  # grip radius


def around(y, angle, reach):
    """A point at `reach` from the grip axis. 0 degrees faces the muzzle, 90 the left."""
    a = radians(angle)
    return (reach * sin(a), y, reach * cos(a))


def finger(y, root, tip, radius, lift=0.):
    """Proximal, middle and distal phalanx wrapped around the grip."""
    reach = GRIP + radius * .92
    span = tip - root
    pts = [(*around(y + lift, root - 8, reach + 1.35), radius * 1.18),
           (*around(y + lift * .6, root, reach + .55), radius * 1.1)]
    for k, t in enumerate((.18, .42, .66, .86, 1.)):
        pts.append((*around(y - .12 * t, root + span * t, reach - .1 * t), radius * (1. - .22 * t)))
    pts.append((*around(y - .14, tip + 6, reach - .45), radius * .32))
    curve(pts, LEATHER, 4, 14)
    # Knuckle pad over the first joint and a seam at the second.
    joint = Vector(around(y + lift, root + 4, reach + 1.05))
    soft(tuple(joint), (radius * .95, radius * .78, radius * .95), DARK)


def hand(trigger):
    # Palm against the right side of the grip, heel at the bottom rear.
    soft((-GRIP - 1.15, -3.3, -.55), (1.35, 4.25, 2.75), PALM)
    soft((-GRIP - 1.75, -3.1, -.9), (1.15, 4.0, 2.55), LEATHER)
    soft((-1.85, -1.45, -2.45), (1.85, 2.2, 1.6), LEATHER)            # thenar
    soft((-GRIP - .9, -6.2, -1.55), (1.9, 1.7, 2.35), SOFT)          # heel of the palm
    # Middle, ring and little fingers; the index either curls too or rides the trigger.
    for y, root, tip, r in ((-2.05, -122, 78, .86), (-3.95, -120, 74, .83), (-5.7, -116, 62, .74)):
        finger(y, root, tip, r)
    if trigger:
        curve([(-GRIP - 1.7, -.45, -.35, 1.05), (-GRIP - 1.05, -.3, .95, .95),
               (-GRIP - .55, -.25, 2.25, .88), (-1.25, -.4, 3.25, .82),
               (-.45, -.85, 3.7, .74), (.05, -1.4, 3.65, .62), (.12, -1.7, 3.35, .22)], LEATHER, 4, 14)
        soft((-GRIP - 1.65, -.4, .2), (.95, .78, 1.0), DARK)
    else:
        finger(-.25, -124, 82, .88)
    # Thumb from the web over the rear of the grip, down the left side.
    curve([(-2.5, -1.75, -2.55, 1.32), (-.85, -.75, -2.85, 1.22), (1.1, -.95, -2.25, 1.12),
           (2.5, -1.45, -1.05, 1.02), (2.9, -1.9, .4, .94), (2.82, -2.25, 1.55, .78),
           (2.66, -2.4, 2.1, .24)], LEATHER, 5, 16)
    soft((1.9, -1.15, -1.7), (.82, .72, 1.0), DARK)
    # Armoured back of the hand and knuckle guard.
    box((-GRIP - 2.75, -3.2, -.75), (.85, 6.3, 4.6), DARK, .32, Matrix.Rotation(-.08, 3, 'Z'))
    for k in range(3):
        box((-GRIP - 3.2, -1.3 - 1.9 * k, -.6), (.32, 1.1, 3.6), COATED, .11)
    box((-GRIP - 1.4, -3.8, 1.55), (.6, 6.6, .9), GUNMETAL, .22)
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
