"""Marks that use leaves on floors and walls, and the small fittings nobody models:
two sheets of sixteen, drawn here, that the shader lays over what it is given.
python tools/haneul/marks.py    after procedural.py

Stored as one more pair of layers, with the mask where the roughness of the others
goes and the roughness where their height does; colours are what they are, linear.
"""
import json
import math

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from textures import OUT, SIZE, UNIT, display

N = SIZE//4             # of a mark
dice = np.random.default_rng(11)
Y, X = np.mgrid[0:N, 0:N]/N-.5
FAR = np.hypot(X, Y)


def cloud(waves, seed, slope=1.):
    f = np.hypot(np.fft.fftfreq(N)[:, None], np.fft.rfftfreq(N)[None])*N
    a = np.fft.rfft2(np.random.default_rng(seed).standard_normal((N, N)))*np.exp(-((f-waves)/(waves*.5*slope))**2)
    a[0, 0] = 0
    a = np.fft.irfft2(a, s=(N, N))
    return a/a.std()


def ramp(a, low, high):
    t = np.clip((a-low)/(high-low), 0, 1)
    return t*t*(3-2*t)


FRAME = 1-ramp(np.maximum(abs(X), abs(Y)), .40, .49)


def drawn(paint, soft=0):
    """A mask drawn at twice the size: `paint` gets the pen and the side."""
    im = Image.new('L', (N*2, N*2), 0)
    paint(ImageDraw.Draw(im), N*2)
    if soft:
        im = im.filter(ImageFilter.GaussianBlur(soft))
    return np.asarray(im.resize((N, N), Image.BOX), 'f4')/255


class Mark:
    def __init__(self, colour, mask, rough=.8, height=None, metres=2., fitting=False):
        flat = np.ones((N, N, 3), 'f4')
        self.colour = flat*np.asarray(colour, 'f4') if np.ndim(colour) != 3 else colour
        self.mask = np.clip(mask, 0, 1)*(1 if fitting else FRAME)
        self.rough = np.clip(np.ones((N, N))*rough, 0, 1)
        self.nx = self.ny = np.zeros((N, N))
        if height is not None:
            step = metres/N
            x, y = (np.roll(height, -1, 1)-np.roll(height, 1, 1))/(2*step), (np.roll(height, -1, 0)-np.roll(height, 1, 0))/(2*step)
            long = np.sqrt(x*x+y*y+1)
            self.nx, self.ny = -x/long, y/long


def mixed(a, b, t):
    return np.asarray(a, 'f4')+(np.asarray(b, 'f4')-np.asarray(a, 'f4'))*t[..., None]


def walk(points, steps, turn, seed, at, way):
    """A crack: a line that hesitates and forks."""
    r = np.random.default_rng(seed)
    lines = []

    def go(x, y, a, length, wide):
        pts = [(x, y)]
        while length > 0:
            a += r.normal(0, turn)
            s = steps*(.5+r.random())
            x, y = x+math.cos(a)*s, y+math.sin(a)*s
            pts.append((x, y))
            length -= s
            if wide > 1.6 and r.random() < .13:
                go(x, y, a+r.choice((-1, 1))*r.uniform(.5, 1.1), length*r.uniform(.3, .6), wide*.6)
        lines.append((pts, wide))
    go(*at, way, points, 5.)
    return lines


def cracked(lines):
    def paint(d, n):
        for pts, wide in lines:
            for i, (a, b) in enumerate(zip(pts, pts[1:])):
                w = max(1, round(wide*(1-.75*i/len(pts))))
                d.line([((a[0]+.5)*n, (a[1]+.5)*n), ((b[0]+.5)*n, (b[1]+.5)*n)], 255, w)
    return drawn(paint), drawn(paint, 9)


# -------------------------------------------------------------------- floors --
def oil():
    a = FAR*3.1+.30*cloud(3, 1)*.55+.10*cloud(9, 2)
    drops = drawn(lambda d, n: [d.ellipse([x-r, y-r, x+r, y+r], fill=255) for x, y, r in zip(dice.normal(.5, .19, 46)*n, dice.normal(.5, .19, 46)*n, dice.exponential(5, 46)+2)], 1)
    core = 1-ramp(a, .55, .72)
    halo = 1-ramp(a, .60, 1.05)
    return Mark((.020, .018, .016), np.maximum(core*.80, np.maximum(halo*.38, drops*.7)), .30+.4*(1-core))


def dried():
    a = FAR*2.5+.26*cloud(2.4, 3)*.6+.05*cloud(12, 4)
    ring = np.exp(-((a-.78)/.035)**2)+.5*np.exp(-((a-.60)/.05)**2)+.3*np.exp(-((a-.45)/.04)**2)
    inside = 1-ramp(a, .72, .80)
    return Mark(mixed((.10, .095, .085), (.62, .60, .55), ramp(ring, .3, .9)), inside*.24+ring*.30, .7)


def tyres():
    def paint(d, n):
        for off in (-.17, .17):
            for k in range(200):
                t = k/199
                x, y = off+.10*math.sin(t*2.2-.6), t-.5
                a = math.atan2(1, .22*math.cos(t*2.2-.6))
                for q in (-.028, -.010, .010, .028):
                    if (k+(abs(q) > .02)*2) % 5 < 3:
                        cx, cy = (x-math.sin(a)*-q+.5)*n, (y+.5)*n
                        d.rectangle([cx-7, cy-3, cx+7, cy+3], fill=255)
    m = drawn(paint, 2.2)
    return Mark((.016, .015, .015), m*np.clip(.55+.35*cloud(5, 6), 0, 1)*.62, .75)


def scuffs():
    def paint(d, n):
        for _ in range(60):
            x, y, a, l, c = *dice.normal(.5, .16, 2)*n, dice.normal(.5, .7), dice.exponential(.10)*n+20, dice.normal(0, .8)
            pts = [(x+math.cos(a+c*t)*l*t, y+math.sin(a+c*t)*l*t) for t in np.linspace(0, 1, 10)]
            d.line(pts, int(dice.uniform(60, 255)), int(dice.integers(2, 8)))
    return Mark((.022, .021, .020), drawn(paint, 1.4)*np.clip(.6+.4*cloud(40, 7), 0, 1)*.55, .55)


def steps_():
    def paint(d, n):
        for k in range(5):
            s = 1 if k % 2 else -1
            cx, cy = (.5+s*.085+.02*math.sin(k))*n, (.10+k*.185)*n
            sole = [(cx+math.cos(t)*n*.034*(1+.18*math.sin(t)), cy+math.sin(t)*n*.082-n*.020) for t in np.linspace(0, 2*math.pi, 30)]
            d.polygon(sole, fill=int(235-k*28))
            d.ellipse([cx-n*.026, cy+n*.055, cx+n*.026, cy+n*.105], fill=int(235-k*28))
            for j in range(16):
                y = cy-n*.09+j*n*.0125
                d.line([(cx-n*.05, y), (cx, y+n*.008), (cx+n*.05, y)], 0, 4)
    return Mark((.33, .30, .26), drawn(paint, 2)*np.clip(.6+.4*cloud(14, 8), 0, 1)*.34, .9)


def crack(seed, at, way, length=1.05):
    line, wide = cracked(walk(length, .03, .32, seed, at, way))
    return Mark(mixed((.10, .095, .09), (.012, .011, .010), line), np.maximum(line*.92, wide*.42), .9, -(line*.004+wide*.0015))


def spall():
    line, wide = np.zeros((N, N)), np.zeros((N, N))
    for k in range(7):
        a, b = cracked(walk(.36, .02, .30, 40+k, (0, 0), k*.9+.2))
        line, wide = np.maximum(line, a), np.maximum(wide, b)
    pit = 1-ramp(FAR*6+.35*cloud(5, 9)*.6, .55, .72)
    stone = np.clip(.5+.35*cloud(60, 10), 0, 1)
    return Mark(mixed((.23, .22, .20), (.40, .37, .33), stone)*(1-.85*line[..., None]), np.maximum(pit*.95, np.maximum(line*.9, wide*.30)), .92, -pit*.012+pit*cloud(40, 12)*.0015-line*.003)


def mortar():
    edge = np.maximum(abs(X)*1.0, abs(Y)*1.35)+.008*cloud(9, 13)
    m = 1-ramp(edge, .335, .345)
    rim = np.exp(-((edge-.342)/.010)**2)
    tone = .30+.030*cloud(4, 14)+.014*cloud(60, 15)+.018*np.sin(Y*190+3*cloud(3, 16))
    return Mark(np.dstack([tone, tone*.975, tone*.93])*(1-.45*rim[..., None]), np.maximum(m*.88, rim*.7), .9, m*.004+.0006*cloud(50, 15)*m-rim*.002)


def splash():
    def paint(d, n):
        for _ in range(150):
            a, q = dice.uniform(0, 2*math.pi), abs(dice.normal(0, .17))
            r = max(1.5, dice.exponential(7)*(1-q))
            x, y = (.5+math.cos(a)*q)*n, (.5+math.sin(a)*q)*n
            d.ellipse([x-r, y-r*dice.uniform(.6, 1), x+r, y+r], fill=255)
        d.polygon([((.5+math.cos(t)*(.10+.02*math.sin(5*t)+.014*math.sin(11*t)))*n, (.5+math.sin(t)*(.085+.018*math.sin(7*t)))*n) for t in np.linspace(0, 2*math.pi, 90)], fill=255)
    m = drawn(paint, 1)
    return Mark((.66, .65, .61), m*np.clip(.86+.12*cloud(30, 17), 0, 1), .5, m*.0012)


def sand():
    a = FAR*2.2+.28*cloud(3, 18)*.6
    grain = np.clip(.5+.5*cloud(150, 19), 0, 1)
    m = 1-ramp(a, .25, .95)
    return Mark(mixed((.34, .29, .22), (.52, .46, .37), grain), np.clip(m*1.5-.7*grain, 0, 1)*.72, .95)


def survey():
    def paint(d, n):
        c = n/2
        for a, b in (((.18, .5), (.82, .5)), ((.5, .18), (.5, .82))):
            d.line([(a[0]*n, a[1]*n), (b[0]*n, b[1]*n)], 255, 9)
        d.arc([c-n*.16, c-n*.16, c+n*.16, c+n*.16], 20, 330, 255, 9)
        for k, pts in enumerate((((0, 0), (0, 1)), ((0, 0), (1, 0), (1, .5), (0, .5), (0, 1), (1, 1)), ((0, 0), (1, 0), (.4, 1)))):
            d.line([((.66+k*.075+x*.05)*n, (.24+y*.10)*n) for x, y in pts], 255, 8, joint='curve')
    spray = drawn(paint, 5)+.35*drawn(paint, 24)
    return Mark((.80, .16, .03), np.clip(spray*np.clip(.85+.35*cloud(120, 20), 0, 1.2), 0, 1)*.80, .7)


def spots():
    r = np.random.default_rng(21)
    m = drawn(lambda d, n: [d.ellipse([x-a, y-b, x+a, y+b], fill=int(v)) for x, y, a, b, v in zip(r.uniform(.06, .94, 36)*n, r.uniform(.06, .94, 36)*n, r.uniform(5, 13, 36), r.uniform(5, 13, 36), r.uniform(120, 255, 36))], 1.6)
    return Mark((.05, .047, .044), m*.62, .6)


def lid():
    e = np.maximum(abs(X), abs(Y))
    plate, gap = 1-ramp(e, .355, .358), np.exp(-((e-.365)/.006)**2)
    rim = (1-ramp(e, .425, .43))*ramp(e, .365, .372)
    u, v = (X+Y)*26, (X-Y)*26
    w = np.where((np.floor(u)+np.floor(v)) % 2 > 0, u-np.floor(u)-.5, v-np.floor(v)-.5)
    o = np.where((np.floor(u)+np.floor(v)) % 2 > 0, v-np.floor(v)-.5, u-np.floor(u)-.5)
    tread = np.exp(-(w/.13)**2)*(1-ramp(abs(o), .30, .42))*(1-ramp(e, .325, .335))
    keys = sum(np.exp(-(((X-x)/.028)**4+((Y-y)/.014)**4)) for x, y in ((-.27, 0), (.27, 0)))
    tone = .17+.05*tread+.014*cloud(6, 22)+.01*cloud(70, 23)
    colour = np.dstack([tone, tone*1.01, tone*1.02])*(1-.88*np.maximum(gap, np.clip(keys, 0, 1)))[..., None]
    return Mark(colour, np.maximum(plate, np.maximum(gap, rim)), .46-.12*tread, plate*.002+tread*.0022-gap*.006+rim*.002-np.clip(keys, 0, 1)*.004, .8, True)


def drain():
    disc, slot = 1-ramp(FAR, .36, .365), np.zeros((N, N))
    for k in range(-5, 6):
        x = k*.052
        slot = np.maximum(slot, (1-ramp(abs(X-x), .012, .016))*(1-ramp(abs(Y), math.sqrt(max(0, .27**2-x*x)), math.sqrt(max(0, .27**2-x*x))+.006)))
    ring = np.exp(-((FAR-.315)/.008)**2)
    wet = 1-ramp(FAR+.05*cloud(4, 24), .36, .48)
    tone = .20+.02*cloud(40, 25)
    c = np.dstack([tone, tone, tone*1.02])*(1-.94*slot-.5*ring)[..., None]
    c = mixed(np.ones((N, N, 3))*.045, c, disc)
    return Mark(c, np.maximum(disc, wet*.45), .38+.3*(1-disc), disc*.003-slot*.010-ring*.002, .7, True)


def dragged():
    def paint(d, n):
        for off in (-.10, -.085, .09, .115):
            pts = [((.5+off+.03*math.sin(t*3+off*9))*n, (.06+t*.88)*n) for t in np.linspace(0, 1, 40)]
            for i, (a, b) in enumerate(zip(pts, pts[1:])):
                d.line([a, b], int(255*(.35+.65*abs(math.sin(i*.35+off*30)))), 4 if abs(off) < .1 else 7)
    return Mark((.58, .56, .52), drawn(paint, 1.2)*np.clip(.6+.5*cloud(30, 26), 0, 1)*.42, .85)


def rings():
    m = np.zeros((N, N))
    for x, y, r in ((-.12, -.08, .235), (.17, .13, .235)):
        q = np.hypot(X-x, Y-y)
        a = np.arctan2(Y-y, X-x)
        m = np.maximum(m, np.exp(-((q-r)/.010)**2)*np.clip(.65+.4*np.sin(a*2+x*20), .1, 1)+.16*(1-ramp(q, r-.01, r+.03)))
    return Mark(mixed((.20, .075, .025), (.10, .035, .014), np.clip(.5+.5*cloud(20, 27), 0, 1)), m*np.clip(.8+.3*cloud(16, 28), 0, 1)*.72, .9)


# --------------------------------------------------------------------- walls --
def runs(colour, seed, much, rust=False):
    r = np.random.default_rng(seed)
    m = np.zeros((N, N))
    for _ in range(9 if not rust else 4):
        x0, w, l = r.normal(0, .15 if not rust else .035), r.uniform(.006, .026), r.uniform(.35, .85)
        x = X-x0-.006*np.sin(Y*14+x0*50)
        t = np.clip((Y+.44)/l, 0, 1.6)
        m += np.exp(-(x/(w*(1+.5*t)))**2)*(1-ramp(t, .35, 1.))*ramp(Y, -.46, -.43)*r.uniform(.5, 1)
    return Mark(colour, np.clip(m, 0, 1)*np.clip(.75+.3*cloud(18, seed), 0, 1)*much, .85)


def filler():
    e = np.maximum(abs(X)*1.15, abs(Y)*1.5)+.010*cloud(5, 31)
    m = 1-ramp(e, .36, .40)
    tone = .60+.012*cloud(4, 32)+.010*cloud(90, 33)
    return Mark(np.dstack([tone, tone*.985, tone*.955]), m*.72, .62+.05*cloud(60, 34), m*.0008+.0002*cloud(120, 33)*m)


def peeled():
    a = FAR*2.4+.34*cloud(3.5, 35)*.6+.10*cloud(13, 36)
    m, rim = 1-ramp(a, .60, .625), np.exp(-((a-.635)/.020)**2)
    tone = .33+.04*cloud(12, 37)+.02*cloud(80, 38)
    return Mark(mixed(np.dstack([tone, tone*.96, tone*.88]), np.ones((N, N, 3))*.68, rim), np.maximum(m*.94, rim*.6), .92, -m*.0016+rim*.0010+m*cloud(80, 38)*.0003)


def torn():
    c, m = np.ones((N, N, 3))*.62, np.zeros((N, N))
    for x, y, w, h, s, t in ((-.17, -.05, .24, .33, 40, (.66, .62, .52)), (.15, -.11, .22, .30, 41, (.55, .16, .10)), (.10, .22, .26, .18, 42, (.62, .64, .62))):
        e = np.maximum(abs(X-x)/(w/2), abs(Y-y)/(h/2))
        hole = .55*cloud(4, s)+.25*cloud(15, s+9)
        p = (1-ramp(e, .97, 1.))*ramp(hole, -.35, -.25)
        lines = (np.sin((Y-y)*150) > .2)*(abs(X-x) < w*.36)*(abs(Y-y) < h*.30)
        ink = np.asarray(t)[None, None]*(1-.75*lines[..., None])
        white = ramp(hole, -.25, .0)[..., None]
        c = np.where(p[..., None] > .02, ink*white+.66*(1-white), c)
        m = np.maximum(m, p)
    return Mark(c, m*.92, .82, m*.0006)


def stickers():
    r = np.random.default_rng(44)
    c, m = np.ones((N, N, 3))*.5, np.zeros((N, N))
    for k in range(11):
        x, y, a, w, h = r.normal(0, .15), r.normal(0, .15), r.normal(0, .25), r.uniform(.045, .10), r.uniform(.04, .075)
        u, v = (X-x)*math.cos(a)+(Y-y)*math.sin(a), -(X-x)*math.sin(a)+(Y-y)*math.cos(a)
        round_ = k % 3 == 0
        e = np.hypot(u, v)/w if round_ else np.maximum(abs(u)/w, abs(v)/h)
        p = 1-ramp(e, .96, 1.)
        base = np.array(((.62, .06, .04), (.05, .20, .42), (.66, .50, .05), (.60, .60, .56), (.04, .28, .16), (.03, .03, .035))[k % 6])
        ink = (np.hypot(u, v) < w*.45) if round_ else (abs(v) < h*.22)*(abs(u) < w*.7)
        other = (.64, .63, .58) if k % 6 != 3 else (.04, .04, .05)
        q = np.where(ink[..., None], np.asarray(other), np.where((e > .86)[..., None], .62, base))
        c = np.where(p[..., None] > .02, q, c)
        m = np.maximum(m, p)
    return Mark(c*(1-.12*np.clip(cloud(20, 45), 0, 1))[..., None], m*np.where(cloud(9, 46) < -1.5, .2, .95), .42, m*.0003, 1.)


def bloom():
    a = FAR*2.3+.30*cloud(2.6, 47)*.6+.05*cloud(14, 48)
    ring, inside = np.exp(-((a-.80)/.030)**2)+.55*np.exp(-((a-.62)/.03)**2), 1-ramp(a, .74, .82)
    return Mark(mixed((.40, .31, .19), (.24, .15, .07), np.clip(ring, 0, 1)), inside*.24+ring*.34, .8)


def fitting(paint_plate, size, dark, tone=.58, metres=.3, seed=50):
    """A plate that stands off the wall, with its shadow under it."""
    w, h, r = size
    q = np.hypot(np.maximum(abs(X)-w/2+r, 0), np.maximum(abs(Y)-h/2+r, 0))-r
    plate = 1-ramp(q, -.004, .002)
    shade = np.exp(-np.maximum(np.hypot(np.maximum(abs(X)-w/2+r, 0), np.maximum(abs(Y-.012)-h/2+r, 0))-r, 0)/.016)*.55
    c = np.ones((N, N, 3))*tone*(1+.01*cloud(6, seed))[..., None]
    c, relief = paint_plate(c)
    c = np.where(plate[..., None] > .5, c, .02)
    return Mark(c, np.maximum(plate, shade*(1-plate)), dark, plate*metres*.03*(1-ramp(q, -.02, 0)*.6)+relief, metres, True)


def socket():
    def paint(c):
        relief = np.zeros((N, N))
        for x in (-.17, .17):
            q = np.hypot(X-x, Y)
            well = 1-ramp(q, .108, .112)
            pins = sum(1-ramp(np.hypot(X-x-s*.045, Y), .013, .016) for s in (-1, 1))
            c = c*(1-.22*well-.12*np.exp(-((q-.110)/.006)**2))[..., None]
            c = c*(1-.94*np.clip(pins, 0, 1))[..., None]
            relief -= well*.008+np.clip(pins, 0, 1)*.006
        return c*(1-.55*np.exp(-(X/.0035)**2)*(abs(Y) < .17))[..., None], relief
    return fitting(paint, (.74, .40, .03), .38)


def vent():
    def paint(c):
        inside = (abs(X) < .36)*(abs(Y) < .21)
        t = ((Y+.21)/.42*9) % 1
        slat = np.where(inside, .25+.75*ramp(t, .25, .95), 1)
        bolts = sum(1-ramp(np.hypot(X-sx*.405, Y-sy*.255), .010, .013) for sx in (-1, 1) for sy in (-1, 1))
        return c*slat[..., None]*(1-.6*np.clip(bolts, 0, 1))[..., None], np.where(inside, -t*.010, 0)
    return fitting(paint, (.88, .60, .02), .45, .50, .6, 51)


def switch():
    def paint(c):
        relief = np.zeros((N, N))
        for x in (-.105, .105):
            key = (abs(X-x) < .092)*(abs(Y) < .20)
            line = (abs(abs(X-x)-.095) < .004)*(abs(Y) < .204)+(abs(abs(Y)-.203) < .004)*(abs(X-x) < .099)
            c = c*(1-.70*np.clip(line, 0, 1)-.08*key*(Y > 0))[..., None]
            relief += key*Y*.03
            lamp = np.hypot(X-x, Y+.15) < .008
            c = np.where(lamp[..., None], np.array((.05, .45, .16)), c)
        return c, relief
    return fitting(paint, (.52, .52, .035), .36, .60, .22, 52)


def junction():
    pipe = (abs(X) < .034)*(Y < -.10)
    clip = (abs(X) < .062)*(abs(Y+.40) < .022)

    def paint(c):
        edge = (abs(np.maximum(abs(X), abs(Y))-.135) < .004)
        bolts = sum(np.hypot(X-sx*.115, Y-sy*.115) < .012 for sx in (-1, 1) for sy in (-1, 1))
        return c*(1-.5*edge-.6*np.clip(bolts, 0, 1))[..., None], np.zeros((N, N))
    m = fitting(paint, (.31, .31, .02), .5, .42, .5, 53)
    round_ = np.sqrt(np.clip(1-(X/.034)**2, 0, 1))
    tube = np.ones((N, N, 3))*(.30+.22*round_)[..., None]
    side = np.exp(-np.maximum(abs(X-.008)-.034, 0)/.016)*(Y < -.12)*.5
    m.mask = np.maximum(m.mask, np.maximum(np.maximum(pipe, clip), side))
    body = (np.maximum(abs(X), abs(Y)) < .152)
    m.colour = np.where((pipe & ~body)[..., None], tube, np.where((clip & ~body)[..., None], .36, m.colour))
    m.nx = np.where(pipe & ~body, X/.034*.8, m.nx)
    return m


def stencil():
    def paint(d, n):
        d.polygon([(.20*n, .30*n), (.42*n, .30*n), (.42*n, .18*n), (.62*n, .38*n), (.42*n, .58*n), (.42*n, .46*n), (.20*n, .46*n)], fill=255)
        for k, pts in enumerate((((0, 0), (1, 0), (1, 1), (0, 1), (0, 0)), ((0, 0), (1, 0), (1, .5), (0, .5), (0, 1), (1, 1)))):
            d.line([((.66+k*.12+x*.08)*n, (.28+y*.20)*n) for x, y in pts], 255, 22)
        for x in (.31, .70, .82):                       # the bridges of the plate
            d.rectangle([x*n-5, .1*n, x*n+5, .9*n], fill=0)
    m = drawn(paint, 1.5)
    return Mark((.045, .045, .05), m*np.clip(.86+.30*cloud(35, 54), .1, 1)*.80, .7)


def tape():
    r = np.random.default_rng(55)
    c, m = np.ones((N, N, 3))*.5, np.zeros((N, N))
    for k in range(6):
        x, y, a = r.uniform(-.28, .28), r.uniform(-.28, .28), r.normal(.5*(k % 2), .5)
        u, v = (X-x)*math.cos(a)+(Y-y)*math.sin(a), -(X-x)*math.sin(a)+(Y-y)*math.cos(a)
        p = (1-ramp(abs(u)+.004*cloud(40, 56), .050, .054))*(1-ramp(abs(v), .016, .018))
        c = np.where(p[..., None] > .02, np.array((.56, .50, .34) if k % 2 else (.60, .60, .57)), c)
        m = np.maximum(m, p*.9)
    holes = drawn(lambda d, n: [d.ellipse([x-4, y-4, x+4, y+4], fill=255) for x, y in zip(r.uniform(.15, .85, 12)*n, r.uniform(.15, .85, 12)*n)])
    c = np.where(holes[..., None] > .1, .04, c)
    return Mark(c, np.maximum(m, holes), .7, m*.0002-holes*.002, 1.)


def smudges():
    def paint(d, n):
        r = np.random.default_rng(57)
        for _ in range(7):
            x, y, a = r.normal(.5, .15)*n, r.normal(.5, .13)*n, r.normal(-1.5, .3)
            d.ellipse([x-30, y-24, x+30, y+36], fill=120)
            for f in range(4):
                b = a+(f-1.5)*.20
                d.line([(x+(f-1.5)*15, y-14), (x+(f-1.5)*15+math.cos(b)*66, y-14+math.sin(b)*66)], 140, 13)
    return Mark((.12, .10, .08), drawn(paint, 5)*np.clip(.55+.5*cloud(30, 58), 0, 1)*.38, .45)


# In this order the shader takes from one to another: inside, on roofs, in the street, at the works; then what is fitted.
FLOORS = (scuffs, steps_, spots, dragged, dried, sand, lambda: crack(60, (-.42, -.30), .55), mortar, oil, rings, splash, spall, tyres, survey, lid, drain)
WALLS = (smudges, tape, scuffs, filler, bloom, peeled, lambda: crack(63, (-.38, -.42), 1.0), lambda: runs((.045, .043, .040), 30, .50), lambda: runs((.20, .070, .022), 31, .85, True),
         torn, stickers, stencil, socket, vent, switch, junction)


def sheet(name, makers):
    a = {k: np.zeros((SIZE, SIZE, 3), 'f4') for k in 'cnh'}
    for i, make in enumerate(makers):
        m, at = make(), (slice(i//4*N, i//4*N+N), slice(i % 4*N, i % 4*N+N))
        a['c'][at] = display(m.colour)
        a['n'][at] = np.dstack([m.nx*.5+.5, m.ny*.5+.5, m.mask])
        a['h'][at] = np.dstack([np.ones((N, N)), m.rough, np.zeros((N, N))])
    for k, v in a.items():
        im = Image.fromarray((np.clip(v, 0, 1)*255+.5).astype('u1'))
        (im.resize((SIZE//2, SIZE//2), Image.BOX) if k == 'h' else im).save(OUT/f'{name}_{k}.jpg', quality=90, subsampling=0, optimize=True)
    return dict(name=name, source='tools/haneul/marks.py', units=UNIT, mean=[.36]*3, rough=.7)


if __name__ == '__main__':
    data = json.loads((OUT/'layers.json').read_text())
    for name, makers in (('marks_floor', FLOORS), ('marks_wall', WALLS)):
        layer = sheet(name, makers)
        data['layers'] = [l for l in data['layers'] if l['name'] != name]+[layer]
        print(name)
    (OUT/'layers.json').write_text(json.dumps(data, indent=1)+'\n')
