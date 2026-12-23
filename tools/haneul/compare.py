"""Before and after, from the same cameras: one sheet for each zone, and the props by
the letter.   python tools/haneul/compare.py BEFORE AFTER BEFORE_PROPS AFTER_PROPS OUT
The pictures come from haneul_shots.sh and from the studio of LastBulletMaqueta."""
import json
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
FONT = ImageFont.truetype(str(ROOT/'assets/ui/OpenSans.ttf'), 20)


def sheet(rows, wide, out, columns=1):
    """rows: a title and its pictures, side by side."""
    first = next(p for _, line in rows for p in line if p.exists())
    with Image.open(first) as im:
        high = round(wide*im.height/im.width)
    per, down = max(len(line) for _, line in rows), -(-len(rows)//columns)
    im = Image.new('RGB', ((per*wide+8)*columns, (high+30)*down), '#15181a')
    d = ImageDraw.Draw(im)
    for i, (title, line) in enumerate(rows):
        x, y = i % columns*(per*wide+8), i//columns*(high+30)
        d.text((x+8, y+1), title, font=FONT, fill='#e8e6e0')
        for k, p in enumerate(line):
            if p.exists():
                im.paste(Image.open(p).convert('RGB').resize((wide-3, high), Image.LANCZOS), (x+k*wide, y+29))
            else:
                d.text((x+k*wide+12, y+high//2), 'no existía', font=FONT, fill='#80868a')
    im.save(out, quality=86, optimize=True)
    return f'{out.name} {out.stat().st_size/1e6:.1f} MB'


def main():
    before, after, small0, small1, out = map(Path, sys.argv[1:6])
    out.mkdir(parents=True, exist_ok=True)
    jobs = []
    for zone in ('norte', 'oeste', 'este', 'clinica', 'sur', 'obra'):
        jobs.append(([(f'{zone} {k}: antes · después', [before/f'{zone}_{k}.png', after/f'{zone}_{k}.png']) for k in 'g1234'], 960, out/f'zona_{zone}.jpg', 1))
    marks = json.loads((ROOT/'docs/haneul/PROPS.json').read_text('utf8'))
    names = sorted(n for n, p in marks.items() if p['estado'] not in ('conservado', 'retirado', 'nuevo'))
    for i in range(0, len(names), 20):
        some = names[i:i+20]
        mean = lambda n, k: f"{sum(marks[n][k].values())/5:.1f}".replace('.', ',')
        jobs.append(([(f"{n}   {mean(n, 'nota_inicial')} > {mean(n, 'nota_final')}", [small0/f'{n}_a.png', small1/f'{n}_a.png', small0/f'{n}_d.png', small1/f'{n}_d.png']) for n in some], 300, out/f'props_{i//20+1}.jpg', 2))
    with ThreadPoolExecutor(4) as hands:
        for line in hands.map(lambda j: sheet(*j), jobs):
            print(line)


if __name__ == '__main__':
    main()
