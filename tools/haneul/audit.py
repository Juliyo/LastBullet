"""Marks of every prop: docs/haneul/auditoria.txt (first round, by eye, from the
studio pictures) and docs/haneul/notas.txt (last round) into PROPS.json.

The impact is what the prop fills of the view from the places where people
walk (solid angle, summed over its copies, seen from its own storey) times
how far it is from a ten.  python tools/haneul/audit.py [how many to list]"""
import json
import sys
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
ART, DOC = ROOT/'art/haneul', ROOT/'docs/haneul'
MARKS = 'silueta', 'detalle_medio', 'detalle_fino', 'materiales', 'credibilidad'


def marks(path):
    out = {}
    for line in path.read_text('utf8').splitlines() if path.exists() else []:
        if line.strip() and line[0] != '#':
            name, rest = line.split(':', 1)
            notes, kind, why = [x.strip() for x in rest.split('|', 2)]
            out[name] = dict(notas=dict(zip(MARKS, map(int, notes.split()))), clase=kind, motivo=why)
    return out


def main():
    first, last = marks(DOC/'auditoria.txt'), marks(DOC/'notas.txt')
    old = json.loads((DOC/'PROPS.json').read_text('utf8')) if (DOC/'PROPS.json').exists() else {}
    placed = json.loads((ART/'props.json').read_text('utf8'))
    names = [m['name'] for m in placed['models']]
    walk = np.array([n[0] for n in json.loads((ART/'haneul.json').read_text('utf8'))['nodes']], float)
    fills, copies = {}, {}
    for c in placed['copies']:
        name = names[c[0]]
        info = json.loads((ART/f'props/list/{name}.json').read_text('utf8'))
        size = np.array(info['high'])-info['low']
        face = max(size[0]*size[1], size[1]*size[2], size[0]*size[2])*c[5]**2*4.41
        d = walk-np.array(c[1], float)
        near = d[np.abs(d[:, 1]) < 9]
        r2 = (near**2).sum(1)
        fills[name] = fills.get(name, 0)+float((face/np.maximum(r2, 6)*(r2 < 60**2)).clip(0, 3).sum())/len(walk)
        copies[name] = copies.get(name, 0)+1
    out = {}
    for name, a in {**last, **first}.items():
        file = ART/f'props/list/{name}.json'
        info = json.loads(file.read_text('utf8')) if file.exists() else {}
        mean = sum(a['notas'].values())/5
        before = old.get(name, {})
        out[name] = dict(zona=info.get('zone', ''), copias=copies.get(name, 0), clase=a['clase'], motivo=a['motivo'],
                         impacto=before.get('impacto', round(fills.get(name, 0)*(10-mean)*10, 2)),
                         nota_inicial=a['notas'] if name in first else None, triangulos_inicial=before.get('triangulos_inicial', info.get('triangles')) if name in first else None,
                         triangulos=info.get('triangles'), texturas=info.get('textures', 'capas comunes de art/haneul/mat, sin mapa propio'),
                         lods=info.get('levels'), estado='pendiente' if a['clase'] != 'CONSERVAR' else 'conservado')
        if name in last:
            out[name].update(nota_final=last[name]['notas'], estado=last[name]['clase'].lower(), justificacion=last[name]['motivo'])
    out = dict(sorted(out.items(), key=lambda kv: -kv[1]['impacto']))
    (DOC/'PROPS.json').write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding='utf8')
    for name, p in list(out.items())[:int(sys.argv[1]) if len(sys.argv) > 1 else 0]:
        print(f"{p['impacto']:8.2f} {name:16} {p['copias']:3} {p['clase']}")
    kinds = [p['clase'] for p in out.values()]
    print({k: kinds.count(k) for k in set(kinds)}, 'pendientes:', sum(p['estado'] == 'pendiente' for p in out.values()))


main()
