"""Hands on the shotgun: the right one goes with the lever, the left one feeds it from below."""
from comunes import *

SCALE, WEARER = .92, 'Medium'
PIN, OPEN = (.0130, -.0070), 44
EXTRA = dict(muzzle=(0, .060, .658), cycle=(0, 0, 0), cycleTime=.06, holdsOpen=False, aimAhead=.150)
WRIST = dict(hand='right', at=(-.0155, .0040, -.1200), palm=(.004, -.0190, .064), back=(-.96, .06, -.26), fingers=(-.20, -.26, .94), touch=FRAME, thumb=dict(angles=(14, 18, 24), twist=(.1, .25, 1, -30)))
GRIPS = {
    **loose(),
    'trigger': dict(WRIST, index=dict(reach=(-.0025, .0010, -.0390), low=(-15, 0, 0, -26), **{'from': (30., 40., 20., -10.)})),
    'ready': dict(WRIST, index=dict(angles=(2, 8, 5), spread=4)),
    'lever': dict(WRIST, part='Lever', index=dict(angles=(14, 24, 14))),
    'support': under((.002, .0075, .222)),
    # Three shells in the palm; then the thumb sends them in.
    'shells': under((.004, .0215, .1300), part='Magazine', touch=('Magazine',), back=(.42, -.90, .05), fingers=(-.72, -.05, .68), thumb=dict(angles=(10, 14, 16), twist=(0, 1, .6, -10))),
    'gate': under((.004, .0030, .0100), back=(.42, -.90, .05), fingers=(-.72, -.05, .68), index=dict(angles=(30, 40, 22)), middle=dict(angles=(34, 44, 24)), ring=dict(angles=(38, 48, 26)), pinky=dict(angles=(42, 50, 28)), thumb=dict(angles=(2, 6, 6), twist=(0, 1, .6, -24))),
}
PHOTOS = photos((('trigger',), (.2, -.7, .6), (0, .02, -.06), .30), (('support', 'lever'), (-1, .1, .2), (0, .03, .0), .40), (('trigger', 'gate'), (1, -.5, .1), (0, .03, .0), .40), (('trigger', 'shells'), (1, -.6, .1), (0, .03, .06), .40))


def work(*keys):
    """(moment, 0..1 open): the lever, and all that it moves."""
    k = [(t, o) for t, o in keys]
    return dict(Lever=swung('pitch', PIN, [(t, OPEN*o) for t, o in k]), Bolt=[[t, 0, 0, -.054*o, 0, 0, 0] for t, o in k],
                Hammer=swung('pitch', (.058, -.070), [(t, 30*o) for t, o in k]))


def fly(t0, end):
    """The empty shell, out of the port."""
    way = [(0, 0, .0600, .0050, 0, 0), (.04, -.012, .064, .000, 40, 10), (.10, -.110, .120, -.020, 200, 60), (.20, -.270, .060, -.050, 480, 150), (.33, -.440, -.260, -.080, 820, 240)]
    return [[0, 0, .06, .005, 0, 0, 0, 0], [t0-.001, 0, .06, .005, 0, 0, 0, 0]]+[[round(t0+t, 3), x, y, z, 0, a, b, 1] for t, x, y, z, a, b in way]+[[round(t0+.331, 3), 0, .06, .005, 0, 820, 240, 0], [end, 0, .06, .005, 0, 820, 240, 0]]


# Relative to where they rest, inside the tube.
FROM, NEAR, IN = [.115, -.290, -.140, -26, 8, 18], [.006, -.058, -.155, 9, 0, 0], [0, -.012, -.040, 3, 0, 0]


def load(t):
    """One push of three, from the vest at t to the tube at t + .30."""
    return [[t, *FROM, 0], [round(t+.001, 3), *FROM, 1], [round(t+.030, 3), *FROM, 1], [round(t+.125, 3), .040, -.120, -.150, -4, 4, 8, 1], [round(t+.175, 3), *NEAR, 1], [round(t+.235, 3), *IN, 1], [round(t+.262, 3), 0, 0, 0, 0, 0, 0, 1]]


def door(*times):
    keys = [[0, 0, 0, 0, 0, 0, 0]]
    for t in times:
        keys += [[round(t+.165, 3), 0, 0, 0, 0, 0, 0], [round(t+.195, 3), 0, .006, .002, -14, 0, 0], [round(t+.250, 3), 0, .006, .002, -14, 0, 0], [round(t+.275, 3), 0, 0, 0, 0, 0, 0]]
    return keys+[[1, 0, 0, 0, 0, 0, 0]]


def hands(*times):
    out = [[0, .02, 'support']]
    for t in times:
        out += [[round(t+.030, 3), round(t+.190, 3), 'shells'], [round(t+.225, 3), round(t+.250, 3), 'gate']]
    return out


def bumps(*times):
    out = []
    for t in times:
        out += [[round(t+.10, 3), .040, .092, .074, 15, -2, -50], [round(t+.185, 3), .041, .094, .072, 16, -2, -52], [round(t+.235, 3), .039, .104, .080, 19, -3, -50], [round(t+.29, 3), .040, .094, .074, 15, -2, -51]]
    return out


CLIPS = {
    # In time with its sound: open at .37, home at .50.
    'cycle': dict(
        gun=[[0, 0, 0, 0, 0, 0, 0], [.20, 0, 0, 0, 0, 0, 0], [.29, .003, .010, .002, 2, 0, -2], [.38, .006, .026, -.006, 9, -1, -6], [.44, .005, .022, -.002, 7, -1, -5], [.505, .001, -.006, .006, -3, 0, 2], [.60, 0, .002, 0, 1, 0, -.5], [.74, 0, 0, 0, 0, 0, 0]],
        left=[[0, .9, 'support']], right=[[0, .16, 'trigger'], [.25, .54, 'lever'], [.66, .9, 'trigger']],
        parts=dict(work((0, 0), (.255, 0), (.375, 1), (.425, 1), (.500, 0), (.74, 0)), Shell=fly(.345, .74))),
    'reload': dict(
        gun=[[0, 0, 0, 0, 0, 0, 0], [.04, .003, -.003, .005, -1.5, 1, 3]]+bumps(.115, .455)+[[.86, .018, .040, .030, 5, 1, -18], [.94, -.001, -.006, -.001, -1.5, 0, 3], [1, 0, 0, 0, 0, 0, 0]],
        left=hands(.105, .445)+[[.88, 1, 'support']], right=[[0, .04, 'trigger'], [.10, .88, 'ready'], [.96, 1, 'trigger']],
        parts=dict(Magazine=[[0, 0, 0, 0, 0, 0, 0, 1]]+load(.105)+load(.445)+[[1, 0, 0, 0, 0, 0, 0, 1]], Release=door(.105, .445))),
    # Empty: the same, quicker, and the lever.
    'empty': dict(
        gun=[[0, 0, 0, 0, 0, 0, 0], [.03, .003, -.003, .005, -1.5, 1, 3]]+bumps(.075, .375)+[[.745, .022, .056, .036, 7, 1, -22], [.80, .008, .030, -.004, 10, -1, -8], [.85, .002, -.006, .006, -3, 0, 2], [.92, 0, .002, 0, 1, 0, -.5], [1, 0, 0, 0, 0, 0, 0]],
        left=hands(.075, .375)+[[.780, 1, 'support']], right=[[0, .02, 'trigger'], [.08, .64, 'ready'], [.71, .87, 'lever'], [.95, 1, 'trigger']],
        parts=dict(work((0, 0), (.725, 0), (.795, 1), (.815, 1), (.850, 0), (1, 0)), Magazine=[[0, 0, 0, 0, 0, 0, 0, 1]]+load(.075)+load(.375)+[[1, 0, 0, 0, 0, 0, 0, 1]], Release=door(.075, .375))),
    'draw': draw(1., 1.1),
    # Its left side, and the lever half open to see that there is one inside.
    'inspect': dict(
        gun=[[0, 0, 0, 0, 0, 0, 0], [.12, -.002, -.006, 0, -1, 0, 2], [.55, .085, .070, .060, 13, 40, -26], [.80, .090, .074, .062, 14, 43, -30], [1.45, .088, .072, .062, 13, 41, -27], [1.95, .050, .060, .090, 9, -16, 30], [2.20, .052, .066, .080, 13, -17, 32], [2.75, .052, .064, .080, 12, -17, 31], [2.95, .048, .052, .092, 6, -15, 27], [3.40, .004, .010, .006, 2, -2, 4], [3.56, -.001, -.005, -.002, -1, .5, -1], [3.7, 0, 0, 0, 0, 0, 0]],
        left=[[0, 3.7, 'support']], right=[[0, 1.6, 'ready'], [1.9, 3.0, 'lever'], [3.3, 3.7, 'trigger']],
        parts=work((0, 0), (1.98, 0), (2.20, .7), (2.72, .7), (2.90, 0), (3.7, 0))),
}
