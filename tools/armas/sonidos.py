"""When each piece of a weapon sounds during a reload, read from how the pieces move.

python tools/armas/sonidos.py     writes it into every art/fp/<weapon>.json
"""
import json
import math
import os
import sys

# What the movement of the pieces does not tell.
EXTRA = {
    ('Sniper', 'empty'): [(.105, 'click'), (.805, 'click')],
    ('Rocket', 'reload'): [(.708, 'spin'), (.945, 'click')],
    ('Rocket', 'empty'): [(.848, 'click')],
}
SHELLS = {'Shotgun'}


def away(k, turning=True):
    far = math.dist(k[1:4], (0, 0, 0)) > .0035
    return far or (turning and any(abs((a+180) % 360-180) > 3 for a in k[4:7]))


def trips(keys, moved):
    """(leaves, comes back) of a piece; None for one that starts away."""
    out, left = [], None if not moved(keys[0]) else -1
    for a, b in zip(keys, keys[1:]):
        if left is None and moved(b):
            left = a[0]
        elif left is not None and not moved(b):
            out.append((None if left < 0 else left, b[0]))
            left = None
    return out


def sounds(name, clip, parts):
    out = list(EXTRA.get((name, clip), []))
    sliding = lambda k: abs(k[3]) > .012
    for part, keys in parts.items():
        if part == 'Magazine':
            for a, b in trips(keys, away)[:None if name in SHELLS else 1]:
                out += [(b, 'shell')] if name in SHELLS else [(a, 'out'), (b, 'in')]
        elif part in ('Handle', 'Bolt', 'Slide'):
            for a, b in trips(keys, sliding):
                out += ([(a, 'back')] if a is not None else [])+[(b, 'home')]
        elif part == 'Cover' and name == 'Machine':
            for a, b in trips(keys, away):
                out += [(a, 'cover'), (b, 'cover')]
        elif part == 'Belt':
            out += [(b, 'belt') for a, b in trips(keys, away)]
        elif part == 'Release' and name not in SHELLS:
            out += [(a[0], 'click') for a, b in zip(keys, keys[1:]) if not any(a[1:7]) and any(b[1:7])]
    kept = []
    for t, kind in sorted(out):
        if not any(k == kind and t-u < .03 for u, k in kept):
            kept.append((round(t, 4), kind))
    return kept


def add(name, data):
    for clip in ('reload', 'empty'):
        if clip in data['clips']:
            data['clips'][clip]['sounds'] = sounds(name, clip, data['clips'][clip].get('parts', {}))
    return data


if __name__ == '__main__':
    folder = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'art', 'fp')
    for f in sorted(os.listdir(folder)):
        path = os.path.join(folder, f)
        if f.endswith('.json') and 'clips' in (data := json.load(open(path))):
            json.dump(add(f[:-5], data), open(path, 'w', newline='\n'), separators=(',', ':'))
            for c in ('reload', 'empty'):
                if c in data['clips']:
                    print(f[:-5], c, data['clips'][c]['sounds'])
