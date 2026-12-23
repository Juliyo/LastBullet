"""What a match of Atraco is played with: the box of money, the vault it comes
out of, the station it is paid into, and the statuette a fallen pilot leaves.

They speak the language of that kind of show: a near-black cube with a lit
emblem on every face, a yellow cradle that holds it, a tall yellow cabinet
that takes it, and a player cast in one piece of plastic of the squad's
colour. The shapes, the emblem (a bullet cut in two) and the words are ours.

Metres, y up. The fronts look towards +Z.
"""
import json
import math
import os
import sys
from pathlib import Path

import bpy
import numpy as np
from kit import IDENT, MATERIAL, ROOT, X, Y, Z, Vector, turn
from parts import *

YELLOW, AMBER, INK, SHELL, EDGE = 'e2a415', 'c98a0c', '16181b', '1b1e22', '5d646a'
LIT, GOLD, OPEN = 'f3f7ff', 'ffc23a', '46ffa8'
# Paint and light of each squad, as everywhere else in the match.
SQUADS = (('1c8fa3', '25e0ff'), ('d8682c', 'ff7a1c'), ('7d4fb8', 'b45cff'), ('4c9a3f', '7bf04a'))
PLASTIC = ('12a5c4', 'ef6a1a', '8a4fe0', '4fb534')
SIDES = (-1, 1)


def emblem(p, at, size, rot=IDENT, tint=LIT, glow=1.5, depth=.006):
    """A bullet, cut across: its point has already left."""
    # Its point: two arcs that meet, as in a real one.
    n, w, y0, y1 = (7, 5, 3)[p.detail], .185, .02, .5
    big = ((y1-y0)**2+w*w)/(2*w)
    side = [(w-big+math.sqrt(big*big-(t*(y1-y0))**2), y0+t*(y1-y0)) for t in (k/n for k in range(n+1))]
    tip = [(-w, -.085)]+[(-x, y) for x, y in side]+[(x, y) for x, y in reversed(side[:-1])]+[(w, .075)]
    base = [(-w, -.185), (w, -.025), (w, -.345), (w-.035, -.365), (w-.035, -.395), (w+.03, -.415), (w+.03, -.5),
            (-w-.03, -.5), (-w-.03, -.415), (-w+.035, -.395), (-w+.035, -.365), (-w, -.345)]
    for shape in (tip, base):
        p.outline([(x*size, y*size) for x, y in reversed(shape)], depth, at, rot, 'glow', tint, 0, glow)


def words(p, text, height, at, rot, mat, tint, depth=.004, glow=0, stretch=1., slant=0.):
    """Set in Blender's own typeface, and centred."""
    curve = bpy.data.curves.new('word', 'FONT')
    curve.body, curve.size, curve.extrude, curve.resolution_u = text, 1., 0., (3, 1, 0)[p.detail]
    curve.offset = .012             # heavier
    obj = bpy.data.objects.new('word', curve)
    bpy.context.scene.collection.objects.link(obj)
    done = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = done.to_mesh()
    pts = np.array([v.co[:2] for v in mesh.vertices])
    faces = [tuple(f.vertices) for f in mesh.polygons]
    done.to_mesh_clear()
    bpy.data.objects.remove(obj)
    low, high = pts.min(0), pts.max(0)
    k = height/(high[1]-low[1])
    pts = (pts-(low+high)/2)*k*[stretch, 1]
    pts[:, 0] += pts[:, 1]*slant
    n = len(pts)
    at = Vector(at)
    v = [at+rot @ Vector((x, y, z)) for z in (0, depth) for x, y in pts]
    edges = {}
    for f in faces:
        for a, b in zip(f, f[1:]+f[:1]):
            edges[a, b] = True
    rim = [(a, b, n+b, n+a) for a, b in edges if (b, a) not in edges]
    p.shape(v, [tuple(n+i for i in f) for f in faces]+rim, mat, tint, 0, glow, rot, at)
    return (high[0]-low[0])*k*stretch


def around():
    for k in range(4):
        yield k, turn(y=90*k)


# -- the box -----------------------------------------------------------------
def cube(p, side, at=(0, 0, 0), glow=1.6, lid=True):
    """Near black, bevelled, with a lit emblem in a shallow well on each side."""
    at, h = Vector(at), side/2
    core = side*.955
    p.box(at, (core,)*3, 'lacquer', SHELL, side*.03)
    q = lambda r, x, y, z: at+r @ Vector((x*side, y*side, z*side))
    for _, r in around():
        # The face: a plate with its corners cut, and the well of the emblem.
        c, w = .43, .29
        cut = [(-c, -c+.07), (-c+.07, -c), (c-.07, -c), (c, -c+.07), (c, c-.07), (c-.07, c), (-c+.07, c), (-c, c-.07)]
        panel(p, q(r, 0, 0, .485), (c*2*side, c*2*side), side*.03, 'lacquer', '22262b', holes=[(0, 0, w*2*side, w*2*side)], rot=r, bevel=side*.006,
              outer=[(x*side, y*side) for x, y in cut])
        p.box(q(r, 0, 0, .474), (w*2*side, w*2*side, side*.012), 'gloss', '0c0e10', 0, r)
        emblem(p, q(r, 0, 0, .487), side*.44, r, LIT, glow, side*.014)
        for s in SIDES:
            # Rails on the corners, and the catches of the lid.
            p.box(q(r, .465, .25*s, .465), (side*.07, side*.30, side*.07), 'aluminium', EDGE, side*.012, r)
            p.box(q(r, .24*s, .395, .505), (side*.10, side*.075, side*.022), 'steel', '8b9196', side*.006, r)
            p.box(q(r, .24*s, .372, .519), (side*.05, side*.03, side*.012), 'steel', 'aab0b4', side*.003, r)
            p.screw(q(r, .39*s, -.39, .5), r @ Z, side*.011)
            p.screw(q(r, .39*s, .335, .5), r @ Z, side*.011)
        p.box(q(r, 0, -.362, .498), (side*.46, side*.016, side*.012), 'glow', LIT, 0, r, glow=glow*.55)
        p.seam(q(r, -.42, .36, .5), q(r, .42, .36, .5), side*.008, .002)
    for s in SIDES:
        # Top and bottom: a frame, a hatch, four feet.
        r = turn(x=-90*s)
        panel(p, q(r, 0, 0, .485), (.84*side, .84*side), side*.03, 'lacquer', '22262b', rot=r, r=side*.07, bevel=side*.006,
              holes=[(0, 0, .48*side, .48*side)])
        p.box(q(r, 0, 0, .474), (side*.48, side*.48, side*.012), 'plastic', '101214', 0, r)
        for k in range(4):
            t = r @ turn(z=90*k)
            p.box(q(t, .345, .345, .50), (side*.10, side*.10, side*.024), 'rubber', '2a2d30', side*.01, t)
            p.box(q(t, .325, 0, .5015), (side*.012, side*.20, side*.004), 'glow', LIT, 0, t, glow=glow*.6)
    if lid:
        r = turn(x=-90)
        p.pipe([q(r, -.15, 0, .47), q(r, -.15, 0, .52), q(r, .15, 0, .52), q(r, .15, 0, .47)], side*.022, 'steel', '9aa0a5', bend=side*.03)


def loot_box(p):
    p.size = 1024
    cube(p, .46)


# -- the vault ---------------------------------------------------------------
def vault(p, shut=True):
    """The cradle: 1.17 on each side and 1.29 tall. With the cube in it, or
    with its petals up after it has gone."""
    p.size = 1024
    w = 1.17
    p.box((0, .035, 0), (w, .07, w), 'rubber', '26292c', .012)
    # The plinth, its corners cut.
    c, k = .555, .14
    ring = [(-c, -c+k), (-c+k, -c), (c-k, -c), (c, -c+k), (c, c-k), (c-k, c), (-c+k, c), (-c, c-k)]
    p.outline(ring, .25, (0, .195, 0), turn(x=-90), 'lacquer', YELLOW, .018)
    p.outline([(x*.93, y*.93) for x, y in ring], .06, (0, .345, 0), turn(x=-90), 'steel', '3a3f44', .006)
    for i, r in around():
        q = lambda x, y, z: r @ Vector((x, y, z))
        # On the plinth: a vent between two bolted plates, and a stripe of light.
        p.box(q(0, .19, c+.004), (.50, .13, .012), 'plastic', '14171a', .003, r)
        for j in range(6 if p.detail < 2 else 0):
            p.box(q(0, .145+j*.018, c+.012), (.46, .007, .012), 'lacquer', '3c4146', .002, r @ turn(x=28))
        for s in SIDES:
            p.box(q(.325*s, .19, c+.004), (.11, .15, .016), 'lacquer', AMBER, .004, r)
            p.bolts([q(.325*s, .19+.045*t, c+.012) for t in SIDES], r @ Z, .010)
        p.box(q(0, .298, c+.003), (.80, .010, .008), 'glow', GOLD, 0, r, glow=1.2 if shut else .5)
        # The claws: a corner post, its shoulder and the pad that holds the cube.
        for a, b, t, tint in ((.07, .92, .115, YELLOW), (.32, .60, .150, AMBER)):
            p.box(q(.488, (a+b)/2+.05, .488), (t, b-a, t), 'lacquer', tint, .014, r)
        p.box(q(.488, 1.0, .488), (.135, .075, .135), 'steel', '4a5056', .012, r)
        p.bolts([q(.488, y, .564) for y in (.45, .58)], r @ Z, .012)
        p.bolts([q(.564, y, .488) for y in (.45, .58)], r @ X, .012)
        p.grime(q(.3, .10, c), .16, .5)
        p.seam(q(-c+k, .245, c), q(c-k, .245, c), .004, .0015)
        # The piston that lifts each petal.
        p.cyl(q(.36, .50, .515), Y, .018, .34, 'steel', '9ea4a8', 14)
        p.cyl(q(.36, .74, .515), Y, .010, .18, 'chrome', 'c9ced2', 12)
    if shut:
        cube(p, .84, (0, .80, 0), 1.7, lid=False)
    # The crown: a yellow ring on the posts, and four petals that meet over it.
    y = 1.075
    for i, r in around():
        q = lambda x, y, z: r @ Vector((x, y, z))
        p.box(q(0, y, .50), (1.12, .085, .115), 'lacquer', YELLOW, .014, r)
        p.box(q(0, y, .561), (.62, .038, .010), 'plastic', '14171a', .003, r)
        p.box(q(0, y, .567), (.56, .012, .006), 'glow', GOLD, 0, r, glow=1.3 if shut else .4)
        for s in SIDES:
            p.bolts([q(.40*s, y, .5585)], r @ Z, .013)
            p.cyl(q(.17*s, y+.052, .47), r @ X, .022, .10, 'steel', '8b9196', 16)
        petal = [(-.41, 0), (.41, 0), (.10, .335), (-.10, .335)]
        tilt = turn(x=-90+14) if shut else turn(x=-6)
        t = r @ tilt
        at = q(0, y+.055, .455)
        if shut:
            p.outline(petal, .030, at, t, 'lacquer', '24282d', .006)
            p.outline([(x*.80, v*.80+.03) for x, v in petal], .014, at+t @ Vector((0, 0, .020)), t, 'lacquer', YELLOW, .004)
            p.box(at+t @ Vector((0, .16, .029)), (.16, .016, .006), 'plastic', '1b1e22', .002, t)
        else:
            # Standing, a little open: the inside is lined.
            small = [(x, v*.46) for x, v in petal]
            small[2], small[3] = (.24, .155), (-.24, .155)
            p.outline(small, .030, at+Vector((0, .0, 0)), t, 'lacquer', '24282d', .006)
            p.outline([(x*.84, v*.8+.015) for x, v in small], .012, at+t @ Vector((0, 0, .019)), t, 'lacquer', YELLOW, .004)
            p.outline([(x*.80, v*.8+.015) for x, v in small], .008, at+t @ Vector((0, 0, -.018)), t, 'foil', 'd8a63a', .002)
    if shut:
        p.lathe((0, y+.105, 0), Y, [(0, .15), (.045, .15), (.062, .135), (.062, .085)], 'steel', '4a5056', 40, .004)
        p.lathe((0, y+.150, 0), Y, [(0, .082), (.012, .082), (.016, .076)], 'glow', GOLD, 32, glow=1.5)
        for k in range(8):
            a = k*math.pi/4
            p.bolts([(math.cos(a)*.118, y+.168, math.sin(a)*.118)], Y, .008)
        return
    # Empty: the well is lined, lit from its foot, and some of the money stayed.
    for i, r in around():
        q = lambda x, y, z: r @ Vector((x, y, z))
        p.box(q(0, .70, .425), (.84, .62, .020), 'steel', '2d3236', .004, r)
        p.box(q(0, .70, .437), (.70, .50, .012), 'lacquer', '3a4046', .004, r)
        p.box(q(0, .70, .447), (.40, .40, .010), 'lacquer', '1a1d20', .003, r)
        emblem(p, q(0, .70, .452), .30, r, '7d8790', .12, .006)
        p.box(q(0, .425, .405), (.78, .014, .014), 'glow', GOLD, 0, r, glow=1.6)
        for s in SIDES:
            p.box(q(.30*s, .70, .412), (.05, .56, .010), 'aluminium', '8f959a', .003, r)
    p.box((0, .385, 0), (.84, .03, .84), 'plastic', '17191c', .004)
    for i in range((46, 22, 8)[p.detail]):
        a, d = p.random.uniform(0, 6.283), .36*math.sqrt(p.random.random())
        at = Vector((math.cos(a)*d, .404+p.random.uniform(0, .022)*(1-d), math.sin(a)*d))
        coin(p, at, turn(p.random.uniform(-24, 24), p.random.uniform(0, 360), p.random.uniform(-24, 24)))


def coin(p, at, rot=IDENT, r=.034):
    p.lathe(at, rot @ Y, [(-.003, r), (.003, r)], 'chrome', 'f0b429', 16, .001)
    p.lathe(at, rot @ Y, [(-.0036, r*.70), (.0036, r*.70)], 'chrome', 'c98a14', 12)


# -- the station -------------------------------------------------------------
W, H, D = 1.0, 2.0, .70


def cash_station(p):
    """A cabinet as tall as a player, back to the wall. Its lit parts are
    `station_mark`, so that whoever is being paid gives them their colour."""
    p.size = 1024
    p.box((0, .05, 0), (W-.04, .10, D-.04), 'rubber', '202326', .01)
    p.box((0, .93, -.01), (W-.05, 1.66, D-.07), 'lacquer', YELLOW, .02)
    # Its corners: posts from the foot to the band.
    for x in SIDES:
        for z in SIDES:
            p.box((x*(W/2-.045), .93, z*(D/2-.045)), (.09, 1.68, .09), 'lacquer', YELLOW, .016)
            p.box((x*(W/2-.045), .135, z*(D/2-.045)), (.104, .10, .104), 'steel', '4a5056', .008)
            p.bolts([(x*(W/2-.045), .135, z*(D/2+.007))], Z*z, .010)
    # The band on top, with what it is.
    p.box((0, 1.885, 0), (W, .23, D), 'lacquer', INK, .02)
    p.box((0, 1.765, 0), (W-.02, .018, D-.02), 'steel', '6b7176', .003)
    p.box((0, 2.0-.006, 0), (W-.12, .024, D-.12), 'lacquer', '2a2e32', .008)
    words(p, 'COBRO', .118, (0, 1.885, D/2+.0005), IDENT, 'lacquer', YELLOW, .010, stretch=1.02, slant=.18)
    for x in SIDES:
        words(p, 'COBRO', .095, (x*(W/2+.0005), 1.885, 0), turn(y=90*x), 'lacquer', YELLOW, .008, slant=.18)
    # The window of the emblem, in front and on both sides.
    for r, out, wide in ((IDENT, D/2, .72), (turn(y=90), W/2, .48), (turn(y=-90), W/2, .48)):
        q = lambda x, y, z: r @ Vector((x, y, z))
        y, h = 1.33, .72 if wide > .6 else .60
        panel(p, q(0, y, out-.030), (wide+.10, h+.10), .040, 'lacquer', AMBER, rot=r, bevel=.008, r=.03,
              holes=[(0, 0, wide, h)])
        p.box(q(0, y, out-.048), (wide+.02, h+.02, .010), 'gloss', '0b0d10', 0, r)
        for a in SIDES:
            for b in SIDES:
                p.screw(q(a*(wide/2+.025), y+b*(h/2+.025), out-.010), r @ Z, .008)
        # Below, a door with its seam, hinges and lock.
        foot = .60 if wide > .6 else .74
        p.box(q(0, .19+foot/2-.02, out-.030), (wide+.06, foot, .030), 'lacquer', YELLOW, .006, r)
        for s in SIDES:
            p.screw(q(s*(wide/2-.0), .215, out-.015), r @ Z, .008)
            p.screw(q(s*(wide/2-.0), .10+foot, out-.015), r @ Z, .008)
        p.grime(q(.1, .16, out), .25, .5)
    # In front the mouth that swallows the box, on a tray that slides out.
    z = D/2
    p.box((0, .765, z-.022), (.66, .13, .020), 'plastic', '0f1113', .003)
    panel(p, (0, .765, z-.006), (.74, .19), .022, 'steel', '5a6066', r=.02, bevel=.004,
          holes=[(0, 0, .62, .11)])
    for i in range(9 if p.detail < 2 else 0):
        p.box((-.28+i*.07, .765, z-.008), (.045, .10, .006), 'rubber', '1b1d1f', .002)
    louvre(p, (0, .30, z-.012), (.46, .16), 6, 'lacquer', AMBER)
    p.box((0, .50, z-.010), (.30, .055, .012), 'lacquer', INK, .004)
    lock(p, (.30, .50, z-.014))
    handle(p, (-.30, .50, z-.014), l=.14)
    for s in SIDES:
        # Stripes of warning at the foot, and the cable that goes to the wall.
        p.box((s*(W/2-.045), .60, z+.0015), (.05, .20, .004), 'lacquer', INK, .001)
        louvre(p, (s*(W/2-.014), .30, 0), (.30, .16), 5, 'lacquer', AMBER, turn(y=90*s))
        p.seam((s*W/2, .93, -.25), (s*W/2, .93, .25), .004, .0015)
    p.pipe([(.30, .16, -D/2+.03), (.30, .16, -D/2-.0), (.30, .05, -D/2-.0)], .018, 'rubber', '1f2224')
    # An aerial and a lamp above everything would show it from afar: only the lamp's cup.
    for x in SIDES:
        p.lathe((x*.36, 1.995, 0), Y, [(0, .045), (.012, .045), (.016, .040)], 'steel', '6b7176', 24)


def station_mark(p, tint=OPEN, k=1.):
    p.fine = True
    for r, out, wide, h, big in ((IDENT, D/2, .72, .72, .50), (turn(y=90), W/2, .48, .60, .38), (turn(y=-90), W/2, .48, .60, .38)):
        q = lambda x, y, z: r @ Vector((x, y, z))
        emblem(p, q(0, 1.33, out-.034), big, r, tint, 1.7*k, .016)
        for s in SIDES:
            p.box(q(s*(wide/2-.012), 1.33, out-.038), (.010, h-.014, .008), 'glow', tint, 0, r, glow=1.5*k)
            p.box(q(0, 1.33+s*(h/2-.012), out-.038), (wide-.014, .010, .008), 'glow', tint, 0, r, glow=1.5*k)
    for s in SIDES:
        p.box((0, .765+s*.0615, D/2-.004), (.60, .007, .008), 'glow', tint, 0, glow=1.5*k)
        p.lathe((s*.36, 2.008, 0), Y, [(0, .034), (.010, .034), (.018, .022)], 'glow', tint, 20, glow=1.6*k)
    for r, out, wide in ((IDENT, D/2, W), (turn(y=90), W/2, D), (turn(y=-90), W/2, D)):
        p.box(r @ Vector((0, 1.765, out-.004)), (wide-.06, .008, .010), 'glow', tint, 0, r, glow=1.3*k)


# -- the statuettes ------------------------------------------------------------
# Where each limb goes, from the pose the clothes were cut in. They face -Z
# there; x to their right is positive.
POSES = {
    # A hand on the hip, the weight on one leg.
    'Light': dict(upperarm_r=(.62, -.74, .26), lowerarm_r=(-.72, -.62, -.30), upperarm_l=(-.24, -.96, .06), lowerarm_l=(-.10, -.97, -.24),
                  thigh_r=(.10, -.99, .02), calf_r=(.03, -.99, .10), thigh_l=(-.24, -.96, -.16), calf_l=(-.10, -.98, .16), head=(0, 24, 0), chest=(0, 0, 5)),
    # One fist up.
    'Medium': dict(upperarm_r=(.72, .62, -.16), lowerarm_r=(-.12, .98, -.10), upperarm_l=(-.62, -.74, .24), lowerarm_l=(.72, -.62, -.28),
                   thigh_r=(.20, -.98, .06), calf_r=(.10, -.98, .12), thigh_l=(-.20, -.98, -.10), calf_l=(-.10, -.99, .06), head=(-10, -14, 0), chest=(-4, 0, -4)),
    # Both fists on the belt, planted.
    'Heavy': dict(upperarm_r=(.66, -.70, .24), lowerarm_r=(-.70, -.62, -.34), upperarm_l=(-.66, -.70, .24), lowerarm_l=(.70, -.62, -.34),
                  thigh_r=(.27, -.96, -.02), calf_r=(.15, -.98, .10), thigh_l=(-.27, -.96, -.02), calf_l=(-.15, -.98, .10), head=(-6, 10, 0), chest=(-5, 0, 0)),
}
CHAIN = {'upperarm': 'lowerarm', 'lowerarm': 'hand', 'thigh': 'calf', 'calf': 'foot'}


def posed(build):
    """The clothes of a build in that pose, as points and faces."""
    sys.path.insert(0, str(ROOT/'tools'))
    from gltf_read import Glb
    rig = json.loads((ROOT/'art'/'outfits'/f'{build}.rig.json').read_text())['bones']
    names = [b['name'] for b in rig]
    at = {n: i for i, n in enumerate(names)}
    bind = np.array([np.array(b['bind']).reshape(4, 4).T for b in rig])
    now = bind.copy()
    def below(i):
        out = [i]
        for k in range(i+1, len(rig)):
            if rig[k]['parent'] in out:
                out.append(k)
        return out
    def spin(name, r):
        i = at[name]
        m = np.eye(4)
        m[:3, :3] = r
        m[:3, 3] = now[i][:3, 3]-r @ now[i][:3, 3]
        for k in below(i):
            now[k] = m @ now[k]
    pose = POSES[build]
    spin('spine_02', np.array(turn(*pose['chest'])))
    spin('neck_01', np.array(turn(*[c*.4 for c in pose['head']])))
    spin('Head', np.array(turn(*[c*.6 for c in pose['head']])))
    for side in 'lr':
        for limb in ('upperarm', 'lowerarm', 'thigh', 'calf'):
            a, b = now[at[f'{limb}_{side}']][:3, 3], now[at[f'{CHAIN[limb]}_{side}']][:3, 3]
            r = Vector(b-a).rotation_difference(Vector(pose[f'{limb}_{side}'])).to_matrix()
            spin(f'{limb}_{side}', np.array(r))
        # The sole stays flat on the disc.
        i = at[f'foot_{side}']
        keep = now[i][:3, 3].copy()
        r = np.array(turn(y=16 if side == 'l' else -16)) @ bind[i][:3, :3] @ np.linalg.inv(now[i][:3, :3])
        spin(f'foot_{side}', r)
    move = [now[i] @ np.linalg.inv(bind[i]) for i in range(len(rig))]
    for side, wrist in (('l', (.037, -.045, -.066)), ('r', (-.027, -.060, -.070))):
        # The gloves are cut on their own: their fingers along +Z, their wrist there.
        ahead = Vector(now[at[f'hand_{side}']][:3, 3]-now[at[f'lowerarm_{side}']][:3, 3]).normalized()
        up = Vector((0, 1, 0)) if abs(ahead.y) < .8 else Vector((0, 0, -1))
        up = (up-ahead*up.dot(ahead)).normalized()
        m = np.eye(4)
        m[:3, :3] = np.array((up.cross(ahead), up, ahead)).T
        m[:3, 3] = now[at[f'hand_{side}']][:3, 3]-m[:3, :3] @ np.array(wrist)
        move.append(m)
    move = np.array(move)
    glb = Glb(ROOT/'art'/'outfits'/f'{build}.glb')
    pts, faces, n = [], [], 0
    for q in glb.json['meshes'][0]['primitives']:
        a = q['attributes']
        v = np.asarray(glb.read(a['POSITION']), float)
        pair, share = np.rint(glb.read(a['TEXCOORD_1'])).astype(int), glb.read(a['COLOR_0'])
        out = np.zeros_like(v)
        for c, joint in enumerate((pair[:, 0]//128, pair[:, 0] % 128, pair[:, 1]//128, pair[:, 1] % 128)):
            m = move[joint]
            out += share[:, c:c+1]*(np.einsum('nij,nj->ni', m[:, :3, :3], v)+m[:, :3, 3])
        pts.append(out)
        faces.append(glb.read(q['indices'], normalize=False).astype(int).reshape(-1, 3)+n)
        n += len(v)
    return np.vstack(pts), np.vstack(faces)     # they look towards -Z, like the pilots


def cast(build, triangles):
    """The same in one piece, without its loose edges: poured in a mould."""
    kept = ROOT/'build'/'statues'/f'{build}_{triangles}.npz'
    if kept.exists() and kept.stat().st_mtime > Path(__file__).stat().st_mtime:
        d = np.load(kept)
        return d['v'], d['f']
    pts, faces = posed(build)
    mesh = bpy.data.meshes.new(build)
    mesh.from_pydata([tuple(q) for q in pts], [], [tuple(int(i) for i in f) for f in faces])
    obj = bpy.data.objects.new(build, mesh)
    bpy.context.scene.collection.objects.link(obj)
    m = obj.modifiers.new('Thick', 'SOLIDIFY')
    m.thickness, m.offset = .014, -1
    m = obj.modifiers.new('One', 'REMESH')
    m.mode, m.voxel_size = 'VOXEL', .0085
    m = obj.modifiers.new('Soft', 'SMOOTH')
    m.factor, m.iterations = .5, 3
    done = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    count = len(done.to_mesh().loop_triangles) or sum(len(f.vertices)-2 for f in done.data.polygons)
    m = obj.modifiers.new('Less', 'DECIMATE')
    m.ratio = min(1., triangles/count)
    done = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    result = done.to_mesh()
    result.calc_loop_triangles()
    v = np.array([q.co[:] for q in result.vertices])
    f = np.array([t.vertices[:] for t in result.loop_triangles])
    done.to_mesh_clear()
    bpy.data.objects.remove(obj)
    # Only the largest pieces: what was inside is not seen.
    v[:, 1] -= v[:, 1].min()
    kept.parent.mkdir(parents=True, exist_ok=True)
    part = kept.with_name(f'{os.getpid()}_{kept.name}')  # other copies of Blender may want it too
    np.savez(part, v=v, f=f)
    try:
        os.replace(part, kept)
    except PermissionError:
        part.unlink()  # one of them was faster: it is the same statue
    return v, f


def statue(p, build, squad):
    p.size = 0                          # one colour: it needs no map of its own
    paint, light = PLASTIC[squad], SQUADS[squad][1]
    v, f = cast(build, (11000, 3200, 900)[p.detail])
    k = .74/1.86                        # a pilot of 1.86 stands .74 tall
    foot = .062
    middle = (v[v[:, 1] < .15].min(0)+v[v[:, 1] < .15].max(0))/2
    pts = [Vector(((x-middle[0])*k, y*k+foot-.003, (z-middle[2])*k)) for x, y, z in v]
    p.shape(pts, [tuple(int(i) for i in t) for t in f], 'gloss', paint, 0, .05, soft='all')
    r = .235
    p.lathe((0, 0, 0), Y, [(0, r-.008), (.006, r), (.020, r)], 'gloss', paint, 48)
    p.lathe((0, .020, 0), Y, [(0, r-.006), (.011, r-.006)], 'glow', light, 48, glow=1.1, caps=False)
    p.lathe((0, .031, 0), Y, [(0, r), (foot-.039, r), (foot-.031, r-.008)], 'gloss', paint, 48)


def for_distrito(name, v, triangles):
    """The same model for the other map, whose shader knows a finish by a
    number in the alpha of the paint (tools/mesh_kit.py) and has no maps."""
    import struct
    style = {'steel': 2, 'aluminium': 2, 'chrome': 2, 'galvanised': 2, 'foil': 2, 'rubber': 3, 'plastic': 3}
    kinds = {MATERIAL[k]: n for k, n in style.items()}
    count = len(v)
    assert count < 65535, (name, count)
    code = np.array([6 if glow >= .5 else kinds.get(int(round(m)), 1) for m, glow in v['m']])
    paint = v['c'].astype(float)
    paint[:, :3] *= np.where(code == 6, 1., .45+.55*paint[:, 3]/255)[:, None]
    paint[:, 3] = 255-code
    parts = [v['p'].astype('<f4').tobytes(), v['n'].astype('<f4').tobytes(), np.zeros((count, 2), '<f4').tobytes(),
             paint.round().astype('u1').tobytes(), np.asarray(triangles, '<u2').tobytes()]
    kinds_ = [('VEC3', 5126), ('VEC3', 5126), ('VEC2', 5126), ('VEC4', 5121), ('SCALAR', 5123)]
    views, accessors, data = [], [], b''
    for i, (raw, (shape, scalar)) in enumerate(zip(parts, kinds_)):
        views.append(dict(buffer=0, byteOffset=len(data), byteLength=len(raw), target=34963 if i == 4 else 34962))
        accessors.append(dict(bufferView=i, componentType=scalar, type=shape, count=len(triangles) if i == 4 else count))
        data += raw+bytes(-len(raw) % 4)
    accessors[0].update(min=[float(c) for c in v['p'].min(0)], max=[float(c) for c in v['p'].max(0)])
    accessors[3]['normalized'] = True
    at = dict(POSITION=0, NORMAL=1, TEXCOORD_0=2, COLOR_0=3)
    head = json.dumps(dict(asset=dict(version='2.0', generator='LastBullet / Blender 4.5'), scene=0, scenes=[dict(nodes=[0])],
                           nodes=[dict(name=name, mesh=0)], meshes=[dict(primitives=[dict(attributes=at, indices=4)])],
                           accessors=accessors, bufferViews=views, buffers=[dict(byteLength=len(data))]), separators=(',', ':')).encode()
    head += b' '*(-len(head) % 4)
    (ROOT/'art'/'distrito'/f'{name}.glb').write_bytes(
        struct.pack('<4sIII4s', b'glTF', 2, 28+len(head)+len(data), len(head), b'JSON')+head+struct.pack('<I4s', len(data), b'BIN\0')+data)


PROPS = {
    'loot_box': dict(make=loot_box, zone='Atraco', ground=False),
    'vault_shut': dict(make=vault, zone='Atraco'),
    'vault_open': dict(make=lambda p: vault(p, False), zone='Atraco'),
    'cash_station': dict(make=cash_station, zone='Atraco'),
    'station_mark': dict(make=lambda p: station_mark(p, GOLD, .55), zone='Atraco', ground=False),      # nobody needs it now
    'station_mark_on': dict(make=station_mark, zone='Atraco', ground=False),      # the box can be brought here
}
for s, (_, light) in enumerate(SQUADS):
    PROPS[f'station_mark_{"abcd"[s]}'] = dict(make=lambda p, t=light: station_mark(p, t), zone='Atraco', ground=False)
    for b in POSES:
        PROPS[f'statue_{b.lower()}_{"abcd"[s]}'] = dict(make=lambda p, b=b, s=s: statue(p, b, s), zone='Atraco')
