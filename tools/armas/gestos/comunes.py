"""Hand poses and moves that many weapons share. See Carbine.py for the units."""
import math

FRAME = ('Frame',)
BOTH = ('trigger', 'support')


def moved(at, by):
    return tuple(a+b for a, b in zip(at, by))


def pistol(dy=0., dz=0., index=(-.0025, .0500, .0540)):
    """The right hand on the pistol grip of piezas.py: finger on the trigger, and along the frame."""
    hold = dict(hand='right', at=(-.0150, .0260+dy, -.0360+dz), palm=(.004, -.0190, .066), back=(-.93, .0, -.37), fingers=(-.26, -.37, .93), touch=FRAME, thumb=dict(angles=(14, 16, 22), twist=(.1, .25, 1, -38)))
    return dict(trigger=dict(hold, index=dict(reach=moved(index, (0, dy, dz)), low=(-15, 0, 0, -26), **{'from': (30., 40., 20., -10.)})),
                ready=dict(hold, index=dict(angles=(2, 8, 5), spread=4)))


def loose():
    """Away from the weapon: at the vest, and simply off it."""
    return dict(
        pouch=dict(hand='left', at=(.150, -.330, .020), palm=(0, 0, 0), back=(.85, -.2, -.45), fingers=(-.2, .55, .80), touch=FRAME,
                   **{f: dict(angles=(38, 48, 26)) for f in ('index', 'middle', 'ring', 'pinky')}, thumb=dict(angles=(12, 22, 20))),
        free=dict(hand='left', at=(.170, -.120, .200), palm=(0, 0, 0), back=(.75, .5, -.2), fingers=(-.3, .35, .88), touch=FRAME,
                  index=dict(angles=(14, 22, 12)), middle=dict(angles=(20, 26, 14)), ring=dict(angles=(26, 30, 16)), pinky=dict(angles=(30, 32, 18)), thumb=dict(angles=(4, 10, 8))))


def under(at, **more):
    """The left hand under the handguard."""
    return dict(dict(hand='left', at=at, palm=(-.004, -.0190, .070), back=(.18, -.98, 0), fingers=(-.90, -.1, .42), touch=FRAME, thumb=dict(angles=(2, 10, 12), twist=(0, 1, .6, -14))), **more)


def round_magazine(at, **more):
    return dict(dict(hand='left', part='Magazine', at=at, palm=(-.004, -.0190, .068), back=(.96, -.20, .10), fingers=(-.05, .35, .93), touch=('Magazine',), thumb=dict(start=-15, twist=(0, 0, 1, 15))), **more)


def hook(at, **more):
    """Fingers hooked behind a charging handle on the left."""
    return dict(dict(hand='left', part='Handle', at=at, palm=(-.012, -.010, .118), back=(.55, .80, .20), fingers=(-.62, .25, -.74), touch=('Handle',),
                     index=dict(angles=(28, 62, 34)), middle=dict(angles=(34, 64, 34)), ring=dict(angles=(44, 66, 34)), pinky=dict(angles=(52, 66, 34)), thumb=dict(angles=(8, 20, 24))), **more)


def palm(at, **more):
    """An open hand flat against the left side."""
    return dict(dict(hand='left', at=at, palm=(-.004, -.0190, .075), back=(.98, .10, .10), fingers=(-.05, .60, .80), touch=FRAME,
                     index=dict(angles=(4, 10, 8)), middle=dict(angles=(4, 10, 8)), ring=dict(angles=(8, 12, 8)), pinky=dict(angles=(12, 14, 8)), thumb=dict(angles=(10, 12, 10))), **more)


def draw(k=1., heavy=1.):
    """It comes up from below, passes a little and settles. k: how long; heavy: how much it weighs."""
    keys = [[0, .010, -.300, -.060, -34, 16, 26], [.06, .006, -.150, -.020, -16, 8, 16], [.145, 0, .008, .012, 4.5, -1.5, -4], [.25, 0, -.003, -.003, -1.2, .4, 1.2], [.36, 0, 0, 0, 0, 0, 0]]
    return dict(gun=[[t*k]+[v*(heavy if 0 < t < .36 and i > 1 else 1) for i, v in enumerate(row, 1)] for t, *row in keys]+[[.70, 0, 0, 0, 0, 0, 0]],
                left=[[0, .02, 'free'], [.17*k, .7, 'support']], right=[[0, .1, 'ready'], [.22*k, .7, 'trigger']])


def photos(*extra):
    return [(('trigger',), (1, .3, .1), (0, .04, .0), .26), (('trigger',), (-1, .2, .3), (0, .04, .0), .26), (BOTH, (1, .25, .1), (0, .08, .15), .50),
            (BOTH, (-1, .25, .1), (0, .08, .15), .50), (BOTH, (.3, -.8, .4), (0, .05, .15), .50), *extra]


def _turned(kind, about, degrees, move):
    """A key for a piece turned about a line: roll about z through (0, y), pitch about x through (y, z)."""
    a = -math.radians(degrees)
    c, s = math.cos(a), math.sin(a)
    if kind == 'roll':
        x, y = 0., about
        o = (x-(x*c-y*s), y-(x*s+y*c), 0.)
        turn = (0, 0, degrees)
    else:
        y, z = about
        o = (0., y-(y*c-z*s), z-(y*s+z*c))
        turn = (degrees, 0, 0)
    return [round(p+q, 5) for p, q in zip(o, move)]+list(turn)


def swung(kind, about, keys, steps=5):
    """Keys of a hinged piece from (moment, degrees[, (left, up, ahead)]): it goes round its pin, not across."""
    out = []
    full = [(k[0], k[1], k[2] if len(k) > 2 else (0, 0, 0)) for k in keys]
    for (t0, d0, m0), (t1, d1, m1) in zip(full, full[1:]):
        n = steps if d0 != d1 else 1
        for i in range(n):
            u = i/n
            v = u*u*(3-2*u) if n > 1 else u
            out.append([round(t0+(t1-t0)*u, 4)]+_turned(kind, about, d0+(d1-d0)*v, [a+(b-a)*v for a, b in zip(m0, m1)]))
    t, d, m = full[-1]
    return out+[[t]+_turned(kind, about, d, m)]
