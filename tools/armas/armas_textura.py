"""The pictures of a weapon and the file the game loads.

    python tools/armas/armas_textura.py Carbine [size]
"""
import json
import sys
import time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'tools/personajes'))
import glb
from sdf import cells, noise, smoothstep, vec

STUFF = ('paint', 'accent', 'alloy', 'steel', 'polymer', 'rubber', 'glass', 'brass', 'squad', 'black', 'light', 'copper')


def srgb(h):
    return np.array([int(h[i:i+2], 16)/255 for i in (0, 2, 4)], 'f4')


# colour, roughness, metal, how much it wears at the edges, and what is under it
FINISH = {
    'paint': ('b9bcba', .47, 0., 1., ('5c6063', .38, 1.)),
    'accent': ('e0641f', .44, 0., 1., ('5c6063', .38, 1.)),
    'squad': ('b4b7b9', .42, 0., .8, ('5c6063', .38, 1.)),
    'alloy': ('3a3d42', .44, 1., .9, ('a4a7aa', .30, 1.)),
    'steel': ('55585c', .36, 1., .8, ('b9bbbd', .24, 1.)),
    'black': ('33373c', .44, 0., .8, ('6c6f72', .36, 1.)),
    'polymer': ('43484e', .52, 0., .55, ('4a4d50', .50, 0.)),
    'rubber': ('26282b', .74, 0., .45, ('37383a', .70, 0.)),
    'glass': ('0b0e10', .06, 0., 0., ('0b0e10', .06, 0.)),
    'brass': ('b58a3e', .28, 1., .3, ('d8b469', .22, 1.)),
    'light': ('f4f1e4', .15, 0., 0., ('f4f1e4', .15, 0.)),
    'copper': ('5a4334', .42, 1., .5, ('8a6248', .34, 1.)),
}
PRINT = {'dark': '24272a', 'pale': 'c9ccce', 'accent': 'e0641f'}


def texels(job):
    p, n, stuff, edge, hollow, open_, near, look = job
    finish = {**FINISH, **{k: tuple(v) for k, v in look.items()}}
    count = len(p)
    colour, rough, metal, wears = np.zeros((count, 3), 'f4'), np.zeros(count, 'f4'), np.zeros(count, 'f4'), np.zeros(count, 'f4')
    under, urough, umetal = np.zeros((count, 3), 'f4'), np.zeros(count, 'f4'), np.zeros(count, 'f4')
    for i, name in enumerate(STUFF):
        m = stuff == i
        if m.any():
            c, r, k, w, (uc, ur, uk) = finish[name]
            colour[m], rough[m], metal[m], wears[m], under[m], urough[m], umetal[m] = srgb(c), r, k, w, srgb(uc), ur, uk
    is_ = {name: stuff == i for i, name in enumerate(STUFF)}
    broad, mid, fine, grain = noise(p*24+3), noise(p*95+7), noise(p*420+1), noise(p*2400+13)
    h = np.zeros(count, 'f4')     # relief, in metres
    # Every stuff has its own skin.
    painted = is_['paint'] | is_['accent'] | is_['squad']
    h += np.where(painted, .000018*noise(p*900)+.000012*noise(p*2600), 0)      # powder coat
    grainy = is_['polymer']
    d1, d2, _ = cells(p*1500)
    h += np.where(grainy, .00005*smoothstep(0, .5, d2-d1)+.00002*grain, 0)       # moulded grain
    h += np.where(is_['rubber'], .00004*noise(p*1800)+.00003*grain, 0)
    blasted = is_['alloy'] | is_['black']
    h += np.where(blasted, .000016*grain, 0)
    # Turned and brushed steel: lines around the barrel.
    line = noise(p*vec(60, 60, 5200))
    h += np.where(is_['steel'] | is_['brass'], .000008*line, 0)
    rough = rough+np.where(is_['steel'], .10*(line-.5), 0)+.10*(mid-.5)+.05*(fine-.5)
    colour = colour*(1+.09*(broad-.5)+.05*(mid-.5))[:, None]
    # Wear: only where it touches things, broken by noise; chips have a rim.
    touch = np.clip(noise(p*17+40)*1.5-.35, 0, 1)
    e = np.clip(edge*1.5, 0, 1)
    chip = wears*(e*(.42+.58*touch)+.42*noise(p*330+5)+.24*noise(p*900+2)-.22*(1-open_))
    bare = smoothstep(.78, .86, chip)
    primer = smoothstep(.72, .78, chip)*(1-bare)*painted
    h -= .00003*smoothstep(.76, .84, chip)*painted
    colour = colour+(srgb('8b8d8e')-colour)*(primer*.8)[:, None]
    colour = colour+(under-colour)*bare[:, None]
    rough, metal = rough+(urough-rough)*bare, metal+(umetal-metal)*bare
    # Rubbed shine before it chips.
    rough -= .13*np.clip(e*touch, 0, 1)*wears*(1-bare)
    # Scratches: short and thin, each its own way.
    for k, (sx, sy, s) in enumerate(((1, .35, 34), (.2, 1, 41), (.8, -.6, 29))):
        a = p[:, 2]*sx+p[:, 1]*sy
        b = -p[:, 2]*sy+p[:, 1]*sx
        cell = np.floor(np.stack([a*s, b*s*2.2, np.sign(p[:, 0])*3+k], 1))
        r1 = noise(cell*7.31+.5)
        r2 = noise(cell*3.17+9.5)
        fa, fb = (a*s) % 1, (b*s*2.2) % 1
        at = r2*.7+.15+(fa-.5)*(r1-.5)*.8
        thin = np.exp(-((fb-at)/.012)**2)*smoothstep(.62, .72, r1)*smoothstep(0, .2, fa)*smoothstep(1, .7, fa)
        thin *= noise(p*300+k) > .35
        hard = ~(is_['rubber'] | is_['glass'] | is_['light'])
        colour = colour+(under*.7+.12-colour)*(thin*hard*.38)[:, None]
        rough = rough+.12*thin*hard
        h -= .00002*thin*hard
    # Dirt stays where nothing rubs; oil by what moves.
    grime = np.clip((1-near)*.95+(1-open_)*.35-.12, 0, 1)*(.45+.75*mid)+np.clip(hollow*1.3, 0, 1)*.35*noise(p*260+3)
    grime = np.clip(grime, 0, .85)
    colour = colour*(1-.55*grime)[:, None]+srgb('2a2622')*(.12*grime)[:, None]
    rough = rough+(.78-rough)*grime*.55
    dust = smoothstep(.45, 1., n[:, 1])*smoothstep(.42, .8, broad*.6+fine*.4)*.14
    colour = colour+(srgb('a59c8d')-colour)*dust[:, None]
    rough = rough+.12*dust
    # Fingers leave their mark on what is smooth.
    touchy = (painted | blasted | grainy)*smoothstep(.55, .75, noise(p*52+80))
    rough = rough-.07*touchy*(1-bare)
    # What is printed is done by the caller, over all this.
    return np.clip(colour, 0, 1), np.clip(rough, .05, 1), np.clip(metal, 0, 1), h, bare


def main():
    name, size = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 2048
    t0 = time.time()
    raw = ROOT/f'build/fp/gun_{name}.npz'
    m = np.load(raw)
    marks = json.load(open(raw.with_suffix('.json')))
    look = next((k['look'] for k in marks if k['kind'] == 'look'), {})
    t, uv = m['t'], m['uv']
    # A vertex for each corner that differs in place, normal, picture or part.
    keys = np.column_stack([t.reshape(-1), np.round(uv.reshape(-1, 2)*65536), np.round(m['n'].reshape(-1, 3)*500), np.repeat(m['part'], 3)]).astype('i8')
    _, first, index = np.unique(keys, axis=0, return_index=True, return_inverse=True)
    index = index.reshape(-1, 3)
    p, n = m['p'][t.reshape(-1)[first]], m['n'].reshape(-1, 3)[first]
    n = n/np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    q = uv.reshape(-1, 2)[first].copy()
    q[:, 1] = 1-q[:, 1]
    g = glb.tangents(p, n, q, index)
    on, (P, N, G) = glb.raster(q, index, size, p, n, g)
    N /= np.linalg.norm(N, axis=1, keepdims=True)
    G[:, 3] = np.sign(G[:, 3])
    # Images from Blender start at the bottom.
    baked = {k: m[k][::-1].astype('f4')/65535 for k in ('normal', 'wide', 'open')}
    s0 = baked['normal'].shape[0]
    rows, cols = np.nonzero(on)
    pick = (rows*s0//size, cols*s0//size)

    # Texels just beyond an island have no bake of their own: the nearest that has.
    def fill(a):
        good = a.sum(2) > .02
        for _ in range(6):
            miss = ~good
            for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
                b, k = np.roll(a, (dy, dx), (0, 1)), np.roll(good, (dy, dx), (0, 1))
                use = miss & k
                a[use] = b[use]
                good |= use
                miss = ~good
        return a
    baked = {k: fill(v) for k, v in baked.items()}
    b1, b2, seen = (baked[k][pick] for k in ('normal', 'wide', 'open'))
    b1, b2 = b1*2-1, b2*2-1
    b1 /= np.maximum(np.linalg.norm(b1, axis=1, keepdims=True), 1e-6)
    b2 /= np.maximum(np.linalg.norm(b2, axis=1, keepdims=True), 1e-6)
    b1 = np.where((b1*N).sum(1, keepdims=True) < .2, N, b1)
    turned = np.clip((1-(b2*N).sum(1))*5.+(1-(b1*b2).sum(1))*4., 0, 1)
    out_, in_ = seen[:, 0], seen[:, 1]
    thin = 1-seen[:, 2]          # hollow of the solid itself: an outer edge
    edge = np.clip(turned*smoothstep(.72, .95, in_)*(.8+.4*smoothstep(.25, .75, thin)), 0, 1)
    hollow = turned*(1-smoothstep(.55, .9, in_))
    tri = triangle_of(q, index, size)[on]
    stuff = m['stuff'][tri]
    step = 90_000
    jobs = [(P[i:i+step].astype('f4'), N[i:i+step], stuff[i:i+step], edge[i:i+step], hollow[i:i+step], out_[i:i+step], in_[i:i+step], look) for i in range(0, len(P), step)]
    with ProcessPoolExecutor(5) as pool:
        colour, rough, metal, h, bare = [np.concatenate(x) for x in zip(*pool.map(texels, jobs))]
    # -- printing ---------------------------------------------------------
    sq = np.isin(stuff, [STUFF.index('squad')]).astype('f4')
    for k in marks:
        if k['kind'] == 'text':
            font = ImageFont.truetype(str(ROOT/'assets/ui/Jura-DemiBold.ttf'), 120)
            box = ImageDraw.Draw(Image.new('L', (8, 8))).textbbox((0, 0), k['words'], font)
            im = Image.new('L', (box[2]-box[0]+8, box[3]-box[1]+8), 0)
            ImageDraw.Draw(im).text((4-box[0], 4-box[1]), k['words'], 255, font, stroke_width=k.get('bold', 3))
            a = np.asarray(im, 'f4')/255
            tall = k['height']
            wide = tall*im.width/im.height
            c = np.array(k['at'])
            u = -(P[:, 2]-c[2])*k['side'] if not k['up'] else -(P[:, 2]-c[2])
            v = c[1]-P[:, 1] if not k['up'] else -(P[:, 0]-c[0])
            here = (np.abs(P[:, 0]-c[0]) < .004) & (N[:, 0]*k['side'] > .6) if not k['up'] else (np.abs(P[:, 1]-c[1]) < .004) & (N[:, 1] > .6)
            x, y = (u/wide+.5)*im.width-.5, (v/tall+.5)*im.height-.5
            here &= (x >= 0) & (y >= 0) & (x < im.width-1) & (y < im.height-1)
            i, j = x[here].astype(int), y[here].astype(int)
            f, e = x[here]-i, y[here]-j
            ink = (a[j, i]*(1-f)+a[j, i+1]*f)*(1-e)+(a[j+1, i]*(1-f)+a[j+1, i+1]*f)*e
            ink = ink*(1-bare[here])*(.80+.2*noise(P[here].astype('f4')*600))
            colour[here] += (srgb(PRINT.get(k['colour'], k['colour']))-colour[here])*ink[:, None]
            sq[here] *= 1-ink
        elif k['kind'] == 'stripe':
            low, high = np.array(k['low']), np.array(k['high'])
            here = ((P > low) & (P < high)).all(1) & np.isin(stuff, [STUFF.index('paint'), STUFF.index('polymer')])
            if k['colour'] == 'squad':
                sq[here] = 1
                colour[here] = srgb('e4e6e8')*(colour[here].mean(1, keepdims=True)/max(1e-3, float(np.median(colour[here])))).clip(.6, 1.1)
            else:
                ink = (1-bare[here])[:, None]
                colour[here] += (srgb(PRINT.get(k['colour'], k['colour']))*colour[here].mean(1, keepdims=True)/max(1e-3, float(np.median(colour[here])))-colour[here])*ink
    # -- normal: the baked one plus the relief, taken across the picture --------
    # The relief changes along the surface: from neighbours in the picture.
    field = np.zeros((size, size), 'f4')
    field[on] = h
    where = np.zeros((size, size, 3), 'f4')
    where[on] = P
    T = G[:, :3]-N*(G[:, :3]*N).sum(1, keepdims=True)
    T /= np.maximum(np.linalg.norm(T, axis=1, keepdims=True), 1e-9)
    B = np.cross(N, T)*np.where(G[:, 3:] < 0, -1, 1)

    def slope(axis):
        a, b = np.roll(field, 1, axis), np.roll(field, -1, axis)
        q0, q1 = np.roll(where, 1, axis), np.roll(where, -1, axis)
        o0, o1 = np.roll(on, 1, axis), np.roll(on, -1, axis)
        d = np.linalg.norm(q1-q0, axis=2)
        ok = o0 & o1 & (d < 8*spot) & (d > .2*spot)
        return np.where(ok, (b-a)/np.maximum(d, 1e-7), 0)[on]
    e = P[index_near(rows, cols, on)]
    spot = float(np.median(np.linalg.norm(e-P, axis=1)))+1e-7
    du, dv = slope(1), slope(0)
    n1 = np.stack([(b1*T).sum(1), (b1*B).sum(1), (b1*N).sum(1)], 1)
    n1[:, 0] -= du
    n1[:, 1] += dv     # rows go down, green goes up
    n1 /= np.maximum(np.linalg.norm(n1, axis=1, keepdims=True), 1e-6)

    def picture(values, fill_):
        a = np.empty((size, size, 3), 'f4')
        a[:] = fill_
        a[on] = values
        return Image.fromarray((np.clip(a, 0, 1)*255+.5).astype('u1'))
    ao = np.clip(out_*.55+in_*.45, .05, 1)
    pictures = [picture(colour, .2), picture(n1*.5+.5, (.5, .5, 1)), picture(np.stack([ao, rough, metal], 1), (1, .6, 0)),
                picture(np.stack([sq*(1-bare), 0*sq, 0*sq], 1), 0).resize((size//2, size//2), Image.BOX)]
    for i, im in enumerate(pictures):
        im.save(ROOT/f'build/fp/gun_{name}_{i}.png')
    meshes = []
    import re
    parts = re.search(r"^PARTS = (\(.*?\))$", (ROOT/'tools/armas/kit.py').read_text(encoding='utf-8'), re.M).group(1)
    parts = eval(parts)
    for k in np.unique(m['part']):
        for clear in (False, True):
            some = (m['part'] == k) & ((m['stuff'] == STUFF.index('glass')) == clear)
            if not some.any():
                continue
            used, at = np.unique(index[some], return_inverse=True)
            c = np.full((len(used), 4), 255, 'u1')
            c[:, 3] = 255-k
            c[:, 2] = 0 if clear else 255
            meshes.append(dict(name=parts[k]+('_glass' if clear else ''), p=p[used], n=n[used], uv=q[used], g=g[used], t=at.reshape(-1, 3), uv2=np.zeros((len(used), 2), 'f4'), c=c))
    glb.write(ROOT/f'art/fp/{name}.glb', meshes, [(pictures[0], 92), (pictures[1], 93), (pictures[2], 90), (pictures[3], 85)])
    print(name, 'done', round(time.time()-t0, 1), (ROOT/f'art/fp/{name}.glb').stat().st_size//1024, 'KB', len(index), 'triangles', len(p), 'vertices', [x['name'] for x in meshes])


def index_near(rows, cols, on):
    number = np.full(on.shape, -1, 'i4')
    number[on] = np.arange(len(rows))
    k = number[rows, np.minimum(cols+1, on.shape[1]-1)]
    return np.where(k < 0, np.arange(len(rows)), k)


def triangle_of(uv, t, size):
    ids = np.arange(len(t), dtype='f4')
    # One value per triangle: corners of its own.
    flat = np.arange(len(t)*3).reshape(-1, 3)
    on, (v,) = glb.raster(uv[t].reshape(-1, 2), flat, size, np.repeat(ids, 3)[:, None])
    a = np.zeros((size, size), 'i4')
    a[on] = np.round(v[:, 0]).astype('i4')
    return a


if __name__ == '__main__':
    main()
