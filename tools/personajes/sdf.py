"""Shapes as distance fields, in metres, evaluated with numpy.

Everything takes points (n, 3) and gives (n,). A field can be sampled on a
grid to make a mesh, and again at every texel to know its exact normal.
"""
import numpy as np


def vec(*a):
    return np.array(a, 'f4')


def smoothstep(a, b, x):
    t = np.clip((x-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


def union(a, b, k=0.):
    if k <= 0:
        return np.minimum(a, b)
    h = np.maximum(k-np.abs(a-b), 0)/k
    return np.minimum(a, b)-h*h*h*k/6


def cut(a, b, k=0.):
    """a without b."""
    return -union(-a, b, k)


def common(a, b, k=0.):
    return -union(-a, -b, k)


def sphere(p, c, r):
    return np.linalg.norm(p-vec(*c), axis=1)-r


def along(p, a, b):
    """How far along the segment (0..1, not clamped) and from it."""
    a, b = np.asarray(a, 'f4'), np.asarray(b, 'f4')
    d = b-a
    t = ((p-a) @ d)/float(d @ d)
    return t, p-a-np.clip(t, 0, 1)[:, None]*d


def capsule(p, a, b, ra, rb=None):
    """Round cone: a radius at each end."""
    rb = ra if rb is None else rb
    t, off = along(p, a, b)
    return np.linalg.norm(off, axis=1)-(ra+(rb-ra)*np.clip(t, 0, 1))


def frame(a, b, up):
    """Axes: x across, y up, z from a to b."""
    z = np.asarray(b, 'f4')-np.asarray(a, 'f4')
    z = z/np.linalg.norm(z)
    x = np.cross(np.asarray(up, 'f4'), z)
    x /= np.linalg.norm(x)
    return np.stack([x, np.cross(z, x), z]).astype('f4')


def oval(p, a, b, ra, rb, up=(0, 1, 0)):
    """Like a capsule, wider than tall: ra, rb are (across, up)."""
    f = frame(a, b, up)
    long = float(np.linalg.norm(np.asarray(b, 'f4')-np.asarray(a, 'f4')))
    q = (p-np.asarray(a, 'f4')) @ f.T
    t = np.clip(q[:, 2]/long, 0, 1)
    w, h = ra[0]+(rb[0]-ra[0])*t, ra[1]+(rb[1]-ra[1])*t
    over = q[:, 2]-t*long
    m = np.minimum(w, h)
    k = np.sqrt((q[:, 0]/w)**2+(q[:, 1]/h)**2+(over/m)**2)
    g = np.sqrt((q[:, 0]/w**2)**2+(q[:, 1]/h**2)**2+(over/m**2)**2)
    return np.where(k < 1e-4, -m, k*(k-1)/np.maximum(g, 1e-6))


def ellipsoid(p, c, r, axes=None):
    q = p-vec(*c)
    if axes is not None:
        q = q @ np.asarray(axes, 'f4').T
    r = vec(*r)
    k = np.linalg.norm(q/r, axis=1)
    g = np.linalg.norm(q/(r*r), axis=1)
    return np.where(k < 1e-4, -r.min(), k*(k-1)/np.maximum(g, 1e-6))


def box(p, c, half, r=0., axes=None):
    q = p-vec(*c)
    if axes is not None:
        q = q @ np.asarray(axes, 'f4').T
    q = np.abs(q)-(vec(*half)-r)
    return np.linalg.norm(np.maximum(q, 0), axis=1)+np.minimum(q.max(1), 0)-r


_grid = np.random.default_rng(11).random((64, 64, 64), 'f4')


def noise(p):
    """Smooth, 0 to 1, one lump per unit."""
    i = np.floor(p).astype('i4')
    f = (p-i).astype('f4')
    f = f*f*(3-2*f)
    i &= 63
    j = (i+1) & 63
    x0, y0, z0, x1, y1, z1 = i[:, 0], i[:, 1], i[:, 2], j[:, 0], j[:, 1], j[:, 2]
    fx, fy, fz = f.T
    a = _grid[x0, y0, z0]*(1-fx)+_grid[x1, y0, z0]*fx
    b = _grid[x0, y1, z0]*(1-fx)+_grid[x1, y1, z0]*fx
    c = _grid[x0, y0, z1]*(1-fx)+_grid[x1, y0, z1]*fx
    d = _grid[x0, y1, z1]*(1-fx)+_grid[x1, y1, z1]*fx
    return (a*(1-fy)+b*fy)*(1-fz)+(c*(1-fy)+d*fy)*fz


def cells(p):
    """Distance to the nearest and to the second of scattered points, and whose."""
    i = np.floor(p).astype('i4')
    f = (p-i).astype('f4')
    first, second, who = np.full(len(p), 9., 'f4'), np.full(len(p), 9., 'f4'), np.zeros(len(p), 'f4')
    for k in range(27):
        o = np.array((k % 3-1, k//3 % 3-1, k//9-1))
        c = (i+o) & 63
        at = np.stack([_grid[c[:, 0], c[:, 1], c[:, 2]], _grid[c[:, 1], c[:, 2], c[:, 0]], _grid[c[:, 2], c[:, 0], c[:, 1]]], 1)
        d = np.linalg.norm(o+at-f, axis=1)
        near = d < first
        second = np.where(near, first, np.minimum(second, d))
        who = np.where(near, at[:, 0], who)
        first = np.where(near, d, first)
    return first, second, who


def gradient(field, p, e=2e-4):
    k = np.array(((1, -1, -1), (-1, -1, 1), (-1, 1, -1), (1, 1, 1)), 'f4')
    g = sum(k[i]*field(p+k[i]*e)[:, None] for i in range(4))
    return g/np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-12)


def chunks(field, p, size=400_000):
    return np.concatenate([field(p[i:i+size]) for i in range(0, len(p), size)])


def sample(field, low, high, voxel, coarse=8):
    """The field on a grid; far from the surface only its sign is right."""
    low = np.asarray(low, 'f4')
    n = (np.ceil((np.asarray(high)-low)/voxel).astype(int)//coarse+2)*coarse+1
    axes = [low[i]+np.arange(n[i])*voxel for i in range(3)]
    rough = np.stack(np.meshgrid(*[a[::coarse] for a in axes], indexing='ij'), -1).reshape(-1, 3).astype('f4')
    m = tuple((n-1)//coarse+1)
    far = chunks(field, rough).reshape(m)
    out = np.repeat(np.repeat(np.repeat(far, coarse, 0), coarse, 1), coarse, 2)[:n[0], :n[1], :n[2]].astype('f4')
    reach = voxel*coarse*1.8
    near = np.zeros(m, bool)
    near |= np.abs(far) < reach
    blocks = np.repeat(np.repeat(np.repeat(near, coarse, 0), coarse, 1), coarse, 2)[:n[0], :n[1], :n[2]]
    at = np.argwhere(blocks)
    pts = low+at.astype('f4')*voxel
    out[blocks] = chunks(field, pts.astype('f4'))
    return out, low
