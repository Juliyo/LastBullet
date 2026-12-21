"""Bind the clothes of the three builds to the Universal Animation Library
skeleton (Quaternius, CC0, third_party/quaternius-ual) and bake its clips.

  python tools/rig_outfits.py

For every build it writes:
  art/outfits/<Build>.glb       the same meshes, skinned to the 65 bones
  art/outfits/<Build>.rig.json  that skeleton fitted to the clothes
and once, for everyone:
  art/anim/ual.json + ual.bin   the clips the pilots use, as local rotations

The clothes keep their rest space (metres, -Z forward, A pose). The library
stands in a T pose facing +Z, a little shorter. Its skeleton is turned and
scaled into that space, then every joint the clothes were cut around (the
shoulders, elbows, wrists, hips, knees and ankles) is moved onto them and
each limb is turned to follow. Bones keep the library's own axes, so its
rotations animate them unchanged: only the lengths are the clothes'.

Weights come from the library's mannequin, posed like the clothes. Each
vertex of the clothes already says which of the old fifteen body parts it
belongs to; it only takes mannequin weights from bones of those parts, so a
hand resting by the thigh never follows the leg.
"""
import json
import subprocess
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))
from gltf_read import Glb, node_matrix, quat_matrix
import rifle_clips

ROOT = Path(__file__).resolve().parent.parent
UAL = ROOT / 'third_party' / 'quaternius-ual' / 'UAL1_Standard.glb'
UAL_RM = ROOT / 'third_party' / 'quaternius-ual' / 'UAL1_Standard_RM.glb'
OUTFITS = ROOT / 'art' / 'outfits'
ANIM = ROOT / 'art' / 'anim'
BUILDS = ('Light', 'Medium', 'Heavy')
# The last commit with the clothes weighted to the fifteen parts of rig::Bone.
PRISTINE = 'cf1fafb'
GLOVE_L, GLOVE_R = 65, 66  # not bones: the renderer places the gloves itself
PACK = 128

CLIPS = ('Idle_Loop', 'Pistol_Idle_Loop', 'Walk_Loop', 'Jog_Fwd_Loop', 'Sprint_Loop', 'Crouch_Idle_Loop',
         'Crouch_Fwd_Loop', 'Jump_Start', 'Jump_Loop', 'Jump_Land', 'Death01', 'Hit_Chest', 'Interact')
FPS = 30

# The rest joints the clothes were cut around (left side; x mirrors).
SHOULDER, ELBOW, WRIST = (-.1699, 1.4964, .0765), (-.3664, 1.2936, .1001), (-.5702, 1.1355, .0331)
HIP, KNEE, ANKLE = (-.1308, .975, .0325), (-.1315, .5232, .0408), (-.1328, .0834, .1021)
NECK = (0., 1.64, .045)

# Which bones each of the old parts may take weights from.
PARTS = {
    0: ('pelvis', 'spine_01', 'thigh_l', 'thigh_r'),
    1: ('spine_01', 'spine_02', 'spine_03', 'clavicle_l', 'clavicle_r', 'neck_01'),
    2: ('neck_01', 'Head'),
    3: ('upperarm_l', 'clavicle_l', 'lowerarm_l'), 4: ('upperarm_r', 'clavicle_r', 'lowerarm_r'),
    5: ('lowerarm_l', 'upperarm_l', 'hand_l'), 6: ('lowerarm_r', 'upperarm_r', 'hand_r'),
    7: ('hand_l', 'lowerarm_l'), 8: ('hand_r', 'lowerarm_r'),
    9: ('thigh_l', 'pelvis', 'calf_l'), 10: ('thigh_r', 'pelvis', 'calf_r'),
    11: ('calf_l', 'thigh_l', 'foot_l'), 12: ('calf_r', 'thigh_r', 'foot_r'),
    13: ('foot_l', 'ball_l', 'calf_l'), 14: ('foot_r', 'ball_r', 'calf_r'),
}
PRIMARY = {0: 'pelvis', 1: 'spine_03', 2: 'Head', 3: 'upperarm_l', 4: 'upperarm_r', 5: 'lowerarm_l',
           6: 'lowerarm_r', 7: 'hand_l', 8: 'hand_r', 9: 'thigh_l', 10: 'thigh_r', 11: 'calf_l', 12: 'calf_r',
           13: 'foot_l', 14: 'foot_r'}
# Hard gear: the light's sling bag rides the upper back.
RIGID = {'MultipocketSling': 'spine_03'}
FLIP = np.diag([-1., 1., -1.])  # half a turn about Y: the library faces +Z


class Skeleton:
    def __init__(self, glb):
        js = glb.json
        skin = js['skins'][0]
        self.nodes = skin['joints']
        self.names = [js['nodes'][j]['name'] for j in self.nodes]
        self.index = {n: i for i, n in enumerate(self.names)}
        parent_node = {c: i for i, n in enumerate(js['nodes']) for c in n.get('children', [])}
        slot = {n: i for i, n in enumerate(self.nodes)}
        self.parent = [slot.get(parent_node.get(n), -1) for n in self.nodes]
        assert all(p < i for i, p in enumerate(self.parent)), 'parents first'
        self.local = [node_matrix(js['nodes'][n]) for n in self.nodes]
        self.world = []
        for i, m in enumerate(self.local):
            self.world.append(m if self.parent[i] < 0 else self.world[self.parent[i]] @ m)
        self.world = np.array(self.world)


def bone_matrix(rotation, position):
    m = np.eye(4)
    m[:3, :3], m[:3, 3] = rotation, position
    return m


def turn_between(a, b):
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    v, c = np.cross(a, b), float(np.dot(a, b))
    k = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + k + k @ k / (1 + c)


def mirror(p, side):
    return np.array(p) * (np.array([1., 1., 1.]) if side == 'l' else np.array([-1., 1., 1.]))


def fit(sk):
    """The library's bind pose moved onto the clothes' joints: world matrices."""
    p0 = sk.world[:, :3, 3] @ FLIP.T
    r0 = np.einsum('ij,njk->nik', FLIP, sk.world[:, :3, :3])
    scale = SHOULDER[1] / p0[sk.index['upperarm_l'], 1]
    pos, rot = p0 * scale, r0.copy()
    target = {}
    for s in 'lr':
        target.update({'upperarm_' + s: mirror(SHOULDER, s), 'lowerarm_' + s: mirror(ELBOW, s),
                       'hand_' + s: mirror(WRIST, s), 'thigh_' + s: mirror(HIP, s), 'calf_' + s: mirror(KNEE, s),
                       'foot_' + s: mirror(ANKLE, s)})
    i = sk.index
    hips = (target['thigh_l'] + target['thigh_r']) / 2 - (pos[i['thigh_l']] + pos[i['thigh_r']]) / 2
    chest = (target['upperarm_l'] + target['upperarm_r']) / 2 - (pos[i['upperarm_l']] + pos[i['upperarm_r']]) / 2
    neck = np.array(NECK) - pos[i['Head']]
    shift = {'root': np.zeros(3), 'pelvis': hips, 'spine_01': hips, 'spine_02': (hips + chest) / 2,
             'spine_03': chest, 'clavicle_l': chest, 'clavicle_r': chest, 'neck_01': (chest + neck) / 2,
             'Head': neck}
    for name, d in shift.items():
        pos[i[name]] += d
    for name, p in target.items():
        pos[i[name]] = p
    # Turn each bone so that it points at its (moved) child, as the clothes do.
    chains = [('spine_01', 'spine_02'), ('spine_02', 'spine_03'), ('spine_03', 'neck_01'), ('neck_01', 'Head')]
    for s in 'lr':
        chains += [('clavicle_' + s, 'upperarm_' + s), ('upperarm_' + s, 'lowerarm_' + s),
                   ('lowerarm_' + s, 'hand_' + s), ('thigh_' + s, 'calf_' + s), ('calf_' + s, 'foot_' + s)]
    turn = {}
    for a, b in chains:
        before = p0[i[b]] * scale - p0[i[a]] * scale
        after = pos[i[b]] - pos[i[a]]
        turn[a] = turn_between(before, after)
        rot[i[a]] = turn[a] @ rot[i[a]]
    world = np.array([bone_matrix(rot[k], pos[k]) for k in range(len(pos))])
    # The hands keep the forearm's turn; fingers, toes and the head ride
    # rigidly on their parent.
    for k, name in enumerate(sk.names):
        if name.startswith('hand_'):
            world[k][:3, :3] = turn['lowerarm_' + name[-1]] @ r0[k]
        parent = sk.parent[k]
        if name.startswith(('index', 'middle', 'ring', 'pinky', 'thumb', 'ball', 'Head')) and parent >= 0:
            before_parent = bone_matrix(r0[parent], p0[parent] * scale)
            before = bone_matrix(r0[k], p0[k] * scale)
            world[k] = world[parent] @ np.linalg.inv(before_parent) @ before
        if name == 'Head':
            world[k][:3, 3] = pos[k]
    library = np.array([bone_matrix(r0[k], p0[k] * scale) for k in range(len(pos))])
    return world, library, scale


def mannequin(glb, sk):
    js = glb.json
    positions, weights = [], []
    for p in js['meshes'][0]['primitives']:
        at = p['attributes']
        v = glb.read(at['POSITION'])
        j = glb.read(at['JOINTS_0'], normalize=False).astype(int)
        w = glb.read(at['WEIGHTS_0'])
        full = np.zeros((len(v), len(sk.names)))
        for c in range(4):
            np.add.at(full, (np.arange(len(v)), j[:, c]), w[:, c])
        positions.append(v)
        weights.append(full)
    return np.vstack(positions), np.vstack(weights)


def pose_mannequin(points, weights, sk, fitted, library):
    """The mannequin in the clothes' space and pose (linear blend skinning)."""
    scale = library[sk.index['upperarm_l']][1, 3] / sk.world[sk.index['upperarm_l']][1, 3]
    p = (points @ FLIP.T) * scale
    out = np.zeros_like(p)
    for b in range(len(sk.names)):
        m = fitted[b] @ np.linalg.inv(library[b])
        w = weights[:, b:b+1]
        if w.any():
            out += w * (p @ m[:3, :3].T + m[:3, 3])
    return out


def transfer(points, parts, source, source_weights, sk):
    """New weights: each old part's share, spread over its allowed bones as
    the nearest mannequin vertices weigh them."""
    allowed = {j: [sk.index[n] for n in names] for j, names in PARTS.items()}
    new = np.zeros((len(points), len(sk.names) + 2))
    for start in range(0, len(points), 256):
        chunk = points[start:start+256]
        d = ((chunk[:, None, :] - source[None, :, :]) ** 2).sum(-1)
        near = np.argpartition(d, 6, axis=1)[:, :6]
        dist = np.sqrt(np.take_along_axis(d, near, 1)) + 1e-3
        blend = (source_weights[near] / dist[:, :, None]).sum(1) / (1 / dist).sum(1)[:, None]
        for row, k in enumerate(range(start, start + len(chunk))):
            for j in np.nonzero(parts[k] > 1e-4)[0]:
                bones = allowed[int(j)]
                share = blend[row, bones]
                if share.sum() < .05:
                    new[k, sk.index[PRIMARY[int(j)]]] += parts[k, j]
                else:
                    new[k, bones] += parts[k, j] * share / share.sum()
    return new


def encode(weights):
    order = np.argsort(-weights, axis=1, kind='stable')[:, :4]
    w = np.take_along_axis(weights, order, axis=1)
    w /= np.maximum(1e-8, w.sum(1, keepdims=True))
    w = np.rint(w * 255).astype(np.int32)
    w[:, 0] += 255 - w.sum(1)
    order = np.where(w > 0, order, 0)
    return np.hstack((order[:, ::2] * PACK + order[:, 1::2])).astype(np.float64), w / 255.


def pristine(build):
    path = OUTFITS / (build + '.glb')
    glb = Glb(path)
    first = glb.json['meshes'][0]['primitives'][0]['attributes']['TEXCOORD_1']
    if glb.read(first).max() < 16 * 16:
        return glb
    # Already bound to the library: start again from the fifteen parts.
    data = subprocess.run(['git', 'show', f'{PRISTINE}:art/outfits/{build}.glb'], cwd=ROOT, capture_output=True,
                          check=True).stdout
    scratch = ROOT / 'build' / f'pristine-{build}.glb'
    scratch.parent.mkdir(exist_ok=True)
    scratch.write_bytes(data)
    glb = Glb(scratch)
    glb.path = path
    return glb


def drape(points, weights, sk, fitted):
    """The light's hood hangs down the back: below the skull and behind it
    the cloth follows the neck and the upper back, not the head, so it lies
    on the shoulders whatever the head does."""
    head, neck, chest = sk.index['Head'], sk.index['neck_01'], sk.index['spine_03']
    skull = fitted[head][:3, 3]
    below = np.clip((skull[1] + .04 - points[:, 1]) / .1, 0, 1)
    behind = np.clip((points[:, 2] - (skull[2] - .02)) / .06, 0, 1)
    move = weights[:, head] * below * behind
    weights[:, head] -= move
    weights[:, neck] += move * .55
    weights[:, chest] += move * .45


def rig(build, sk, fitted, library, scale, source, source_weights):
    glb = pristine(build)
    js = glb.json
    for p in js['meshes'][0]['primitives']:
        at = p['attributes']
        points = glb.read(at['POSITION'])
        packed = np.rint(glb.read(at['TEXCOORD_1'])).astype(int)
        share = glb.read(at['COLOR_0'])
        parts = np.zeros((len(points), 15))
        for c, (pair, div) in enumerate(((0, True), (0, False), (1, True), (1, False))):
            joint = packed[:, pair] // 16 if div else packed[:, pair] % 16
            np.add.at(parts, (np.arange(len(points)), joint), share[:, c])
        name = js['materials'][p['material']]['name']
        if 'Gloves' in name:
            weights = np.zeros((len(points), len(sk.names) + 2))
            weights[:, GLOVE_L if parts[:, 7].sum() > parts[:, 8].sum() else GLOVE_R] = 1
        elif name in RIGID:
            # Hard gear rides one bone whole instead of bending with the cloth.
            weights = np.zeros((len(points), len(sk.names) + 2))
            weights[:, sk.index[RIGID[name]]] = 1
        else:
            weights = transfer(points, parts, source, source_weights, sk)
            if build == 'Light':
                drape(points, weights, sk, fitted)
        joints, shares = encode(weights)
        glb.write(at['TEXCOORD_1'], joints)
        glb.write(at['COLOR_0'], shares)
    glb.save(OUTFITS / (build + '.glb'))
    # Local translations: the child in its parent's bind frame.
    bones = []
    for k, name in enumerate(sk.names):
        parent = sk.parent[k]
        local = fitted[k] if parent < 0 else np.linalg.inv(fitted[parent]) @ fitted[k]
        bones.append({'name': name, 'parent': parent, 'offset': [round(float(v), 6) for v in local[:3, 3]],
                      'bind': [round(float(v), 6) for v in fitted[k].T.ravel()],
                      'rest': [round(float(v), 6) for v in sk.local[k][:3, 3]]})
    (OUTFITS / (build + '.rig.json')).write_text(json.dumps({'scale': round(float(scale), 6), 'bones': bones}))
    print(build, 'bound to', len(sk.names), 'bones', flush=True)


def sample(glb, sk, clip):
    js = glb.json
    anim = next(a for a in js['animations'] if a['name'] == clip)
    end = 0.
    tracks = {}
    for ch in anim['channels']:
        s = anim['samplers'][ch['sampler']]
        times = glb.read(s['input'])[:, 0]
        values = glb.read(s['output'])
        end = max(end, float(times[-1]))
        tracks[(ch['target']['node'], ch['target']['path'])] = (times, values, s.get('interpolation', 'LINEAR'))
    frames = max(2, int(round(end * FPS)) + 1)
    rotations = np.zeros((frames, len(sk.names), 4))
    pelvis = np.zeros((frames, 3))
    root = np.zeros((frames, 3))
    for f in range(frames):
        t = min(end, f / FPS)
        for k, node in enumerate(sk.nodes):
            rest = js['nodes'][node]
            q = np.array(rest.get('rotation', [0, 0, 0, 1]), np.float64)
            if (node, 'rotation') in tracks:
                q = interpolate(*tracks[(node, 'rotation')], t, True)
            rotations[f, k] = q / np.linalg.norm(q)
            if sk.names[k] in ('pelvis', 'root'):
                v = np.array(rest.get('translation', [0, 0, 0]), np.float64)
                if (node, 'translation') in tracks:
                    v = interpolate(*tracks[(node, 'translation')], t, False)
                (pelvis if sk.names[k] == 'pelvis' else root)[f] = v
    return rotations, pelvis, root, end


def interpolate(times, values, mode, t, quaternion):
    if mode == 'CUBICSPLINE':
        values = values[1::3]
    k = int(np.searchsorted(times, t, side='right')) - 1
    if k < 0:
        return values[0]
    if k >= len(times) - 1 or mode == 'STEP':
        return values[min(k, len(values) - 1)]
    u = (t - times[k]) / max(1e-6, times[k + 1] - times[k])
    a, b = values[k], values[k + 1]
    if quaternion:
        if np.dot(a, b) < 0:
            b = -b
        q = a * (1 - u) + b * u
        return q / np.linalg.norm(q)
    return a * (1 - u) + b * u


def bake(sk, glb, moving):
    ANIM.mkdir(parents=True, exist_ok=True)
    blob, meta = [], []
    offset = 0
    sampled = {}
    for clip in CLIPS:
        rotations, pelvis, _, length = sample(glb, sk, clip)
        stride = 0.
        if clip in ('Walk_Loop', 'Jog_Fwd_Loop', 'Sprint_Loop', 'Crouch_Fwd_Loop'):
            _, _, root, _ = sample(moving, Skeleton(moving), clip)
            stride = float(np.linalg.norm(root[-1] - root[0]))
        sampled[clip] = (rotations, pelvis, length, stride)
    # The same clips with arms that hold a rifle (tools/rifle_clips.py).
    armed, grip, grips = rifle_clips.bake(sk, lambda base: sampled[base][:2])
    every = [(clip, *sampled[clip]) for clip in CLIPS]
    every += [(name, rotations, pelvis, *sampled[base][2:]) for name, base, rotations, pelvis in armed]
    for clip, rotations, pelvis, length, stride in every:
        data = np.hstack((rotations.reshape(len(rotations), -1), pelvis)).astype('<f4')
        meta.append({'name': clip, 'frames': len(rotations), 'fps': FPS, 'length': round(length, 4),
                     'stride': round(stride, 4), 'offset': offset})
        offset += data.size
        blob.append(data.ravel())
    (ANIM / 'ual.bin').write_bytes(np.concatenate(blob).tobytes())
    (ANIM / 'ual.json').write_text(json.dumps({'bones': sk.names, 'clips': meta,
                                               'grip': [round(float(v), 6) for v in rifle_clips.matrix_quat(grip)],
                                               'grips': {b: [round(float(v), 6) for v in rifle_clips.matrix_quat(g)]
                                                         for b, g in grips.items()},
                                               'source': 'Universal Animation Library, Quaternius, CC0 1.0'},
                                              indent=1))
    print('clips', ', '.join(f"{m['name']} ({m['frames']}, stride {m['stride']})" for m in meta), flush=True)


def main():
    glb = Glb(UAL)
    sk = Skeleton(glb)
    fitted, library, scale = fit(sk)
    points, weights = mannequin(glb, sk)
    source = pose_mannequin(points, weights, sk, fitted, library)
    # --clips bakes the animation alone, the clothes as they are.
    if sys.argv[1:] != ['--clips']:
        for build in sys.argv[1:] or BUILDS:
            rig(build, sk, fitted, library, scale, source, weights)
    bake(sk, glb, Glb(UAL_RM))


if __name__ == '__main__':
    main()
