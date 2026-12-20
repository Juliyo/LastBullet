"""Convert Last Bullet Models outfits to the renderer's two-texture fabric layout.

python tools/import_outfits.py "F:\\Last Bullet Models" --blender /path/to/blender
"""
import argparse
from pathlib import Path
import subprocess
import tempfile

import numpy as np
from import_equipment import ROOT, Model, layer, planes

# sRGB, roughness, squad dye. Dye changes only the fabric panels, leaving
# the rubber sole, straps, zips and bare fittings their original material.
FABRICS = {
    'base': ('273040', .78, 0), 'nylon': ('424e60', .74, 0),
    'rubber': ('181f2b', .81, 0), 'black': ('2c3340', .5, 0),
    'trim': ('dae2df', .42, .02), 'silver': ('99a5ad', .32, 0),
    'amber': ('f9ae3a', .39, .03), 'plate': ('555f67', .44, .07),
    'dye': ('d4d7de', .62, .96), 'dark': ('848996', .66, .72),
    'paint': ('e1e6e9', .34, .94), 'piping': ('fbffff', .4, .75),
    'visor': ('122e45', .99, .42), 'lens': ('2f98ac', .98, .36),
}
# Base, green mask, blue mask, overlap.
WARDROBE = {
    'TechHoodie': 'dye nylon trim rubber',
    'TechTrousers': 'base nylon dark black',
    'LargeSneakers': 'base trim dye rubber',
    'Balaclava': 'base rubber black nylon',
    'BikerJacket': 'nylon base dark black',
    'DemonLedMask': 'black silver paint rubber',
    'MultipocketSling': 'black dark trim silver',
    'TacticalGloves': 'rubber base paint silver',
    'TacticalTrousers': 'nylon base black dark',
    'TacticalVest': 'dye base trim black',
    'TacticalBoots': 'base black plate rubber',
    'TacticalHelmet': 'paint black silver trim',
    'Torso': 'dye dark amber trim',
    'AssaultPants': 'base dark plate rubber',
    'HipBag': 'plate base silver trim',
    'Helmet': 'paint base silver rubber',
    'AssaultGloves': 'base black paint silver',
}
BUILDS = ['Light', 'Medium', 'Heavy']


def fabric(name):
    rgb, r, dye = FABRICS[name]
    return np.array([v / 255 for v in bytes.fromhex(rgb)] + [r, dye], np.float32)


def material(folder, label):
    solid = {'Undersuit': 'base', 'Visor': 'visor', 'FilterLens': 'lens', 'DemonLedMaskVisor': 'lens'}
    if label in solid:
        paint = fabric(solid[label])
        return (np.full((4, 4, 4), paint[:4], np.float32),
                np.full((4, 4, 4), [.5, .5, 1, paint[4]], np.float32))
    if label == 'GasMask':
        base, norm = planes(folder, 'GasMask_01_A', 'GasMask')
        norm[:, :, 3] = 0
        base[:, :, 3] = np.clip(base[:, :, 3], .25, .79)
        return base, norm
    dim = 1024 if label in ('TacticalVest', 'Torso', 'TechHoodie') else (
        256 if label in ('Balaclava', 'HipBag', 'TacticalGloves', 'AssaultGloves') else 512)
    def read(suffix):
        path = next(folder.glob('T_' + label + '_' + suffix + '.*'))
        return layer(path, (dim, dim))
    tint = read('BaseColor')[:, :, :1]
    normal = read('Normal')
    pack = read('OcclusionCurvatureMaterialID')
    masks = read('ColorMask')
    palette = np.stack([fabric(i) for i in WARDROBE[label].split()])
    g, b = masks[:, :, 1:2], masks[:, :, 2:3]
    paint = ((palette[0] * (1.-g) + palette[1] * g) * (1.-b)
             + (palette[2] * (1.-g) + palette[3] * g) * b)
    ao, curve = pack[:, :, :1], pack[:, :, 1:2] - .54
    base = paint[:, :, :4]
    base[:, :, :3] *= np.clip(.25 + .78 * ao + .4 * curve + .26 * (tint - tint.mean()), .18, 1.24)
    base[:, :, :3] += np.clip(curve, 0, .46) ** 2 * .31
    base[:, :, 3:4] = np.clip(base[:, :, 3:4] - .27 * curve + .16 * (1.-ao), .19, .85)
    xy = (normal[:, :, :2] * 2 - 1) * .93
    normal[:, :, :2] = .5 * xy + .5
    normal[:, :, 2] = .5 + .5 * np.sqrt(np.maximum(0, 1 - (xy * xy).sum(2)))
    normal[:, :, 3] = paint[:, :, 4]
    return np.round(base * 63) / 63, np.round(normal * 127) / 127


def pack(src, tmp, target, name, materials):
    glb = Model(name)
    lookup = {}
    triangles = 0
    with np.load(tmp / (name + '.npz'), allow_pickle=False) as arrays:
        for key in arrays:
            if key.endswith('.i'):
                continue
            label = key.split('_')[0]
            if label not in lookup:
                if label not in materials:
                    materials[label] = material(src / 'Textures', label)
                lookup[label] = glb.material(label, *materials[label])
            v, i = arrays[key], arrays[key + '.i']
            triangles += len(i) // 3
            glb.piece(v[:, :12], i, lookup[label], skin=(v[:, 12:14], v[:, 14:]))
    path = target / (name + '.glb')
    glb.save(path)
    print(f'{name:14s} {triangles:6d} triangles   {path.stat().st_size/1048576:.2f} MiB', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library', type=Path)
    parser.add_argument('--blender', default='blender')
    args = parser.parse_args()
    src = args.library.resolve()
    target = ROOT / 'art' / 'outfits'
    target.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(prefix='lb-outfits-') as tmp:
        tmp = Path(tmp)
        subprocess.run([args.blender, '--background', '--factory-startup', '--python-exit-code', '1',
                        '--python', str(Path(__file__).with_name('outfit_mesh.py')),
                        '--', str(src / 'Models'), str(tmp), *BUILDS], check=True)
        materials = {}
        for item in BUILDS:
            pack(src, tmp, tmp, item, materials)
        for item in BUILDS:
            (target / (item + '.glb')).write_bytes((tmp / (item + '.glb')).read_bytes())


if __name__ == '__main__':
    main()
