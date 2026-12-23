"""What each class wears on its hands and forearms, on the arm of mano.py.

dress(p, kind) gives, for points near the surface, how far each layer comes
out, what it is made of and where its seams run. The field of the dressed arm
uses the first; the pictures of its texture, everything.
"""
import numpy as np

import mano
from sdf import along, cells, common, cut, ellipsoid, noise, smoothstep, union, vec

KNIT, SUEDE, RUBBER, NEOPRENE, HOOK, SKIN, NAIL, CLOTH, PLATE, WEBBING, TAPE = range(11)

LOOK = {
    # grow: the thickness of the glove; bare: where a finger comes out of it
    'Light': dict(grow=.0007, bare=1.02, pads=0, guard=0, sleeve=.0032, cuff=-.020, ribs=1),
    'Medium': dict(grow=.0013, bare=None, pads=1, guard=1, sleeve=.0072, cuff=-.050, ribs=0),
    'Heavy': dict(grow=.0024, bare=None, pads=2, guard=2, sleeve=.0125, cuff=-.040, ribs=0),
}


class Coat:
    """Layers one over another: the last that covers a point is what is seen."""

    def __init__(self, p):
        self.p = p
        n = len(p)
        self.out = np.zeros(n, 'f4')       # how far it comes out
        self.stuff = np.full(n, KNIT, 'i4')
        self.seam = np.full(n, 9., 'f4')   # distance to the nearest stitching
        self.run = np.zeros(n, 'f4')       # along it
        self.edge = np.full(n, 9., 'f4')   # to the nearest edge of a piece
        self.tint = np.zeros(n, 'f4')

    def panel(self, inside, stuff, thick, round_=.0008, stitch=None, run=None, tint=0.):
        """`inside`: metres to the edge, positive within."""
        on = inside > 0
        lift = thick*smoothstep(-.0002, round_, inside)
        self.out = np.where(inside > -.0002, np.maximum(self.out*(1-smoothstep(-.0002, round_, inside))+0, 0)+lift+0*self.out, self.out)
        self.stuff = np.where(on, stuff, self.stuff)
        self.tint = np.where(on, tint, self.tint)
        self.edge = np.where(on, np.minimum(np.abs(inside), 9), np.minimum(self.edge, np.abs(inside)))
        if stitch is not None:
            d = np.abs(inside-stitch)
            self.seam = np.where(on, d, self.seam)
            if run is not None:
                self.run = np.where(on, run, self.run)
        else:
            self.seam = np.where(on, 9., self.seam)


def least(*a):
    a = np.broadcast_arrays(*a)
    return np.minimum.reduce(a)


def folds(p, seedy, far):
    """Cloth that bunches: soft creases across, thicker where it gathers."""
    q = p*vec(1, 1, 1)
    warp = noise(p*22+seedy)*.030+noise(p*47+seedy+9)*.010
    a = np.arctan2(p[:, 0], p[:, 1])
    z = p[:, 2]+warp+.010*np.sin(a*2+seedy)
    ridge = 1-np.abs(2*((z/.034) % 1)-1)
    ridge2 = 1-np.abs(2*(((z*1.0+.018*np.sin(a+1))/.057+.37) % 1)-1)
    soft = smoothstep(.10, .95, ridge)*(.45+.75*noise(p*31+3+seedy))+.8*smoothstep(.15, .95, ridge2)*noise(p*19+5+seedy)
    return soft*far


def dress(p, kind):
    look = LOOK[kind]
    c = Coat(p)
    x, y, z = p.T
    who, s, fx, fy = mano.which(p)
    on_finger = who >= 0
    r = np.zeros(len(p), 'f4')
    long = np.ones(len(p), 'f4')*.03
    for i, f in enumerate(mano.FINGERS):
        m = who == i
        if m.any():
            r[m] = np.interp(np.clip(s[m], 0, 3), range(4), mano.RADII[f])
            j = [np.linalg.norm(np.subtract(mano.FINGERS[f][k+1], mano.FINGERS[f][k])) for k in range(3)]
            long[m] = np.array(j)[np.clip(s[m].astype(int), 0, 2)]
    round_ = np.arctan2(np.abs(fx), fy)              # 0 on the back, pi under it
    # Under the hand: how far inside the palm, across and along.
    thumbside = who == 0
    down = np.where(on_finger, (round_-1.85)*np.maximum(r, .006), -.0035-y-.0015*np.sin(z*60))
    down = np.where(~on_finger & (y > .004), -.01, down)
    tip = np.where(on_finger, (s-2.30)*long, -9)     # caps of the fingers
    glove = z > look['cuff']-.03

    if kind == 'Light':
        # Suede palm, mesh on the back, ends open at the first joint.
        c.panel(least(down, z-.002), SUEDE, .0005, .0006, .0016, z)
        # The web of the thumb is one more piece.
        web = .0135-np.linalg.norm(p-vec(-.032, -.004, .066), axis=1)
        c.panel(web, SUEDE, .0008, .0006, .0014, y+x)
        # Two strips over the back, in the colour of the squad.
        for a, b, w in (((-.002, .02, .022), (-.0045, .02, .082), .0040), ((.0085, .02, .022), (.0150, .02, .078), .0040)):
            t, off = along(p*vec(1, 0, 1), np.array(a)*(1, 0, 1), np.array(b)*(1, 0, 1))
            c.panel(np.where((y > .002) & ~on_finger, least(w-np.linalg.norm(off, axis=1), t*.06, (1-t)*.06), -.01), RUBBER, .0008, .0008, None, None, 1.)
        # The hem of each finger.
        end = (look['bare']-s)*long
        c.panel(np.where(on_finger & ~thumbside, least(end, .0042-end), -.01), KNIT, .0010, .0009, .0021, round_*r)
        end = (1.30-s)*long
        c.panel(np.where(thumbside, least(end, .0042-end), -.01), KNIT, .0010, .0009, .0021, round_*r)
    else:
        big = kind == 'Heavy'
        # Suede palm that climbs the sides of the fingers.
        c.panel(np.where(on_finger, down, least(down, z+.004)), SUEDE, .0006, .0007, .0017, np.where(on_finger, s*long, z))
        # Reinforcements: heel of the hand, ball of the thumb, web.
        t, off = along(p, (-.014, -.02, .014), (-.042, -.03, .050))
        c.panel(np.where(y < -.004, .0135-np.linalg.norm(off, axis=1), -.01), SUEDE, .0013, .0008, .0017, z+x)
        c.panel(np.where(y < -.004, 1.6e-2*(1-np.sqrt(((x-.021)/.0135)**2+((z-.036)/.031)**2)), -.01), SUEDE, .0013, .0008, .0017, z)
        c.panel(.0170-np.linalg.norm(p-vec(-.0325, -.004, .066), axis=1), SUEDE, .0012, .0007, .0016, y+x)
        # Caps, sewn round.
        c.panel(np.where(on_finger, tip, -.01), SUEDE, .0007, .0006, .0015, round_*r)
        # Moulded ribs on the backs of the phalanges.
        if look['pads']:
            side = (.86-round_)*np.maximum(r, .006)
            for a, b in ((.30, .78), (1.20, 1.80)):
                cell = least(side, (s-a)*long, (b-s)*long)
                c.panel(np.where(on_finger & ~(thumbside & (s < 1)), cell, -.01), RUBBER, .0016 if big else .0011, .0010)
            nail = least((.80-round_)*np.maximum(r, .006), (s-2.12)*long, (2.72-s)*long)
            if big:
                c.panel(np.where(on_finger, nail, -.01), RUBBER, .0013, .0010)
        # The guard over the knuckles: one piece that follows them.
        bow = z-(.0905-.35*np.maximum(x-.004, 0)-.10*np.maximum(-x-.004, 0)-6.*(x-.004)**2*.4)
        reach = .0185 if big else .0145
        base = least(reach-np.abs(bow), .0440-np.abs(x-.0035), (y+.001)*2)
        guard = np.where(y > -.001, base, -.01)
        c.panel(guard, RUBBER, .0016, .0012, None, None)
        plate = PLATE if big else RUBBER
        gaps = np.min([np.abs(x-g) for g in (-.0155, .0062, .0255)], axis=0)
        dome = least(guard-.0030, gaps-.0011)
        c.panel(np.where(dome > -.0002, dome, -.01), plate, .0052 if big else .0036, .0026)
        # Back of the hand: a panel in the squad's colour, with its number.
        t, off = along(p*vec(1, 0, 1), (.0015, 0, .024), (.0015, 0, .056))
        back = least(.0175-np.abs(x-.0015-.10*(z-.04)), z-.018, .064-z)
        c.panel(np.where(y > .004, back, -.01), KNIT, .0009, .0008, .0016, np.where(np.abs(z-.041) > .021, x, z), 1.)
    # Cuff: neoprene, with its strap and the tab to pull it off.
    wrist = smoothstep(.0, .004, .012-z)
    c.panel(np.where(~on_finger, least(.009-z, z+.052), -.01), NEOPRENE, .0011, .0012, .0018, x*np.sign(y)+y)
    turn = np.arctan2(x, y)
    if kind != 'Light':
        strap = least(.0105-np.abs(z+.0165), .60*.024+turn*.024+.030)
        c.panel(np.where(turn < 2.2, strap, -.01), HOOK, .0019, .0008, .0014, turn*.026)
        end = least(.0118-np.abs(z+.0165), (turn+.62)*.024, (.42-turn)*.024)
        c.panel(end, RUBBER, .0032, .0011, None, None, .9)
    else:
        c.panel(least(.0085-np.abs(z+.012), .05), TAPE, .0009, .0004)
        c.panel(least(.0075-np.abs(z+.018), .05), TAPE, .0015, .0004)
    # Sleeve, over the cuff.
    hem = look['cuff']-z
    inside = np.where(on_finger, -.01, hem)
    rise = look['sleeve']
    sleeve = inside > 0
    gather = {'Light': .15, 'Medium': 1., 'Heavy': 1.35}[kind]
    crease = folds(p, {'Light': 1., 'Medium': 4., 'Heavy': 8.}[kind], smoothstep(.024, .055, hem))
    hemline = {'Light': .012, 'Medium': .020, 'Heavy': .030}[kind]
    c.panel(inside, CLOTH, rise, .0016, hemline, turn*.030)
    c.out = np.where(sleeve, c.out+crease*.0032*gather-.0009*np.exp(-((hem-hemline)/.0012)**2)*(rise > .005), c.out)
    if kind == 'Heavy':        # an elastic cuff, ribbed
        rib = np.where(hem < .028, .0011*np.cos(turn*42), 0)
        c.out = np.where(sleeve, c.out+rib-.0030*smoothstep(.030, .010, hem), c.out)
    # A band with the colour of the squad round the forearm.
    band = least(hem-.050, .078-hem)
    c.panel(np.where(on_finger, -.01, band), WEBBING if kind == 'Heavy' else CLOTH, 0, .0006, .0015, turn*.032, 1.)
    c.out = np.where(band > 0, rise+.0007*smoothstep(0, .0006, band)+crease*.0032*gather, c.out)
    # The seam that closes the sleeve, underneath.
    under = (np.pi-np.abs(turn))*np.maximum(np.hypot(x, y), .01)
    c.out = np.where(sleeve, c.out-.0010*np.exp(-(under/.0008)**2)+.0006*smoothstep(.006, .003, under), c.out)
    c.seam = np.where(sleeve & (under < .006), np.abs(under-.0030), c.seam)
    c.run = np.where(sleeve & (under < .006), z, c.run)
    # The skin that is left outside.
    if look['bare']:
        naked = on_finger & (s > np.where(thumbside, 1.30, look['bare']))
        c.out = np.where(naked, -look['grow'], c.out)
        c.stuff = np.where(naked, SKIN, c.stuff)
        c.seam = np.where(naked, 9, c.seam)
        c.tint = np.where(naked, 0, c.tint)
        # Nails: a plate set into the back of the tip.
        rr = np.maximum(r, .004)
        nail = 1-np.sqrt((fx/(rr*.80))**4+(((s-2.42)*long)/(rr*1.02))**4)**.5
        nail = np.where(naked & (fy > 0), nail, -1)
        c.out = np.where(nail > -.25, c.out+.0004*smoothstep(0, .10, nail)-.0005*np.exp(-(nail/.10)**2), c.out)
        c.stuff = np.where(nail > 0, NAIL, c.stuff)
        c.edge = np.where(nail > 0, nail*rr, c.edge)
        # Creases over the joints and under them.
        for at in (1., 2.):
            k = (s-at)*long
            for o in (-.0022, 0, .0022):
                c.out = np.where(naked & (fy > 0), c.out-.00035*np.exp(-((k-o+.0006*np.sin(fx*900))/.00045)**2), c.out)
            c.out = np.where(naked & (fy < 0), c.out-.0005*np.exp(-(k/.0006)**2), c.out)
    return c


def arm(p, kind):
    look = LOOK[kind]
    d = mano.knuckles(p, mano.palm(p))
    for f in mano.FINGERS:
        d = union(d, mano.finger(p, f), .0055 if f != 'thumb' else .008)
    near = np.abs(d) < .03
    out = np.zeros(len(p), 'f4')
    if near.any():
        out[near] = dress(p[near], kind).out
    return d-look['grow']-out


def light(p):
    return arm(p, 'Light')


def medium(p):
    return arm(p, 'Medium')


def heavy(p):
    return arm(p, 'Heavy')
