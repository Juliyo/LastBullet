"""Convert the 2017 models and textures for scripts/import-media.sh on macOS and Linux."""
from collections import defaultdict
from functools import lru_cache
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "assets"
KINDS = {"map_kd": "albedo", "map_ks": "specular", "map_ke": "emissive",
         "map_kn": "normal", "norm": "normal", "map_bump": "normal", "bump": "normal"}
MODELS = {
    "weapons/pistol.obj": "Weapons/pistolaTexturizada.obj",
    "weapons/assault.obj": "Weapons/asalto.obj",
    "weapons/sniper.obj": "Weapons/sniperFinalv2.obj",
    "weapons/rocket.obj": "Weapons/rocket.obj",
    "items/medkit.obj": "Weapons/MedkitFinalV2.obj",
    "items/platform.obj": "Props/Plataforma.obj",
    "items/rocket_shell.obj": "bullets/rocketbullet.obj",
}
CLIPS = {
    "rifle_run": "0-16", "rifle_idle": "17-47", "rifle_jump": "94-117",
    "rocket_run": "118-134", "rocket_idle": "136-166", "rocket_jump": "168-190",
    "death": "48-93",
}
SOUNDS = (
    "shootPistola.mp3", "shoot.mp3", "shootSniper.mp3", "shootRocket.mp3", "reloadPistola.mp3",
    "reloadAssault.mp3", "reloadRifle.mp3", "rocketReload.mp3", "Jump.mp3", "death1.wav", "death2.wav",
    "death3.wav", "death4.wav", "health.mp3", "pickup.wav", "footsteps.wav", "Aim.mp3", "MenuSong.mp3",
    "sonidoAmbiente.mp3",
)
GUI = (
    "imagesets/LastBulletBackground.png", "imagesets/LastBulletHeader.png", "imagesets/LastBulletHUD2.png",
    "imagesets/LastBulletCarga.png", "imagesets/sniper.png", "fonts/Jura-DemiBold.ttf",
    "fonts/OpenSans.ttf", "fonts/LicenseSIL.txt", "fonts/LicenseApache.txt",
)


def convert_with_pillow(source, target, limit, alpha):
    """The conversion sips does on macOS, for systems without it."""
    from PIL import Image

    with Image.open(source) as image:
        if image.mode.startswith("I;16"):
            # Pillow clips 16-bit greyscale instead of scaling it.
            image = image.point(lambda v: v / 257).convert("L")
        # Drop the alpha without blending it, as the other importers do.
        image = image.convert("RGBA" if alpha else "RGB")
        if max(image.size) > limit:
            image.thumbnail((limit, limit), Image.Resampling.LANCZOS)
        if alpha:
            image.save(target)
        else:
            image.save(target, quality=92)


def has_alpha(source):
    from PIL import Image

    with Image.open(source) as image:
        return image.has_transparency_data


class Importer:
    def __init__(self, media, max_size):
        self.media = media
        self.max_size = max_size
        self.catalog = {}
        self.index = defaultdict(list)
        for path in sorted(media.rglob("*")):
            if path.suffix.lower() in (".png", ".jpg", ".jpeg", ".tif", ".tiff", ".tga") and path.is_file():
                self.index[path.name.lower()].append(path)

    def find_texture(self, reference, folder):
        ref = Path(reference.strip('"').replace("\\", "/"))
        for path in (self.media / ref, folder / ref, folder / ref.name):
            if path.is_file() and self.media in path.resolve().parents:
                return path.resolve()
        for ext in (ref.suffix.lower(), ".png", ".jpg", ".tif", ".tga"):
            hits = self.index.get(ref.stem.lower() + ext)
            if hits:
                return next((p for p in hits if folder in p.parents), hits[0])
        return None

    @lru_cache(maxsize=None)
    def convert(self, source, kind):
        sips = shutil.which("sips")
        if sips:
            info = subprocess.check_output([sips, "-g", "hasAlpha", "-g", "pixelWidth",
                                            "-g", "pixelHeight", source], text=True)
            props = dict(line.strip().split(": ", 1) for line in info.splitlines()[1:] if ": " in line)
            alpha = kind == "albedo" and props["hasAlpha"] == "yes"
        else:
            alpha = kind == "albedo" and has_alpha(source)
        limit = self.max_size if kind in ("albedo", "normal") else min(self.max_size, 1024)
        stem = re.sub(r"[^A-Za-z0-9_-]", "_", source.stem)
        if kind != "albedo":
            stem += "_" + kind
        name = "textures/" + stem + (".png" if alpha else ".jpg")
        if not sips:
            convert_with_pillow(source, OUT / name, limit, alpha)
            return name
        args = [sips, "-s", "format", "png" if alpha else "jpeg"]
        if not alpha:
            args += ["-s", "formatOptions", "92"]
        if max(int(props["pixelWidth"]), int(props["pixelHeight"])) > limit:
            args += ["-Z", str(limit)]
        subprocess.run([*args, source, "--out", OUT / name], check=True, stdout=subprocess.DEVNULL)
        return name

    def materials(self, mtl):
        result = []
        for raw in mtl.read_text(encoding="utf-8-sig", errors="replace").splitlines():
            parts = raw.split(None, 1)
            if len(parts) != 2:
                continue
            key, value = parts[0].lower(), parts[1].strip()
            if key == "newmtl":
                result.append({"name": value, "color": [1, 1, 1]})
            elif result and key == "kd":
                result[-1]["color"] = [float(v) for v in value.split()[:3]]
            elif result and key in KINDS and "noemisivo" not in value.lower():
                ref = re.sub(r"^(?:-\S+\s+\S+\s+)+", "", value)
                source = self.find_texture(ref, mtl.parent)
                if source:
                    result[-1][KINDS[key]] = self.convert(source, KINDS[key])
                else:
                    print(f"Warning: {mtl.name}: texture {ref} not found", file=sys.stderr)
        return result

    def model(self, obj, target):
        if not obj.is_file():
            print(f"Warning: missing {obj}", file=sys.stderr)
            return
        lines = obj.read_text(encoding="utf-8-sig", errors="replace").splitlines()
        library = next((line.split(None, 1)[1].strip() for line in lines if re.match(r"^mtllib\s+\S", line)), None)
        materials = []
        if library:
            mtl = obj.parent / library.replace("\\", "/")
            if not mtl.is_file() or self.media not in mtl.resolve().parents:
                mtl = obj.with_suffix(".mtl")
            if mtl.is_file():
                materials = self.materials(mtl)
        self.catalog[target] = materials
        if target.endswith(".lbanim"):
            return

        # The renderer shares textures through models.json, not the MTL files.
        mtl_out = (OUT / target).with_suffix(".mtl")
        with mtl_out.open("w", encoding="ascii", errors="replace") as out:
            for material in materials:
                print("newmtl", material["name"], file=out)
                print("Kd", *material["color"], end="\n\n", file=out)
        with (OUT / target).open("w", encoding="ascii", errors="replace") as out:
            print("mtllib", mtl_out.name, file=out)
            for line in lines:
                if re.match(r"^mtllib\s", line):
                    continue
                if re.match(r"^f\s", line):
                    # Fan triangulate n-gons for raylib's OBJ loader.
                    vertices = line.split()[1:]
                    for i in range(1, len(vertices) - 1):
                        print("f", vertices[0], vertices[i], vertices[i + 1], file=out)
                else:
                    print(line, file=out)


def main(media, max_size, baker):
    for folder in ("maps", "props", "textures", "weapons", "items", "sounds", "characters", "ui"):
        (OUT / folder).mkdir(parents=True, exist_ok=True)
    shutil.copyfile(media / "landing.json", OUT / "maps/landing.json")
    importer = Importer(media, max_size)
    zones = json.loads((media / "landing.json").read_text(encoding="utf-8-sig"))
    props = {prop["nombre"] for zone in zones if zone.get("tag") == "Zona" for prop in zone["o_children"]}
    for name in sorted(props):
        if "/" in name or "\\" in name:
            raise ValueError(f"Invalid prop name: {name}")
        base = re.sub(r"\s*\(\d+\)$", "", name)
        obj = media / "Props" / (name + ".obj")
        if not obj.is_file():
            obj = media / "Props" / (base + ".obj")
        importer.model(obj, f"props/{base}.obj")
    for target, source in MODELS.items():
        importer.model(media / source, target)

    soldier = media / "personaje1"
    for clip, frames in CLIPS.items():
        target = f"characters/soldier_{clip}.lbanim"
        importer.model(soldier / ("0" + frames.split("-")[0] + ".obj"), target)
        if baker:
            args = ["inplace"] if clip.endswith("_jump") else []
            subprocess.run([baker, soldier, OUT / target, frames, *args], check=True)
    if not baker:
        print("Warning: run scripts/build.sh to build LastBulletBake and bake the soldier.", file=sys.stderr)

    (OUT / "models.json").write_text(json.dumps(importer.catalog, indent=2) + "\n", encoding="utf-8")
    for sound in SOUNDS:
        shutil.copyfile(media / "Sounds" / sound, OUT / "sounds" / sound)
    for file in GUI:
        shutil.copy(ROOT / "Desarrollo/BulletTest/GUI" / file, OUT / "ui")
    size = sum(p.stat().st_size for p in OUT.rglob("*") if p.is_file()) / 1024**2
    print(f"Imported {len(props)} props, {importer.convert.cache_info().currsize} textures, {size:.1f} MiB")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve(), int(sys.argv[2]), sys.argv[3])
