"""What grows: trees with their boughs and twigs, and house plants leaf by leaf."""
import math
from kit import REGIONS, IDENT, X, Y, Z, Vector, facing, turn, _pictures
from parts import RUBBER, TAU, cable, curve, panel, rr, steps, surface

BARK = '9a8a78'


def blade(p, base, way, up, length, region, bend=.5, fold=.18, nu=7, tint='ffffff', width=1., curl=0.):
    """A leaf from its picture: it leaves along `way`, droops by `bend`, is folded along its rib."""
    sheet, u0, v0, u1, v1 = REGIONS[region]
    way = Vector(way).normalized()
    side = way.cross(Vector(up)).normalized()
    if side.length < .5:
        side = X.copy()
    wide = length*(u1-u0)/(v1-v0)*width
    nu, nv = steps(p, nu, max(3, nu//2), 2), steps(p, 4, 2, 2)
    q, d, step = Vector(base), way.copy(), length/nu
    v, uv, n, f = [], [], [], []
    for i in range(nu+1):
        t = i/nu
        lift = side.cross(d).normalized()
        for j in range(nv+1):
            s = j/nv*2-1
            v.append(q+side*(s*wide/2*(1-.15*fold))+lift*(abs(s)*fold*wide*.5-curl*s*s*wide*t))
            uv.append((u0+(u1-u0)*(s+1)/2, v1+(v0-v1)*t))
            n.append((lift*1.-side*(s*fold*1.2)).normalized())
        down = Vector((d.x, d.y-bend/nu*1.6, d.z)).normalized()
        q, d = q+d*step, down
    w = nv+1
    for i in range(nu):
        for j in range(nv):
            a = i*w+j
            f.append((a, a+1, a+w+1, a+w))
    p.shape(v, f, _pictures['sheets'][sheet]['name'], tint, 0, -1, kind='own', uv=uv, normals=n)


def soil(p, y, r, square=None):
    """Earth heaped to the middle, with chips of bark on it."""
    n = steps(p, 9, 5, 2)
    grain = [[p.random.uniform(-1, 1) for _ in range(14)] for _ in range(48)]

    def spot(u, v):
        a = u*TAU
        k = max(abs(math.cos(a)), abs(math.sin(a))) if square else 1.
        q = r/k*v
        return (math.cos(a)*q, y+.02*(1-v*v)+grain[int(u*47)][int(v*13)]*.0035*min(1, v*4)*(v < .97), math.sin(a)*q*(square or 1.))
    surface(p, spot, steps(p, 28, 14, 8), n, 'gravel', '4a3a2c', around=True)
    spots = []
    for _ in range(steps(p, 90, 24, 0)):
        a, q = p.random.uniform(0, TAU), r*math.sqrt(p.random.random())*.93
        if square:
            q /= max(abs(math.cos(a)), abs(math.sin(a)))
        d = Vector((p.random.uniform(-1, 1), p.random.uniform(-.25, .25), p.random.uniform(-1, 1))).normalized()
        c = Y.cross(d).normalized()
        spots.append((Vector((math.cos(a)*q, y+.026*(1-(q/r)**2 if q < r else 0)+.006, math.sin(a)*q*(square or 1.)))-d*.02, d, c, .045*p.random.uniform(.6, 1.25), Y))
    if spots:
        p.leaves(spots, 'chip', 3, 'ffffff')


def monstera(p, at=(0, 0, 0), h=1.0, n=13):
    at = Vector(at)
    for i in range(n):
        a, t = i*2.4+.3, (i+.5)/n
        lean = .95-.62*t
        out = Vector((math.cos(a), 0, math.sin(a)))
        l = h*(.42+.46*t)*p.random.uniform(.9, 1.08)
        root = at+out*.02+Vector((p.random.uniform(-.02, .02), 0, p.random.uniform(-.02, .02)))
        tip = root+(out*lean+Y*(1.25-lean*.55)).normalized()*l
        mid = root.lerp(tip, .5)+Y*l*.10-out*l*.03
        curve(p, [root-Y*.02, root.lerp(mid, .5)+Y*.01, mid, tip], .0062, 'leaf', '5f7f45')
        way = (out*1.+Y*(-.10+.35*t)).normalized()
        blade(p, tip-way*.012, way, Y, h*p.random.uniform(.31, .40), f'monstera{i % 2}', .75, .20, 7, 'f4ffe8' if i % 3 else 'dff0c4')


def sword(p, at, h=.75, n=17, r=.11):
    at = Vector(at)
    for i in range(n):
        a, q = i*2.4, r*math.sqrt((i+.5)/n)
        out = Vector((math.cos(a), 0, math.sin(a)))
        way = (Y+out*(.05+.22*q/r)+Vector((p.random.uniform(-.05, .05), 0, p.random.uniform(-.05, .05)))).normalized()
        yaw = a+p.random.uniform(-.6, .6)
        blade(p, at+out*q-Y*.02, way, Vector((math.cos(yaw), 0, math.sin(yaw))), h*(1-.38*q/r)*p.random.uniform(.8, 1.08), f'sword{i % 2}', .05, .34, 6, 'eef6cf', 1.15)


def lyrata(p, at, h=1.25, n=26):
    """A small fig on its stem."""
    at = Vector(at)
    top = at+Vector((.05, h*.80, -.03))
    stem = [at-Y*.03, at+Vector((.03, h*.28, .02)), at+Vector((-.01, h*.55, .01)), top]
    curve(p, stem, .013, 'bark', '8b7460')
    for i in range(n):
        t = .30+.70*(i+.5)/n
        a = i*2.4
        c = stem[1].lerp(stem[2], (t-.28)/.27) if t < .55 else stem[2].lerp(top, min(1, (t-.55)/.42))
        out = Vector((math.cos(a), 0, math.sin(a)))
        way = (out+Y*(.10+1.1*max(0, t-.6)*2)).normalized()
        blade(p, c, way, Y, h*p.random.uniform(.24, .31)*(1.08-.35*t), 'lyrata0', .9, .16, 6, 'fbffe6' if t > .85 else 'e2f0d0')


def areca(p, at, h=1.5, n=15):
    at = Vector(at)
    for i in range(n):
        a, t = i*2.4, (i+.5)/n
        out = Vector((math.cos(a), 0, math.sin(a)))
        way = (Y+out*(.62-.42*t)).normalized()
        root = at+out*.05*(1-t)
        l = h*(.72+.28*t)
        cut = root+way*l*.28
        curve(p, [root-Y*.02, root.lerp(cut, .5), cut], .007, 'leaf', '9aa65a')
        blade(p, cut, way, out.cross(Y).cross(way), l*.78, f'frond{i % 2}', 1.15, .22, 8, 'f4ffd8')


def bush(p, at, r, h, n, region='rubber0', size=.16):
    at = Vector(at)
    for i in range(n):
        a, t = i*2.4, (i+.5)/n
        out = Vector((math.cos(a), 0, math.sin(a)))
        c = at+out*r*.55*p.random.uniform(.3, 1)*(1-.5*t)+Y*h*t*.8
        blade(p, c, (out+Y*(.25+.9*t)).normalized(), Y, size*p.random.uniform(.8, 1.2), region, .7, .2, 5, 'eaf6d2')


# --------------------------------------------------------------------- trees --
def limb(p, points, r, thin):
    p.pipe(points, r, 'bark', BARK, 12, r*5, thin=thin)


def tree(p, h, spread, trunk, first, boughs, leaves, leaf, name, count, tint, flat=.8):
    """Trunk with its flare, boughs, branches and twigs; the leaves go on the twigs."""
    rng, lod = p.random, p.detail
    wob = lambda k: Vector((rng.uniform(-k, k), rng.uniform(-k, k)*.4, rng.uniform(-k, k)))
    line = [Vector((0, 0, 0)), Vector((.01, h*.12, 0))+wob(.02), Vector((0, h*.3, 0))+wob(h*.012), Vector((0, h*.5, 0))+wob(h*.02), Vector((0, h*.7, 0))+wob(h*.03), Vector((0, h*.92, 0))+wob(h*.03)]
    n = steps(p, 24, 12, 7)
    lobes = [rng.uniform(0, TAU) for _ in range(3)]

    def bole(u, v):
        a, y = u*TAU, v*line[2].y
        c = line[0].lerp(line[1], y/line[1].y) if y < line[1].y else line[1].lerp(line[2], (y-line[1].y)/(line[2].y-line[1].y))
        flare = math.exp(-y/(trunk*1.6))
        q = trunk*(1-.16*v)*(1+flare*(.45+.35*math.cos(a*3+lobes[0])+.15*math.cos(a*5+lobes[1]))+.05*math.cos(a*2+y*3)+.03*math.cos(a*7+y*9))
        return c+Vector((math.cos(a)*q, -.03*(v == 0), math.sin(a)*q))
    surface(p, bole, n, steps(p, 14, 7, 3), 'bark', BARK, around=True, fine=True)
    limb(p, line[2:], trunk*.84, .22)
    middle, twigs = Vector((0, (first*h+h)/2, 0)), []
    half = (h-first*h)/2

    def within(q):
        d = q-middle
        return (d.x/spread)**2+(d.z/spread)**2+(d.y/half)**2
    for i in range(boughs):
        t = (i+.5)/boughs
        a = i*2.4+rng.uniform(-.25, .25)
        y = h*(first+.02)+(h*.90-h*(first+.02))*t
        k = min(4, int(y/h/.2))
        root = Vector((0, y, 0))
        for u, v in zip(line, line[1:]):
            if u.y <= y <= v.y:
                root = u.lerp(v, (y-u.y)/(v.y-u.y))
        out = Vector((math.cos(a), 0, math.sin(a)))
        reach = spread*math.sqrt(max(.12, 1-((y+h*.08-middle.y)/half)**2))*rng.uniform(.82, 1.0)
        rise = .50+.75*t
        pts = [root, root+out*reach*.33+Y*reach*rise*.22+wob(.05*reach), root+out*reach*.68+Y*reach*rise*.42+wob(.07*reach), root+out*reach*.93+Y*reach*rise*.52+wob(.05*reach)]
        r = trunk*(.42-.22*t)
        limb(p, pts, r, .25)
        for j in range(8):
            s = .22+.76*j/8
            c = pts[1].lerp(pts[2], (s-.33)/.35) if s < .68 else pts[2].lerp(pts[3], (s-.68)/.3)
            if s < .33:
                c = pts[0].lerp(pts[1], s/.33)
            m = 1 if j % 2 else -1
            side = out.cross(Y)*m
            way = (side*rng.uniform(.6, 1.)+out*rng.uniform(.35, .8)+Y*rng.uniform(.05, .8)).normalized()
            l = reach*rng.uniform(.30, .48)*(1.15-.55*s)
            e = c+way*l
            if within(e) > 1.15:
                e = c+way*l*.6
            mid = c.lerp(e, .5)+wob(.06*l)+Y*l*.05
            if lod < 2:
                p.pipe([c, mid, e], r*.34, 'bark', BARK, 7, bend=-1, thin=.35)
            twigs += [(c.lerp(mid, .6), (way+Y*.5+wob(.5)).normalized()), (mid, (way-side*.7+wob(.4)).normalized()), (mid, (way+side*.5+wob(.4)).normalized()), (e, way), (e, (way+wob(.8)).normalized())]
        twigs += [(pts[3], (out+wob(.5)).normalized()), (pts[3], (out+Y*.6+wob(.5)).normalized())]
    twigs += [(line[5], (Y+wob(.8)).normalized()) for _ in range(4)]+[(line[4], (Y*.5+wob(1.2)).normalized()) for _ in range(4)]
    each, big = max(1, round(leaves/len(twigs)*(1, .30, .10)[lod])), (1, 1.7, 2.9)[lod]
    spots = []
    for c, way in twigs:
        l = spread*rng.uniform(.17, .27)
        end = c+way*l-Y*l*.12
        if lod == 0:
            p.pipe([c, c.lerp(end, .5)+Y*l*.05, end], .0055, 'bark', '7c7058', 5, bend=-1, thin=.4)
        cross = way.cross(Y).normalized()
        for k in range(each):
            t = (k+rng.random())/each
            q = c.lerp(end, .12+.92*t)+Y*l*.18*t*(1-t)
            m = 1 if k % 2 else -1
            d = (cross*m*rng.uniform(.5, 1.)+way*rng.uniform(.35, .9)+Y*rng.uniform(-.55, .30)+wob(.25)).normalized()
            across = d.cross(Y*flat+wob(.75)).normalized()
            # Lit partly as the round thing they all make.
            whole = ((q-middle).normalized()*.55+Y*.45+across.cross(d)*(.35 if across.cross(d).y > 0 else -.35)).normalized()
            spots.append((q, d, across, leaf*big*rng.uniform(.72, 1.15), whole))
    p.leaves(spots, name, count, tint, bend=-.10)


def stakes(p, r, h=1.35):
    """What holds a young tree: three poles, their rail, and the belt round the trunk."""
    for i in range(3):
        a = i*TAU/3+.4
        out = Vector((math.cos(a), 0, math.sin(a)))
        p.pipe([out*.62-Y*.02, out*(r+.055)+Y*(h+.10)], .032, 'boards', 'b59a72', bend=.1)
        p.cyl(out*.60+Y*.03, (out*-.36+Y).normalized(), .036, .05, 'galvanised', 'aab0b3', bevel=.002)
    for k in range(3):
        a, b = (Vector((math.cos(j*TAU/3+.4), 0, math.sin(j*TAU/3+.4)))*(r+.09)+Y*(h-.02) for j in (k, k+1))
        d = (b-a).normalized()
        p.pipe([a-d*.05, b+d*.05], .024, 'boards', 'a98f68', bend=.1)
        p.bolts([a+(a*.0+Vector((a.x, 0, a.z)).normalized()*.028)], Vector((a.x, 0, a.z)), .006)
    p.lathe((0, h-.12, 0), Y, [(0, r+.004), (0, r+.014), (.09, r+.014), (.09, r+.004)], 'weave', '6b5a42', closed=True)
    for y in (h-.10, h-.075, h-.05):
        p.ring((0, y, 0), Y, r+.017, .0035, 'boards', 'c9b48a', 24, 5)


def grate(p, size=1.2, hole=.24, tint='4a4f52'):
    """The iron at its foot, in two halves, with its slots."""
    n = steps(p, 13, 7, 0)
    for s in (-1, 1):
        w = size/2-.004
        slots = []
        for i in range(n):
            x = -w/2+.05+(i+.5)*(w-.10)/n
            for z in (-1, 1):
                a, b = hole+.05, size/2-.05
                cx = s*(w/2+.004)+x
                a = max(.04, math.sqrt(max(0, (hole+.045)**2-cx*cx)))
                if b-a > .04:
                    slots.append((x, z*(a+b)/2, .014, b-a, .0069))
        c = [(-w/2 if s > 0 else w/2, -size/2), (w/2 if s > 0 else -w/2, -size/2), (w/2 if s > 0 else -w/2, size/2), (-w/2 if s > 0 else w/2, size/2)]
        m = steps(p, 12, 6, 3)
        arc = [(-s*w/2+s*math.sin(k*math.pi/m)*hole-s*.004*0, math.cos(k*math.pi/m)*hole) for k in range(m+1)]
        panel(p, (s*(w/2+.004), .012, 0), (w, size), .024, 'lacquer', tint, slots, turn(x=-90), outer=c+arc)
    for s in (-1, 1):
        p.box((s*size/2, .010, 0), (.035, .028, size+.07), 'lacquer', tint, .003)
        p.box((0, .010, s*size/2), (size, .028, .035), 'lacquer', tint, .003)


def grass(p, at, r, h, n, tint='c8d2a8', name='blades', count=9, droop=.55):
    """Tufts that rise and fall over: each a strip of a few steps, not a card."""
    sheet = REGIONS[name+'0'][0]
    n, seg, big = (n, n//2, n//7)[p.detail], (4, 2, 1)[p.detail], (1., 1.25, 2.2)[p.detail]
    v, f, uv, nn = [], [], [], []
    for _ in range(n):
        _, u0, v0, u1, v1 = REGIONS[f'{name}{p.random.randrange(count)}']
        a, d = p.random.uniform(0, TAU), math.sqrt(p.random.random())*r
        out = Vector((math.cos(a), 0, math.sin(a)))
        l = h*p.random.uniform(.55, 1.1)*(1-.25*d/max(r, .01))
        way = (Y+out*(.10+.50*d/max(r, .01))*p.random.uniform(.5, 1.4)).normalized()
        yaw = p.random.uniform(0, TAU)
        side = Vector((math.cos(yaw), 0, math.sin(yaw))).cross(way).normalized()
        w, q, k = min(l*(u1-u0)/(v1-v0), .16)*.5*big, Vector(at)+out*d-Y*.01, len(v)
        for i in range(seg+1):
            t = i/seg
            v += [q-side*w*(.75+.5*t), q+side*w*(.75+.5*t)]
            uv += [(u0, v1+(v0-v1)*t), (u1, v1+(v0-v1)*t)]
            nn += [(Y*(.9-.3*t)+out*.5).normalized()]*2
            q = q+way*l/seg
            way = (way+(out-Y*.8)*droop/seg*t*1.1).normalized()
        f += [(k+2*i, k+2*i+1, k+2*i+3, k+2*i+2) for i in range(seg)]
    p.shape(v, f, _pictures['sheets'][sheet]['name'], tint, 0, -1, kind='own', uv=uv, normals=nn)


def shrub(p, at, r, h, stems=9, leaves=1500, leaf=.07, name='oval', count=6, tint='c0c4a0', bare=.12):
    """Stems from one root, their twigs, and the leaves on the twigs in pairs."""
    at, rng, twigs = Vector(at), p.random, []
    for i in range(stems):
        a, out = i*2.4+rng.uniform(-.3, .3), math.sqrt((i+.6)/stems)
        end = at+Vector((math.cos(a)*r*out*.82, h*(1.-.42*out*out)*rng.uniform(.86, 1.02), math.sin(a)*r*out*.82))
        root = at+Vector((math.cos(a), 0, math.sin(a)))*.035*out*r/.3
        pts = [root, root.lerp(end, .35)+Y*h*.10, root.lerp(end, .7)+Y*h*.05, end]
        if p.detail < 2:
            curve(p, pts, .0065*(h/.8)**.5, 'bark', BARK, 3)
        for k in range(7):
            t = bare+(1-bare)*(k+.5)/7
            c = pts[0].lerp(pts[-1], t)+Y*h*.09*math.sin(math.pi*t)
            b = a+k*2.3
            q = c+Vector((math.cos(b), rng.uniform(.25, .9), math.sin(b)))*r*.30*rng.uniform(.6, 1.1)
            twigs.append((c, q))
            if p.detail == 0:
                p.pipe([c, c.lerp(q, .55)+Y*.01, q], .0028, 'bark', BARK, bend=-1, caps=False)
    n, big = (leaves, leaves*2//5, leaves//9)[p.detail], (1., 1.45, 2.6)[p.detail]
    spots, mid = [], at+Y*h*.45
    for i in range(n):
        a, b = twigs[i % len(twigs)]
        t = rng.uniform(.15, 1.08)
        q, d = a.lerp(b, t), (b-a).normalized()
        out = (d*.6+Vector([rng.uniform(-1, 1) for _ in range(3)])*.8+Y*.15).normalized()
        across = out.cross((Y+d*.3).normalized())
        across = (across.normalized() if across.length > .1 else X)
        whole = ((q-mid).normalized()*.75+Y*.45+across.cross(out)*.35).normalized()
        spots.append((q, out, across, leaf*big*rng.uniform(.65, 1.15), whole))
    p.leaves(spots, name, count, tint, .12)
