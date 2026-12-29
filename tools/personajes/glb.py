"""Writes what the game reads: skinned or rigid meshes with their pictures.

Bones as in the clothes of the pilots: the four weights in the colour and two
bones packed in each number of the second pair of UV (a*128+b).
Pictures: colour, normal, (occlusion, roughness, metal), (squad, cloth, skin).
"""
import io
import json
import struct
from pathlib import Path

import numpy as np


def tangents(p, n, uv, t):
    e1, e2 = p[t[:, 1]]-p[t[:, 0]], p[t[:, 2]]-p[t[:, 0]]
    d1, d2 = uv[t[:, 1]]-uv[t[:, 0]], uv[t[:, 2]]-uv[t[:, 0]]
    det = d1[:, 0]*d2[:, 1]-d2[:, 0]*d1[:, 1]
    k = np.where(np.abs(det) < 1e-14, 0, 1/np.where(np.abs(det) < 1e-14, 1, det))[:, None]
    # Weighted by the area in the picture, so that slivers do not count.
    size = np.abs(det)[:, None]
    a = (e1*d2[:, 1:]-e2*d1[:, 1:])*k*size
    b = (e2*d1[:, :1]-e1*d2[:, :1])*k*size
    T, B = np.zeros_like(p), np.zeros_like(p)
    for c in range(3):
        np.add.at(T, t[:, c], a)
        np.add.at(B, t[:, c], b)
    T -= n*(T*n).sum(1, keepdims=True)
    long = np.linalg.norm(T, axis=1, keepdims=True)
    spare = np.cross(n, np.where(np.abs(n[:, :1]) < .9, [[1., 0, 0]], [[0, 1., 0]]))
    T = np.where(long > 1e-12, T/np.maximum(long, 1e-12), spare/np.linalg.norm(spare, axis=1, keepdims=True))
    # In glTF green goes up the picture, and v down it.
    w = np.where((np.cross(n, T)*B).sum(1) < 0, 1., -1.)
    return np.column_stack([T, w]).astype('f4')


def packed(bone, weight):
    order = np.argsort(-weight, axis=1)
    bone, weight = np.take_along_axis(bone, order, 1), np.take_along_axis(weight, order, 1)
    w = np.rint(weight*255).astype(int)
    w[:, 0] += 255-w.sum(1)
    return np.column_stack([bone[:, 0]*128+bone[:, 1], bone[:, 2]*128+bone[:, 3]]).astype('<f4'), w.astype('u1')


def write(path, meshes, pictures, extras=None):
    """meshes: dicts with name, p, n, uv, g (tangent), t, and uv2, c. The normal
    picture has its green as OpenGL wants. v grows downwards, as in glTF."""
    data, views, access, primitives, images = bytearray(), [], [], [], []

    def raw(b, **more):
        views.append(dict(buffer=0, byteOffset=len(data), byteLength=len(b), **more))
        data.extend(b+bytes(-len(b) % 4))
        return len(views)-1

    def add(a, kind, scalar, target=34962, **more):
        a = np.ascontiguousarray(a)
        access.append(dict(bufferView=raw(a.tobytes(), target=target), componentType=scalar, type=kind, count=len(a), **more))
        return len(access)-1
    for m in meshes:
        assert len(m['p']) < 65536 and np.isfinite(m['p']).all() and np.isfinite(m['n']).all(), m['name']
        at = dict(POSITION=add(m['p'].astype('<f4'), 'VEC3', 5126, min=m['p'].min(0).tolist(), max=m['p'].max(0).tolist()), NORMAL=add(m['n'].astype('<f4'), 'VEC3', 5126),
                  TANGENT=add(m['g'].astype('<f4'), 'VEC4', 5126), TEXCOORD_0=add(m['uv'].astype('<f4'), 'VEC2', 5126),
                  TEXCOORD_1=add(m['uv2'].astype('<f4'), 'VEC2', 5126), COLOR_0=add(m['c'], 'VEC4', 5121, normalized=True))
        primitives.append(dict(attributes=at, indices=add(m['t'].reshape(-1).astype('<u2'), 'SCALAR', 5123, 34963), material=0))
    for im, quality in pictures:
        b = io.BytesIO()
        im.save(b, 'JPEG', quality=quality, subsampling=0)
        images.append(dict(bufferView=raw(b.getvalue()), mimeType='image/jpeg'))
    ref = [dict(index=i) for i in range(len(images))]
    material = dict(name=Path(path).stem, pbrMetallicRoughness=dict(baseColorTexture=ref[0], metallicRoughnessTexture=ref[2]), normalTexture=ref[1], emissiveTexture=ref[3], emissiveFactor=[1, 1, 1])
    doc = dict(asset=dict(version='2.0', generator='LastBullet personajes'), scene=0, scenes=[dict(nodes=list(range(len(meshes))))],
               nodes=[dict(name=m['name'], mesh=i) for i, m in enumerate(meshes)], meshes=[dict(name=m['name'], primitives=[p]) for m, p in zip(meshes, primitives)],
               materials=[material], textures=[dict(source=i) for i in range(len(images))], images=images, accessors=access, bufferViews=views,
               buffers=[dict(byteLength=len(data))])
    if extras:
        doc['extras'] = extras
    text = json.dumps(doc, separators=(',', ':')).encode()
    text += b' '*(-len(text) % 4)
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    Path(path).write_bytes(struct.pack('<4sIII4s', b'glTF', 2, 28+len(text)+len(data), len(text), b'JSON')+text+struct.pack('<I4s', len(data), b'BIN\0')+bytes(data))


def raster(uv, t, size, *values):
    """Which triangle each texel sees, a little beyond its edges, and the
    values of the corners there."""
    who = np.full((size, size), -1, 'i4')
    bary = np.zeros((size, size, 3), 'f4')
    best = np.full((size, size), -9., 'f4')
    q = uv[t]*size-.5
    grow = 5.
    for i, (a, b, c) in enumerate(q):
        det = (b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])
        if abs(det) < 1e-9:
            continue
        x0, y0 = np.floor(np.minimum(np.minimum(a, b), c)-grow).astype(int)
        x1, y1 = np.ceil(np.maximum(np.maximum(a, b), c)+grow).astype(int)
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, size-1), min(y1, size-1)
        if x1 < x0 or y1 < y0:
            continue
        X, Y = np.meshgrid(np.arange(x0, x1+1), np.arange(y0, y1+1))
        w1 = ((X-a[0])*(c[1]-a[1])-(c[0]-a[0])*(Y-a[1]))/det
        w2 = ((b[0]-a[0])*(Y-a[1])-(X-a[0])*(b[1]-a[1]))/det
        w0 = 1-w1-w2
        # Metres of picture outside of the triangle: inside is over zero.
        out = np.minimum(np.minimum(w0*abs(det)/max(np.hypot(*(c-b)), 1e-6), w1*abs(det)/max(np.hypot(*(c-a)), 1e-6)), w2*abs(det)/max(np.hypot(*(b-a)), 1e-6))
        out = np.minimum(out, .5)
        spot = best[y0:y1+1, x0:x1+1]
        m = (out > spot) & (out > -grow)
        spot[m] = out[m]
        who[y0:y1+1, x0:x1+1][m] = i
        bary[y0:y1+1, x0:x1+1][m] = np.stack([w0, w1, w2], -1)[m]
    on = who >= 0
    corner = t[who[on]]
    b = np.clip(bary[on], 0, 1)
    b /= b.sum(1, keepdims=True)
    return on, [(v[corner]*b[:, :, None]).sum(1) for v in values]
