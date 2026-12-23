"""Cooks the sky of Haneul out of a CC0 panorama from Poly Haven.

python -I tools/haneul/sky.py kloofendal_48d_partly_cloudy_puresky_8k.hdr

art/haneul/Sky.jpg   the upper half, 8192 x 2048, radiance / 3 in sRGB: what is seen
art/haneul/Sky.env   the light it gives, without the sun: half floats, one level
                     after another, each blurred for a rougher surface (GGX)
The sun, which the game adds on its own, is on the first column of both. Below
the horizon there is the haze over the city.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parents[2] / 'art' / 'haneul'
HAZE = np.array([.56, .64, .76])
ROUGH = [0, .2, .4, .6, .8, 1]
TOP = 3.


def load(path):
    """Radiance .hdr with the usual run-length encoding."""
    data = Path(path).read_bytes()
    start = data.index(b'\n\n') + 2
    end = data.index(b'\n', start)
    size = data[start:end].split()
    high, wide = int(size[1]), int(size[3])
    out, k = np.empty((high, 4, wide), np.uint8), end + 1
    for y in range(high):
        k += 4
        for c in range(4):
            row = bytearray()
            while len(row) < wide:
                n = data[k]
                if n > 128:
                    row += data[k + 1:k + 2] * (n - 128)
                    k += 2
                else:
                    row += data[k + 1:k + 1 + n]
                    k += 1 + n
            out[y, c] = np.frombuffer(row, np.uint8)
    out = out.transpose(0, 2, 1)
    return out[..., :3] * np.ldexp(1., out[..., 3].astype(int) - 136).astype(np.float32)[..., None]


def shrink(a, wide):
    f = a.shape[1] // wide
    return a[:a.shape[0] // f * f].reshape(a.shape[0] // f, f, wide, f, -1).mean((1, 3))


def directions(high, wide):
    v, u = np.meshgrid((np.arange(high) + .5) / high * np.pi, (np.arange(wide) + .5) / wide * 2 * np.pi, indexing='ij')
    return np.dstack([np.sin(v) * np.sin(u), np.cos(v), np.sin(v) * np.cos(u)]), np.sin(v)


sky = load(sys.argv[1])
light = sky @ np.array([.2126, .7152, .0722])
row, column = np.unravel_index(light.argmax(), light.shape)
print('sol a', round(90 - row / sky.shape[0] * 180, 2), 'grados')
sky = np.roll(sky, -column, 1)
half = sky[:sky.shape[0] // 2]
code = np.clip(half / TOP, 0, 1)
code = np.where(code <= .0031308, code * 12.92, 1.055 * code ** (1 / 2.4) - .055)
Image.fromarray((code * 255 + np.random.default_rng(1).random(code.shape)).clip(0, 255).astype(np.uint8)).save(
    OUT / 'Sky.jpg', quality=90, subsampling=0, optimize=True)

env = shrink(sky, 512).astype(np.float64)
glare = env @ np.array([.2126, .7152, .0722])
env *= np.minimum(1, 5 / np.maximum(glare, 1e-6))[..., None]     # the disc is the game's own light
down = np.clip((np.arange(256) + .5 - 124) / 14, 0, 1)[:, None, None]
env = env * (1 - down) + HAZE * down
levels, source = [env], shrink(env, 128)
ways, area = directions(*source.shape[:2])
ways, flat, area = ways.reshape(-1, 3), source.reshape(-1, 3), area.reshape(-1)
for i, rough in enumerate(ROUGH[1:], 1):
    wide = 512 >> i
    out = directions(wide // 2, wide)[0].reshape(-1, 3)
    a2, level = rough ** 4, []
    for block in np.array_split(out, max(1, len(out) // 1024)):
        # The lobe of the light that a surface facing the eye mirrors.
        nl = np.clip(block @ ways.T, -1, 1)
        nh2 = (1 + nl) / 2
        weight = np.where(nl > 0, nl * a2 / (nh2 * (a2 - 1) + 1) ** 2, 0) * area
        level.append(weight @ flat / weight.sum(1, keepdims=True))
    levels.append(np.concatenate(level).reshape(wide // 2, wide, 3))
with open(OUT / 'Sky.env', 'wb') as f:
    for level in levels:
        f.write(np.dstack([level, np.ones(level.shape[:2])]).astype('<f2').tobytes())
upper, weight = directions(256, 512)
gather = np.clip(upper[..., 1], 0, 1) * weight
print('irradiancia/pi hacia arriba', (env * gather[..., None]).sum((0, 1)) / gather.sum())
print([p.name + f' {p.stat().st_size / 1e6:.1f} MB' for p in OUT.glob('Sky.*')])
