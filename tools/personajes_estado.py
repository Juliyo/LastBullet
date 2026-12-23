"""docs/personajes/PERSONAJES.json: the state of every element, in one place.

    python tools/personajes_estado.py            the table, from the file
    python tools/personajes_estado.py NAME key=value ...   sets marks: final.malla=8 estado=rehecho

Marks go from 1 to 10. An element is finished with 8 or more in all of them.
"""
import json
import sys
from pathlib import Path

FILE = Path(__file__).resolve().parents[1]/'docs'/'personajes'/'PERSONAJES.json'
MARKS = ('malla', 'texturas', 'materiales', 'deformacion', 'animaciones', 'transiciones', 'legibilidad', 'luz')


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    data = json.loads(FILE.read_text(encoding='utf-8'))
    if len(sys.argv) > 2:
        for pair in sys.argv[2:]:
            path, value = pair.split('=', 1)
            place = data[sys.argv[1]]
            *into, last = path.split('.')
            for key in into:
                place = place.setdefault(key, {})
            place[last] = json.loads(value) if value[:1] in '0123456789[{"' else value
        FILE.write_text(json.dumps(data, ensure_ascii=False, indent=1)+'\n', encoding='utf-8')
    print('| Elemento | '+' | '.join(MARKS)+' | estado |\n|'+'---|'*(len(MARKS)+2))
    for name, e in data.items():
        was, now = e.get('inicial', {}), e.get('final', {})
        print(f'| {name} | '+' | '.join(f"{was.get(m, '–')}→{now[m]}" if m in now else str(was.get(m, '–')) for m in MARKS)+f" | {e['estado']} |")


if __name__ == '__main__':
    main()
