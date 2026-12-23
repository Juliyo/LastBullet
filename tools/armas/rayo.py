"""The healing beam of the Medium: a white medical tool with a live screen and an emitter that turns.

blender -b --python tools/armas/rayo.py
Beam axis at y=.075, tip at z=.420; the left hand holds a bar at its side.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import Gun
from piezas import *

g = Gun('Healer')
look(g, paint=('f1f2ee', .52, 0., .3, ('c4c8c8', .50, 0.)), accent=('19a88c', .40, 0., .9, ('5c6063', .38, 1.)), alloy=('5a626b', .36, 1., .8, ('b4b8bc', .24, 1.)))
AX = .075


def egg(w, low, high, k=2.8):
    return oval(w, low, high, 40, k)


# -- body: a smooth white shell with a dark waist -------------------------------------------------
body = g.loft('body', [(-.1080, egg(.0180, .0560, .0940)), (-.1020, egg(.0270, .0440, .1060)), (-.0800, egg(.0330, .0350, .1140)), (.0000, egg(.0360, .0310, .1180)), (.1000, egg(.0370, .0300, .1180)), (.1500, egg(.0350, .0330, .1150)), (.1580, egg(.0320, .0370, .1110))], 'paint', bevel=0)
g.minus(body, [g.slab('panel', [(-.0500, .0560), (.0560, .0560), (.0680, .0680), (.0680, .0900), (-.0500, .0900)], s*.0420-.0080, s*.0420+.0080, bevel=0, corner=.006) for s in (1, -1)]+[
    g.box('seam', (-.05, .0745, -.12), (.05, .0755, -.0560), bevel=0)])
for s in (1, -1):
    a, b = sorted((s*.0320, s*.0338))
    g.slab('plate', [(-.0480, .0580), (.0550, .0580), (.0660, .0690), (.0660, .0880), (-.0480, .0880)], a, b, 'polymer', bevel=.0006, corner=.005)
    for i in range(6):
        g.slab('slot', [(-.0400+i*.0090, .0640), (-.0360+i*.0090, .0640), (-.0300+i*.0090, .0820), (-.0340+i*.0090, .0820)], *sorted((s*.0332, s*.0344)), 'black', bevel=.0004)
g.slab('squad', [(.0260, .0650), (.0520, .0650), (.0580, .0710), (.0580, .0740), (.0260, .0740)], .0332, .0350, 'squad', bevel=.0005, corner=.0012)
g.slab('squad', [(.0260, .0650), (.0520, .0650), (.0580, .0710), (.0580, .0740), (.0260, .0740)], -.0350, -.0332, 'squad', bevel=.0005, corner=.0012)
# A raised cross on the right, one more on the left behind the plate.
for s in (1, -1):
    x0, x1 = sorted((s*.0350, s*.0392))
    for w, h in ((.0030, .0090), (.0090, .0030)):
        g.box('cross', (x0, .0750-h, .1150-w), (x1, .0750+h, .1150+w), 'accent', bevel=.0010)
g.turned('waist', [(.1540, .0330), (.1560, .0360), (.1760, .0360), (.1780, .0330)], (0, AX, 0), stuff='black', sides=48, bevel=.0008)
for i in range(24):
    a = 2*math.pi*i/24
    o = g.box('rib', (.0350, -.0014, .1590), (.0370, .0014, .1730), 'rubber', bevel=.0004, segments=1)
    g.turn(o, (0, 0, math.degrees(a)), (0, 0, 0))
    g.move(o, (0, AX, 0))
g.turned('cap', [(-.1160, .0100), (-.1140, .0130), (-.1040, .0130)], (0, AX, 0), stuff='accent', sides=30, bevel=.0008)

# -- the vial: what it heals with, seen through glass --------------------------------------------------
g.turned('fluid', [(.0290, .0112), (.1210, .0112)], (0, .1290, 0), stuff='accent', sides=28, bevel=.0008)
for a, b in ((.0180, .0300), (.1200, .1320)):
    g.turned('ring', [(a, .0120), (a+.0010, .0140), (b-.0010, .0140), (b, .0120)], (0, .1290, 0), stuff='alloy', sides=32, bevel=.0008)
    g.slab('saddle', [(a+.0010, .1080), (b-.0010, .1080), (b-.0010, .1290), (a+.0010, .1290)], -.0125, .0125, 'alloy', bevel=.0014, segments=3)
for i in range(5):       # marks that shine along it
    g.turned('mark', [(.0420+i*.0140, .0115), (.0450+i*.0140, .0115)], (0, .1290, 0), stuff='light', sides=28, bevel=0)
g.tube('hose', [(0, .1290, .1310), (0, .1310, .1420), (.0080, .1250, .1560), (.0200, .1100, .1680), (.0260, .1000, .1800)], .0040, 'rubber', sides=14)

# -- the screen, leaning towards who holds it -------------------------------------------------------------
LEAN = 38
bezel = g.box('bezel', (-.0190, -.0245, -.0050), (.0190, .0245, .0050), 'paint', bevel=.0030, segments=4)
dark = g.box('glass', (-.0160, -.0208, -.0057), (.0160, .0208, -.0040), 'black', bevel=.0008)
key = g.turned('key', [(-.0060, .0010), (-.0048, .0013)], (0, -.0226, 0), stuff='accent', sides=16, bevel=0)
for o in (bezel, dark, key):
    g.turn(o, (LEAN, 0, 0), (0, 0, 0))
    g.move(o, (0, .1290, -.0260))
g.slab('neck', [(-.0360, .1080), (-.0060, .1080), (-.0080, .1290), (-.0300, .1200)], -.0150, .0150, 'alloy', bevel=.0020, segments=3)

# -- neck and emitter: three claws that go round a lens -------------------------------------------------------
g.turned('neck', [(.1760, .0290), (.2300, .0250), (.2700, .0250), (.2720, .0230)], (0, AX, 0), stuff='paint', sides=48, bevel=.0010)
g.turned('collar', [(.2300, .0262), (.2310, .0275), (.2400, .0275), (.2410, .0262)], (0, AX, 0), stuff='accent', sides=48, bevel=.0005)
V = 'Vent'
g.turned('rotor', [(.2740, .0225), (.2760, .0260), (.2960, .0260), (.2990, .0230)], (0, AX, 0), stuff='alloy', part=V, sides=42, bevel=.0008)
for i in range(3):
    o = g.slab('claw', [(.2820, .0200), (.3000, .0215), (.3500, .0275, .010), (.4000, .0200, .008), (.4200, .0110), (.4170, .0090), (.3960, .0140, .006), (.3500, .0195, .010), (.3000, .0150)], -.0048, .0048, 'paint', V, .0016, 3)
    c = g.slab('tip', [(.4020, .0150), (.4200, .0100), (.4180, .0080), (.3990, .0126)], -.0053, .0053, 'accent', V, .0006, corner=.0006)
    w = g.slab('wire', [(.3050, .0216), (.3500, .0268, .008), (.3950, .0202), (.3950, .0212), (.3500, .0286, .008), (.3050, .0228)], -.0014, .0014, 'light', V, .0002)
    for p in (o, c, w):
        g.turn(p, (0, 0, 120*i), (0, 0, 0))
        g.move(p, (0, AX, 0))
g.turned('lens', [(.2980, .0140), (.3060, .0140), (.3120, .0110), (.3150, .0050)], (0, AX, 0), stuff='light', sides=30, bevel=0)
g.turned('stem', [(.2960, .0165), (.3040, .0165), (.3050, .0150)], (0, AX, 0), stuff='steel', part=V, sides=30, bevel=.0004)

# -- the bar for the other hand --------------------------------------------------------------------------------
g.slab('arm', [(.1980, .0560), (.2220, .0560), (.2220, .0800), (.1980, .0800)], .0180, .0420, 'alloy', bevel=.0030, segments=3, corner=.004)
rows = [(.0400, .0100), (.0430, .0118)]
for i in range(8):       # its ribs, in one piece with it
    z = .0500+i*.0088
    rows += [(z-.0012, .0118), (z, .0131), (z+.0042, .0131), (z+.0054, .0118)]
g.turned('bar', rows+[(.1230, .0118), (.1260, .0105)], (0, .0660, .2100), 'x', 'rubber', sides=30, bevel=0)
g.turned('stop', [(.1240, .0130), (.1255, .0150), (.1310, .0150), (.1330, .0125)], (0, .0660, .2100), 'x', 'accent', sides=30, bevel=.0010)

# -- grip, with its trigger ------------------------------------------------------------------------------------------
g.slab('lower', [(-.0600, .0360), (-.0540, .0480), (.1080, .0480), (.1140, .0360), (.1060, .0300), (-.0480, .0300)], -.0170, .0170, 'polymer', bevel=.0024, segments=3)
trigger(g, -.0200)
grip(g, -.0200, 0., 'rubber', 'paint')

g.text('LAZO', (.0342, .0850, -.0100), .0060, 1, 'pale')
g.save()
