"""Blender side of import_equipment.py. Import only the FBX files requested."""
from pathlib import Path
import math
import sys

import bpy
import numpy as np
from mathutils import Matrix

sys.path.insert(0, str(Path(__file__).parent))
from equipment_parts import PIECES, ROLES, WEIGHTS
from equipment_gloves import POSES, glove_pose


def fields(seq, prop, count, dtype=np.float32):
    data = np.empty((len(seq), count), dtype=dtype)
    seq.foreach_get(prop, data.ravel())
    return data


def corners_of(obj, mount):
    mesh = obj.data
    mesh.calc_loop_triangles()
    mesh.calc_tangents(uvmap=mesh.uv_layers[0].name)
    # A model's local +X points along the barrel. The renderer uses +Z,
    # +X to the pilot's left and +Y up, a rotation (no mirror).
    basis = Matrix(((0, 1, 0), (0, 0, 1), (1, 0, 0))).to_4x4()
    world = basis @ mount @ obj.matrix_world
    xyz = np.asarray(world.to_3x3(), dtype=np.float32)
    positions = fields(mesh.vertices, 'co', 3) @ xyz.T + np.asarray(world.translation, dtype=np.float32)
    rotation = np.asarray(world.to_quaternion().to_matrix(), dtype=np.float32)
    corners = fields(mesh.loops, 'vertex_index', 1, np.int32).ravel()
    normal = fields(mesh.corner_normals, 'vector', 3) @ rotation.T
    tangent = fields(mesh.loops, 'tangent', 3) @ rotation.T
    sign = fields(mesh.loops, 'bitangent_sign', 1)
    uv = fields(mesh.uv_layers[0].data, 'uv', 2)
    uv[:, 1] = 1 - uv[:, 1]
    # Changing texture origin reverses the bitangent, too.
    rows = np.hstack((positions[corners], normal, uv, tangent, -sign)).astype('<f4')
    assert np.isfinite(rows).all(), obj.name
    tris = fields(mesh.loop_triangles, 'loops', 3, np.int32)
    return rows, corners, tris, len(positions)


def geometry(obj, mount, groups, default):
    mesh = obj.data
    rows, corners, tris, count = corners_of(obj, mount)
    roles = np.full(count, ROLES.index(default), dtype=np.uint8)
    if groups and obj.vertex_groups:
        names = {vg.index: ROLES.index(groups.get(vg.name, default)) for vg in obj.vertex_groups}
        for v in mesh.vertices:
            if v.groups:
                roles[v.index] = names[max(v.groups, key=lambda g: g.weight).group]
    # Keep every mechanical part rigid. The few triangles with mixed
    # weights belong to the same part as the majority of their vertices.
    per_tri = np.median(roles[corners[tris]], axis=1).astype(np.uint8)
    for role in np.unique(per_tri):
        data = rows[tris[per_tri == role].ravel()]
        data[:, 3:] = np.round(data[:, 3:], 6)
        unique, idx = np.unique(data, axis=0, return_inverse=True)
        assert len(unique) < 65536, obj.name
        yield ROLES[role], unique, idx.astype('<u2').ravel()


def extract(src, out, item):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sockets = {}
    pieces = {}
    for part in PIECES[item]:
        name, labels = part[:2]
        labels = (labels,) if isinstance(labels, str) else labels
        mount = Matrix.Identity(4)
        if len(part) >= 3:
            socket = part[2]
            mount = sockets[socket] if isinstance(socket, str) else Matrix.Translation(socket)
        # These FBX files contain metres in a centimetre container. Keep the
        # root and bone transforms together. Never ask Blender to find textures
        # recursively in the source library.
        bpy.ops.object.select_all(action='DESELECT')
        bpy.ops.import_scene.fbx(filepath=str(src / (name + '.fbx')), use_image_search=False,
                                 global_scale=100.0, use_anim=False, use_custom_normals=True)
        imported = list(bpy.context.selected_objects)
        for obj in imported:
            if obj.type == 'ARMATURE':
                for bone in obj.data.bones:
                    world = obj.matrix_world @ bone.matrix_local
                    # Blender bones run along +Y whereas FBX sockets use +Z.
                    sockets[bone.name] = (Matrix.Translation(world.translation)
                                          @ world.to_quaternion().to_matrix().to_4x4()
                                          @ Matrix.Rotation(-math.pi * .5, 4, 'X'))
        meshes = sorted([obj for obj in imported if obj.type == 'MESH'], key=lambda o: o.name)
        assert len(meshes) == len(labels), (name, [m.name for m in meshes], labels)
        for obj, label in zip(meshes, labels):
            if label is None:
                continue
            if item == 'Gloves':
                for pose in POSES:
                    hand = glove_pose(bpy.context.scene, obj, pose)
                    for role, vertices, indices in geometry(hand, mount, {}, 'frame'):
                        key = '%s.%s.%s' % (pose, label, role)
                        pieces[key], pieces[key + '.i'] = vertices, indices
                    bpy.data.objects.remove(hand, do_unlink=True)
                continue
            default = part[3] if len(part) > 3 else 'frame'
            for role, vertices, indices in geometry(obj, mount, WEIGHTS.get(item), default):
                key = '%s.%s.%s' % (name, label, role)
                assert key not in pieces, key
                pieces[key] = vertices
                pieces[key + '.i'] = indices
        bpy.ops.object.delete()
    np.savez(out / (item + '.npz'), **pieces)
    print('EXPORTED', item, len(pieces) // 2, 'meshes', flush=True)


if __name__ == '__main__':
    src, out, *items = sys.argv[sys.argv.index('--') + 1:]
    for item in items or PIECES:
        extract(Path(src), Path(out), item)
