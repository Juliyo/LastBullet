"""Models the props of Haneul and writes them for the game.

blender -b --factory-startup --python-exit-code 1 --python tools/haneul/build.py -- [names...] [--blend file]
    ... -- --names FILE     only writes the names of all of them, one a line

One GLB per level of detail in art/haneul/props, and a line for each one in
art/haneul/props/list/NAME.json with its size, from which the inventory comes.
"""
import inspect
import json
import os
import subprocess
import sys
import time
from pathlib import Path
import bpy
sys.path.insert(0, str(Path(__file__).resolve().parent))
import bake
import kit
import catalogue
import heist

OUT = kit.ROOT/'art'/'haneul'/'props'


def settle(path, text):
    """Whole or not at all: several copies of Blender share these files."""
    part = path.with_name(f'{path.name}.{os.getpid()}')
    part.write_text(text)
    for wait in range(50):
        try:
            os.replace(part, path)
            return
        except PermissionError:  # another copy is reading it
            time.sleep(.05)
    os.replace(part, path)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    args = sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    if '--names' in args:
        Path(args[args.index('--names')+1]).write_text('\n'.join(catalogue.PROPS)+'\n')
        return
    blend = args[args.index('--blend')+1] if '--blend' in args else None
    names = [a for a in args if not a.startswith('--') and a != blend] or list(catalogue.PROPS)
    (OUT/'list').mkdir(parents=True, exist_ok=True)
    for number, name in enumerate(names):
        start, entry = time.time(), catalogue.PROPS[name]
        info = dict(name=name, levels=entry.get('levels', 3), zone=entry.get('zone', ''), triangles=[], vertices=[])
        for level in range(info['levels']):
            p = kit.Prop(name, level)
            entry['make'](p)
            home = None
            if blend and level == 0:
                home = bpy.data.collections.new(name)
                group = bpy.data.collections.get(entry.get('zone') or 'Comunes') or bpy.data.collections.new(entry.get('zone') or 'Comunes')
                if group.name not in bpy.context.scene.collection.children:
                    bpy.context.scene.collection.children.link(group)
                group.children.link(home)
            if home:
                p.table(entry.get('ground', True), collection=home, occlusion=False)
                for o in home.objects:
                    o.location = ((number % 12)*6, -(number//12)*6, 0)
                break
            v, t, own = p.finish(entry.get('ground', True))
            kit.write_glb(OUT/f'{bake.level_name(name, level)}.glb', v, t, own)
            if level == 0 and entry.get('zone') == 'Atraco':
                heist.for_distrito(name, v, t)
            info.setdefault('textures', []).append(p.mapped)
            info['triangles'].append(len(t)//3)
            info['vertices'].append(len(v))
            if level == 0:
                info['lamps'] = p.lamps
                low, high = v['p'].min(0)/kit.UNIT, v['p'].max(0)/kit.UNIT
                info.update(low=[round(float(c), 3) for c in low], high=[round(float(c), 3) for c in high],
                            materials=sorted({kit.PROPS_MATERIAL(int(m)) for m in v['m'][:, 0]}))
        if not blend:
            settle(OUT/'list'/f'{name}.json', json.dumps(info))
            print(f'{name:22} {info["triangles"]} triangles, {time.time()-start:.1f} s', flush=True)
    if not blend:
        # Several at once: export-haneul.ps1 finishes the maps of all of them later.
        lit = {f.stem: json.loads(f.read_text()).get('lamps') for f in sorted((OUT/'list').glob('*.json'))}
        settle(OUT/'lights.json', json.dumps({k: v for k, v in lit.items() if v}, indent=1)+'\n')
        if '--no-maps' in args:
            return
        python = os.environ.get('LB_PYTHON', 'python')
        subprocess.run([python, str(Path(__file__).with_name('maps.py')), *names], check=True, env={k: v for k, v in os.environ.items() if k != 'PYTHONHOME'})
    if blend:
        bpy.ops.wm.save_as_mainfile(filepath=blend, compress=True)


main()
