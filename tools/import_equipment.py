"""Cook Last Bullet Models for the game. Use Python 3.11+, Pillow, NumPy
and Blender 4.5. No dependencies or source library are needed to play.

python tools/import_equipment.py "F:\\Last Bullet Models" --blender /path/to/blender
"""
import argparse
import io
import json
from pathlib import Path
import struct
import subprocess
import tempfile

import numpy as np
from PIL import Image

from equipment_parts import PIECES, ROLES

ROOT = Path(__file__).resolve().parents[1]

# LastBullet finishes. The source ID maps describe regions, not base colour.
# sRGB, roughness, metallic. An alpha of 1 in the base map denotes a light.
FINISH = {
    'ink': ('272e3a', .63, .09),
    'rubber': ('1f2329', .78, .02),
    'steel': ('525d6b', .36, .72),
    'iron': ('383f49', .44, .64),
    'nickel': ('99acbc', .31, .76),
    'ice': ('bed4e2', .43, .22),
    'ivory': ('e6e5dc', .36, .21),
    'rust': ('c45034', .38, .43),
    'saffron': ('ffaf22', .38, .29),
    'copper': ('c28b56', .34, .78),
    'brass': ('e6b058', .26, .79),
    'crimson': ('b62b30', .42, .32),
    'salmon': ('ff5833', .37, .25),
    'blue': ('307397', .35, .39),
    'mint': ('20c5b6', .32, .32),
    'violet': ('7774dd', .34, .32),
    'lime': ('adde43', .38, .29),
    'signal': ('aafefe', 1, .08),
    'flare': ('ffaf48', 1, .1),
    'green': ('b0ff63', 1, .08),
}
# Base, R, G, B masks. Limited bright accents preserve the original colour
# language, including the three grenade types and the white medical tool.
PALETTES = {
    'Pistol': 'iron saffron rubber nickel',
    'Smg': 'iron saffron steel ink',
    'Rifle': 'iron copper rubber steel',
    'Carbine': 'ivory steel rust ink',
    'Shotgun': 'iron crimson nickel steel',
    'Sniper': 'steel copper ink iron',
    'Machine': 'iron rust steel nickel',
    'Rocket': 'iron saffron rubber steel',
    'RocketShell': 'iron saffron rubber steel',
    'Healer': 'ivory mint iron signal',
    'Dome': 'blue ivory signal steel',
    'Pad': 'iron saffron signal steel',
    'Cloak': 'ink steel signal violet',
    'Frag': 'saffron steel ink iron',
    'Fire': 'iron crimson flare steel',
    'Gas': 'steel rubber lime green',
    'Tablet': 'steel blue signal iron',
    'Paddle': 'mint signal ink ivory',
    'LMG_01_Belt_A': 'iron copper steel brass',
    'LMG_01_ButtStock_A': 'ink rust iron steel',
    'Shotgun_03_Shell_A': 'iron crimson brass brass',
    'Shotgun_03_Stock_A': 'crimson iron rubber ink',
    'PistolSuppressed_01_Slide_A': 'ink ivory steel blue',
    'MP5_01_Main_A': 'iron steel saffron ink',
    'MP5_01_Stock_B': 'rubber ink iron steel',
    'ScarH_01_Grip_A': 'steel rubber iron ink',
    'ScarH_01_Magazine_A': 'steel iron rust ink',
    'ScarH_01_StockFold_A': 'rubber ice iron ink',
    'Sniper_01_Stock_A': 'ice ink rubber blue',
    'Sniper_01_Scope_B': 'iron copper steel blue',
    'AssaultRifle_01_DustCover_A': 'iron steel rubber ice',
    'AssaultRifle_01_Mag_A': 'iron steel rubber ink',
    'Holographic_01_A': 'ink steel iron rust',
    'RedDotSight_01_A': 'iron rust ink steel',
    'HealingGun_01_Barrel_A': 'steel ink mint ivory',
}


def png(pixels):
    stream = io.BytesIO()
    data = np.uint8(np.clip(np.rint(pixels * 255), 0, 255))
    Image.fromarray(data).save(stream, 'PNG', compress_level=5)
    return stream.getvalue()


def layer(file, size):
    with Image.open(file) as im:
        # The alpha channel contains independent data. In RGBA mode,
        # ordinary resampling premultiplies RGB and destroys those channels.
        channels = im.convert('RGBA').split()
        return np.stack([np.asarray(c.resize(size, Image.Resampling.LANCZOS)) for c in channels],
                        axis=-1).astype(np.float32) / 255


def palette(entry):
    rgb, r, m = FINISH[entry]
    return np.array([a / 255 for a in bytes.fromhex(rgb)] + [r, m], dtype=np.float32)


def planes(folder, label, name):
    """Two RGBA8 textures. Normal RGB in glTF tangent space, metalness
    in its spare channel. Base alpha holds roughness (all parts are solid).
    """
    if label.startswith('@'):
        fixed = {'@signal': 'signal', '@screen': 'signal', '@lens': 'blue', '@lights': 'flare',
                 '@fins': 'steel', '@fuel': 'flare', '@panel': 'ink'}
        paint = palette(fixed[label])
        return (np.full((4, 4, 4), paint[:4], np.float32),
                np.full((4, 4, 4), [.5, .5, 1, paint[4]], np.float32))

    def path(suffix):
        for ext in ('.tga', '.dds'):
            file = folder / ('T_' + label + '_' + suffix + ext)
            if file.is_file():
                return file
        return None

    if label == 'TacticalGloves':
        size = (1024, 1024)
        norm = layer(path('Normal'), size)
        color = layer(path('BaseColor'), size)
        surface = layer(path('OcclusionCurvatureMaterialID'), size)
        masks = layer(path('ColorMask'), size)
        leather = palette('ink')[:3]
        fabric = palette('steel')[:3]
        base = np.zeros_like(norm)
        base[:, :, :3] = leather + (fabric - leather) * masks[:, :, 1:2]
        base[:, :, :3] += (palette('nickel')[:3] - leather) * masks[:, :, 2:3] * .53
        base[:, :, :3] *= (.24 + .68 * surface[:, :, :1] + .23 * color[:, :, :1]
                           + .35 * (surface[:, :, 1:2] - .45))
        base[:, :, 3] = .75 - .17 * masks[:, :, 1] - .21 * masks[:, :, 2]
        xy = (norm[:, :, :2] * 2 - 1) * .85
        norm[:, :, :2] = .5 * xy + .5
        norm[:, :, 2] = .5 + .5 * np.sqrt(np.maximum(0, 1 - (xy * xy).sum(2)))
        norm[:, :, 3] = .06 + masks[:, :, 2] * .26
        return np.round(base * 63) / 63, np.round(norm * 127) / 127

    normals = path('NWO') or path('NOW') or path('NOM')
    if not normals:
        raise FileNotFoundError('Missing relief for ' + label)
    cap = 1024 if any(x in label for x in ('Main', 'Scope', 'Stock', 'ScarH_01_A', 'Harvest',
                                            'Holographic', 'MP5_01_Barrel')) else 512
    if name in ('Case', 'Cartridge', 'RocketShell'):
        cap = 256
    with Image.open(normals) as source:
        ratio = max(1, max(source.size) // cap)
        size = tuple(i // ratio for i in source.size)
    norm = layer(normals, size)
    if normals.stem.endswith('_NOM'):
        base = layer(path('CR'), size)
        base[:, :, :3] *= (.4 + .6 * norm[:, :, 2:3])
        if name == 'Loot':
            base[:, :, :3] *= [1.32, .87, .30]
        metal = norm[:, :, 3] * .74
    else:
        mask = path('ID')
        ids = layer(mask, size) if mask else np.zeros_like(norm)
        if mask is None and label != 'Sniper_01_Mag_A':
            raise FileNotFoundError('Missing material masks for ' + label)
        scheme = PALETTES[label] if label in PALETTES else PALETTES[name]
        colors = np.array([palette(c) for c in scheme.split()])
        rgb = ids[:, :, :3]
        total = rgb.sum(2, keepdims=True)
        surface = colors[0] * np.maximum(0, 1 - total) + (rgb @ colors[1:]) / np.maximum(1, total)
        base, metal = surface[:, :, :4], surface[:, :, 4]
        wear, occ = (norm[:, :, k] for k in ((3, 2) if normals.stem.endswith('_NOW') else (2, 3)))
        light = base[:, :, 3] > .94
        # The packed masks have different ranges for cloth and bare metal.
        # Keep edge highlights and recessed fasteners when downsampling.
        scratch = np.clip((wear - .62) * 2.45, 0, 1) * .43
        base[:, :, :3] *= (.91 + .21 * wear - .29 * occ)[:, :, None]
        base[:, :, :3] += (np.array([.77, .79, .8]) - base[:, :, :3]) * scratch[:, :, None]
        base[:, :, 3] = np.where(light, 1, np.clip(base[:, :, 3] + .13 * occ - .14 * wear, .23, .86))
        metal += (.88 - metal) * scratch
    # TGA already uses the same downward V as our exported tangent frame.
    xy = (norm[:, :, :2] * 2 - 1) * .91
    norm[:, :, :2] = .5 * xy + .5
    norm[:, :, 2] = .5 + .5 * np.sqrt(np.maximum(0, 1 - (xy * xy).sum(2)))
    norm[:, :, 3] = metal
    # Discard sub-visible variation before compressing the material library.
    return np.round(base * 63) / 63, np.round(norm * 127) / 127

class Model:
    """Small glTF writer to preserve rigid pieces, custom normals and both
    packed alpha channels, including negative (mirrored) U coordinates.
    """
    def __init__(self, name):
        self.binary = bytearray()
        self.parts = []
        self.data = {'asset': {'version': '2.0', 'generator': 'LastBullet equipment'},
                     'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'mesh': 0, 'name': name}],
                     'meshes': [{'primitives': self.parts}], 'bufferViews': [], 'accessors': [],
                     'materials': [], 'textures': [], 'images': []}

    def append(self, table, entry):
        index = len(self.data[table])
        self.data[table].append(entry)
        return index

    def store(self, content):
        start = len(self.binary)
        self.binary.extend(content)
        self.binary.extend(bytes(-len(content) % 4))
        return self.append('bufferViews', {'buffer': 0, 'byteOffset': start, 'byteLength': len(content)})

    def accessor(self, data, kind, component, **fields):
        raw = data.tobytes()
        return self.append('accessors', dict(type=kind, componentType=component, count=len(data),
                                             bufferView=self.store(raw), **fields))

    def texture(self, data):
        image = self.append('images', {'bufferView': self.store(png(data)), 'mimeType': 'image/png'})
        return {'index': self.append('textures', {'source': image})}

    def material(self, label, base, norm):
        return self.append('materials', {
            'name': label,
            'pbrMetallicRoughness': {'baseColorTexture': self.texture(base), 'metallicFactor': .3},
            'normalTexture': self.texture(norm),
        })

    def piece(self, vertex, indices, material, role='frame', display=False, skin=None):
        xyz, n, uv, tangent = np.split(vertex, [3, 6, 8], axis=1)
        attrs = {'POSITION': self.accessor(xyz, 'VEC3', 5126, min=xyz.min(0).tolist(), max=xyz.max(0).tolist()),
                 'NORMAL': self.accessor(n, 'VEC3', 5126), 'TEXCOORD_0': self.accessor(uv, 'VEC2', 5126),
                 'TANGENT': self.accessor(tangent, 'VEC4', 5126)}
        if skin is not None:
            # Two pairs of bone IDs, packed into UV1, and four normalised
            # weights. The skeleton is driven by the live LastBullet pose.
            bones, weights = skin
            attrs['TEXCOORD_1'] = self.accessor(bones.astype('<f4'), 'VEC2', 5126)
            attrs['COLOR_0'] = self.accessor(weights.astype('u1'), 'VEC4', 5121, normalized=True)
        elif role != 'frame' or display:
            # Raylib discards primitive names. Keep the role on alpha, leaving
            # RGB white for viewers which multiply the vertex and base colours.
            colors = np.full((len(vertex), 4), 255, np.uint8)
            colors[:, 3] -= ROLES.index(role)
            if display:
                colors[:, 1] = 0
            attrs['COLOR_0'] = self.accessor(colors, 'VEC4', 5121, normalized=True)
        self.parts.append({'attributes': attrs, 'indices': self.accessor(indices, 'SCALAR', 5123),
                           'material': material, 'extras': {'hardware': role}})

    def save(self, destination):
        self.data['buffers'] = [{'byteLength': len(self.binary)}]
        js = json.dumps(self.data, separators=(',', ':'), allow_nan=False).encode()
        js += b' ' * (-len(js) % 4)
        buf = struct.pack('<4sIII4s', b'glTF', 2, 28 + len(js) + len(self.binary), len(js), b'JSON')
        buf += js + struct.pack('<I4s', len(self.binary), b'BIN\0')
        destination.write_bytes(buf + self.binary)


def pack(src, tmp, target, name):
    glb = Model(name)
    materials = {}
    triangles = 0
    with np.load(tmp / (name + '.npz'), allow_pickle=False) as arrays:
        for key in arrays:
            if key.endswith('.i'):
                continue
            _, label, role = key.split('.')
            if label not in materials:
                materials[label] = glb.material(label, *planes(src / 'Textures', label, name))
            vertex, indices = arrays[key], arrays[key + '.i']
            triangles += len(indices) // 3
            display = label in ('@panel', '@screen')
            if label == '@panel':
                # Render-target textures start at the lower left. Match the
                # active rectangle, excluding the tablet's black bezel.
                vertex[:, 6] = .5 + vertex[:, 2] / .166
                vertex[:, 7] = .5 + (vertex[:, 1] + .009) / .222
            if label == '@screen':
                vertex[:, 7] = (vertex[:, 1] - .079) / .028
            if display:
                vertex[:, 6:8] = np.clip(vertex[:, 6:8], .002, .998)
            glb.piece(vertex, indices, materials[label], role, display)
    path = target / (name + '.glb')
    glb.save(path)
    print(f'{name:14s} {triangles:6d} triangles   {path.stat().st_size/1048576:.2f} MiB', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library', type=Path)
    parser.add_argument('--blender', default='blender')
    parser.add_argument('--only', nargs='+', choices=list(PIECES))
    args = parser.parse_args()
    src = args.library.resolve()
    target = ROOT / 'art' / 'equipment'
    items = args.only or list(PIECES)
    target.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(prefix='lb-gear-') as tmp:
        tmp = Path(tmp)
        subprocess.run([args.blender, '--background', '--factory-startup', '--python-exit-code', '1',
                        '--python', str(Path(__file__).with_name('equipment_mesh.py')),
                        '--', str(src / 'Models'), str(tmp), *items], check=True)
        for name in items:
            pack(src, tmp, tmp, name)
        for item in items:
            (target / (item + '.glb')).write_bytes((tmp / (item + '.glb')).read_bytes())


if __name__ == '__main__':
    main()
