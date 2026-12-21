"""Arms that hold a rifle, baked over the library's own clips.

The Universal Animation Library has no armed locomotion, so its clips swing
empty hands. For each clip a pilot plays while armed this writes two
variants with the same legs, hips, spine and head, and new clavicles, arms
and hands:

  Rifle_<clip>   carried at low ready: the grip by the right hip, the
                 muzzle down and across to the left, both elbows bent and
                 down by the ribs
  Aim_<clip>     shouldered: the stock at the right shoulder, the muzzle
                 straight ahead

The weapon is placed in the chest's frame, so it rides every lean, twist and
bob of the clip's own spine, and a little of the clip's own arm swing is
kept, in phase with the stride. The right hand is fixed to the weapon; the
renderer hangs the weapon from that hand (GRIP, the weapon's axes in the
hand's) and only the left arm reaches, a little, for each weapon's own
handguard.

Each build gets its own set (<Build>:Rifle_<clip>, <Build>:Aim_<clip>),
baked on that build's skeleton as the game poses it (the fitted joints,
widened with the clothes) and checked against its clothes: any part of a
forearm or hand inside the trunk brings the weapon forward and out, an
elbow in the flank opens, each by as much as the clip's worst frame needs
and the same in every frame, so the arms never jump from one to the next.

Everything is in the library's space: metres, Y up, +Z forward, +X the
pilot's left.
"""
import json
from pathlib import Path

import numpy as np

from gltf_read import Glb, quat_matrix

ROOT = Path(__file__).resolve().parent.parent
BUILDS = ('Light', 'Medium', 'Heavy')
BULK = {'Light': 1.88, 'Medium': 2.17, 'Heavy': 2.56}  # buildShape in src/client/skeleton.cpp
PACK = 128
TRUNK = ('pelvis', 'spine_01', 'spine_02', 'spine_03')

BASES = ('Idle_Loop', 'Walk_Loop', 'Jog_Fwd_Loop', 'Sprint_Loop', 'Crouch_Idle_Loop', 'Jump_Loop')
SIDES = 'lr'

# Wrists and weapon, from the right shoulder at rest, in the chest's axes.
POSES = {
    'Rifle': {
        'wrist': (.12, -.36, .10),        # the right wrist by the hip, in front
        'muzzle': (.62, -.23, .75),       # down and across to the left
        'cant': .35,                      # the top of the weapon rolled out a little
        'support': (.02, -.035, .265),    # the left wrist, along the weapon
        'pole': {'r': (-.22, -1., -.30), 'l': (.45, -1., .05)},
        'swing': .06,                     # how much of the clip's arm swing is kept
        'follow': .2,                     # how much of the chest's twist the weapon takes
        'lean': .2,                       # and of its lean
    },
    'Aim': {
        'wrist': (.09, -.14, .14),
        'muzzle': (.03, 0., 1.),
        'cant': 0.,
        'support': (.02, -.05, .28),
        'pole': {'r': (-.65, -1., -.15), 'l': (.45, -1., .05)},
        'swing': .03,
        'follow': .25,
        'lean': .1,
    },
}


def partial(r, k):
    """k of a rotation: the axis kept, the angle scaled."""
    angle = np.arccos(np.clip((np.trace(r) - 1) / 2, -1, 1))
    if angle < 1e-6:
        return np.eye(3)
    axis = unit([r[2, 1] - r[1, 2], r[0, 2] - r[2, 0], r[1, 0] - r[0, 1]])
    a = angle * k
    kx = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
    return np.eye(3) + np.sin(a) * kx + (1 - np.cos(a)) * kx @ kx


def unit(v):
    v = np.asarray(v, np.float64)
    return v / np.linalg.norm(v)


def matrix_quat(m):
    t = np.trace(m)
    if t > 0:
        s = np.sqrt(t + 1) * 2
        q = [(m[2, 1] - m[1, 2]) / s, (m[0, 2] - m[2, 0]) / s, (m[1, 0] - m[0, 1]) / s, .25 * s]
    elif m[0, 0] > m[1, 1] and m[0, 0] > m[2, 2]:
        s = np.sqrt(1 + m[0, 0] - m[1, 1] - m[2, 2]) * 2
        q = [.25 * s, (m[0, 1] + m[1, 0]) / s, (m[0, 2] + m[2, 0]) / s, (m[2, 1] - m[1, 2]) / s]
    elif m[1, 1] > m[2, 2]:
        s = np.sqrt(1 + m[1, 1] - m[0, 0] - m[2, 2]) * 2
        q = [(m[0, 1] + m[1, 0]) / s, .25 * s, (m[1, 2] + m[2, 1]) / s, (m[0, 2] - m[2, 0]) / s]
    else:
        s = np.sqrt(1 + m[2, 2] - m[0, 0] - m[1, 1]) * 2
        q = [(m[0, 2] + m[2, 0]) / s, (m[1, 2] + m[2, 1]) / s, .25 * s, (m[1, 0] - m[0, 1]) / s]
    q = np.array(q)
    return q / np.linalg.norm(q)


def between(a, b):
    a, b = unit(a), unit(b)
    v, c = np.cross(a, b), float(np.dot(a, b))
    if c < -.9999:
        return np.diag([1., -1., -1.])
    k = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + k + k @ k / (1 + c)


def weapon_axes(muzzle, cant):
    """Columns: the weapon's left, up and muzzle, in the chest's axes."""
    z = unit(muzzle)
    x = unit(np.cross((0, 1, 0), z))
    y = np.cross(z, x)
    c, s = np.cos(cant), np.sin(cant)
    return np.column_stack((x * c + y * s, -x * s + y * c, z))


def elbow_of(a, b, pole, upper, lower):
    span = b - a
    d = float(np.clip(np.linalg.norm(span), 1e-3, upper + lower - 1e-4))
    axis = span / max(np.linalg.norm(span), 1e-6)
    bend = pole - axis * np.dot(pole, axis)
    if np.linalg.norm(bend) < 1e-6:
        bend = np.array([0., -1., 0.])
    along = (upper * upper - lower * lower + d * d) / (2 * d)
    height = np.sqrt(max(0., upper * upper - along * along))
    return a + axis * along + unit(bend) * height


class Body:
    """Forward kinematics of the library skeleton for one frame."""

    def __init__(self, sk, rotations, pelvis, fit=None):
        self.sk = sk
        self.fit = fit
        self.rot = [quat_matrix(q) for q in rotations]
        self.pelvis = pelvis if fit is None else fit.pelvis(pelvis)
        self.solve()

    def solve(self):
        sk = self.sk
        self.world_rot, self.world_pos = [], []
        for k in range(len(sk.names)):
            offset = (sk.local[k][:3, 3] if self.fit is None else self.fit.offsets[k]).copy()
            if sk.names[k] == 'pelvis':
                offset = np.array(self.pelvis, np.float64)
            p = sk.parent[k]
            if p < 0:
                self.world_rot.append(self.rot[k])
                self.world_pos.append(offset)
            else:
                self.world_rot.append(self.world_rot[p] @ self.rot[k])
                self.world_pos.append(self.world_pos[p] + self.world_rot[p] @ offset)

    def set_world(self, bone, world):
        """Gives a bone a world rotation; its children follow after solve()."""
        p = self.sk.parent[bone]
        self.rot[bone] = self.world_rot[p].T @ world
        self.solve()


class Fit:
    """One build's skeleton as the game poses it, and its clothes.

    The game widens the fitted joints across (x, z) by bulk / height and
    measures each bone from its widened parent (BodyRig in skeleton.cpp);
    the offsets here are the same numbers. The clothes are kept as points
    on their bones: the trunk's with their outward normals, the arms'
    below the middle of the upper arm."""

    def __init__(self, build, sk):
        self.build = build
        rig = json.loads((ROOT / 'art' / 'outfits' / (build + '.rig.json')).read_text())
        bones = rig['bones']
        assert [b['name'] for b in bones] == list(sk.names)
        bulk = BULK[build]
        across = bulk / (2.13 + (bulk - 2.17) * .17)
        widen = np.diag([across, 1., across])
        binds = [np.array(b['bind'], np.float64).reshape(4, 4).T for b in bones]
        for m in binds:
            m[:3, 3] = widen @ m[:3, 3]
        self.offsets = []
        for k, b in enumerate(bones):
            p = b['parent']
            self.offsets.append(np.zeros(3) if p < 0 else binds[p][:3, :3].T @ (binds[k][:3, 3] - binds[p][:3, 3]))
        i = sk.index
        self.scale = float(rig['scale'])
        self.rest = np.array(bones[i['pelvis']]['rest'], np.float64)
        self.pelvis_offset = self.offsets[i['pelvis']]
        self.across = across
        self.chests = [(i[n], binds[i[n]][:3, :3], binds[i[n]][:3, 3]) for n in ('spine_01', 'spine_03')]
        # The trunk's outline every five centimetres from the hips to the
        # shoulders, measured on its clothes: half its width, how far it
        # reaches in front (-z as authored) and behind. The hips are dressed
        # on the thighs, so the trunk alone reads too narrow there: they are
        # held to a hip's width at least.
        glb = Glb(ROOT / 'art' / 'outfits' / (build + '.glb'))
        trunk = [i[n] for n in TRUNK]
        found = []
        for mesh in glb.json['meshes']:
            for prim in mesh['primitives']:
                at = prim['attributes']
                v = glb.read(at['POSITION']).astype(np.float64)
                top = np.rint(glb.read(at['TEXCOORD_1'])[:, 0]).astype(int) // PACK
                found.append(v[np.isin(top, trunk)])
        v = np.concatenate(found)
        self.heights = np.arange(.9, 1.451, .05)
        outline = []
        for y in self.heights:
            band = v[np.abs(v[:, 1] - y) < .025]
            outline.append((np.percentile(np.abs(band[:, 0]), 95), -np.percentile(band[:, 2], 3),
                            np.percentile(band[:, 2], 97)))
        outline = np.array(outline)
        # Each the widest of it and its neighbours: the cloth between bands.
        outline = np.maximum.reduce([outline, np.roll(outline, 1, 0), np.roll(outline, -1, 0)])
        outline[:, 0] = np.maximum(outline[:, 0], .16)
        outline[:, 1] = np.clip(outline[:, 1], .12, .2)
        outline[:, 2] = np.maximum(outline[:, 2], .12)
        self.outline = outline

    def pelvis(self, clip_pelvis):
        return self.pelvis_offset + (np.asarray(clip_pelvis, np.float64) - self.rest) * self.scale

    def authored(self, body, p):
        """A point of the posed body where the clothes had it as made: by the
        belly's bone low down, by the chest's higher up."""
        for bone, r, o in self.chests:
            local = body.world_rot[bone].T @ (p - body.world_pos[bone])
            q = (r @ local + o) / [self.across, 1., self.across]
            if bone == self.chests[0][0] and q[1] < 1.1:
                return q
        return q

    def inside(self, body, p, radius):
        q = self.authored(body, p)
        y = (q[1] - self.heights[0]) / .05
        if y < -1 or y > len(self.heights):
            return 0.
        w, front, back = (np.interp(y, np.arange(len(self.heights)), self.outline[:, c]) + radius for c in range(3))
        depth = back if q[2] > 0 else front
        e = np.hypot(q[0] / w, q[2] / depth)
        return max(0., (1 - e) * min(w, depth))

    def buried(self, body, side):
        """How deep the side's forearm and wrist (first) and lower upper arm
        and elbow (second) are inside the trunk, in metres, sleeves and all."""
        i = self.sk_index
        a = body.world_pos[i['upperarm_' + side]]
        e = body.world_pos[i['lowerarm_' + side]]
        w = body.world_pos[i['hand_' + side]]
        fore = max(self.inside(body, e + (w - e) * t, .05) for t in (.3, .55, .8, 1.))
        elbow = max(self.inside(body, a + (e - a) * t, .045) for t in (.6, .8, 1.))
        return fore, elbow


def length(sk, bone, fit=None):
    return float(np.linalg.norm(sk.local[bone][:3, 3] if fit is None else fit.offsets[bone]))


def arms(sk, rotations, pelvis, pose, grip=None, fit=None):
    """New rotations for one clip: (frames, bones, 4)."""
    i = sk.index
    spec = POSES[pose]
    frames = len(rotations)
    if fit is not None:
        fit.sk_index = i
    rest_pelvis = sk.local[i['pelvis']][:3, 3] if fit is None else fit.rest
    rest = Body(sk, [sk_rest_quat(sk, k) for k in range(len(sk.names))], rest_pelvis, fit)
    chest0 = rest.world_rot[i['spine_03']]
    shoulder0 = rest.world_pos[i['upperarm_r']] - rest.world_pos[i['spine_03']]
    axes = weapon_axes(spec['muzzle'], spec['cant'])
    # The clip's own right hand relative to the chest, to keep some of its swing.
    bodies = [Body(sk, rotations[f], pelvis[f], fit) for f in range(frames)]
    swings = []
    for b in bodies:
        chest = b.world_rot[i['spine_03']] @ chest0.T
        swings.append(chest.T @ (b.world_pos[i['hand_r']] - b.world_pos[i['upperarm_r']]))
    swings = np.array(swings)
    swings -= swings.mean(axis=0)

    def solve(f, push, opened):
        b = Body(sk, rotations[f], pelvis[f], fit)
        chest = b.world_rot[i['spine_03']] @ chest0.T
        centre = b.world_pos[i['spine_03']]
        shoulder = centre + chest @ shoulder0
        # The weapon takes some of the chest's twist and little of its lean:
        # carried, it stays steadier than the trunk swinging under it, and a
        # run's forward lean does not tip the muzzle at the ground.
        ahead = chest @ np.array([0., 0., 1.])
        level = unit([ahead[0], 0., ahead[2]])
        yaw = np.arctan2(level[0], level[2]) * spec['follow']
        twist = np.array([[np.cos(yaw), 0, np.sin(yaw)], [0, 1, 0], [-np.sin(yaw), 0, np.cos(yaw)]])
        held = partial(between(level, ahead), spec['lean']) @ twist
        weapon = held @ axes
        # Clear of the trunk: forward, and out to the right (-x).
        clear = np.array([-.25, 0., .85]) * push
        wrist = shoulder + held @ (np.array(spec['wrist']) + spec['swing'] * swings[f] + clear)
        support = wrist + weapon @ np.array(spec['support'])
        for side, target in (('r', wrist), ('l', support)):
            up, low, hand = i['upperarm_' + side], i['lowerarm_' + side], i['hand_' + side]
            a = b.world_pos[up]
            l1, l2 = length(sk, low, fit), length(sk, hand, fit)
            out = np.array([1. if side == 'l' else -1., 0., 0.])
            pole = held @ (np.array(spec['pole'][side]) + out * opened[side])
            elbow = elbow_of(a, target, pole, l1, l2)
            b.set_world(up, between(b.world_pos[low] - a, elbow - a) @ b.world_rot[up])
            e = b.world_pos[low]
            b.set_world(low, between(b.world_pos[hand] - e, target - e) @ b.world_rot[low])
            # The wrist straight on the forearm, then the right hand onto the weapon.
            straight = b.world_rot[low] @ rest.rot[hand]
            if side == 'r' and grip is not None:
                b.set_world(hand, weapon @ grip.T)
            else:
                b.set_world(hand, straight)
        return b

    push = np.zeros(frames)
    opened = {'l': np.zeros(frames), 'r': np.zeros(frames)}
    if fit is not None:
        for f in range(frames):
            for _ in range(16):
                b = solve(f, push[f], {s: opened[s][f] for s in 'lr'})
                fore = {s: fit.buried(b, s) for s in 'lr'}
                moved = False
                if max(fore['r'][0], fore['l'][0]) > 0 and push[f] < .25:
                    push[f] += min(.02, max(.005, max(fore['r'][0], fore['l'][0])))
                    moved = True
                for s in 'lr':
                    if fore[s][1] > 0 and opened[s][f] < .8:
                        opened[s][f] += .1
                        moved = True
                if not moved:
                    break
        # One clearance for the whole loop: the weapon is held, not knocked
        # about by the trunk, so it keeps its place as the body moves under it.
        push[:] = push.max()
        opened = {s: np.full(frames, opened[s].max()) for s in 'lr'}
    out = np.array(rotations, np.float64).copy()
    worst = 0.
    for f in range(frames):
        b = solve(f, push[f], {s: opened[s][f] for s in 'lr'})
        if fit is not None:
            worst = max(worst, *(max(fit.buried(b, s)) for s in 'lr'))
        for k in range(len(sk.names)):
            out[f, k] = matrix_quat(b.rot[k])
    if fit is not None:
        print(f'  {fit.build} {pose}: push up to {push.max():.3f}, elbows {opened["l"].max():.2f}/'
              f'{opened["r"].max():.2f}, still inside {worst:.3f}', flush=True)
    return out


def sk_rest_quat(sk, k):
    return matrix_quat(sk.local[k][:3, :3])


def hand_grip(sk, fit=None):
    """The weapon's axes in the right hand's, the hand straight on the forearm
    of the shouldered pose: the same for every clip."""
    i = sk.index
    spec = POSES['Aim']
    rest_rot = [sk_rest_quat(sk, k) for k in range(len(sk.names))]
    rest_pelvis = sk.local[i['pelvis']][:3, 3] if fit is None else fit.rest
    rest = Body(sk, rest_rot, rest_pelvis, fit)
    rotations = np.array([rest_rot])
    pelvis = np.array([rest_pelvis])
    posed = arms(sk, rotations, pelvis, 'Aim', grip=None, fit=fit)[0]
    b = Body(sk, posed, pelvis[0], fit)
    chest0 = rest.world_rot[i['spine_03']]
    chest = b.world_rot[i['spine_03']] @ chest0.T
    weapon = chest @ weapon_axes(spec['muzzle'], spec['cant'])
    return b.world_rot[i['hand_r']].T @ weapon


def bake(sk, sample):
    """(name, base, rotations, pelvis) for every armed clip, the library's
    grip and each build's."""
    grip = hand_grip(sk)
    made = []
    for base in BASES:
        rotations, pelvis = sample(base)
        for pose in POSES:
            made.append((pose + '_' + base, base, arms(sk, rotations, pelvis, pose, grip), pelvis))
    grips = {}
    for build in BUILDS:
        fit = Fit(build, sk)
        grips[build] = hand_grip(sk, fit)
        print(build, flush=True)
        for base in BASES:
            rotations, pelvis = sample(base)
            for pose in POSES:
                print(' ', base, end='', flush=True)
                made.append((f'{build}:{pose}_{base}', base, arms(sk, rotations, pelvis, pose, grips[build], fit),
                             pelvis))
    return made, grip, grips
