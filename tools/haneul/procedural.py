"""Layers that no photograph gives clean: made here, seamless, and added to the
rest in art/haneul/mat after textures.py.   python tools/haneul/procedural.py

    zinc    hot-dip galvanised sheet, with the flower of its crystals
    powder  powder-coated metal: orange peel, faint clouds, smudges in the shine
    mould   injected plastic: the fine grain of its mould
    weave   a flat woven cloth
    cork    pressed cork
    stone   granite sawn and flamed, in one block: no joints
    carton  corrugated board: the flutes that show through its paper
    crust   what comes out of an oven
    fins    the thin fins of a coil, upright, some of them bent
"""
import json

import numpy as np
from PIL import Image

from textures import MEAN, OUT, SIZE, UNIT, display

dice = np.random.default_rng(5)


def noise(waves, seed=0, slope=1.):
    """Seamless clouds with that many waves across the tile."""
    f = np.hypot(np.fft.fftfreq(SIZE)[:, None], np.fft.rfftfreq(SIZE)[None])*SIZE
    g = np.random.default_rng(seed)
    a = np.fft.rfft2(g.standard_normal((SIZE, SIZE)))*np.exp(-((f-waves)/(waves*.45*slope))**2)
    a[0, 0] = 0
    a = np.fft.irfft2(a, s=(SIZE, SIZE))
    return (a/a.std()).astype('f4')


def crystals(across):
    """Each texel's nearest seed: its number, and how far the border is."""
    seeds = dice.random((across, across, 2))
    y, x = np.mgrid[0:SIZE, 0:SIZE]/SIZE*across
    cy, cx = np.floor(y).astype(int), np.floor(x).astype(int)
    best, second, who = np.full(x.shape, 9.), np.full(x.shape, 9.), np.zeros(x.shape, int)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            j, i = (cy+dy) % across, (cx+dx) % across
            d = np.hypot(cy+dy+seeds[j, i, 0]-y, cx+dx+seeds[j, i, 1]-x)
            closer = d < best
            second = np.where(closer, best, np.minimum(second, d))
            who = np.where(closer, j*across+i, who)
            best = np.minimum(best, d)
    return who, second-best


def bend(height, metres):
    """Normals from a height in metres."""
    step = metres/SIZE
    x = (np.roll(height, -1, 1)-np.roll(height, 1, 1))/(2*step)
    y = (np.roll(height, -1, 0)-np.roll(height, 1, 0))/(2*step)
    long = np.sqrt(x*x+y*y+1)
    return -x/long, y/long


def save(name, metres, light, rough, nx, ny, hollow=None, height=None):
    light = light/light.mean()*MEAN
    one = np.ones((SIZE, SIZE), 'f4')
    for a, suffix, size in ((np.dstack([display(light)]*3), 'c', SIZE), (np.dstack([nx*.5+.5, ny*.5+.5, rough]), 'n', SIZE),
                            (np.dstack([one if hollow is None else hollow, one*.5 if height is None else height, one*0]), 'h', SIZE//2)):
        im = Image.fromarray((np.clip(a, 0, 1)*255+.5).astype('u1'))
        (im if size == SIZE else im.resize((size, size), Image.BOX)).save(OUT/f'{name}_{suffix}.jpg', quality=88, subsampling=0, optimize=True)
    return dict(name=name, source='tools/haneul/procedural.py', units=round(metres*UNIT, 3), mean=[MEAN]*3, rough=round(float(rough.mean()), 3))


def zinc():
    who, border = crystals(64)
    tone, shine, tx, ty = (dice.standard_normal(64*64)[who].astype('f4') for _ in range(4))
    small, sb = crystals(150)
    tone += .5*dice.standard_normal(150*150)[small]
    streak = noise(300, 3, .8)
    wide = noise(4, 1)
    light = 1+.075*tone+.02*streak+.05*wide-.05*np.exp(-(border/.06)**2)
    return save('zinc', 1.3, light, np.clip(.40+.055*shine+.05*wide+.02*streak, .12, 1), .018*tx+.006*streak, .018*ty)


def powder():
    peel = noise(260, 7, .7)*.000018+noise(90, 8)*.00002
    nx, ny = bend(peel, .8)
    wide, mid = noise(3, 9), noise(13, 10)
    return save('powder', .8, 1+.022*wide+.018*mid+.012*noise(260, 7, .7), np.clip(.46+.05*wide+.045*mid, .1, 1), nx, ny)


def mould():
    grain = noise(700, 11, .6)*.000006+noise(330, 12)*.000007
    nx, ny = bend(grain, .5)
    wide = noise(4, 13)
    return save('mould', .5, 1+.02*wide+.02*noise(700, 11, .6), np.clip(.52+.05*wide+.03*noise(17, 14), .1, 1), nx, ny)


def weave():
    n = 220
    y, x = np.mgrid[0:SIZE, 0:SIZE]/SIZE*n
    over = (np.floor(x)+np.floor(y)) % 2
    fx, fy = x % 1-.5, y % 1-.5
    thread = np.where(over, np.sqrt(np.clip(1-(fy*1.9)**2, 0, 1))*(1-.6*(fx*2)**2), np.sqrt(np.clip(1-(fx*1.9)**2, 0, 1))*(1-.6*(fy*2)**2))
    slub = noise(40, 21)*.5+noise(9, 22)*.5
    nx, ny = bend((thread*.00028).astype('f4'), .5)
    tone = dice.standard_normal((n, n))[np.floor(y).astype(int) % n, np.floor(x).astype(int) % n]
    return save('weave', .5, .62+.38*thread+.05*tone+.05*slub, np.full((SIZE, SIZE), .86, 'f4'), nx, ny, .55+.45*thread, thread)


def cork():
    who, border = crystals(110)
    tone = dice.random(110*110)[who]
    dark = tone > .93
    nx, ny = bend((np.clip(border, 0, .3)*.001+tone*.0002).astype('f4'), .6)
    return save('cork', .6, np.where(dark, .45, .85+.3*tone)*(.8+.2*np.clip(border/.15, 0, 1)), np.full((SIZE, SIZE), .82, 'f4'), nx, ny, np.clip(.6+border*2, 0, 1))


def fins():
    n = 132
    y, x = np.mgrid[0:SIZE, 0:SIZE]/SIZE
    bent = np.clip(noise(5, 31)-1.5, 0, 2)*np.clip(noise(14, 32)*.5+.5, 0, 1.5)*.5
    phase = (x*n+bent*.9) % 1
    edge = np.exp(-((phase-.5)/.17)**2)
    tubes = np.exp(-(((y*16) % 1-.5)/.3)**2)
    wide = noise(6, 33)
    nx, ny = bend((edge*.0004).astype('f4'), .4)
    dust = np.clip(noise(9, 34)*.5+.4, 0, 1)
    return save('fins', .4, (.22+.78*edge)*(.92+.08*tubes)*(1+.03*wide)*(1-.10*dust), np.clip(.38+.10*dust+.03*wide, .1, 1), nx, ny, .25+.75*edge, edge)



def stone():
    big, b1 = crystals(190)
    small, b2 = crystals(330)
    a, b = dice.random(190*190)[big], dice.random(330*330)[small]
    dark, pink = (b > .86) | (a > .95), (a < .22) & (b < .6)
    tone = np.where(dark, .30, np.where(pink, .92, .98+.16*(b-.4)))*(1+.03*noise(4, 41))
    pits = np.clip(-noise(200, 42, .7)-.9, 0, 2)
    nx, ny = bend((-pits*.00035+np.where(dark, -.00006, 0)+noise(60, 43)*.00006).astype('f4'), .9)
    return save('stone', .9, tone-.10*pits, np.clip(.66-.18*dark+.06*noise(5, 44)+.10*pits, .1, 1), nx, ny, 1-.35*np.clip(pits, 0, 1))



def carton():
    y, x = np.mgrid[0:SIZE, 0:SIZE]/SIZE
    flute = np.sin(x*2*np.pi*110+noise(6, 51)*.4)
    fibre = noise(420, 52, .8)*.5+noise(150, 53)*.5
    nx, ny = bend((flute*.00004+fibre*.000008).astype('f4'), .7)
    speck = np.clip(noise(240, 54, .8)-2.1, 0, 1)
    return save('carton', .7, 1+.012*flute+.030*fibre+.035*noise(5, 55)-.30*speck, np.clip(.88+.03*noise(8, 56), .1, 1), nx, ny)


def crust():
    deep, mid, fine = noise(9, 61), noise(34, 62), noise(170, 63)
    cracks = np.exp(-(noise(22, 64)/.05)**2)
    nx, ny = bend((mid*.0006+fine*.00012-cracks*.0004).astype('f4'), .3)
    return save('crust', .3, np.clip(1+.20*deep+.12*mid+.07*fine+.22*cracks, .3, 1.8), np.clip(.55+.09*mid+.05*fine, .1, 1), nx, ny, 1-.3*cracks)


if __name__ == '__main__':
    data = json.loads((OUT/'layers.json').read_text())
    for make in (zinc, powder, mould, weave, cork, stone, carton, crust, fins):
        layer = make()
        data['layers'] = [l for l in data['layers'] if l['name'] != layer['name']]+[layer]
        print(layer['name'], layer['rough'])
    # The joints of these photographs lean to green once the mean is taken out.
    for name in ('ceiling', 'tiles', 'terrazzo', 'chequer'):
        im = Image.open(OUT/f'{name}_c.jpg')
        a = np.asarray(im, 'f4')
        if np.abs(a[..., 0]-a[..., 1]).mean() > (3.2 if name == 'terrazzo' else 1.2):
            keep = .45 if name == 'terrazzo' else .12
            grey = a.mean(2, keepdims=True)
            Image.fromarray((grey+(a-grey)*keep+.5).clip(0, 255).astype('u1')).save(OUT/f'{name}_c.jpg', quality=88, subsampling=0, optimize=True)
            print('neutral', name)
    # And those between boards came out green: they are only dark.
    for name in ('deck', 'boards', 'oak'):
        a = np.asarray(Image.open(OUT/f'{name}_c.jpg'), 'f4')
        grey = a.mean(2, keepdims=True)
        odd = np.clip((np.maximum(a[..., 1:2], a[..., 2:])-a[..., :1])/6+.5, 0, 1)
        if odd.mean() > .02:
            Image.fromarray((a+(grey*np.array((1.10, .98, .88), 'f4')-a)*odd+.5).clip(0, 255).astype('u1')).save(OUT/f'{name}_c.jpg', quality=88, subsampling=0, optimize=True)
            print('brown', name, round(float(odd.mean()), 3))
    (OUT/'layers.json').write_text(json.dumps(data, indent=1)+'\n')
