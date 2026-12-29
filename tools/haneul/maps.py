"""From what bake.py saw to the pictures of each prop in art/haneul/props/map.

python tools/haneul/maps.py names...

NAME_n.jpg   how the surface bends (red, green) and how open it is (blue)
NAME_m.jpg   worn edges, dirt, rust

The marks are what the functions of the props leave in space, in metres:
    seam    a, b, width, depth      a groove, or a fold if it comes out
    weld    a, b, width             a bead, with its heat and its rust
    dent    at, radius, depth
    screw   at, axis, radius        a head with its slot, for those too small to model
    drip    at, width, length       what the rain leaves below
    grime   at, radius, how much    dirt around a point
    rust    at, radius, how much
    wrinkle at, radius, depth, axis folds of a cloth around a point
"""
import json
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
RAW, OUT = ROOT/'build/bake', ROOT/'art/haneul/props/map'


def smooth(a, b, x):
    t = np.clip((x-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


_grid = np.random.default_rng(7).random((64, 64, 64), 'f4')


def noise(p):
    """Smooth, in three dimensions, from 0 to 1."""
    i = np.floor(p).astype('i4')
    f = (p-i).astype('f4')
    f = f*f*(3-2*f)
    out = np.zeros(len(p), 'f4')
    for k in range(8):
        o = np.array((k & 1, k >> 1 & 1, k >> 2))
        w = np.prod(np.where(o, f, 1-f), axis=1)
        c = (i+o) & 63
        out += w*_grid[c[:, 0], c[:, 1], c[:, 2]]
    return out


def along(p, a, b):
    """How far each point is from a segment, and how far along it."""
    a, b = np.array(a, 'f4'), np.array(b, 'f4')
    d, long = b-a, float(np.linalg.norm(b-a))
    t = np.clip((p-a) @ d/max(long*long, 1e-12), 0, 1)
    return np.linalg.norm(p-a-t[:, None]*d, axis=1), t*long


def compose(name):
    raw = np.load(RAW/f'{name}.npz')
    seen, at, normal = raw['seen'].astype('f4'), raw['at'].astype('f4'), raw['normal'].astype('f4')
    size = seen.shape[0]
    full = np.abs(normal).sum(2) > .1
    full &= np.abs(at).max(2) < 60
    P, N = at[full], normal[full]
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-6)
    height = np.zeros(len(P), 'f4')
    edge, cavity = seen[full][:, 2].copy(), 1-seen[full][:, 1]
    coarse, mid, fine = noise(P*3.1+11), noise(P*11+5), noise(P*47)
    dirt = smooth(.18, .75, cavity)*(.45+.75*mid)
    rust = np.zeros(len(P), 'f4')
    side = 1-np.abs(N[:, 1])
    low = float(P[:, 1].min())
    # What splashes up from the floor, on what stands there.
    dirt += .55*smooth(.16, 0, P[:, 1]-low+(mid-.5)*.12)*smooth(-.05, .02, -low+.03)*side
    for m in json.loads(str(raw['marks'])):
        kind = m[0]
        if kind in ('seam', 'weld'):
            a, b, wide = np.array(m[1]), np.array(m[2]), m[3]
            pad = wide*(6 if kind == 'weld' else 3)
            near = np.flatnonzero(((P > np.minimum(a, b)-pad) & (P < np.maximum(a, b)+pad)).all(1))
            if not len(near):
                continue
            d, l = along(P[near], a, b)
            if kind == 'seam':
                height[near] -= m[4]*np.exp(-(d/(wide*.5))**2*1.2)
                if m[4] > 0:
                    dirt[near] += .8*np.exp(-(d/wide)**2)*(.5+.7*mid[near])
                    rust[near] += .25*np.exp(-(d/wide)**2)*smooth(.55, .8, coarse[near])
            else:
                bead = np.sqrt(np.clip(1-(d/wide)**2, 0, 1))*(.75+.25*np.cos(l/wide*2.6-(d/wide)**2*1.5))
                height[near] = np.maximum(height[near], bead*wide*.55)
                rust[near] += .55*np.exp(-(d/(wide*2.2))**2)*smooth(.35, .75, mid[near]*.6+fine[near]*.4)
                dirt[near] += .35*np.exp(-(d/(wide*3))**2)
        elif kind in ('dent', 'grime', 'rust', 'wrinkle'):
            c, r, much = np.array(m[1]), m[2], m[3]
            near = np.flatnonzero((np.abs(P-c) < r*1.6).all(1))
            q = P[near]-c
            d = np.linalg.norm(q, axis=1)/r
            fall = np.exp(-d*d*2.2)
            if kind == 'dent':
                height[near] -= much*fall
            elif kind == 'grime':
                dirt[near] += much*fall*(.5+.8*mid[near])
            elif kind == 'rust':
                rust[near] += much*np.exp(-(d*(.7+.6*mid[near]))**2*2.2)
            else:
                turn = np.arctan2(q @ np.array(m[5]), q @ np.array(m[4]))
                height[near] += much*fall*np.sin(turn*m[6]+coarse[near]*9)*smooth(0, .25, d)
        elif kind == 'screw':
            c, ax, r = np.array(m[1]), np.array(m[2]), m[3]
            near = np.flatnonzero((np.abs(P-c) < r*5).all(1))
            near = near[(N[near] @ ax) > .7]
            q = P[near]-c
            h = q @ ax
            flat = q-h[:, None]*ax
            d = np.linalg.norm(flat, axis=1)
            u = np.cross(ax, (0, 1, 0) if abs(ax[1]) < .9 else (1, 0, 0))
            u /= np.linalg.norm(u)
            w = np.cross(ax, u)
            tilt = c.sum()*40
            x, y = flat @ (u*np.cos(tilt)+w*np.sin(tilt)), flat @ (w*np.cos(tilt)-u*np.sin(tilt))
            head = np.sqrt(np.clip(1.15-(d/r)**2, 0, 1))
            slot = (np.minimum(abs(x), abs(y)) < r*.16) & (np.maximum(abs(x), abs(y)) < r*.62)
            height[near] += r*.45*head*(1-slot)
            dirt[near] += .8*np.exp(-((d-r*1.15)/(r*.35))**2)+.9*slot
            rust[near] += .5*np.exp(-(d/(r*1.6))**2)*smooth(.45, .7, noise(np.tile(c*31, (len(near), 1)))) if len(near) else 0
        elif kind == 'drip':
            c, wide, long = np.array(m[1]), m[2], m[3]
            q = P-c
            near = np.flatnonzero((q[:, 1] < .004) & (q[:, 1] > -long) & (np.abs(q[:, 0]) < wide) & (np.abs(q[:, 2]) < wide) & (side > .5))
            q = q[near]
            down = -q[:, 1]/long
            across = np.where(np.abs(N[near][:, 2]) > np.abs(N[near][:, 0]), q[:, 0], q[:, 2])
            wander = (noise(np.column_stack([down*4+c.sum()*7, 0*down, 0*down]).astype('f4'))-.5)*wide*.5
            lines = noise(np.column_stack([across/wide*7+c.sum()*13, down*1.2, 0*down]).astype('f4'))
            much = smooth(1, .15, np.abs(across-wander)/wide)*(1-down)**1.3*smooth(.3, .75, lines)
            dirt[near] += .9*much*(m[4] if len(m) > 4 else 1)
            rust[near] += much*(m[5] if len(m) > 5 else 0)
        else:
            raise ValueError(kind)
    # The slope of the height along each way of the picture, in metres.
    H, X = np.zeros((size, size), 'f4'), np.zeros((size, size, 3), 'f4')
    H[full], X[full] = height, P
    slope = []
    for axis in (1, 0):
        a, b = np.roll(H, 1, axis), np.roll(H, -1, axis)
        pa, pb = np.roll(X, 1, axis), np.roll(X, -1, axis)
        fa, fb = np.roll(full, 1, axis) & full, np.roll(full, -1, axis) & full
        wa, wb = np.linalg.norm(X-pa, axis=2), np.linalg.norm(pb-X, axis=2)
        # A neighbour far away in space is another island.
        step = np.median(np.concatenate([wa[fa], wb[fb]])) if (fa.any() and fb.any()) else 1
        fa &= wa < step*4
        fb &= wb < step*4
        s = np.where(fa, (H-a)/np.maximum(wa, step*.3), 0)+np.where(fb, (b-H)/np.maximum(wb, step*.3), 0)
        slope.append(s/np.maximum(fa.astype('f4')+fb, 1))
    nx, ny = -slope[0], slope[1]
    long = np.sqrt(nx*nx+ny*ny+1)
    grow = lambda im: im
    relief = np.zeros((size, size, 3), 'f4')
    relief[:, :, 0], relief[:, :, 1] = nx/long*.5+.5, ny/long*.5+.5
    relief[:, :, 2] = np.where(full, seen[:, :, 0], .8)
    masks = np.zeros((size, size, 3), 'f4')
    masks[full] = np.column_stack([edge, dirt, rust]).clip(0, 1)
    OUT.mkdir(parents=True, exist_ok=True)
    im = Image.fromarray((relief.clip(0, 1)*255+.5).astype('u1'))
    im.save(OUT/f'{name}_n.jpg', quality=91, subsampling=0)
    im = Image.fromarray((masks*255+.5).astype('u1')).filter(ImageFilter.GaussianBlur(size/1400))
    im.resize((size//2, size//2), Image.BOX).save(OUT/f'{name}_m.jpg', quality=88, subsampling=0)
    return name


if __name__ == '__main__':
    names = [n+s for n in sys.argv[1:] for s in ('', '_1') if (RAW/f'{n}{s}.npz').exists()]
    with ProcessPoolExecutor(min(8, max(1, len(names)))) as pool:
        done = list(pool.map(compose, names))
    print(len(done), 'maps')
