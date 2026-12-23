"""The launcher of the Heavy: a white tube with a drum of five that turns after each round.

blender -b --python tools/armas/lanzacohetes.py
Barrel axis at y=.066, muzzle at z=.465, optical centre at y=.146; the drum turns about y=.018.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import Gun
from piezas import *

g = Gun('Rocket')
look(g, paint=('dcd8cc', .42, 0., 1., ('5c6063', .38, 1.)), accent=('e0a51c', .44, 0., 1., ('5c6063', .38, 1.)), alloy=('3a4048', .42, 1., .9, ('a4a7aa', .28, 1.)))
AX, DY, SY = .066, .018, .146
Z0, Z1 = .1060, .2140          # the drum
M = 'Magazine'

# -- rear tube, that rests on the shoulder ---------------------------------------------------
g.turned('rear', [(-.2700, .0400), (-.2680, .0440), (.0840, .0440), (.0900, .0420)], (0, AX, 0), stuff='paint', sides=48, bevel=.0008)
bell = g.turned('bell', [(-.3500, .0560), (-.3460, .0590), (-.3340, .0590), (-.3060, .0470), (-.2900, .0440), (-.2600, .0465), (-.2560, .0465), (-.2560, .0380), (-.3000, .0330), (-.3420, .0500), (-.3500, .0520)], (0, AX, 0), stuff='alloy', sides=48, bevel=.0008)
g.turned('dark', [(-.3000, .0345), (-.2900, .0345)], (0, AX, 0), stuff='black', sides=36, bevel=0)
for i in range(6):
    a = math.pi*(i+.5)/3
    x, y = .0565*math.cos(a), AX+.0565*math.sin(a)
    g.turned('stud', [(-.3480, .0030), (-.3420, .0036), (-.3360, .0036)], (x, y, 0), stuff='steel', sides=12, bevel=0)
for z in (-.2300, .0600):          # bands that hold it
    g.turned('band', [(z, .0440), (z+.0010, .0465), (z+.0170, .0465), (z+.0180, .0440)], (0, AX, 0), stuff='black', sides=48, bevel=.0005)
    g.box('buckle', (.0440, AX-.0110, z+.0030), (.0490, AX+.0110, z+.0150), 'alloy', bevel=.0012)
    g.screw((.0490, AX, z+.0090), r=.0034)
g.loft('pad', [(-.2050, [(-.0360, .0420), (-.0300, .0060), (.0300, .0060), (.0360, .0420)]), (-.1950, [(-.0385, .0440), (-.0320, .0000), (.0320, .0000), (.0385, .0440)]), (-.0850, [(-.0385, .0440), (-.0320, .0060), (.0320, .0060), (.0385, .0440)]), (-.0750, [(-.0360, .0420), (-.0300, .0140), (.0300, .0140), (.0360, .0420)])], 'rubber', bevel=.0040, segments=3)
for i in range(8):
    g.box('tread', (-.0300, -.0012, -.1920+i*.0130), (.0300, .0100, -.1860+i*.0130), 'rubber', bevel=.0010)
for s in (1, -1):               # yellow rails along the sides
    a, b = sorted((s*.0410, s*.0478))
    g.slab('rail', [(-.2060, .0600), (.0480, .0600), (.0540, .0660), (.0480, .0720), (-.2060, .0720), (-.2110, .0660)], a, b, 'accent', bevel=.0012, corner=.001)
    for z in (-.1900, -.0800, .0300):
        g.turned('screw', [(s*.0474, .0032), (s*.0486, .0030), (s*.0486, .0016), (s*.0478, .0016)], (0, AX, z), 'x', 'steel', sides=14, bevel=0)

# -- spine and the two yokes the drum hangs between -----------------------------------------------
g.loft('spine', [(-.0300, oct_(.0190, .1000, .1120, .004, .001)), (-.0100, oct_(.0215, .0990, .1210, .005, .001)), (.3000, oct_(.0215, .0990, .1210, .005, .001)), (.3300, oct_(.0180, .1000, .1130, .004, .001))], 'alloy', bevel=.0014, segments=3)
g.rail(.0000, .2700, .1205)


def yoke(r, low):
    ring = [(r*math.cos(a), AX+r*math.sin(a)) for a in (math.pi*i/14 for i in range(15))]
    return ring+[(-r*.94, .0400), (-.0300, low+.0060), (-.0220, low), (.0220, low), (.0300, low+.0060), (r*.94, .0400)]


for name, a, b in (('yoke', .0830, .1030), ('front', .2170, .2370)):
    o = g.loft(name, [(a, yoke(.0490, -.0060)), (b, yoke(.0490, -.0060))], 'alloy', bevel=.0020, segments=3)
    for s in (1, -1):
        for y in (.0060, .0900):
            g.turned('bolt', [(0, .0040), (-.0016, .0040), (-.0024, .0032)], (s*(.0300 if y > .05 else .0240), y, a), stuff='steel', sides=6, bevel=0)
g.turned('axle', [(.0820, .0070), (.0800, .0070), (.0790, .0058)], (0, DY, 0), stuff='steel', sides=24, bevel=.0004)
# The catch of the drum, on the left of the rear yoke.
g.slab('catch', [(.0850, .0200), (.1010, .0200), (.1010, .0400), (.0970, .0440), (.0890, .0440), (.0850, .0400)], .0440, .0505, 'accent', 'Release', .0010, 3, .002)
for i in range(4):
    g.box('grip', (.0500, .0230+i*.0046, .0870), (.0514, .0254+i*.0046, .0990), 'black', 'Release', .0003, 1)

# -- drum: five chambers, fluted between them ------------------------------------------------------------
RING, HOLE = .0470, .0225
ring = []
for i in range(100):
    a = 2*math.pi*i/100
    near = math.cos(5*(a-math.pi/2))      # one chamber up
    r = .0725+.0045*max(-1, min(1, near*1.8))
    ring.append((r*math.cos(a), DY+r*math.sin(a)))
inner = [(x*.955, DY+(y-DY)*.955) for x, y in ring]
drum = g.loft('drum', [(Z0, inner), (Z0+.0040, ring), (Z1-.0040, ring), (Z1, inner)], 'paint', M, bevel=0)
holes = [(RING*math.cos(math.pi/2+2*math.pi*i/5), DY+RING*math.sin(math.pi/2+2*math.pi*i/5)) for i in range(5)]
g.minus(drum, [g.turned('hole', [(Z1-.0220, HOLE), (Z1+.01, HOLE)], (x, y, 0), bevel=0, sides=28) for x, y in holes]+[
    g.turned('flute', [(Z0+.0220, .0120), (Z1-.0220, .0120)], (.0790*math.cos(math.pi/2+2*math.pi*(i+.5)/5), DY+.0790*math.sin(math.pi/2+2*math.pi*(i+.5)/5), 0), bevel=0, sides=24) for i in range(5)])
for z in (Z0+.0080, Z1-.0140):
    k = [(x*1.012, DY+(y-DY)*1.012) for x, y in ring]
    g.loft('hoop', [(z, k), (z+.0060, k)], 'black', M, bevel=.0006, segments=1)
for i, (x, y) in enumerate(holes):       # what waits in each
    g.turned('nose', [(Z1-.0200, .0214), (Z1-.0080, .0214), (Z1-.0060, .0200), (Z1+.0000, .0120), (Z1+.0012, .0060)], (x, y, 0), stuff='accent', part=M, sides=26, bevel=0)
    g.turned('ring', [(Z1-.0190, .0219), (Z1-.0150, .0219)], (x, y, 0), stuff='black', part=M, sides=26, bevel=0)
    g.turned('primer', [(Z0-.0010, .0100), (Z0+.0010, .0100)], (x, y, 0), stuff='brass', part=M, sides=20, bevel=.0003)
    a = math.pi/2+2*math.pi*i/5
    o = g.slab('window', [(Z0+.0260, -.0050), (Z1-.0260, -.0050), (Z1-.0260, .0050), (Z0+.0260, .0050)], .0755, .0780, 'squad', M, .0006, corner=.002)
    g.turn(o, (0, 0, math.degrees(a)), (0, 0, 0))
    g.move(o, (0, DY, 0))
g.turned('hub', [(Z0-.0010, .0140), (Z0+.0010, .0160), (Z1-.0010, .0160), (Z1+.0020, .0130)], (0, DY, 0), stuff='steel', part=M, sides=28, bevel=.0005)

# -- front tube --------------------------------------------------------------------------------------------
g.turned('front', [(.2300, .0440), (.4300, .0440), (.4320, .0420)], (0, AX, 0), stuff='paint', sides=48, bevel=.0008)
g.turned('muzzle', [(.4240, .0440), (.4260, .0480), (.4400, .0480), (.4560, .0510), (.4640, .0510), (.4650, .0490), (.4650, .0330), (.4100, .0270), (.4000, .0270)], (0, AX, 0), stuff='alloy', sides=48, bevel=.0008, open_=True)
g.turned('dark', [(.3990, .0290), (.4040, .0290)], (0, AX, 0), stuff='black', sides=36, bevel=0)
for i in range(8):
    a = 2*math.pi*(i+.5)/8
    o = g.box('notch', (.0480, -.0050, .4440), (.0520, .0050, .4600), 'black', bevel=.0008)
    g.turn(o, (0, 0, math.degrees(a)), (0, 0, 0))
    g.move(o, (0, AX, 0))
for z in (.2480, .4000):
    g.turned('band', [(z, .0440), (z+.0010, .0465), (z+.0150, .0465), (z+.0160, .0440)], (0, AX, 0), stuff='black', sides=48, bevel=.0005)
for s in (1, -1):
    a, b = sorted((s*.0410, s*.0478))
    g.slab('rail', [(.2720, .0600), (.3900, .0600), (.3940, .0660), (.3900, .0720), (.2720, .0720), (.2680, .0660)], a, b, 'accent', bevel=.0012, corner=.001)
    for z in (.2820, .3800):
        g.turned('screw', [(s*.0474, .0032), (s*.0486, .0030), (s*.0486, .0016), (s*.0478, .0016)], (0, AX, z), 'x', 'steel', sides=14, bevel=0)
fore = g.loft('fore', [(.2620, oval(.0200, .0060, .0360, 24, 3)), (.2700, oval(.0235, .0000, .0380, 24, 3)), (.3800, oval(.0235, .0000, .0380, 24, 3)), (.3900, oval(.0200, .0060, .0360, 24, 3))], 'rubber', bevel=0)
for i in range(9):
    g.loft('rib', [(.2760+i*.0118, oval(.0246, -.0012, .0380, 24, 3)), (.2820+i*.0118, oval(.0246, -.0012, .0380, 24, 3))], 'rubber', bevel=.0010)

# -- sight and the post that goes with it ---------------------------------------------------------------------
Z = .1300
g.slab('mount', [(Z-.0220, .1250), (Z+.0200, .1250), (Z+.0200, .1330), (Z-.0220, .1330)], -.0150, .0150, 'black', bevel=.0014, segments=3)
g.slab('jaw', [(Z-.0180, .1220), (Z+.0160, .1220), (Z+.0160, .1310), (Z-.0180, .1310)], .0140, .0190, 'accent', bevel=.0010, corner=.0015)
for z in (Z-.0110, Z+.0090):
    g.screw((.0190, .1265, z), r=.0030)
W, LOW, HIGH = .0230, .1300, .1690
hood = g.loft('hood', [(Z-.0120, oct_(W+.0048, LOW-.0060, HIGH+.0045, .0060, .003)), (Z+.0120, oct_(W+.0048, LOW-.0060, HIGH+.0045, .0060, .003))], 'black', bevel=.0014, segments=3)
g.minus(hood, g.loft('window', [(Z-.05, oct_(W, LOW, HIGH, .0045)), (Z+.05, oct_(W, LOW, HIGH, .0045))], bevel=0))
g.loft('pane', [(Z, oct_(W+.0004, LOW-.0004, HIGH+.0004, .0045)), (Z+.0006, oct_(W+.0004, LOW-.0004, HIGH+.0004, .0045))], 'glass', bevel=0)
g.turned('wheel', [(-.0270, .0066), (-.0330, .0066), (-.0340, .0054)], (0, .1480, Z), 'x', 'accent', sides=24, bevel=.0004)
g.slab('foot', [(.3900, .1080), (.4180, .1080), (.4140, .1180), (.4070, .1220), (.4010, .1220), (.3940, .1180)], -.0080, .0080, 'alloy', bevel=.0012)
g.slab('post', [(.4010, .1200), (.4070, .1200), (.4060, .1330), (.4020, .1330)], -.0014, .0014, 'light', bevel=.0004)

# -- box of electronics on the left, with its cable ------------------------------------------------------------
g.slab('case', [(-.1500, .0760), (-.0560, .0760), (-.0500, .0820), (-.0500, .1040), (-.0560, .1100), (-.1500, .1100), (-.1560, .1040), (-.1560, .0820)], .0240, .0500, 'polymer', bevel=.0026, segments=3)
g.slab('lid', [(-.1420, .0820), (-.0900, .0820), (-.0900, .1040), (-.1420, .1040)], .0496, .0512, 'black', bevel=.0008, corner=.003)
for i in range(3):
    g.turned('lamp', [(.0496, .0032), (.0512, .0030), (.0518, .0018)], (0, .0870+i*.0072, -.0800), 'x', 'light' if i == 0 else 'accent', sides=16, bevel=0)
g.box('key', (.0496, .0850, -.0700), (.0520, .1010, -.0600), 'alloy', bevel=.0008)
g.tube('cable', [(.0400, .0950, -.0500), (.0440, .1000, -.0300), (.0400, .1090, -.0100), (.0260, .1120, .0100)], .0030, 'rubber', sides=10)

# -- grip and trigger ---------------------------------------------------------------------------------------------
g.slab('lower', [(-.0640, .0100), (-.0560, .0260), (.0840, .0260), (.0840, .0120), (-.0440, .0080)], -.0170, .0170, 'polymer', bevel=.0020, segments=3)
trigger(g, -.0370, -.0080)
grip(g, -.0370)
# The handle that arms it.
g.box('slot', (.0420, .0860, -.0320), (.0452, .0930, .0560), 'black', bevel=.0006)
g.box('stem', (.0400, .0872, .0260), (.0580, .0918, .0360), 'steel', 'Handle', .0008)
g.turned('knob', [(.0570, .0064), (.0590, .0080), (.0740, .0080), (.0760, .0064)], (0, .0895, .0310), 'x', 'accent', 'Handle', 24, .0008)
for i in range(3):
    g.turned('ring', [(.0615+i*.0040, .0083), (.0633+i*.0040, .0083)], (0, .0895, .0310), 'x', 'black', 'Handle', 24, .0002)

g.text('CICLON', (.0385, .0880, -.1780), .0072, 1, 'dark')
g.text('LB-R5  40 MM', (.0498, .0795, -.0980), .0040, 1, 'pale')
g.save()
