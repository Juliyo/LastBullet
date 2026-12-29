"""Hands on the healing beam: one on the grip, the other round the bar at its side."""
from comunes import *

SCALE, WEARER = .86, 'Medium'
EXTRA = dict(muzzle=(0, .075, .430), cycle=(0, 0, 0), holdsOpen=False, vent=(0, .075, 0), further=(.020, .010, .110),
             screen=dict(at=(0, .1290+.0060*.6157, -.0260-.0060*.7880), size=(.0294, .0392), lean=38))
BAR = dict(hand='left', at=(.0850, .0790, .2060), palm=(-.004, -.0190, .072), back=(.10, .90, -.42), fingers=(-.15, .42, .90), touch=FRAME, thumb=dict(angles=(14, 26, 26), twist=(0, 1, .6, -10)))
GRIPS = {
    **pistol(-.0200, index=(-.0045, .0470, .0540)), **loose(),
    'support': BAR,
    'tap': dict(hand='left', at=(.0080, .1310, -.0420), palm=(-.002, -.0120, .150), back=(.62, .74, -.25), fingers=(-.62, .35, .70), touch=FRAME, index=dict(angles=(6, 12, 8)), middle=dict(angles=(40, 52, 30)), ring=dict(angles=(50, 58, 32)), pinky=dict(angles=(54, 60, 32)), thumb=dict(angles=(14, 26, 26), twist=(0, 1, .6, -6))),
}
PHOTOS = photos((('trigger', 'support'), (1, .6, .2), (.02, .07, .16), .40), (('ready', 'tap'), (.6, .7, -.8), (0, .10, .0), .36))
CLIPS = {
    'draw': draw(1.),
    # A look at the vial, and a tap on the screen.
    'inspect': dict(
        gun=[[0, 0, 0, 0, 0, 0, 0], [.12, -.002, -.006, 0, -1, 0, 2], [.60, .050, .056, .070, 9, 26, -16], [.90, .054, .060, .074, 10, 29, -20], [1.35, .052, .058, .072, 9, 27, -17], [1.75, .040, .050, .080, 14, 6, -4], [2.02, .040, .046, .078, 13, 6, -4], [2.08, .040, .049, .080, 14, 6, -4], [2.55, .040, .050, .080, 14, 6, -4],
             [2.95, .004, .010, .006, 2, -1, 2], [3.10, -.001, -.005, -.001, -1, .4, -1], [3.25, 0, 0, 0, 0, 0, 0]],
        left=[[0, 1.40, 'support'], [1.98, 2.10, 'tap'], [2.60, 3.25, 'support']], right=[[0, 2.9, 'ready'], [3.05, 3.25, 'trigger']], parts={}),
}
