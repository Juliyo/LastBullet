"""The trophy of the fourth squad of Haneul, in Blender 4.5 LTS. Those of the
other three are in build_distrito.py.

blender -b --factory-startup --python-exit-code 1 --python tools/build_figure.py
"""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import mesh_kit
from mesh_kit import ROOT, X, Y, Z, finish, box, cyl, rings, export

mesh_kit.OUT = ROOT/'art'/'haneul'
PAINT, NEON, SIDES = finish('4c9a3f'), finish('7bf04a', 6), (-1, 1)

cyl((0, .10, 0), Y, .56, .20, PAINT, .03, 28)
cyl((0, .22, 0), Y, .50, .06, NEON, 0, 28)
cyl((0, .30, 0), Y, .42, .12, PAINT, .02, 28)
rings((0, .34, 0), Y, [(0, .16), (.12, .13), (.22, .20), (.34, .34), (.42, .38)], PAINT, 24)
box((0, .84, -.02), (.92, .26, .46), PAINT, .08)
for x in SIDES:
    rings((x*.46, .80, 0), X*x, [(-.02, .20), (.10, .19), (.18, .10)], NEON, 16)
rings((0, 1.0, 0), Y, [(-.06, .2), (.06, .31), (.22, .36), (.38, .33), (.50, .22), (.56, .08)], PAINT, 24)
rings((0, 1.18, .10), Y, [(-.11, .24), (0, .30), (.13, .28)], NEON, 24)
box((0, 1.50, -.04), (.07, .12, .5), NEON, .02)
export('Figure3', fit=False, assembled=True)
