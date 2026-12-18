"""Bring CC0 street props into art/props, ready for the game, in Blender 4.5 LTS.

blender -b --factory-startup --python-exit-code 1 --python tools/import_props.py
Sources (CC0, downloaded to build/packs, not in the repository):
  polyhaven/<id>   https://polyhaven.com, glTF with 1K textures
  kaykit-city-builder-bits   https://kaylousberg.itch.io/city-builder-bits
Each prop is joined into one object, stands on y = 0 centred on its footprint,
faces +Z, is decimated to a budget and gets 512 px textures. Its size goes to
art/props/props.json, which distrito_layout.py reads to give it a collider.
"""
import json
import sys
from math import radians
from pathlib import Path

import bpy
from mathutils import Vector, Matrix

ROOT = Path(__file__).resolve().parents[1]
PACKS = ROOT / 'build' / 'packs'
OUT = ROOT / 'art' / 'props'
KAYKIT = 'kaykit-city-builder-bits/KayKit_City_Builder_Bits_1.0_FREE/Assets/gltf'

# name: source, yaw (degrees, to face +Z), triangle budget, uniform scale, objects to keep
PROPS = {
    'BarrelRed': ('polyhaven/Barrel_01/Barrel_01_1k.gltf', 0, 3000, 1, None),
    'BarrelBlue': ('polyhaven/Barrel_02/Barrel_02_1k.gltf', 0, 3000, 1, None),
    'BarrelOld': ('polyhaven/barrel_03/barrel_03_1k.gltf', 0, 3000, 1, None),
    'Cardboard': ('polyhaven/cardboard_box_01/cardboard_box_01_1k.gltf', 0, 2500, 1, None),
    'TrashCan': ('polyhaven/metal_trash_can/metal_trash_can_1k.gltf', 0, 5000, 1,
                 ['metal_trash_can', 'metal_trash_can_lid', 'metal_trash_can_handle_left', 'metal_trash_can_handle_right']),
    'TrashBag': ('polyhaven/trashbag/trashbag_1k.gltf', 0, 3000, 1, None),
    'Barrier': ('polyhaven/concrete_road_barrier_02/concrete_road_barrier_02_1k.gltf', 0, 5000, 1, None),
    'WetFloor': ('polyhaven/WetFloorSign_01/WetFloorSign_01_1k.gltf', 0, 1000, 1, None),
    'AirCon': ('polyhaven/exterior_aircon_unit/exterior_aircon_unit_1k.gltf', 0, 6000, 1, ['exterior_aircon_unit']),
    'Tyre': ('polyhaven/old_tyre/old_tyre_1k.gltf', 0, 2500, 1, None),
    'PlasticCrate': ('polyhaven/plastic_crate_02/plastic_crate_02_1k.gltf', 0, 3000, 1, None),
    'WoodCrate': ('polyhaven/wooden_crate_01/wooden_crate_01_1k.gltf', 0, 3000, 1, None),
    'WoodCrate2': ('polyhaven/wooden_crate_02/wooden_crate_02_1k.gltf', 0, 3000, 1, None),
    'Propane': ('polyhaven/propane_tank/propane_tank_1k.gltf', 0, 3000, 1, None),
    'Generator': ('polyhaven/portable_generator/portable_generator_1k.gltf', 0, 7000, 1, None),
    'Utility': ('polyhaven/utility_box_01/utility_box_01_1k.gltf', 0, 4000, 1, None),
    'Utility2': ('polyhaven/utility_box_02/utility_box_02_1k.gltf', 0, 5000, 1, None),
    'Jerrycan': ('polyhaven/metal_jerrycan_green/metal_jerrycan_green_1k.gltf', 0, 3000, 1, None),
    'HandTruck': ('polyhaven/hand_truck/hand_truck_1k.gltf', 0, 5000, 1, None),
    'CoveredCar': ('polyhaven/covered_car/covered_car_1k.gltf', 0, 8000, 1, None),
    'Sedan': (f'{KAYKIT}/car_sedan.gltf', 0, 4000, 4.6, None),
    'Taxi': (f'{KAYKIT}/car_taxi.gltf', 0, 4000, 4.6, None),
    'Hatchback': (f'{KAYKIT}/car_hatchback.gltf', 0, 4000, 4.6, None),
    'Wagon': (f'{KAYKIT}/car_stationwagon.gltf', 0, 4000, 4.6, None),
    'Police': (f'{KAYKIT}/car_police.gltf', 0, 4000, 4.6, None),
}
TEXTURE = 512


def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def triangles(objs):
    return sum(len(p.vertices) - 2 for o in objs for p in o.data.polygons)


def prepare(name, source, yaw, budget, scale, keep):
    clear()
    bpy.ops.import_scene.gltf(filepath=str(PACKS / source))
    meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH' and (not keep or o.name in keep)]
    for o in list(bpy.context.scene.objects):
        if o not in meshes:
            continue
        world = o.matrix_world.copy()
        o.parent = None
        o.matrix_world = world
    for o in list(bpy.context.scene.objects):
        if o not in meshes:
            bpy.data.objects.remove(o)
    bpy.ops.object.select_all(action='DESELECT')
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    obj.data.transform(Matrix.Rotation(radians(yaw), 4, 'Z') @ Matrix.Scale(scale, 4))
    pts = [v.co for v in obj.data.vertices]
    mn = Vector(min(p[i] for p in pts) for i in range(3))
    mx = Vector(max(p[i] for p in pts) for i in range(3))
    obj.data.transform(Matrix.Translation(-Vector(((mn.x + mx.x) / 2, (mn.y + mx.y) / 2, mn.z))))
    before = triangles([obj])
    if before > budget:
        mod = obj.modifiers.new('budget', 'DECIMATE')
        mod.ratio = budget / before
        bpy.ops.object.modifier_apply(modifier=mod.name)
    for image in bpy.data.images:
        if image.size[0] > TEXTURE:
            image.scale(TEXTURE, max(1, image.size[1] * TEXTURE // image.size[0]))
    size = mx - mn
    # Blender is Z up; the game is Y up with depth along Z.
    return [round(size.x * 1, 3), round(size.z, 3), round(size.y, 3)], before, triangles([obj])


def main():
    OUT.mkdir(exist_ok=True)
    only = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    index_path = OUT / 'props.json'
    index = json.loads(index_path.read_text()) if index_path.exists() else {}
    for name, (source, yaw, budget, scale, keep) in PROPS.items():
        if only and name not in only:
            continue
        size, before, after = prepare(name, source, yaw, budget, scale, keep)
        bpy.ops.export_scene.gltf(filepath=str(OUT / f'{name}.glb'), export_format='GLB', export_yup=True,
                                  export_apply=True, export_image_format='JPEG', export_jpeg_quality=85,
                                  export_animations=False, export_cameras=False, export_lights=False)
        index[name] = size
        print(f'PROP {name}: {size} m, {before} -> {after} triangles')
    index_path.write_text(json.dumps(dict(sorted(index.items())), indent=1) + '\n')


main()
