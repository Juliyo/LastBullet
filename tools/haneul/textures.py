"""Cooks the CC0 texture sets of Haneul for the game's texture arrays.

python -I tools/haneul/textures.py DOWNLOADS

DOWNLOADS holds ph/<name>/{Diffuse,nor_gl,Rough,AO,Displacement}.jpg from Poly
Haven and acg/<name>.zip from ambientCG (2K JPG sets). Each layer becomes
  <name>_c.jpg  colour divided by its mean, so that the game tints it freely
  <name>_n.jpg  normal x, normal y (OpenGL), roughness
  <name>_h.jpg  occlusion, height (half size)
and layers.json says the mean colour and how many game units a tile covers.
"""
import io
import json
import sys
import zipfile
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parents[2] / 'art' / 'haneul' / 'mat'
UNIT = 2.1    # game units in a metre
MEAN = .36    # what the mean colour is stored as, linear
SIZE = 2048

# name, source, metres a tile covers (None: what the author measured), how
# much of its large-scale shading to take out, jpeg quality of the normals
LAYERS = [
    ('concrete', 'concrete_floor_worn_001', None, .7), ('cast', 'concrete_wall_008', None, .7),
    ('board', 'concrete_wall_007', None, .5), ('plaster', 'painted_plaster_wall', None, .7),
    ('wall', 'beige_wall_001', None, .8), ('screed', 'granular_concrete', None, .6),
    ('coating', 'painted_concrete', None, .2), ('granite', 'granite_tile_03', None, .5),
    ('paving', 'concrete_pavement', None, .5), ('terrazzo', 'Terrazzo013', 1.2, .3),
    ('tiles', 'Tiles040', 2.4, .5), ('ceiling', 'OfficeCeiling001', 2.4, .3),
    ('cladding', 'rectangular_facade_tiles', None, .5), ('sheet', 'box_profile_metal_sheet', None, .5),
    ('corrugated', 'CorrugatedSteel005', 1.9, .5), ('panel', 'blue_metal_plate', None, .6),
    ('steel', 'Metal009', 1.0, .5), ('chequer', 'metal_plate', None, .5), ('rust', 'rust_coarse_01', None, .3),
    ('chipped', 'PaintedMetal004', 1.6, .2), ('oak', 'oak_veneer_01', None, .4),
    ('boards', 'laminate_floor_02', None, .4), ('deck', 'wood_floor_deck', None, .4),
    ('plywood', 'plywood', None, .4), ('osb', 'oriented_strand_board', None, .5),
    ('brick', 'brick_wall_006', None, .5), ('broken', 'rough_concrete', None, .5),
    ('rooftiles', 'grey_roof_tiles', None, .5), ('fabric', 'poly_wool_herringbone', None, .5),
    ('vinyl', 'fabric_leather_02', None, .7), ('rubber', 'rubber_tiles', None, .5),
    ('gravel', 'gravel_floor_02', None, .6), ('grass', 'leafy_grass', None, .5),
    ('bark', 'bark_brown_02', None, .4), ('streaks', 'Leaking012C', 2.0, 0),
]


def linear(a):
    return np.where(a <= .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4)


def display(a):
    a = np.clip(a, 0, 1)
    return np.where(a <= .0031308, a * 12.92, 1.055 * a ** (1 / 2.4) - .055)


def blurred(a, radius):
    """A Gaussian blur that wraps around the tile, in the frequency domain."""
    f = np.fft.fftfreq(SIZE)[:, None] ** 2 + np.fft.rfftfreq(SIZE)[None] ** 2
    return np.fft.irfft2(np.fft.rfft2(a) * np.exp(-2 * (np.pi * radius * SIZE) ** 2 * f), s=a.shape)


def cook(job):
    name, source, metres, flatten, folder, sizes = job
    folder = Path(folder)
    zipped = folder / 'acg' / f'{source}.zip'
    if zipped.exists():
        pack = zipfile.ZipFile(zipped)
        names = dict(Diffuse='Color', nor_gl='NormalGL', Rough='Roughness', AO='AmbientOcclusion', Displacement='Displacement')
        files = {k: f'{source}_2K-JPG_{v}.jpg' for k, v in names.items()}

        def load(kind, mode):
            if files[kind] not in pack.namelist():
                return None
            return read(io.BytesIO(pack.read(files[kind])), mode)
    else:
        def load(kind, mode):
            path = folder / 'ph' / source / f'{kind}.jpg'
            return read(path, mode) if path.exists() else None
        metres = metres or sizes[source] / 1000

    def read(stream, mode):
        image = Image.open(stream)
        if image.mode.startswith('I'):  # 16 bits
            image = Image.fromarray((np.asarray(image, dtype=np.float32) / 257).astype(np.uint8))
        image = image.convert(mode)
        if image.size != (SIZE, SIZE):
            image = image.resize((SIZE, SIZE), Image.LANCZOS)
        return np.asarray(image, dtype=np.float32) / 255

    colour = linear(load('Diffuse', 'RGB'))
    mean = colour.reshape(-1, 3).mean(0)
    if flatten:
        light = colour @ np.array([.2126, .7152, .0722])
        wide = np.maximum(blurred(light, .16), 1e-3)
        colour = colour * ((light.mean() / wide) ** flatten)[..., None]
    colour = colour / np.maximum(colour.reshape(-1, 3).mean(0), 2e-3) * MEAN
    normal, rough = load('nor_gl', 'RGB'), load('Rough', 'L')
    hollow, height = load('AO', 'L'), load('Displacement', 'L')
    if hollow is None:
        hollow = np.ones((SIZE, SIZE), np.float32)
        if height is not None:  # what lies under its surroundings gets less light
            hollow = np.clip(1 - 3 * np.maximum(blurred(height, .02) - height, 0), .3, 1)
    if height is None:
        height = np.full((SIZE, SIZE), .5, np.float32)
    low, high = np.percentile(height, (.5, 99.5))
    height = np.clip((height - low) / max(high - low, 1e-3), 0, 1)

    def save(a, suffix, quality, size=SIZE):
        image = Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8))
        if size != SIZE:
            image = image.resize((size, size), Image.LANCZOS)
        image.save(OUT / f'{name}_{suffix}.jpg', quality=quality, subsampling=0, optimize=True)
        return (OUT / f'{name}_{suffix}.jpg').stat().st_size

    size = save(display(colour), 'c', 84)
    size += save(np.dstack([normal[..., 0], normal[..., 1], rough]), 'n', 84)
    size += save(np.dstack([hollow, height, height * 0]), 'h', 84, SIZE // 2)
    print(f'{name:12}{source:28}{metres:5.2f} m  rugosidad {rough.mean():.2f}  {size / 1e6:5.1f} MB', flush=True)
    return dict(name=name, source=source, units=round(metres * UNIT, 3), mean=[round(float(v), 4) for v in mean],
                rough=round(float(rough.mean()), 3))


if __name__ == '__main__':
    folder = Path(sys.argv[1])
    OUT.mkdir(parents=True, exist_ok=True)
    info = json.loads((folder / 'meta' / 'textures.json').read_text(encoding='utf-8'))
    sizes = {k: v['dimensions'][0] for k, v in info.items() if v.get('dimensions')}
    jobs = [(n, s, m, f, str(folder), {s: sizes.get(s, 2000)}) for n, s, m, f in LAYERS]
    with ProcessPoolExecutor(8) as pool:
        layers = list(pool.map(cook, jobs))
    (OUT / 'layers.json').write_text(json.dumps(dict(stored_mean=MEAN, layers=layers), indent=1) + '\n')
