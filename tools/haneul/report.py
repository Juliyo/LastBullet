"""The sheets of captures and the list of props of docs/haneul, from what the game drew.

python tools/haneul/report.py <folder of haneul_shots.sh> [folder of an earlier round]"""
import collections, json, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT/'docs/haneul/capturas'
W, H = 960, 540


def picture(path, size=(W, H)):
    return Image.open(path).convert('RGB').resize(size, Image.LANCZOS)


def sheets(shots, before):
    OUT.mkdir(parents=True, exist_ok=True)
    for zone in ('norte', 'oeste', 'este', 'clinica', 'sur', 'obra'):
        sheet = Image.new('RGB', (2*W, 4*H))
        sheet.paste(picture(shots/f'{zone}_g.png', (2*W, 2*H)), (0, 0))
        for i in range(4):
            sheet.paste(picture(shots/f'{zone}_{i+1}.png'), (i % 2*W, 2*H+i//2*H))
        sheet.resize((1440, 1620), Image.LANCZOS).save(OUT/f'{zone}.jpg', quality=84)
    if before:
        views = 'norte_2', 'norte_3', 'oeste_1', 'este_g'
        sheet = Image.new('RGB', (2*W, H*len(views)))
        draw, font = ImageDraw.Draw(sheet), ImageFont.load_default(30)
        for row, view in enumerate(views):
            for column, (folder, title) in enumerate(((before, 'Antes'), (shots, 'Después'))):
                sheet.paste(picture(folder/f'{view}.png'), (column*W, row*H))
                draw.text((column*W+14, row*H+8), title, font=font, fill='white', stroke_width=2, stroke_fill='black')
        sheet.resize((1440, 1620), Image.LANCZOS).save(OUT/'antes_despues.jpg', quality=84)


def inventory():
    props = json.loads((ROOT/'art/haneul/props.json').read_text('utf8'))
    names = [m['name'] for m in props['models']]
    count = collections.Counter(names[c[0]] for c in props['copies'])
    rows = []
    for path in (ROOT/'art/haneul/props/list').glob('*.json'):
        p = json.loads(path.read_text('utf8'))
        size = ' × '.join(f'{b-a:.2f}'.replace('.', ',') for a, b in zip(p['low'], p['high']))
        rows.append((p.get('zone') or 'General', p['name'], size, p['triangles'], p['materials'], count[p['name']]))
    rows.sort()
    absent = lambda r: 'lo coloca la partida' if r[0] == 'Atraco' else 'sin colocar'
    lines = ['# Inventario de props', '',
             f'{len(rows)} modelos hechos en Blender con `tools/haneul/`, {sum(1 for r in rows if r[5])} de ellos en el mapa, y {sum(count.values())} copias.',
             'Medidas en metros: ancho × alto × fondo. Triángulos por nivel de detalle, de cerca a lejos.', '',
             f'Todo a la vez y al máximo detalle serían {sum(r[3][0]*r[5] for r in rows)/1e6:.1f} millones de triángulos.'.replace('.', ',', 1)]
    zone = None
    for r in rows:
        if r[0] != zone:
            zone = r[0]
            lines += ['', f'## {zone}', '', '| Prop | Medidas | Triángulos | Materiales | Copias |', '|---|---|---|---|---|']
        lines.append(f"| `{r[1]}` | {r[2]} | {' / '.join(map(str, r[3]))} | {', '.join(r[4])} | {r[5] or absent(r)} |")
    (ROOT/'docs/haneul/INVENTARIO.md').write_text('\n'.join(lines)+'\n', encoding='utf8')
    print(len(rows), 'props,', sum(count.values()), 'copies; not placed:', *(r[1] for r in rows if not r[5] and r[0] != 'Atraco'))


sheets(Path(sys.argv[1]), Path(sys.argv[2]) if len(sys.argv) > 2 else None)
inventory()
