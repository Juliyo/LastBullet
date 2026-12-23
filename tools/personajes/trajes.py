"""What the clothes of art/outfits carry besides their own model, which stays as it is.

    blender -b --factory-startup --python tools/personajes/trajes.py -- [Light Medium Heavy]

Writes art/outfits/<Build>.wear. For every mesh of the GLB, in its order: what
it is made of (one byte), how many tiles of that weave fit in its texture, how
much loose fibre it has and how deep its relief is (floats); the vertex count; per vertex, how open it is to the light around it and how much
its edges stick out (one byte each); how many levels of detail follow, and for
each the count of its indices and the indices, into the same vertices.
"""
import heapq
import json
import struct
import sys
import time
from pathlib import Path

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ART = Path(__file__).resolve().parents[2] / 'art' / 'outfits'
# The tiles of tejidos.py: metres of each, loose fibre, relief.
WEAVES = ('Knit', 'Twill', 'Ripstop', 'Cordura', 'Leather', 'Shell')
CLOTH = {'Knit': (.042, 1., .85), 'Twill': (.050, .70, .8), 'Ripstop': (.055, .30, .7),
         'Cordura': (.040, .55, 1.), 'Leather': (.075, .12, .7), 'Shell': (.16, 0., .5)}
MADE = {'Undersuit': 'Knit', 'TechHoodie': 'Knit', 'TechTrousers': 'Ripstop', 'LargeSneakers': 'Leather',
        'Balaclava': 'Knit', 'DemonLedMask': 'Shell', 'DemonLedMaskVisor': 'Shell', 'MultipocketSling': 'Cordura',
        'BikerJacket': 'Leather', 'TacticalGloves': 'Leather', 'TacticalTrousers': 'Twill', 'TacticalVest': 'Cordura',
        'TacticalBoots': 'Leather', 'TacticalHelmet': 'Shell', 'FilterLens': 'Shell', 'GasMask': 'Shell',
        'Torso': 'Ripstop', 'AssaultPants': 'Twill', 'Helmet': 'Shell', 'Visor': 'Shell', 'HipBag': 'Cordura',
        'AssaultGloves': 'Leather'}
LEVELS = (.27, .075)  # share of the triangles that each level keeps
RAYS, FAR = 40, .30


def read(path):
    raw = path.read_bytes()
    size = struct.unpack('<I', raw[12:16])[0]
    doc, data = json.loads(raw[20:20 + size]), raw[28 + size:]

    def get(i):
        a = doc['accessors'][i]
        v = doc['bufferViews'][a['bufferView']]
        kind = {5126: 'f4', 5121: 'u1', 5123: 'u2', 5125: 'u4'}[a['componentType']]
        wide = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a['type']]
        return np.frombuffer(data, kind, a['count'] * wide, v.get('byteOffset', 0) + a.get('byteOffset', 0)).reshape(-1, wide)

    out = []
    for m in doc['meshes']:
        for p in m['primitives']:
            a = p['attributes']
            out.append(dict(name=doc['materials'][p['material']]['name'], at=get(a['POSITION']).astype(float),
                            normal=get(a['NORMAL']).astype(float),
                            uv=get(a['TEXCOORD_0']).astype(float), tris=get(p['indices']).reshape(-1, 3).astype(int)))
    return out


def density(m):
    """How much of its texture a metre of cloth takes."""
    at, uv = m['at'][m['tris']], m['uv'][m['tris']]
    real = np.linalg.norm(np.cross(at[:, 1] - at[:, 0], at[:, 2] - at[:, 0]), axis=1).sum()
    a, b = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
    return float(np.sqrt(np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]).sum() / real))


def directions(count):
    """Spread evenly over a half sphere, more of them near its top."""
    k = np.arange(count) + .5
    up, turn = np.sqrt(1 - k / count), k * 2.399963
    side = np.sqrt(1 - up * up)
    return np.stack([side * np.cos(turn), side * np.sin(turn), up], 1)


def openness(meshes):
    """How much of what surrounds each point is not cloth close by."""
    rays = directions(RAYS)
    # The gloves are kept at the origin of their own space, not on the hands.
    for group in ([m for m in meshes if 'Gloves' not in m['name']], *[[m] for m in meshes if 'Gloves' in m['name']]):
        verts, faces, base = [], [], 0
        for m in group:
            verts += m['at'].tolist()
            faces += (m['tris'] + base).tolist()
            base += len(m['at'])
        tree = BVHTree.FromPolygons(verts, faces)
        for m in group:
            places, back = np.unique(np.round(np.hstack([m['at'], m['normal']]), 4), axis=0, return_inverse=True)
            seen = np.zeros(len(places))
            for i, row in enumerate(places):
                n = row[3:] / max(1e-9, np.linalg.norm(row[3:]))
                t = np.cross(n, (0, 1, 0) if abs(n[1]) < .9 else (1, 0, 0))
                t /= np.linalg.norm(t)
                b = np.cross(n, t)
                start, free = Vector(row[:3] + n * .0015), 0.
                for d in (rays @ np.stack([t, b, n])).tolist():
                    hit = tree.ray_cast(start, Vector(d), FAR)
                    # Turning a sleeve inside out: what looks away does not cover.
                    free += 1. if hit[0] is None else (hit[3] / FAR) ** 1.2
                seen[i] = free / RAYS
            m['open'] = seen[back.reshape(-1)]


def edges(m, places, back):
    """Where the cloth sticks out: seams, pockets, the rims of the plates."""
    total, count = np.zeros_like(places), np.zeros(len(places))
    t = back[m['tris']]
    for a, b in ((0, 1), (1, 2), (2, 0)):
        for u, v in ((t[:, a], t[:, b]), (t[:, b], t[:, a])):
            np.add.at(total, u, places[v])
            np.add.at(count, u, 1)
    span = places - total / np.maximum(count, 1)[:, None]
    normal = np.zeros_like(places)
    np.add.at(normal, back, m['normal'])
    normal /= np.maximum(np.linalg.norm(normal, axis=1), 1e-9)[:, None]
    out = (span * normal).sum(1)
    size = np.linalg.norm(span, axis=1) + 1e-6
    sharp = np.clip(out / np.maximum(size, .0012), 0, 1) * np.clip(out / .0016, 0, 1)
    return sharp[back]


def simplify(m, places, back, shares):
    """Edges collapse onto one of their ends, the cheapest first, so every level
    uses the vertices the model already has: same seams, same weights."""
    tris = m['tris'].copy()
    group = back
    of = [set() for _ in range(len(places))]
    for i, t in enumerate(tris):
        for v in t:
            of[group[v]].add(i)
    p = places
    a, b, c = (p[group[tris[:, k]]] for k in range(3))
    n = np.cross(b - a, c - a)
    area = np.linalg.norm(n, axis=1)
    n = n / np.maximum(area, 1e-14)[:, None]
    plane = np.hstack([n, -(n * a).sum(1)[:, None]])
    q = np.zeros((len(p), 4, 4))
    each = plane[:, :, None] * plane[:, None, :] * area[:, None, None]
    for k in range(3):
        np.add.at(q, group[tris[:, k]], each)
    # An open edge holds its line; so does the seam of a texture, a little.
    uses = {}
    for i, t in enumerate(tris):
        for k in range(3):
            u, v = group[t[k]], group[t[(k + 1) % 3]]
            uses.setdefault((min(u, v), max(u, v)), []).append((i, tuple(sorted((t[k], t[(k + 1) % 3])))))
    border = set()
    for (u, v), who in uses.items():
        seam = len(who) == 2 and who[0][1] != who[1][1]
        if len(who) == 2 and not seam:
            continue
        if len(who) == 1:
            border.update((u, v))
        along = p[v] - p[u]
        for i, _ in who:
            side = np.cross(along, n[i])
            length = np.linalg.norm(side)
            if length > 1e-12:
                side /= length
                w = np.append(side, -side @ p[u])
                more = np.outer(w, w) * (along @ along) * (6. if len(who) == 1 else 1.2)
                q[u] += more
                q[v] += more
    alive = np.ones(len(tris), bool)
    gone = np.zeros(len(p), bool)
    stamp = [0] * len(p)
    heap = []

    def around(u):
        return {group[w] for i in of[u] for w in tris[i]} - {u}

    def offer(u, v):
        x = np.append(p[v], 1.)
        cost = float(x @ (q[u] + q[v]) @ x) + 1e-9 * float((p[u] - p[v]) @ (p[u] - p[v]))
        heapq.heappush(heap, (cost, u, v, stamp[u], stamp[v]))

    for u in range(len(p)):
        for v in around(u):
            offer(u, v)
    left, results = len(tris), []
    goals = [int(len(tris) * s) for s in shares]
    while goals:
        if left <= goals[0] or not heap:
            results.append(tris[alive].copy())
            goals.pop(0)
            continue
        _, u, v, su, sv = heapq.heappop(heap)
        if gone[u] or gone[v] or stamp[u] != su or stamp[v] != sv:
            continue
        shared = [i for i in of[u] if any(group[w] == v for w in tris[i])]
        if not shared or (u in border and (v not in border or len(shared) > 1)):
            continue
        # Each copy of the vertex goes to the copy of the other on its own side.
        to = {}
        for i in shared:
            mine = [w for w in tris[i] if group[w] == u]
            theirs = [w for w in tris[i] if group[w] == v]
            if len(mine) == 1 and len(theirs) == 1:
                to[mine[0]] = theirs[0]
        rest = [i for i in of[u] if i not in shared]
        if any(w not in to for i in rest for w in tris[i] if group[w] == u):
            continue
        fold = False
        for i in rest:
            g = [group[w] for w in tris[i]]
            x = [p[k] for k in g]
            y = [p[v] if k == u else p[k] for k in g]
            old, new = np.cross(x[1] - x[0], x[2] - x[0]), np.cross(y[1] - y[0], y[2] - y[0])
            if old @ new < .25 * np.linalg.norm(old) * np.linalg.norm(new) or new @ new < 1e-18:
                fold = True
                break
        if fold:
            continue
        for i in shared:
            alive[i] = False
            left -= 1
            for w in tris[i]:
                of[group[w]].discard(i)
        for i in rest:
            tris[i] = [to.get(w, w) for w in tris[i]]
            of[v].add(i)
        of[u] = set()
        gone[u] = True
        q[v] += q[u]
        stamp[v] += 1
        near = around(v)
        for w in near:
            offer(v, w)
            offer(w, v)
    return results


def main():
    names = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    for name in names or ('Light', 'Medium', 'Heavy'):
        began = time.time()
        meshes = read(ART / f'{name}.glb')
        openness(meshes)
        out, sums = bytearray(struct.pack('<4sI', b'WEAR', len(meshes))), np.zeros(1 + len(LEVELS), int)
        for m in meshes:
            places, back = np.unique(np.round(m['at'], 5), axis=0, return_inverse=True)
            back = back.reshape(-1)
            wear = edges(m, places, back)
            pair = np.stack([m['open'], wear], 1)
            levels = simplify(m, places, back, LEVELS)
            kind = MADE[m['name']]
            size, fibre, relief = CLOTH[kind]
            out += struct.pack('<Bfff', WEAVES.index(kind), 1 / (size * density(m)), fibre, relief)
            out += struct.pack('<I', len(m['at'])) + (np.clip(pair, 0, 1) * 255 + .5).astype(np.uint8).tobytes()
            out += struct.pack('<I', len(levels))
            for t in levels:
                out += struct.pack('<I', t.size) + t.astype('<u2').tobytes()
            sums += [len(m['tris'])] + [len(t) for t in levels]
            print(f"  {m['name']}: {len(m['tris'])} -> {[len(t) for t in levels]}, abierto {m['open'].mean():.2f}, canto {wear.mean():.2f}", flush=True)
        (ART / f'{name}.wear').write_bytes(out)
        print(name, 'triangulos', sums.tolist(), f'{len(out) // 1024} KiB, {time.time() - began:.0f} s', flush=True)


main()
