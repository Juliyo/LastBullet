"""The materials of Haneul, shared by the game's shader and by the props.

python tools/haneul/materials.py    writes art/haneul/mat/materials.json

Everything that is not a picture of its own is made of a few tileable layers
(textures.py) and a tint. A material says how a layer is worn: its number here
is what the vertices of a prop carry. LOOKS say which one each finish of a
building wears, so that a colour is changed here and nowhere else.
"""
import json
from pathlib import Path

OUT = Path(__file__).resolve().parents[2] / 'art' / 'haneul' / 'mat'

# name: layer, size of the pattern, metal, roughness (times, plus), relief
MATERIALS = {
    'concrete': ('concrete', 1, 0, 1, .05, 1), 'cast': ('cast', 1, 0, 1, 0, 1), 'board': ('board', 1, 0, 1, 0, 1.2),
    'plaster': ('plaster', 1, 0, .9, 0, .8), 'wall': ('wall', 1, 0, .9, 0, .6), 'screed': ('screed', 1, 0, 1, .05, .8),
    'coating': ('coating', 1.6, 0, .75, 0, .8), 'granite': ('granite', 1.35, 0, .72, 0, .8), 'paving': ('paving', 1.2, 0, .95, 0, 1),
    'terrazzo': ('terrazzo', 1, 0, 1, .08, .5), 'tiles': ('tiles', 1, 0, .8, 0, 1), 'ceiling': ('ceiling', 1, 0, 1, .1, 1),
    'cladding': ('cladding', 1, 0, .6, 0, 1), 'sheet': ('sheet', 1, 0, 1, 0, 1), 'corrugated': ('corrugated', 1, 0, 1, .05, 1),
    'panel': ('panel', 1, 0, 1, .12, .6), 'steel': ('steel', 1, 1, 1, 0, 1), 'chequer': ('chequer', 1.5, 1, .8, 0, 1),
    'rust': ('rust', 1, 0, 1, 0, 1), 'chipped': ('chipped', 1, 0, 1, .22, .8), 'oak': ('oak', 1, 0, .9, 0, .6),
    'boards': ('boards', 1.1, 0, 1, .05, .8), 'deck': ('deck', 1.1, 0, 1, .12, 1), 'plywood': ('plywood', 2.4, 0, .9, 0, .7),
    'osb': ('osb', 1, 0, 1, 0, 1), 'brick': ('brick', .9, 0, 1, 0, 1.2), 'broken': ('broken', 1.6, 0, 1, .05, 1.3),
    'rooftiles': ('rooftiles', 1, 0, 1, 0, 1.3), 'fabric': ('fabric', 1.6, 0, 1, 0, 1), 'vinyl': ('vinyl', 1.2, 0, .9, 0, .6),
    'rubber': ('rubber', 1, 0, .8, 0, 1), 'gravel': ('gravel', 1, 0, 1, .2, 1.2), 'grass': ('grass', 1, 0, 1, .1, 1),
    'bark': ('bark', 1, 0, 1, 0, 1.2),
    # The same layers worn another way, for the props.
    'lacquer': ('powder', 1, 0, 1, 0, 1), 'aluminium': ('steel', .8, 1, .8, 0, .7), 'galvanised': ('zinc', 1, 1, 1, 0, 1),
    'plastic': ('mould', 1, 0, 1, 0, 1), 'gloss': ('powder', 1, 0, .36, 0, .6), 'chrome': ('steel', 1, 1, .25, 0, .3),
    'black_glass': ('powder', 2, 0, .12, .01, .12), 'glow': ('wall', 1, 0, .8, 0, 0), 'sign': ('powder', 1, 0, .8, 0, .6),
    'detail': ('wall', 1, 0, .6, 0, 1), 'water': ('wall', 4, 0, .05, 0, .3),
    'weave': ('weave', 1, 0, 1, 0, 1), 'cork': ('cork', 1, 0, 1, 0, 1), 'paper': ('wall', .5, 0, .6, .4, .15), 'foil': ('steel', .5, 1, .7, .05, .5),
    'stone': ('stone', 1, 0, 1, 0, 1), 'carton': ('carton', 1, 0, 1, 0, 1), 'crust': ('crust', 1, 0, 1, 0, 1), 'fins': ('fins', 1, 1, 1, 0, 1), 'ceramic': ('mould', 1, 0, .22, .02, .3), 'enamel': ('powder', 1.4, 0, .3, .02, .8), 'leaf': ('vinyl', .3, 0, .5, .12, .6),
    # Not materials: the two sheets of marks.py, that the shader lays over floors and walls.
    'marks_floor': ('marks_floor', 1, 0, 1, 0, 1), 'marks_wall': ('marks_wall', 1, 0, 1, 0, 1),
}
NAMES = list(MATERIALS)
# Without joints or boards: their picture can be turned to hide its repeats.
LOOSE = {'concrete', 'cast', 'plaster', 'screed', 'coating', 'terrazzo', 'broken', 'gravel', 'grass', 'chipped', 'rust', 'fabric'}

# How much of the stains of the picture is left.
STRENGTH = {'coating': .34, 'terrazzo': .8, 'black_glass': .3, 'paper': .3, 'cast': .8, 'chipped': .8, 'paving': .7, 'vinyl': .5}

RAW, FACADE, ACCENT, INTERIOR, TILES, BOARDS, CEILING, ROOF, PANE, METAL, CRATE = range(11)
# How the outer walls are put together: large panels, plain render with bands,
# upright cladding, timber and plaster, ribbed sheet, brick, bare concrete.
PANELS, RENDER, CLADDING, TIMBER, RIBBED, BRICKS, BARE = range(7)


def look(pattern, accent, facade, ground, inner, floor, roof, ceiling=('ceiling', 'e6e6e2'), boards=('boards', 'aa9478'),
         metal=('lacquer', '5b6368'), raw=('concrete', 'a6a39d'), crate=('plywood', 'b98f5f')):
    return dict(pattern=pattern, accent=accent,
                finishes=[raw, facade, ground, inner, floor, boards, ceiling, roof, ('black_glass', '27343b'), metal, crate])


GREEN = ('coating', '8fb5a0')
LOOKS = {
    'galerias': look(PANELS, '1c9fb2', ('cast', 'd6dad6'), ('granite', '6d7274'), ('wall', 'e4e4df'), ('terrazzo', 'd3d0c8'), GREEN),
    'invernadero': look(PANELS, '1c9fb2', ('panel', 'dfe3e3'), ('granite', '6d7274'), ('wall', 'e8e9e6'), ('terrazzo', 'd6d3ca'),
                        ('screed', 'b4b8b5'), metal=('lacquer', 'dfe3e2')),
    'viviendas': look(RENDER, 'b4543c', ('plaster', 'd9cdb8'), ('brick', '86604f'), ('wall', 'ddd6c8'), ('boards', 'ac9678'), GREEN),
    'hanok': look(TIMBER, '74503a', ('plaster', 'e2dccd'), ('oak', '664a38'), ('plaster', 'ded7c6'), ('deck', 'a08468'),
                  ('deck', '8c7a68'), ceiling=('oak', '80634c'), metal=('lacquer', '3b3833')),
    'datos': look(CLADDING, 'd8a312', ('cladding', '596067'), ('panel', '39424a'), ('wall', 'c3ccd2'), ('rubber', '5c666d'),
                  ('screed', 'a3a7a5'), metal=('lacquer', '2f3a44')),
    'casetas': look(RIBBED, 'd8a312', ('sheet', 'd4d7d3'), ('sheet', 'c9ccc8'), ('plywood', 'b8a184'), ('chequer', '8c9196'),
                    ('sheet', '9aa19f')),
    'clinica': look(PANELS, '1560a0', ('cast', 'dce2e2'), ('tiles', 'e0e6e6'), ('wall', 'e3e9e8'), ('tiles', 'c9d6d3'), GREEN),
    'anexo': look(PANELS, '1560a0', ('panel', '8fb9cc'), ('cast', 'b9c0c0'), ('wall', 'dfe5e4'), ('concrete', 'a5a8a6'), ('screed', 'b0b4b1')),
    'taller': look(BARE, 'd4552a', ('board', 'b5b1a8'), ('concrete', '8b8983'), ('cast', 'c9c6bd'), ('concrete', '9a9890'), GREEN,
                   ceiling=('board', 'a7a49c')),
    'cafe': look(BRICKS, 'd4552a', ('brick', 'b98d72'), ('granite', '55534f'), ('plaster', 'e1d8c8'), ('oak', 'a48c70'), GREEN),
    'obra': look(BARE, 'dcae12', ('board', 'aaa79f'), ('concrete', '9b9891'), ('board', 'a8a59d'), ('concrete', '9c9a93'),
                 ('concrete', 'a09d96'), ceiling=('board', 'a19e96')),
    'pasarela': look(BARE, '1c9fb2', ('lacquer', 'd5d9d8'), ('lacquer', '5d666b'), ('lacquer', 'd5d9d8'), ('deck', 'a08468'), ('chequer', '9aa0a3')),
}
# What the broken faces show: concrete, brick, plaster, glass, steel, wood.
STUFF = [('broken', 'a8a49c'), ('brick', '9c5a44'), ('plaster', 'd2cec4'), ('black_glass', '6f8f96'), ('steel', '6e7479'), ('plywood', 'a37c50')]


# What shows where the edges wear, whether it is metal, and how much each
# material wears at them, takes dirt, dust and rust.
AGE = {
    'concrete': ('b7b2a8', 0, .5, .9, .5, .5), 'cast': ('c4c0b8', 0, .4, .8, .5, .4), 'board': ('b7b2a8', 0, .5, .9, .5, .5), 'plaster': ('c9c4ba', 0, .5, .8, .4, .2),
    'granite': ('8d8d8b', 0, .3, .7, .4, .2), 'terrazzo': ('c8c4bc', 0, .3, .7, .3, .2), 'sheet': ('8b9196', 1, .7, .9, .6, 1), 'corrugated': ('8b9196', 1, .7, .9, .6, 1),
    'steel': ('b0b4b8', 1, .5, .9, .4, .9), 'chequer': ('b8bcc0', 1, .7, 1, .5, .8), 'rust': ('5a3a28', 0, .3, .8, .4, 1), 'chipped': ('6a6e72', 1, .9, 1, .5, 1),
    'oak': ('8a6a48', 0, .6, .7, .25, 0), 'boards': ('8f7252', 0, .6, .8, .4, .2), 'deck': ('8f8272', 0, .6, .9, .5, .3), 'plywood': ('b08e62', 0, .6, .8, .4, .2),
    'osb': ('b08e62', 0, .5, .8, .4, .1), 'fabric': ('9a948a', 0, .15, .5, .15, 0), 'vinyl': ('55504a', 0, .25, .6, .2, 0), 'rubber': ('3a3a3a', 0, .2, .8, .7, 0),
    'lacquer': ('74797d', 1, .85, .95, .5, 1), 'aluminium': ('d4d7da', 1, .4, .85, .4, .1), 'galvanised': ('a9adb0', 1, .4, .9, .5, .9), 'plastic': ('9a9a98', 0, .3, .85, .5, .5),
    'gloss': ('8a8f94', 1, .4, .7, .35, .6), 'chrome': ('c8ccd0', 1, .1, .5, .2, .3), 'black_glass': ('303234', 0, 0, .4, .35, 0), 'sign': ('74797d', 1, .4, .8, .3, .6), 'weave': ('b0aaa0', 0, .12, .5, .1, 0),
    'cork': ('8f7252', 0, .3, .5, .2, 0), 'paper': ('d8d4c8', 0, .3, .5, .1, 0), 'foil': ('d4d7da', 1, .3, .8, .4, .1), 'ceramic': ('d8d4c8', 0, .25, .7, .3, 0),
    'stone': ('8d8d8b', 0, .3, .8, .4, .3), 'carton': ('c0a382', 0, .5, .4, .4, 0), 'crust': ('d8b27a', 0, .1, 0, 0, 0), 'fins': ('b4b8ba', 1, .2, .9, .4, .2), 'enamel': ('3a3c40', 0, .5, .8, .3, .5), 'leaf': ('6f7f4a', 0, .1, .2, .1, 0),
}


def main():
    known = [l['name'] for l in json.loads((OUT / 'layers.json').read_text())['layers']]
    index = lambda pair: [NAMES.index(pair[0]), pair[1]]
    (OUT / 'materials.json').write_text(json.dumps(dict(
        materials=[dict(name=k, layer=known.index(v[0]), scale=v[1], metal=v[2], rough=[v[3], v[4]], relief=v[5], loose=int(k in LOOSE), strength=STRENGTH.get(k, 1.), bare=list(AGE.get(k, ('808080', 0))[:2]), age=list(AGE.get(k, (0, 0, .3, .7, .4, .3))[2:])) for k, v in MATERIALS.items()],
        looks=[dict(name=k, pattern=v['pattern'], accent=v['accent'], finishes=[index(f) for f in v['finishes']]) for k, v in LOOKS.items()],
        stuff=[index(s) for s in STUFF]), indent=1) + '\n')
    print(len(MATERIALS), 'materiales,', len(LOOKS), 'aspectos')


if __name__ == '__main__':
    main()
