"""The pictures of the arms of one class, and the file that the game loads.

    python brazos_textura.py Medium [size]

For each texel: where it is on the exact shape, how that is turned, what it is
made of and what has happened to it.
"""
import sys
import time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image

import glb
import guante
import mano
from guante import CLOTH, HOOK, KNIT, NAIL, NEOPRENE, PLATE, RUBBER, SKIN, SUEDE, TAPE, WEBBING
from sdf import cells, noise, smoothstep, vec

ROOT = Path(__file__).resolve().parents[2]


def srgb(h):
    return np.array([int(h[i:i+2], 16)/255 for i in (0, 2, 4)], 'f4')


# On screen, by day; the squad's panels are light, so that its dye shows.
PAINT = {
    'Light': {KNIT: '363940', SUEDE: '514f4f', RUBBER: 'c9ccd0', NEOPRENE: '2b2f36', CLOTH: '3d4957', TAPE: 'd9d6cd', WEBBING: '42484f', HOOK: '313131', PLATE: '555', NAIL: 'dca596', SKIN: 'c08a6b'},
    'Medium': {KNIT: '464d56', SUEDE: '8d8375', RUBBER: '2d3136', NEOPRENE: '333840', CLOTH: 'b9bdbf', TAPE: 'd9d6cd', WEBBING: '42484f', HOOK: '3c4149', PLATE: '4a4f55', NAIL: '000000', SKIN: '000000'},
    'Heavy': {KNIT: '3c3d3c', SUEDE: '6a4a2f', RUBBER: '28292a', NEOPRENE: '323332', CLOTH: '5f5a45', TAPE: '323332', WEBBING: '4f4d40', HOOK: '363734', PLATE: 'c39a2c', NAIL: '000000', SKIN: '000000'},
}
ROUGH = {KNIT: .82, SUEDE: .78, RUBBER: .52, NEOPRENE: .74, HOOK: .92, SKIN: .47, NAIL: .26, CLOTH: .80, PLATE: .42, WEBBING: .70, TAPE: .74}
FUZZ = {KNIT: .7, SUEDE: .9, RUBBER: 0, NEOPRENE: .45, HOOK: 1., SKIN: 0, NAIL: 0, CLOTH: .8, PLATE: 0, WEBBING: .5, TAPE: .6}


def lay(p):
    """Metres along and across the cloth, wherever it is."""
    who, s, fx, fy = mano.which(p)
    turn = np.arctan2(p[:, 0], p[:, 1])
    u, v = p[:, 0].copy(), p[:, 2].copy()
    arm = p[:, 2] < -.004
    u = np.where(arm, turn*.034, u)
    f = who >= 0
    u = np.where(f, np.arctan2(fx, fy)*.0095, u)
    return u, v


def weave(p, c, kind):
    """The relief of each stuff itself, in metres."""
    u, v = lay(p)
    h = np.zeros(len(p), 'f4')
    is_ = c.stuff
    tau = 2*np.pi
    # Knit: rows of loops.
    a, b = u/.00145, v/.00120
    loop = np.abs(np.sin(tau*a/2))**.7*(.6+.4*np.cos(tau*(b+.25*np.cos(tau*a))))
    h = np.where(is_ == KNIT, .00011*loop, h)
    # Neoprene: a fine jersey over foam.
    h = np.where(is_ == NEOPRENE, .000045*np.sin(tau*u/.0009)*np.sin(tau*v/.0009)+.0004*noise(p*140), h)
    # Suede: nap that has been stroked.
    h = np.where(is_ == SUEDE, .00010*noise(p*2300)+.00012*noise(p*900)+.00022*noise(p*260), h)
    # Cloth: twill with a stronger thread every few.
    warp = .0010
    twill = np.abs(((u+v)/warp) % 1-.5)*2
    rip = np.exp(-((((u/.0062) % 1)-.5)/.055)**2)+np.exp(-((((v/.0062) % 1)-.5)/.055)**2)
    h = np.where(is_ == CLOTH, .000075*twill+(.00009*rip if kind == 'Medium' else 0)+.00005*noise(p*1500), h)
    if kind == 'Light':
        h = np.where(is_ == CLOTH, .00005*np.sin(tau*u/.0008)+.00003*np.sin(tau*v/.0008), h)
    rib = .5+.5*np.cos(tau*v/.0019)
    h = np.where(is_ == WEBBING, .00022*rib+.00004*np.cos(tau*u/.0011), h)
    h = np.where(is_ == TAPE, .00006*np.sign(np.sin(tau*u/.0011))*np.sin(tau*v/.0011)+.0002*noise(p*300), h)
    h = np.where(is_ == HOOK, .00035*noise(p*1900)+.0003*noise(p*800), h)
    # Rubber: a fine grain, out of its mould.
    h = np.where(is_ == RUBBER, .000035*noise(p*3000), h)
    h = np.where(is_ == PLATE, .00003*noise(p*1200), h)
    if (is_ == SKIN).any():
        m = is_ == SKIN
        q = p[m]
        d1, d2, _ = cells(q*1300)
        e1, e2, _ = cells(q*vec(520, 520, 380))
        h[m] = -.000022*smoothstep(.22, 0., d2-d1)-.000030*smoothstep(.20, 0., e2-e1)+.00012*noise(q*160)
    h = np.where(is_ == NAIL, 0, h)
    # Stitches: a groove, and a thread that comes and goes in it.
    far = c.seam
    step = (c.run/.0027) % 1
    stitch = np.sqrt(np.maximum(0, 1-((step-.5)/.38)**2))*np.sqrt(np.maximum(0, 1-(far/.00042)**2))
    h = h*(1-.8*smoothstep(.0011, .0003, far))-.00030*np.exp(-(far/.0008)**2)+.00055*stitch
    return h, stitch


def field(p, kind):
    c = guante.dress(p, kind)
    h, stitch = weave(p, c, kind)
    d = base(p)
    return d-guante.LOOK[kind]['grow']-c.out-h, c, h, stitch


def base(p):
    from sdf import union
    d = mano.knuckles(p, mano.palm(p))
    for f in mano.FINGERS:
        d = union(d, mano.finger(p, f), .0055 if f != 'thumb' else .008)
    return d


def texels(job):
    kind, p, n, g = job
    # Onto the shape, along the normal of the mesh.
    for _ in range(3):
        d = base(p)-guante.LOOK[kind]['grow']-guante.dress(p, kind).out
        p = p-n*np.clip(d, -.0025, .0025)[:, None]
    k = np.array(((1, -1, -1), (-1, -1, 1), (-1, 1, -1), (1, 1, 1)), 'f4')
    e = 1.1e-4
    N = sum(k[i]*field(p+k[i]*e, kind)[0][:, None] for i in range(4))
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    _, c, h, stitch = field(p, kind)

    def shape(q):
        return base(q)-guante.LOOK[kind]['grow']-guante.dress(q, kind).out
    # How closed it is: what the field gives a little further out.
    dark = np.zeros(len(p), 'f4')
    for i, far in enumerate((.0012, .003, .007, .015)):
        dark += np.clip(far-shape(p+n*far), 0, far)/far*(.50, .42, .34, .26)[i]
    open_ = np.clip(1-dark, .12, 1)
    # Tangent space of the mesh.
    T = g[:, :3]-n*(g[:, :3]*n).sum(1, keepdims=True)
    T /= np.maximum(np.linalg.norm(T, axis=1, keepdims=True), 1e-9)
    B = np.cross(n, T)*np.where(g[:, 3:] < 0, -1, 1)
    N = np.where((N*n).sum(1, keepdims=True) < .1, n, N)
    tn = np.stack([(N*T).sum(1), (N*B).sum(1), (N*n).sum(1)], 1)

    paint = PAINT[kind]
    colour, rough, fuzz = np.zeros((len(p), 3), 'f4'), np.zeros(len(p), 'f4'), np.zeros(len(p), 'f4')
    for m, hexa in paint.items():
        on = c.stuff == m
        colour[on] = srgb((hexa*2)[:6] if len(hexa) == 3 else hexa)
        rough[on], fuzz[on] = ROUGH[m], FUZZ[m]
    broad, mid, fine = noise(p*28), noise(p*110+5), noise(p*700+9)
    cloth = np.isin(c.stuff, (KNIT, SUEDE, NEOPRENE, HOOK, CLOTH, WEBBING, TAPE))
    # The squad's panels are pale: what they are dyed with says the rest.
    colour = np.where((c.tint > .5)[:, None], srgb('dfe2e4'), colour)
    colour *= (1+.16*(broad-.5)+.10*(mid-.5)+.10*(fine-.5)*cloth)[:, None]
    # Threads: the valleys between them are darker.
    height = np.where(cloth, np.clip(h/.00016, -1, 1.3), 0)
    colour *= (1+.10*height)[:, None]
    # Worn where it sticks out and touches things; dirty where it does not.
    edge = np.exp(-(c.edge/.0009)**2)
    rub = np.clip(noise(p*65+2)*1.5-.45, 0, 1)
    suede = c.stuff == SUEDE
    worn = np.where(suede, smoothstep(.50, .78, noise(p*48+20)*.6+noise(p*150)*.4), 0)
    colour = colour*(1+.32*worn[:, None])
    rough = rough-.20*worn
    hard = np.isin(c.stuff, (RUBBER, PLATE))
    scuff = np.where(hard, np.clip(edge*rub*1.3, 0, 1), 0)
    colour = colour+(np.array((.42, .41, .39))-colour)*(scuff*.55)[:, None]
    rough = np.where(hard, rough+.16*scuff+.10*(mid-.5), rough)
    if kind == 'Heavy':     # paint chipped off the plates, down to the plastic
        chip = (c.stuff == PLATE) & (edge*.6+noise(p*210)*.75 > .93)
        colour[chip], rough[chip] = srgb('3a3a38'), .6
    grime = np.clip((1-open_)*1.35, 0, 1)*(.45+.55*mid)
    earth = np.array((.20, .17, .14))
    colour = colour*(1-.42*grime[:, None])+earth*(.13*grime)[:, None]
    # Sweat and dust at the hem and on the heel of the hand.
    dust = np.where(cloth, smoothstep(.55, .9, broad*.7+fine*.3)*.20, 0)
    colour = colour+(np.array((.56, .52, .46))-colour)*dust[:, None]
    rough = np.clip(rough+.06*grime+.05*dust, .05, 1)
    # The thread of the stitching, lighter than what it holds.
    thread = np.clip(stitch*1.4, 0, 1)
    own = np.where((c.tint > .5)[:, None], srgb('6e7275'), np.where(colour.mean(1, keepdims=True) < .30, colour*1.9+.10, colour*.72))
    colour = colour*(1-thread[:, None])+own*thread[:, None]
    # Skin: redder at joints and tips, freckled, veins under it.
    skin = c.stuff == SKIN
    if skin.any():
        q = p[skin]
        who, s, fx, fy = mano.which(q)
        red = np.exp(-((s-1)/.16)**2)+np.exp(-((s-2)/.16)**2)+smoothstep(2.35, 2.9, s)*.9
        red = red*(.55+.45*(fy > 0))
        colour[skin] *= 1+np.outer(red, (.05, -.13, -.13))+np.outer(noise(q*420)-.5, (.10, .16, .18))+np.outer(noise(q*90)-.5, (.10, .10, .06))
        colour[skin] += np.outer((fy < 0)*.05, (1, .7, .6))
        rough[skin] += .10*(noise(q*260)-.5)-.05*smoothstep(2.3, 2.8, s)
    nail = c.stuff == NAIL
    if nail.any():
        q = p[nail]
        who, s, fx, fy = mano.which(q)
        colour[nail] *= (1-.35*np.exp(-(c.edge[nail]/.0005)**2))[:, None]
        tip = smoothstep(2.80, 2.84, s)[:, None]
        colour[nail] = colour[nail]*(1-tip)+srgb('ecdccb')*tip
    seen = np.where(skin, 1., np.where(nail, .5, 0))
    return (np.clip(colour, 0, 1), tn, np.stack([open_, rough, np.zeros(len(p))], 1), np.stack([c.tint, np.where(c.tint > .5, .4 if kind != 'Light' else fuzz, fuzz), seen], 1))


def picture(on, values, size, fill):
    a = np.empty((size, size, 3), 'f4')
    a[:] = fill
    a[on] = values
    return Image.fromarray((np.clip(a, 0, 1)*255+.5).astype('u1'))


def main():
    kind, size = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 2048
    t0 = time.time()
    m = np.load(ROOT/f'build/fp/arm_{kind}.npz')
    p, n, uv, t = m['p'], m['n'], m['uv'].copy(), m['t']
    uv[:, 1] = 1-uv[:, 1]
    g = glb.tangents(p, n, uv, t)
    on, (P, N, G) = glb.raster(uv, t, size, p, n, g)
    N /= np.linalg.norm(N, axis=1, keepdims=True)
    G[:, 3] = np.sign(G[:, 3])
    print(kind, 'texels', on.sum(), round(time.time()-t0, 1))
    jobs = [(kind, P[i:i+90_000].astype('f4'), N[i:i+90_000].astype('f4'), G[i:i+90_000].astype('f4')) for i in range(0, len(P), 90_000)]
    with ProcessPoolExecutor(5) as pool:
        out = [np.concatenate(x) for x in zip(*pool.map(texels, jobs))]
    pictures = [picture(on, out[0], size, (.2, .2, .2)), picture(on, out[1]*.5+.5, size, (.5, .5, 1)), picture(on, out[2], size, (1, .8, 0)), picture(on, out[3], size, 0).resize((size//2, size//2), Image.BOX)]
    for i, im in enumerate(pictures):
        im.save(ROOT/f'build/fp/arm_{kind}_{i}.png')
    uv2, c = glb.packed(m['bone'], m['weight'])
    left = dict(name='left', p=p, n=n, uv=uv, g=g, t=t, uv2=uv2, c=c)
    # The other arm is its mirror, with the bones that come after.
    flip = np.array((-1, 1, 1), 'f4')
    count = len(mano.names())
    uv2r, _ = glb.packed(m['bone']+count, m['weight'])
    right = dict(name='right', p=p*flip, n=n*flip, uv=uv, g=np.column_stack([g[:, :3]*flip, -g[:, 3]]), t=t[:, ::-1], uv2=uv2r, c=c)
    glb.write(ROOT/f'art/fp/Arms{kind}.glb', [left, right], [(pictures[0], 92), (pictures[1], 93), (pictures[2], 90), (pictures[3], 88)])
    print(kind, 'done', round(time.time()-t0, 1), (ROOT/f'art/fp/Arms{kind}.glb').stat().st_size//1024, 'KB', 2*len(t), 'triangles')


if __name__ == '__main__':
    main()
