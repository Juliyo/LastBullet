"""Pose the supplied glove on its finger skeleton without needing animations.

Lengths come from the medium pilot's bind pose. The grip origin is the
top of the handle, +Z points forward. Export several lightweight poses using
one shared set of materials. The sleeve follows the wrist separately.
"""
import math
import bpy
import bmesh
from mathutils import Vector, Matrix

POSES = ['Trigger', 'Support', 'Carry', 'Point', 'Open', 'Clamp', 'Grip']
FINGERS = ['index', 'middle', 'ring', 'pinky']


def glove_pose(scene, source, pose, scale=1., smooth_fingers=True):
    right = pose in ('Trigger', 'Point', 'Grip')
    arm = next(o for o in scene.objects if o.type == 'ARMATURE')
    joints = {b.name[:-2]: (arm.matrix_world @ b.head_local) * scale
              for b in arm.data.bones if b.name.endswith('_l')}
    # Shorter finger chains on the armoured gloves end at the last
    # articulated knuckle. Give them a tip so the same grips work.
    for finger in FINGERS:
        a, b, c = [finger + '_0' + str(j) for j in (2, 3, 4)]
        joints.setdefault(c, joints[b] + (joints[b] - joints[a]) * .72)
    joints.setdefault('thumb_03', joints['thumb_02'] + (joints['thumb_02'] - joints['thumb_01']) * .75)
    y = (joints['index_02'] - joints['pinky_02']).normalized()
    x = y.cross(joints['middle_02'] - joints['hand']).normalized()
    z = x.cross(y)
    basis = Matrix((x, y, z))
    local = lambda p: basis @ (p - joints['hand'])
    rest = {k: local(v) for k, v in joints.items()}
    palm = Matrix.Rotation(-.083, 3, 'X')
    wrist = Vector((.032, -.055, -.074))
    if pose == 'Carry':
        wrist.x += .011
    elif pose == 'Support':
        palm = Matrix.Rotation(-.73, 3, 'Y') @ Matrix.Rotation(-1.42, 3, 'Z')
        wrist = Vector((.037, -.045, -.066))
    elif pose == 'Open' or pose == 'Point':
        palm = Matrix.Identity(3)
        wrist = Vector((0, 0, -.09))

    transforms = {}
    for finger in [*FINGERS, 'thumb']:
        thumb = finger == 'thumb'
        names = [finger + '_0' + str(j) for j in range(1, 4 if thumb else 5)]
        base = 0 if thumb else 1
        src = [rest[n] for n in names]
        src.append(src[-1] + (src[-1]-src[-2]).normalized() * (.029 if thumb else .021))
        pos = wrist + palm @ src[base]
        rot = palm
        for j in range(base, len(names)):
            seg = src[j + 1] - src[j]
            k = j - base
            if pose == 'Open' or (pose == 'Point' and finger == 'index'):
                d = seg.normalized()
                if pose == 'Point':
                    d = Vector((-.04, .13, 1))
            elif thumb:
                if pose == 'Support':
                    d = [(.1, .52, .87), (.21, .5, .82), (-.1, .18, .98)][k]
                elif pose == 'Point':
                    d = [(-.74, .11, .65), (-.83, .12, .57), (-.12, .11, 1)][k]
                else:
                    d = [(-.65,.42,.7), (-.83,.04,.64), (-.22,-.08,.94)][k]
            elif pose == 'Support':
                d = [(-.80, .16, .63), (-.45,.75,.49), (.15,.9,.4)][k]
                if finger == 'pinky':
                    d = [(-.68,.22,.71), (-.3,.81,.48), (.15,.9,.4)][k]
            elif pose == 'Trigger' and finger == 'index':
                d = [(-.19,.06,.98), (-.76,-.24,.61), (-.35,-.32,-.87)][k]
            else:
                angles = (.19,.88,1.66) if pose == 'Point' else (
                    (.58, 1.41, 2.17) if pose == 'Carry' else (.88, 2.03, 2.85))
                angle = angles[k]
                if finger == 'pinky':
                    angle += .17
                d = (-math.sin(angle), -.09, math.cos(angle))
            # Rotate about the current knuckle and preserve each phalanx
            # length. Accumulate from the parent so fingertips never flip.
            target = Vector(d).normalized()
            rot = (rot @ seg).rotation_difference(target).to_matrix() @ rot
            transforms[names[j]] = (rot, pos - rot @ src[j])
            pos += target * seg.length

    def vertex(v):
        p = local((source.matrix_world @ v.co) * scale)
        if not v.groups:
            return wrist + palm @ p
        posed = Vector()
        for g in v.groups:
            joint = source.vertex_groups[g.group].name[:-2]
            rot, move = transforms.get(joint, (palm, wrist))
            posed += (rot @ p + move) * g.weight
        if right:
            posed.x *= -1
        # geometry() converts from FBX axes to the render frame.
        return (posed.z, posed.x, posed.y)

    mesh = source.data
    selected = [v for v in mesh.vertices if (source.matrix_world @ v.co).x > 0]
    indices = {v.index: j for j, v in enumerate(selected)}
    faces = [f for f in mesh.polygons if all(i in indices for i in f.vertices)]
    winding = slice(None, None, -1 if right else 1)
    target = bpy.data.meshes.new(pose)
    target.from_pydata([vertex(v) for v in selected], [],
                       [[indices[i] for i in list(f.vertices)[winding]] for f in faces])
    uv = target.uv_layers.new(name='Glove')
    for f, orig in zip(target.polygons, faces):
        f.use_smooth = True
        for i, j in zip(f.loop_indices, list(orig.loop_indices)[winding]):
            uv.data[i].uv = mesh.uv_layers[0].data[j].uv
    # The original FBX has split normals at UV islands. Join the coincident
    # corners, retain per-loop UVs, then soften fingers at arm's length.
    bm = bmesh.new()
    bm.from_mesh(target)
    bmesh.ops.remove_doubles(bm, verts=list(bm.verts), dist=.00003)
    bm.to_mesh(target)
    bm.free()
    target.update()
    obj = bpy.data.objects.new(pose, target)
    scene.collection.objects.link(obj)
    if not smooth_fingers:
        return obj
    sub = obj.modifiers.new('Finger curvature', 'SUBSURF')
    sub.levels = 1
    dg = bpy.context.evaluated_depsgraph_get()
    smooth = bpy.data.meshes.new_from_object(obj.evaluated_get(dg))
    bpy.data.objects.remove(obj, do_unlink=True)
    return bpy.data.objects.new(pose + '_posed', smooth)
