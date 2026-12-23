"""The weave of the pilots' clothes, close up: tiles of 512 x 512 that repeat.

    python tools/personajes/tejidos.py

Red and green, the normal; blue, how deep it is (light that does not get in);
alpha, how much rougher or smoother than the garment. All of it computed here.
"""
from pathlib import Path

import numpy as np
from PIL import Image

N = 512
OUT = Path(__file__).resolve().parents[2] / 'art' / 'outfits'
V, U = np.mgrid[0:N, 0:N] / N
rng = np.random.default_rng(7)


def noise(cells, octaves=1, stretch=(1, 1)):
    """Smooth noise that repeats, about -1 to 1."""
    total, size, out = 0, 1., np.zeros((N, N))
    for o in range(octaves):
        cu, cv = cells * stretch[0] << o, cells * stretch[1] << o
        grid = rng.uniform(-1, 1, (cv, cu))
        x, y = U * cu, V * cv
        i, j = x.astype(int), y.astype(int)
        fx, fy = x - i, y - j
        fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
        at = lambda a, b: grid[(j + b) % cv, (i + a) % cu]
        out += size * ((at(0, 0) * (1 - fx) + at(1, 0) * fx) * (1 - fy) + (at(0, 1) * (1 - fx) + at(1, 1) * fx) * fy)
        total += size
        size *= .5
    return out / total


def threads(count, over, twist=6., rows=None):
    """Two sets of threads; over(i, j) says which one goes on top there."""
    rows = rows or count
    # Every thread wanders a little and is a little thicker or thinner.
    u = U * count + noise(8) * .10
    v = V * rows + noise(8) * .10
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    a, b = u - i - .5, v - j - .5
    fat = rng.uniform(.86, 1., 64)
    warp = np.sqrt(np.clip(1 - (a * 2 / fat[i % count % 64]) ** 2, 0, 1))
    weft = np.sqrt(np.clip(1 - (b * 2 / fat[(j % rows + 17) % 64]) ** 2, 0, 1))
    top = over(i % count, j % rows)
    # Where a thread goes under, it dives before the edge of the crossing.
    lift = np.cos(a * np.pi) * np.cos(b * np.pi)
    up = np.where(top, warp * (.62 + .38 * np.cos(b * np.pi)), weft * (.62 + .38 * np.cos(a * np.pi)))
    down = np.where(top, weft, warp) * .35
    fibre = np.where(top, np.sin((a * 5 + b * twist) * np.pi * 2), np.sin((b * 5 + a * twist) * np.pi * 2))
    return np.maximum(up, down) + .05 * fibre * np.clip(lift + .4, 0, 1)


def knit(columns, rows):
    """Jersey: columns of nested V."""
    u, v = U * columns + noise(6) * .08, V * rows
    a = (u % 1) - .5
    side = np.abs(a)
    # The two legs of each stitch lean towards the middle of the column.
    w = (v + side * 1.25) % 1 - .5
    leg = np.sqrt(np.clip(1 - (w * 2.05) ** 2, 0, 1)) * np.sqrt(np.clip(1 - ((side - .25) * 3.9) ** 2, 0, 1))
    return leg + .06 * np.sin((w * 3 + side * 7) * np.pi * 2) * leg


def cells(count):
    """Distance to the border between random cells, and a value for each."""
    p = rng.uniform(0, 1, (count, count, 2))
    x, y = U * count, V * count
    i, j = x.astype(int), y.astype(int)
    first, second, tone = np.full((N, N), 9.), np.full((N, N), 9.), np.zeros((N, N))
    value = rng.uniform(0, 1, (count, count))
    for dj in range(-2, 3):
        for di in range(-2, 3):
            c, r = (i + di) % count, (j + dj) % count
            d = np.hypot(i + di + p[r, c, 0] - x, j + dj + p[r, c, 1] - y)
            near = d < first
            second = np.where(near, first, np.minimum(second, d))
            tone = np.where(near, value[r, c], tone)
            first = np.where(near, d, first)
    return second - first, tone


def save(name, height, relief, rough=None):
    """relief: how far the height reaches, as a share of the tile."""
    k = relief * N * .5
    du = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * k
    dv = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * k
    length = np.sqrt(du * du + dv * dv + 1)
    low, high = np.percentile(height, [1, 99])
    depth = np.clip((height - low) / (high - low), 0, 1)
    rough = np.zeros((N, N)) if rough is None else rough
    out = np.stack([.5 - du / length * .5, .5 + dv / length * .5, depth, np.clip(.5 + rough * .5, 0, 1)], -1)
    Image.fromarray((out * 255 + .5).astype(np.uint8), 'RGBA').save(OUT / f'{name}.png', optimize=True)
    print(name)


# Cotton knit: the hoodie, the balaclava, the undersuit.
save('Knit', knit(16, 20) + .10 * noise(24, 3), .011, noise(16, 3) * .3)
# Twill: three over, one under, a step along each row. Trousers.
save('Twill', threads(24, lambda i, j: (i + j) % 4 != 0) + .08 * noise(32, 2), .009, noise(12, 3) * .3)
# Ripstop: a fine plain weave with a raised square of doubled thread.
fine = threads(40, lambda i, j: (i + j) % 2 == 0)
rib = np.maximum(np.exp(-((((U * 5) % 1) - .5) / .055) ** 2), np.exp(-((((V * 5) % 1) - .5) / .055) ** 2))
save('Ripstop', fine * .9 + rib * .38 + .1 * noise(16, 3), .007, noise(10, 3) * .4 - rib * .1)
# Cordura: thick threads two by two. Vests, slings, bags.
save('Cordura', threads(16, lambda i, j: (i // 2 + j // 2) % 2 == 0, 9.) + .12 * noise(40, 2), .014, noise(14, 3) * .35)
# Leather: grain, creases and pores. Boots, gloves, the jacket.
edge, tone = cells(22)
small, _ = cells(52)
grain = np.clip(edge * 3.2, 0, 1) ** .6 * (.75 + .25 * tone) + np.clip(small * 3, 0, 1) * .25
save('Leather', grain - .25 * np.exp(-(noise(5, 3) / .05) ** 2), .010, (1 - np.clip(edge * 4, 0, 1)) * .5 + noise(8, 3) * .4)
# Moulded plastic and painted shells: the finest orange peel, and scratches.
scratch = np.zeros((N, N))
for _ in range(46):
    angle, x, y, long_ = rng.uniform(0, np.pi), rng.uniform(), rng.uniform(), rng.uniform(.04, .3)
    dx, dy = (U - x + .5) % 1 - .5, (V - y + .5) % 1 - .5
    along, across = dx * np.cos(angle) + dy * np.sin(angle), dy * np.cos(angle) - dx * np.sin(angle)
    scratch = np.maximum(scratch, np.exp(-(across * N / 1.1) ** 2) * np.clip(1 - np.abs(along) / long_, 0, 1) * rng.uniform(.3, 1))
save('Shell', noise(64, 2) * .25 - scratch * .5, .003, scratch * .9 + noise(6, 4) * .45)
