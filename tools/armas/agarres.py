"""How the hands hold a weapon, and what they do with it: art/fp/NAME.json.

    blender -b --python tools/armas/agarres.py -- Carbine [--foto OUT]

gestos/NAME.py says where each palm goes and which way it looks; here every
finger closes, joint by joint, until it touches the weapon. All is worked out
for a left hand: a right one holds the mirror image of the weapon.
"""
import importlib.util
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path[:0] = [os.path.join(HERE, 'gestos'), HERE, os.path.join(ROOT, 'tools', 'personajes')]
import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector
from mathutils.bvhtree import BVHTree

import kit
import mano
import sonidos
from sdf import frame

HAND = 1.12          # how big the hands are drawn, as the weapon's own scale is
VIEW = 1.3
args = sys.argv[sys.argv.index('--')+1:]
name = args[0]
spec = importlib.util.spec_from_file_location('gestos', os.path.join(HERE, 'gestos', name+'.py'))
gestos = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gestos)
SIZE = HAND/(gestos.SCALE*VIEW)     # of a hand in the metres of the weapon
order = list(mano.FINGERS)
rest = {f: [Vector(p) for p in j] for f, j in mano.FINGERS.items()}
axis = {f: Vector(frame(j[0], j[1], mano.UP.get(f, (0, 1, 0)))[0].tolist()) for f, j in mano.FINGERS.items()}
AWAY = Vector((0, 1, 0))
GROW = {'Light': .0007, 'Medium': .0013, 'Heavy': .0024}[gestos.WEARER]

raw = np.load(os.path.join(kit.OUT, f'gun_{name}.npz'))


def tree(parts, mirror):
    some = np.isin(raw['part'], [kit.PARTS.index(p) for p in parts])
    v = raw['p'].copy()
    if mirror:
        v[:, 0] *= -1
    return BVHTree.FromPolygons(v.tolist(), raw['t'][some].tolist())


def look(back, fingers):
    y = Vector(back).normalized()
    z = Vector(fingers)
    z = (z-y*z.dot(y)).normalized()
    x = y.cross(z)
    return Matrix((x, y, z)).transposed()      # columns: the axes of the hand


def chain(base, at, f, q):
    """Where the joints of a finger end up, for its three rotations."""
    m = base.to_quaternion()
    o = at+m @ rest[f][0]*SIZE
    out = [o]
    for i in range(3):
        m = m @ q[i]
        o = o+m @ (rest[f][i+1]-rest[f][i])*SIZE
        out.append(o)
    return out


def gap(bvh, a, b, ra, rb):
    """The least room between a phalanx and the weapon."""
    best = 9.
    for k in (.15, .4, .65, .9):
        p = a.lerp(b, k)
        hit = bvh.find_nearest(p, .08)
        if hit[0] is not None:
            best = min(best, hit[3]-(ra+(rb-ra)*k+GROW)*SIZE)
    return best


def solve(g):
    mirror = g['hand'] == 'right'
    flip = Vector((-1, 1, 1)) if mirror else Vector((1, 1, 1))

    def m(v):
        return Vector(v)*flip
    base = look(m(g['back']), m(g['fingers']))
    at = m(g['at'])-base @ Vector(g.get('palm', (0, -.0185, .060)))*SIZE
    bvh = tree(g.get('touch', kit.PARTS), mirror)
    q = {}
    for f in order:
        ax, want = axis[f], g.get(f, {})
        side = Quaternion(AWAY, math.radians(want.get('spread', 0)))
        r = mano.RADII[f]
        if 'angles' in want:
            q[f] = [side @ Quaternion(ax, math.radians(want['angles'][0]))]+[Quaternion(ax, math.radians(a)) for a in want['angles'][1:]]
            if 'twist' in want:
                q[f][0] = Quaternion(Vector(want['twist'][:3]).normalized(), math.radians(want['twist'][3])) @ q[f][0]
            if not want.get('close'):
                continue
        if 'reach' in want:       # the pad of its tip on a point
            goal = m(want['reach'])
            best = None
            rng = np.random.default_rng(3)
            # From several poses, 1200 tries each: one alone gets stuck behind the guard.
            starts = [want.get('from', (35., 45., 25., 0.)), (10., 60., 35., 0.), (-5., 75., 45., 6.), (25., 70., 20., -8.), (55., 20., 10., 0.)]
            for k in range(1200*len(starts)):
                if k % 1200 == 0:
                    a, step, mine = np.array(starts[k//1200], float), 25., 9.
                b = a+rng.normal(size=4)*step*(1, 1, .6, .35) if k % 1200 else a
                b = np.clip(b, want.get('low', (-15, 0, 0, -14)), want.get('high', (95, 105, 70, 14)))
                t = [Quaternion(AWAY, math.radians(b[3])) @ Quaternion(ax, math.radians(b[0])), Quaternion(ax, math.radians(b[1])), Quaternion(ax, math.radians(b[2]))]
                p = chain(base, at, f, t)
                n = base.to_quaternion() @ t[0] @ t[1] @ t[2]
                pad = p[2].lerp(p[3], .55)-n @ Vector(frame(mano.FINGERS[f][2], mano.FINGERS[f][3], mano.UP.get(f, (0, 1, 0)))[1].tolist())*(r[2]+GROW)*SIZE
                cost = (pad-goal).length+.00003*abs(b[2]-b[1]*.55)
                for i in range(2):
                    cost += max(0, -gap(bvh, p[i], p[i+1], r[i], r[i+1])-.0015)*1.5
                if cost < mine:
                    mine, a = cost, b
                if best is None or cost < best:
                    best, won, q[f] = cost, b, t
                if k % 120 == 119:
                    step *= .7
            print('   ', f, 'reach', round(best*1000, 1), 'mm', won.round())
            continue
        # Close it: each joint until its phalanx, or what follows, touches.
        start = want.get('start', -8 if f != 'thumb' else -25)
        turn = [start, 4., 3.]
        if 'angles' in want:
            turn = list(want['angles'])
        limit = want.get('limit', (92, 105, 75) if f != 'thumb' else (45, 55, 75))
        press = want.get('press', .0012)

        def pose(t):
            first = side @ Quaternion(ax, math.radians(t[0]))
            if 'twist' in want:
                first = Quaternion(Vector(want['twist'][:3]).normalized(), math.radians(want['twist'][3])) @ first
            return [first, Quaternion(ax, math.radians(t[1])), Quaternion(ax, math.radians(t[2]))]
        for i in range(3):
            while turn[i] < limit[i]:
                p = chain(base, at, f, pose(turn))
                if gap(bvh, p[i], p[i+1], r[i], r[i+1]) < -press:
                    turn[i] -= 1.5
                    break
                turn[i] += 1.5
        # A finger that found nothing curls as fingers do.
        if turn[1] >= limit[1]-2 and turn[0] >= limit[0]-2:
            turn = [want.get('idle', 40.), 45., 25.]
        q[f] = pose(turn)
        print('   ', f, [round(t) for t in turn])
    return dict(hand=0 if g['hand'] == 'left' else 1, part=g.get('part', 'Frame'), at=[round(c, 5) for c in at], turn=quat(base.to_quaternion()), fingers=[quat(k) for f in order for k in q[f]]), base, at, q


def quat(q):
    return [round(c, 5) for c in (q.x, q.y, q.z, q.w)]


grips, posed = {}, {}
for k, g in gestos.GRIPS.items():
    print('GRIP', k)
    grips[k], *posed[k] = solve(g)
out = os.path.join(ROOT, 'art', 'fp', name+'.json')
json.dump(sonidos.add(name, dict(hand=HAND, grips=grips, clips=gestos.CLIPS, **getattr(gestos, 'EXTRA', {}))), open(out, 'w', newline='\n'), separators=(',', ':'))
print('WROTE', out, os.path.getsize(out))

if '--foto' in args:
    where = args[args.index('--foto')+1]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene

    def add(label, v, t, colour):
        me = bpy.data.meshes.new(label)
        me.from_pydata([(p[0], -p[2], p[1]) for p in v], [], t)
        me.polygons.foreach_set('use_smooth', np.ones(len(t), bool))
        o = bpy.data.objects.new(label, me)
        s.collection.objects.link(o)
        mat = bpy.data.materials.new(label)
        mat.diffuse_color = colour
        me.materials.append(mat)
        return o
    tint = {'paint': (.7, .7, .68, 1), 'accent': (.9, .35, .1, 1), 'squad': (.3, .6, .9, 1), 'brass': (.7, .5, .2, 1)}
    for i, k in enumerate(kit.STUFF):
        if (raw['stuff'] == i).any() and k != 'glass':
            add(k, raw['p'].tolist(), raw['t'][raw['stuff'] == i].tolist(), tint.get(k, (.12, .13, .15, 1)))
    arm = np.load(os.path.join(kit.OUT, f'arm_{gestos.WEARER}.npz'))
    names = [n[0] for n in mano.names()]
    objects = {}
    for k, (base, at, q) in posed.items():
        m = {}
        b = base.to_quaternion()
        for bone in ('hand', 'twist', 'forearm'):
            m[bone] = (b, at)
        for f in order:
            r, o = b, at+b @ rest[f][0]*SIZE
            for i in range(3):
                r = r @ q[f][i]
                m[f'{f}{i+1}'] = (r, o-r @ rest[f][i]*SIZE)
                o = o+r @ (rest[f][i+1]-rest[f][i])*SIZE
        v = np.zeros_like(arm['p'])
        for i, bone in enumerate(names):
            r, o = m[bone]
            R = np.array(r.to_matrix())
            w = (arm['weight']*(arm['bone'] == i)).sum(1)
            v += w[:, None]*(arm['p']*SIZE @ R.T+np.array(o))
        t = arm['t']
        if grips[k]['hand']:
            v[:, 0] *= -1
            t = t[:, ::-1]
        objects[k] = add(k, v.tolist(), t.tolist(), (.25, .42, .36, 1) if grips[k]['hand'] else (.42, .33, .25, 1))
    s.render.engine = 'BLENDER_WORKBENCH'
    s.display.shading.light, s.display.shading.color_type, s.display.shading.show_cavity = 'STUDIO', 'MATERIAL', True
    s.display.shading.show_shadows = True
    s.world = bpy.data.worlds.new('w')
    s.world.color = (.5, .55, .6)
    cam = bpy.data.objects.new('c', bpy.data.cameras.new('c'))
    s.collection.objects.link(cam)
    s.camera = cam
    cam.data.type, cam.data.clip_start = 'ORTHO', .001
    s.render.resolution_x, s.render.resolution_y = 760, 620
    for i, (hands, way, centre, span) in enumerate(gestos.PHOTOS):
        for k, o in objects.items():
            o.hide_render = k not in hands
        d = Vector((way[0], -way[2], way[1])).normalized()
        cam.location = Vector((centre[0], -centre[2], centre[1]))+d
        cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
        cam.data.ortho_scale = span
        s.render.filepath = os.path.abspath(f'{where}{i}.png')
        bpy.ops.render.render(write_still=True)
    print('PHOTOS', len(gestos.PHOTOS))
