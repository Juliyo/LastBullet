"""Opens the glass of a weapon sight so the aim looks through it.

The holographic sight of art/equipment/Carbine.glb is closed by an opaque
dark pane. Its triangles (flat, facing down the barrel, inside the window)
are collapsed onto one vertex, so nothing draws there and the game's own
reticle shows the target. Run again: it does nothing the second time.

    python tools/clear_lens.py
"""
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from gltf_read import Glb  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent.parent
# file, material, window (x half width, y range, z range) in model metres
LENSES = [("art/equipment/Carbine.glb", "Holographic_01_A", .02, (.16, .2), (.114, .124))]

for file, material, half, (y0, y1), (z0, z1) in LENSES:
    g = Glb(str(ROOT / file))
    for mesh in g.json["meshes"]:
        for p in mesh["primitives"]:
            if g.json["materials"][p["material"]]["name"] != material:
                continue
            P = g.read(p["attributes"]["POSITION"])
            I = g.read(p["indices"]).astype(np.int64).reshape(-1, 3)
            T = P[I]
            n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
            n /= np.maximum(np.linalg.norm(n, axis=1), 1e-12)[:, None]
            c = T.mean(1)
            pane = ((abs(n[:, 2]) > .95) & (abs(c[:, 0]) < half) & (c[:, 1] > y0) & (c[:, 1] < y1)
                    & (c[:, 2] > z0) & (c[:, 2] < z1) & (I[:, 0] != I[:, 1]))
            I[pane] = I[pane][:, :1]
            g.write(p["indices"], I.reshape(-1))
            print(f"{file}: {int(pane.sum())} glass triangles opened")
    g.save()
