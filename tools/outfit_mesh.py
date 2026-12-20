"""Cook the recovered clothes on a common metre-scale rest pose in Blender.
The runtime skeleton is driven from the original LastBullet motion clips.
"""
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector, kdtree

sys.path.insert(0, str(Path(__file__).parent))
from equipment_mesh import corners_of
from equipment_gloves import glove_pose

OUTFITS = {
    'Light': [
        'Streetwear_TechHoodie', 'Streetwear_TechTrousers', 'Streetwear_LargeSneakers',
        'Streetwear_Balaclava', 'Streetwear_DemonLedMask', 'Streetwear_MultipocketSling',
        'Streetwear_BikerJacket', 'Military_TacticalGloves',
    ],
    'Medium': [
        'Military_TacticalTrousers', 'Military_TacticalVest', 'Military_TacticalBoots',
        'Streetwear_Balaclava', 'Military_TacticalHelmet', 'SM_GasMask_01_A',
        'Streetwear_BikerJacket', 'Military_TacticalGloves',
    ],
    'Heavy': [
        'Municipal_Torso', 'Military_AssaultPants', 'Military_TacticalBoots',
        'Streetwear_Balaclava', 'Racing_Helmet', 'Streetwear_HipBag',
        'Military_AssaultGloves',
    ],
}


def import_meshes(src, name):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(src / (name + '.fbx')), use_image_search=False,
                             global_scale=100.0, use_anim=False, use_custom_normals=True)
    return sorted((o for o in bpy.context.scene.objects if o.type == 'MESH'), key=lambda o: o.name)


def profile(name):
    """Collapse the extra twist, roll, collar and bend bones into rig::Bone."""
    side = int(name.endswith('_r'))
    if name.startswith('head'):
        return [(2, 1.)]
    if name.startswith('neck'):
        return [(1, .7), (2, .3)] if name == 'neck_01' else [(1, .27), (2, .73)]
    if name in ('spine_01', 'spine_02', 'spine_03'):
        rise = {'spine_01': .21, 'spine_02': .51, 'spine_03': .95}[name]
        return [(0, 1-rise), (1, rise)]
    if name.startswith(('chest', 'clavicle')):
        return [(1, 1.)]
    if name.startswith('upperarm'):
        return [(3 + side, 1.)]
    if name.startswith('elbow'):
        return [(3 + side, .5), (5 + side, .5)]
    if name.startswith(('lowerarm', 'hand', 'index', 'middle', 'ring', 'pinky', 'thumb')):
        return [(5 + side, 1.)]
    if name.startswith('thigh'):
        if name.startswith(('thigh_back', 'thigh_front')):
            return [(0, .8), (9 + side, .2)]
        return [(9 + side, 1.)]
    if name.startswith('knee'):
        return [(9 + side, .5), (11 + side, .5)]
    if name.startswith('calf'):
        return [(11 + side, 1.)]
    if name.startswith(('foot', 'ball')):
        return [(13 + side, 1.)]
    return [(0, 1.)]


def weights_for(obj):
    groups = {g.index: profile(g.name) for g in obj.vertex_groups}
    weights = np.zeros((len(obj.data.vertices), 15), np.float32)
    for v in obj.data.vertices:
        for g in v.groups:
            for joint, factor in groups[g.group]:
                weights[v.index, joint] += factor * g.weight
    return weights


def encode(weights):
    order = np.argsort(-weights, axis=1, kind='stable')[:, :4]
    w = np.take_along_axis(weights, order, axis=1)
    w /= np.maximum(1e-8, w.sum(1, keepdims=True))
    w = np.rint(w * 255).astype(np.int32)
    w[:, 0] += 255 - w.sum(1)
    assert w.min() >= 0 and w.max() <= 255
    return np.hstack((order[:, ::2] * 16 + order[:, 1::2], w)).astype(np.float32)


def save(arrays, name, rows, tris, weights):
    data = np.hstack((rows, encode(weights)))[tris.ravel()]
    data[:, 3:12] = np.round(data[:, 3:12], 6)
    unique, indices = np.unique(data, axis=0, return_inverse=True)
    assert name not in arrays and 0 < len(unique) < 65536, name
    arrays[name], arrays[name + '.i'] = unique, indices.astype('<u2').ravel()


def fit_base(src, build, mount, arrays):
    # The three low-poly archetypes carry no bone data. Transfer weights from
    # their matching, rigged mannequin to form an opaque technical underlayer.
    # Exclude the open hands since the fitted gloves are already articulated.
    mannequin, = import_meshes(src, 'SK_Mannequin_FullBody_' + build[0])
    tree = kdtree.KDTree(len(mannequin.data.vertices))
    for v in mannequin.data.vertices:
        tree.insert(mannequin.matrix_world @ v.co, v.index)
    tree.balance()
    skin = weights_for(mannequin)
    base, = import_meshes(src, 'SM_Archetype_' + build)
    ids = [tree.find(base.matrix_world @ v.co)[1] for v in base.data.vertices]
    w = skin[ids]
    rows, corners, tris, _ = corners_of(base, mount)
    p = rows[:, :3]
    # The heavy underlayer is wider and deeper than its armoured shell.
    # Fit the hidden trunk and thighs inside it without displacing joints.
    if build == 'Heavy':
        trunk = np.clip((.31 - np.abs(p[:, 0])) * 13, 0, 1)
        p[:, 2] *= 1. - .46 * trunk
        p[:, 0] *= 1. - .23 * trunk
        rows[:, :3] -= rows[:, 3:6] * .018
    else:
        rows[:, :3] -= rows[:, 3:6] * .005
    keep = ((np.abs(p[:, 0]) < .576) & (p[:, 1] > .16) & (p[:, 1] < 1.80))
    save(arrays, 'Undersuit', rows, tris[keep[tris].all(1)], w[corners])


def extract(src, out, build):
    arrays = {}
    scale = 1.0 / {'Light': .85, 'Medium': 1., 'Heavy': 1.15}[build]
    # Convert the FBX character space (-Y forward) to game space (-Z forward).
    mount = Matrix.Scale(scale, 4) @ Matrix(((0, 1, 0), (-1, 0, 0), (0, 0, 1))).to_4x4()
    fit_base(src, build, mount, arrays)
    for part in OUTFITS[build]:
        rigid = part.startswith('SM_')
        file = part if rigid else 'SK_' + part + '_' + build[0]
        for o in import_meshes(src, file):
            label = o.data.materials[0].name.split('_')[-1]
            if part.endswith('Gloves'):
                for joint, pose in ((7, 'Support'), (8, 'Trigger')):
                    hand = glove_pose(bpy.context.scene, o, pose, scale, smooth_fingers=False)
                    rows, _, tris, _ = corners_of(hand, Matrix.Identity(4))
                    weights = np.zeros((len(rows), 15), np.float32)
                    weights[:, joint] = 1
                    save(arrays, label + '_' + pose, rows, tris, weights)
                continue
            rows, corners, tris, count = corners_of(o, mount)
            if rigid:
                weights = np.zeros((count, 15), np.float32)
                weights[:, 2] = 1.
                label = 'FilterLens' if label == 'Glass' else 'GasMask'
            else:
                weights = weights_for(o)
            if label == 'BikerJacket':
                # Use the long cuffs under the rolled-up sleeves. The
                # transition stays inside the elbow protectors.
                p = rows[:, :3]
                tris = tris[(np.abs(p[:, 0]) > .397)[tris].all(1)]
                rows[:, :3] -= rows[:, 3:6] * .006
            elif label == 'Torso':
                # Extra space around the seams of the armoured undersuit.
                rows[:, :3] += rows[:, 3:6] * .009
            save(arrays, label, rows, tris, weights[corners])
    np.savez(out / (build + '.npz'), **arrays)
    print(build, list(k for k in arrays if not k.endswith('.i')), flush=True)


if __name__ == '__main__':
    source, target, *items = sys.argv[sys.argv.index('--') + 1:]
    for item in items or OUTFITS:
        extract(Path(source), Path(target), item)
