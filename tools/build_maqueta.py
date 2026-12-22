"""The plain volumes of tools/azoteas.html to walk through, at one scale.

blender -b --factory-startup --python-exit-code 1 --python tools/build_maqueta.py -- SCALE FOLDER
"""
import random
import sys
from math import sin, cos, pi, atan2
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import mesh_kit
from mesh_kit import Vector, Matrix, box, beam, tube, loop, rings, cyl, shape, export, finish
import azoteas_layout as layout

layout.SCALE = float(sys.argv[-2])
mesh_kit.OUT = Path(sys.argv[-1])
UP = Vector((0, 1, 0))
# The colours of the plan: slate for the roofs, yellow for the bridges.
TOP, SIDE, YELLOW = finish('8ca5ba', 26), finish('5d7284', 4), finish('ffd64b')
SHAFT, STEEL, ICE = finish('7f8a94', 4), finish('4a535c', 2), finish('72e6ff', 6)


def prism(poly, bottom, top, above, side):
    n = len(poly)
    v = [(layout.X(x), layout.H(h), layout.Z(y)) for h in (bottom, top) for x, y in poly]
    shape(v, [tuple(range(n, 2*n))], above)
    shape(v, [(i, (i+1) % n, n+(i+1) % n, n+i) for i in range(n)]+[tuple(range(n))], side)


for kind, poly, bottom, top in layout.art:
    is_bridge = len(poly) == 4 and kind == 'deck'
    if is_bridge and (top or (poly[0][0], poly[0][1]) != (415, 236) and (poly[0][0], poly[0][1]) != (592, 1652)):
        prism(poly, top-15, top, YELLOW, YELLOW)
    elif kind == 'shaft':
        prism(poly, -185, top, SHAFT, SHAFT)
    else:
        prism(poly, -185, top, TOP, SIDE)
export('Ground0', fit=False, assembled=True)
mesh_kit.groups.clear()

rng = random.Random(4)
for count, radius, low, high in ((26, 380, -20, 50), (36, 500, 0, 110)):
    for i in range(count):
        a = (i+rng.uniform(-.2, .2))/count*2*pi
        w, h = rng.uniform(22, 38), rng.uniform(low, high)
        box((sin(a)*radius, (h-140)/2, cos(a)*radius), (w, h+140, w), SIDE, 0, Matrix.Rotation(a, 3, 'Y'))
export('Skyline', fit=False, assembled=True)
mesh_kit.groups.clear()

for number, (a, b, radius, flight, *line) in enumerate(layout.transits):
    # The nodes were made at the scale of the import: from their units again.
    p, q = (Vector(layout.nodes[i][0])*(layout.SCALE/.25) for i in (a, b))
    ahead = Vector((q.x-p.x, 0, q.z-p.z)).normalized()
    side = ahead.cross(UP)
    turn = Matrix.Rotation(atan2(ahead.x, ahead.z), 3, 'Y')
    if line:
        for at, back in ((p, -1), (q, 1)):
            foot = at+ahead*back*1.15
            for k in (-1, 1):
                beam(foot+side*k*1.15, at+side*k*.18+UP*5.2+ahead*back*.75, .16, .16, STEEL, 0)
        tube(p+UP*5.15, q+UP*5.15, .07, YELLOW, 6)
    else:
        cyl(p+UP*.1, UP, 2.2, .2, STEEL, 0, 32)
        for i in range(3):
            for s in (-1, 1):
                box(p+UP*.22+ahead*(i*.7-.5)+side*s*.5, (1.15, .04, .26), ICE, 0, turn @ Matrix.Rotation(-s*.57, 3, 'Y'))
    loop(p+UP*.06, UP, radius, .06, ICE, 32)
    export(f'Cable{number}', fit=False, assembled=True)
    mesh_kit.groups.clear()
