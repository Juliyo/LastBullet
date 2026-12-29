"""The left arm of a pilot in first person, as a field: bones, hand, glove.

Rest pose, in metres: the wrist at the origin, the fingers towards +Z, the
back of the hand up (+Y) and the thumb towards -X (a left hand, palm down,
points its thumb to the right, and +X is left in the view models).
"""
import numpy as np

from sdf import (along, box, capsule, cells, common, cut, ellipsoid, frame, noise, oval, smoothstep, sphere, union, vec)

# Joints: where each begins; the last of a finger is its tip.
FINGERS = {
    'thumb': [(-.020, -.010, .020), (-.0445, -.0185, .0540), (-.0610, -.0225, .0850), (-.0720, -.0245, .1130)],
    'index': [(-.0265, .0015, .0945), (-.0300, -.0005, .1385), (-.0318, -.0025, .1645), (-.0328, -.0045, .1880)],
    'middle': [(-.0040, .0030, .0975), (-.0045, .0015, .1465), (-.0048, -.0008, .1760), (-.0050, -.0030, .2010)],
    'ring': [(.0165, .0010, .0930), (.0190, -.0005, .1375), (.0205, -.0025, .1650), (.0213, -.0045, .1890)],
    'pinky': [(.0345, -.0035, .0845), (.0400, -.0050, .1190), (.0432, -.0065, .1385), (.0452, -.0080, .1590)],
}
# Half widths at each of those joints.
RADII = {
    'thumb': (.0150, .0122, .0112, .0092),
    'index': (.0111, .0098, .0088, .0073),
    'middle': (.0113, .0100, .0090, .0075),
    'ring': (.0107, .0094, .0085, .0071),
    'pinky': (.0096, .0083, .0075, .0063),
}
ELBOW = (.012, -.010, -.330)
UP = {'thumb': (-.62, .74, -.20)}


def names():
    out = [('forearm', None, ELBOW, (0, 0, 0)), ('twist', 'forearm', tuple(np.array(ELBOW)*.45), (0, 0, 0)), ('hand', 'forearm', (0, 0, 0), (-.004, .003, .0975))]
    for f, j in FINGERS.items():
        for i in range(3):
            out.append((f'{f}{i+1}', 'hand' if i == 0 else f'{f}{i}', j[i], j[i+1]))
    return out


def finger(p, f, grow=0.):
    j, r = FINGERS[f], RADII[f]
    up = UP.get(f, (0, 1, 0))
    d = None
    for i in range(3):
        a, b = np.array(j[i]), np.array(j[i+1])
        ra, rb = r[i], r[i+1]
        if i == 2:  # the tip ends before its joint, rounded
            b = b-(b-a)/np.linalg.norm(b-a)*rb*.95
        s = oval(p, a, b, (ra*.98+grow, ra*.93+grow), (rb*1.02+grow, rb*.92+grow), up)
        # The pad under each phalanx.
        x = frame(a, b, up)
        mid = a*.5+b*.5-x[1]*ra*.32
        s = union(s, ellipsoid(p, mid, (ra*.84+grow, ra*.74+grow, np.linalg.norm(b-a)*.44+grow), x), .004)
        d = s if d is None else union(d, s, .0055)
        if i:   # the joint is a little wider than what it joins
            d = union(d, ellipsoid(p, a+x[1]*ra*.06, (ra*1.0+grow, ra*.95+grow, ra*1.1+grow), x), .006)
    return d


def palm(p, grow=0.):
    """Of the hand without its fingers, and the forearm."""
    d = None
    for f, wrist, r0 in (('index', (-.0125, .0015, .012), .0125), ('middle', (-.0030, .0035, .008), .0130), ('ring', (.0075, .0020, .008), .0125), ('pinky', (.0160, -.0015, .010), .0115)):
        knuckle = np.array(FINGERS[f][0])
        s = oval(p, wrist, knuckle, (r0+grow, r0*.95+grow), (RADII[f][0]*1.10+grow, RADII[f][0]*1.0+grow))
        d = s if d is None else union(d, s, .009)
    # The ball of the thumb, the outer edge of the hand and the hollow between.
    d = union(d, oval(p, (-.013, -.008, .010), (-.0410, -.0165, .0530), (.0150+grow, .0145+grow), (.0130+grow, .0122+grow), (-.5, .8, 0)), .012)
    d = union(d, ellipsoid(p, (.0225, -.0125, .037), (.0130+grow, .0110+grow, .030+grow)), .010)
    d = union(d, ellipsoid(p, (.0040, -.0125, .078), (.036+grow, .0095+grow, .0180+grow)), .012)
    # What fills the palm between them.
    d = union(d, ellipsoid(p, (.0010, -.0070, .047), (.026+grow, .0105+grow, .040+grow)), .012)
    # The web between thumb and index.
    d = union(d, capsule(p, (-.0270, -.0060, .0700), (-.0400, -.0140, .0560), .0062+grow, .0070+grow), .014)
    # Wrist and forearm: flat at the wrist, round below the elbow.
    d = union(d, oval(p, (0, -.002, -.030), (0, -.001, .012), (.0262+grow, .0180+grow), (.0250+grow, .0170+grow)), .012)
    d = union(d, oval(p, (.004, -.004, -.150), (0, -.002, -.030), (.0372+grow, .0318+grow), (.0258+grow, .0182+grow)), .015)
    d = union(d, oval(p, ELBOW, (.004, -.004, -.150), (.0455+grow, .0430+grow), (.0376+grow, .0322+grow)), .02)
    # The two bones that show on the outer side of the wrist.
    d = union(d, ellipsoid(p, (.0185, .0060, -.016), (.0085+grow, .0085+grow, .012+grow)), .012)
    return d


def knuckles(p, d, amount=1.):
    for f in ('index', 'middle', 'ring', 'pinky'):
        a = np.array(FINGERS[f][0])+(0, .0030, -.002)
        d = union(d, ellipsoid(p, a, (.0088, .0084, .0125)), .009)
    return d


def bare(p):
    """Skin: what a fingerless glove shows."""
    d = knuckles(p, palm(p))
    for f in FINGERS:
        d = union(d, finger(p, f), .0055 if f != 'thumb' else .008)
    return d


def place(p, f):
    """Along a finger: 0..1 the first phalanx, 1..2 the second, 2..3 the last;
    and its frame there: across, up."""
    j = FINGERS[f]
    up = UP.get(f, (0, 1, 0))
    s = np.full(len(p), -9., 'f4')
    best = np.full(len(p), 9., 'f4')
    x, y = np.zeros(len(p), 'f4'), np.zeros(len(p), 'f4')
    for i in range(3):
        t, off = along(p, j[i], j[i+1])
        far = np.linalg.norm(off, axis=1)
        a = frame(j[i], j[i+1], up)
        near = far < best
        best = np.where(near, far, best)
        s = np.where(near, i+np.clip(t, -.6 if i == 0 else 0, 1.3 if i == 2 else 1), s)
        x = np.where(near, off @ a[0], x)
        y = np.where(near, off @ a[1], y)
    return s, x, y, best


def which(p):
    """The finger each point belongs to (or -1), and where on it."""
    best = np.full(len(p), 1e9, 'f4')
    who = np.full(len(p), -1)
    s, x, y = np.zeros((3, len(p)), 'f4')
    for i, f in enumerate(FINGERS):
        a, b, c, far = place(p, f)
        far = far-np.interp(np.clip(a, 0, 3), range(4), RADII[f])
        far = far+np.maximum(0, -a)*.02     # behind the knuckle it is the palm's
        near = far < best
        best = np.where(near, far, best)
        who = np.where(near, i, who)
        s, x, y = np.where(near, a, s), np.where(near, b, x), np.where(near, c, y)
    who = np.where((s < 0) | (best > .02), -1, who)
    return who, s, x, y


def weights(p):
    """Bones and weights, four at most, the same order as names()."""
    order = [n[0] for n in names()]
    w = np.zeros((len(p), len(order)), 'f4')
    who, s, x, y = which(p)
    elbow, twist = p[:, 2], 0
    # The forearm twists little by little towards the wrist.
    half = smoothstep(-.26, -.045, p[:, 2])
    hand = smoothstep(-.026, .012, p[:, 2])
    w[:, 0], w[:, 1], w[:, 2] = (1-half)*(1-hand), half*(1-hand), hand
    for i, f in enumerate(FINGERS):
        a, _, up, far = place(p, f)
        r = np.interp(np.clip(a, 0, 3), range(4), RADII[f])
        # Of which finger, softly, in the web between them.
        others = np.full(len(p), 9., 'f4')
        for g in FINGERS:
            if g != f:
                b, _, _, away = place(p, g)
                others = np.minimum(others, away-np.interp(np.clip(b, 0, 3), range(4), RADII[g]))
        mine = smoothstep(-.0045, .0045, others-(far-r))
        root = (-.42, .30) if f == 'thumb' else (-.24, .24)
        on = smoothstep(root[0], root[1], a)*mine*smoothstep(.022, .010, far-r)
        first = 1-smoothstep(.82, 1.18, a)
        third = smoothstep(1.82, 2.18, a)
        k = 3+3*i
        w *= (1-on)[:, None]
        w[:, k] += on*first
        w[:, k+1] += on*(1-first-third)
        w[:, k+2] += on*third
    top = np.argsort(-w, axis=1)[:, :4]
    v = np.take_along_axis(w, top, 1)
    v[v < .01] = 0
    v /= v.sum(1, keepdims=True)
    return top.astype('i4'), v
