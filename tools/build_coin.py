"""The coin a fallen pilot in Atraco bursts into: a gold piece a metre
across, drawn small at runtime (Renderer::drawCoins).

blender -b --factory-startup --python-exit-code 1 --python tools/build_coin.py
"""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))

import mesh_kit
from mesh_kit import ROOT, Y, finish, cyl, rings, box, export

mesh_kit.OUT = ROOT / 'art' / 'distrito'
FACE = finish('e9b23a', 2)
RIM = finish('ffd36b', 2)
MARK = finish('b07a1c', 2)

# The disc with a raised rim on both faces and a stamped bar across.
cyl((0, 0, 0), Y, .5, .1, FACE, .02, 32)
for side in (-1, 1):
    rings((0, side * .05, 0), Y * side, [(0, .5), (.018, .47), (.018, .4), (0, .38)], RIM, 32)
    box((0, side * .056, 0), (.42, .016, .1), MARK, .004)
export('Coin', fit=False, assembled=True)
