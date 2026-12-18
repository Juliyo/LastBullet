"""What tells the three builds apart at a glance, worn over the pilot's suit.

blender -b --factory-startup --python-exit-code 1 --python tools/build_classgear.py
Same units and frames as the suit in build_props.py: centimetres, Y along the
bone, -Z in front of the chest and the face. Each piece rides one bone:
  HeavyPlate   Chest  slab breastplate and pauldrons wide past the arms
  MediumPack   Chest  a field medic's case on the back, with a mint cross
  LightHood    Head   a scarf with its tail over the back and a whip antenna
"""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))

from math import pi, cos, sin
from mathutils import Matrix
import mesh_kit
from mesh_kit import (ROOT, YELLOW, ORANGE, DARK, GUNMETAL, BLACK, RUBBER, X, Y, Z, finish, box, cyl, export)

mesh_kit.OUT = ROOT / 'art' / 'landing'
PLATE = finish('d8dde3')
MINT = finish('5cffb4', 6)
CLOTH = finish('2c333d', 3)
SIDES = (-1, 1)

# ---------------------------------------------------------------- heavy --
# A thick breastplate, a collar and two big pauldrons: the silhouette of a tank.
box((0, 6, -23.5), (32, 24, 5), PLATE, 2)
box((0, 6, -26.4), (24, 17, 1.5), DARK, .8)
for k in range(3):
    box((0, -1+k*6, -27.3), (18, 2, .8), YELLOW if k % 2 else BLACK, .3)
box((0, 19, -17), (28, 5, 10), GUNMETAL, 1.5)
for s in SIDES:
    turn = Matrix.Rotation(s*-.42, 3, 'Z')
    box((s*21, 14, -9), (14, 7, 20), PLATE, 2.2, turn)
    box((s*22.5, 10, -9), (12, 4, 18), DARK, 1.2, turn)
    box((s*21.6, 17.6, -9), (5, 1, 15), ORANGE, .3, turn)
export('HeavyPlate', False)

# --------------------------------------------------------------- medium --
# The medic's case: square, light, a mint cross that reads from the side too.
box((0, 6, 17), (26, 30, 12), PLATE, 2)
box((0, 6, 23.2), (20, 24, 1), DARK, .5)
box((0, 6, 23.9), (12, 3.5, .6), MINT, 0)
box((0, 6, 23.9), (3.5, 12, .6), MINT, 0)
for s in SIDES:
    box((s*13.4, 6, 17), (1, 18, 7), MINT, 0)
    cyl((s*9, 23, 17), Y, 2.2, 4, GUNMETAL, .4, 10)
box((0, -10, 14), (22, 4, 8), RUBBER, 1)
export('MediumPack', False)

# ---------------------------------------------------------------- light --
# A scarf around the neck with its tail over the back, and an antenna.
SCARF = finish('ff8a3d', 3)
cyl((0, -19, 0), Y, 13.5, 7, SCARF, 2.5, 20)
box((4, -27, 13), (9, 16, 3), SCARF, 1.2, Matrix.Rotation(.35, 3, 'X'))
box((6, -38, 18), (8, 12, 2.5), SCARF, 1.0, Matrix.Rotation(.2, 3, 'X'))
cyl((12.5, 8, 6), Y, 1.6, 6, BLACK, .3, 8)
cyl((12.5, 30, 6), Y, .45, 40, GUNMETAL, 0, 6)
cyl((12.5, 50.5, 6), Y, 1.1, 1.6, ORANGE, .2, 8)
export('LightHood', False)
