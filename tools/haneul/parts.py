"""Pieces that real things are made of, for the props: folded sheet, slats, fans,
guards, sections of steel, cables with their glands, hinges, cushions, cloth.

Each takes the Prop first. Metres; `rot` is the frame of the piece: x to the
right, y up, z towards who looks at it.
"""
import math
from mathutils.geometry import tessellate_polygon
from kit import IDENT, X, Y, Z, Vector, facing, turn

DARK, GALV, RUBBER = '202427', 'b9bfc3', '1d1f21'
TAU = 2*math.pi


# ------------------------------------------------------------------ outlines --
def rr(w, h, r=.02, n=4):
    """A rectangle with round corners."""
    if r <= 0:
        return [(-w/2, -h/2), (w/2, -h/2), (w/2, h/2), (-w/2, h/2)]
    r = min(r, w*.499, h*.499)
    return [(sx*(w/2-r)+math.cos(a+k*math.pi/2/n)*r, sy*(h/2-r)+math.sin(a+k*math.pi/2/n)*r)
            for sx, sy, a in ((1, 1, 0), (-1, 1, math.pi/2), (-1, -1, math.pi), (1, -1, math.pi*1.5)) for k in range(n+1)]


def disc(x, y, r, n):
    return [(x+math.cos(i*TAU/n)*r, y+math.sin(i*TAU/n)*r) for i in range(n)]


def steps(p, a, b=None, c=1):
    return (a, b or max(1, a//2), c)[p.detail]


def rbox(p, at, size, mat, tint='ffffff', r=.02, bevel=.002, rot=IDENT, axis='y', glow=0):
    """A box of folded sheet or of moulded plastic: round along one axis, and a fine edge at both ends."""
    spin, (w, h, l) = {'y': (turn(x=-90), (size[0], size[2], size[1])), 'x': (turn(y=90), (size[2], size[1], size[0])),
                       'z': (IDENT, size)}[axis]
    p.outline(rr(w, h, r if p.detail < 2 else 0, steps(p, 4, 2)), l, at, rot @ spin, mat, tint, bevel, glow)


def panel(p, at, size, thick, mat, tint='ffffff', holes=(), rot=IDENT, r=0, bevel=0, outer=None, glow=0):
    """Sheet with real holes: (x, y, radius) or (x, y, w, h[, r])."""
    loops = [outer or rr(size[0], size[1], r, steps(p, 4, 2))]
    for h in holes:
        if len(h) == 3:
            loops.append(disc(h[0], h[1], h[2], p.around(h[2])))
        else:
            loops.append([(h[0]+x, h[1]+y) for x, y in rr(h[2], h[3], h[4] if len(h) > 4 else 0, steps(p, 3, 1))])
    flat = [q for l in loops for q in l]
    tris, n, at = tessellate_polygon([[Vector((x, y, 0)) for x, y in l] for l in loops]), len(flat), Vector(at)
    v = [at+rot @ Vector((x, y, z)) for z in (thick/2, -thick/2) for x, y in flat]
    f = [tuple(t) for t in tris]+[tuple(n+i for i in reversed(t)) for t in tris]
    k = 0
    for l in loops:
        m = len(l)
        f += [(k+i, k+(i+1) % m, n+k+(i+1) % m, n+k+i) for i in range(m)]
        k += m
    p.shape(v, f, mat, tint, bevel, glow, rot, at)


def surface(p, fn, nu, nv, mat, tint='ffffff', thick=0., around=False, soft='all', glow=0, fine=False):
    """fn(u, v) from 0 to 1 gives a point. With a thickness it is closed behind."""
    pts = [[Vector(fn(i/nu, j/nv)) for j in range(nv+1)] for i in range(nu if around else nu+1)]
    m, w = len(pts), nv+1
    at = lambda i, j: (i % m)*w+j
    v = [q for row in pts for q in row]
    f = [(at(i, j), at(i+1, j), at(i+1, j+1), at(i, j+1)) for i in range(nu) for j in range(nv)]
    if thick:
        def normal(i, j):
            a = pts[(i+1) % m if around else min(i+1, m-1)][j]-pts[(i-1) % m if around else max(i-1, 0)][j]
            b = pts[i][min(j+1, nv)]-pts[i][max(j-1, 0)]
            n = a.cross(b)
            return n.normalized() if n.length > 1e-9 else Vector((0, 0, 0))
        k = len(v)
        v += [pts[i][j]-normal(i, j)*thick for i in range(m) for j in range(w)]
        f += [tuple(k+q for q in reversed(face)) for face in f]
        for i in range(nu):
            f += [(at(i, 0), k+at(i, 0), k+at(i+1, 0), at(i+1, 0)), (at(i+1, nv), k+at(i+1, nv), k+at(i, nv), at(i, nv))]
        if not around:
            for j in range(nv):
                f += [(at(0, j+1), k+at(0, j+1), k+at(0, j), at(0, j)), (at(nu, j), k+at(nu, j), k+at(nu, j+1), at(nu, j+1))]
    was, p.fine = p.fine, p.fine or fine
    p.shape(v, f, mat, tint, 0, glow, soft=soft)
    p.fine = was


# --------------------------------------------------------------- steel and co --
PROFILES = {
    'L': lambda w, h, t: [(-w/2, -h/2), (w/2, -h/2), (w/2, -h/2+t), (-w/2+t, -h/2+t), (-w/2+t, h/2), (-w/2, h/2)],
    'C': lambda w, h, t: [(-w/2, -h/2), (w/2, -h/2), (w/2, -h/2+t), (-w/2+t, -h/2+t), (-w/2+t, h/2-t), (w/2, h/2-t), (w/2, h/2), (-w/2, h/2)],
    'U': lambda w, h, t: [(-w/2, -h/2), (w/2, -h/2), (w/2, h/2), (w/2-t, h/2), (w/2-t, -h/2+t), (-w/2+t, -h/2+t), (-w/2+t, h/2), (-w/2, h/2)],
    'I': lambda w, h, t: [(-w/2, -h/2), (w/2, -h/2), (w/2, -h/2+t), (t/2, -h/2+t), (t/2, h/2-t), (w/2, h/2-t), (w/2, h/2), (-w/2, h/2), (-w/2, h/2-t), (-t/2, h/2-t), (-t/2, -h/2+t), (-w/2, -h/2+t)],
    'T': lambda w, h, t: [(-t/2, -h/2), (t/2, -h/2), (t/2, h/2-t), (w/2, h/2-t), (w/2, h/2), (-w/2, h/2), (-w/2, h/2-t), (-t/2, h/2-t)],
    # A channel for clamps: with its lips turned in, open upwards.
    'strut': lambda w, h, t: [(-w/2, -h/2), (w/2, -h/2), (w/2, h/2), (w*.24, h/2), (w*.24, h/2-t*2.4), (w*.24+t, h/2-t*2.4), (w*.24+t, h/2-t), (w/2-t, h/2-t), (w/2-t, -h/2+t),
                              (-w/2+t, -h/2+t), (-w/2+t, h/2-t), (-w*.24-t, h/2-t), (-w*.24-t, h/2-t*2.4), (-w*.24, h/2-t*2.4), (-w*.24, h/2), (-w/2, h/2)],
    'box': lambda w, h, t: rr(w, h, t*1.5, 2),
}


def along(a, b, up=Y):
    """A frame with z from a to b and y as near `up` as it goes."""
    z = (Vector(b)-Vector(a)).normalized()
    up = Vector(up)
    x = (up if abs(z.dot(up)) < .98 else Z if abs(z.z) < .9 else X).cross(z).normalized()
    m = turn()
    m.col[0], m.col[1], m.col[2] = x, z.cross(x), z
    return m


def section(p, a, b, kind, w, h, t, mat, tint='ffffff', up=Y, roll=0, bevel=.0012):
    a, b = Vector(a), Vector(b)
    if p.detail == 2:
        kind = 'box' if kind in ('box', 'strut', 'C', 'U') else kind
        t = 0 if kind == 'box' else t
    p.outline(PROFILES[kind](w, h, t), (b-a).length, (a+b)/2, along(a, b, up) @ turn(z=roll), mat, tint, bevel if p.detail == 0 else 0)


def tube(p, points, r, mat, tint='ffffff', bend=None):
    p.pipe(points, r, mat, tint, 12, bend)


# ------------------------------------------------------------- slats and wires --
def louvre(p, at, size, count, mat, tint, rot=IDENT, tilt=38, depth=.03, frame=.022, back=DARK, thin=.0016, drop=1.25):
    """Slats in their frame: each is a blade with its drip edge; the dark is behind, set back."""
    at, (w, h) = Vector(at), size
    count = steps(p, count, count//2, max(2, count//4))
    if back:
        p.box(at-rot @ Vector((0, 0, depth*.95)), (w, h, .004), 'plastic', back, 0, rot)
    step = h/count
    blade = step*drop
    for i in range(count):
        q = at+rot @ Vector((0, -h/2+(i+.5)*step, 0))
        if p.detail == 0:
            c, s = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))
            y0, z0 = blade/2*c, -blade/2*s
            prof = [(z0, y0), (-z0, -y0), (-z0, -y0-thin*2.6), (-z0-thin, -y0-thin*2.6), (-z0-thin, -y0-thin*.2), (z0-thin, y0-thin*.2)]
            p.outline([(-z, y) for z, y in prof], w, q, rot @ turn(y=90), mat, tint, 0)
        else:
            p.box(q, (w, blade, thin*1.5), mat, tint, 0, rot @ turn(x=-tilt))
    if frame:
        for s in (-1, 1):
            p.box(at+rot @ Vector((s*(w+frame)/2, 0, 0)), (frame, h+2*frame, depth), mat, tint, .002, rot)
            p.box(at+rot @ Vector((0, s*(h+frame)/2, 0)), (w, frame, depth), mat, tint, .002, rot)


def grille(p, at, size, rot, nx, ny, r=.002, mat='lacquer', tint='2b2f32', frame=.004, dome=0.):
    """Rods crossed: nx upright, ny across, in a rim of thicker rod."""
    at, (w, h), was = Vector(at), size, p.fine
    p.fine = True
    q = lambda x, y, z=0: at+rot @ Vector((x, y, z))
    for i in range(steps(p, nx, nx//2, 0)):
        x = -w/2+(i+.5)*w/steps(p, nx, nx//2, 1)
        p.pipe([q(x, -h/2), q(x, -h/2+dome*1.2+.001, dome), q(x, h/2-dome*1.2-.001, dome), q(x, h/2)] if dome else [q(x, -h/2), q(x, h/2)], r, mat, tint, caps=False)
    for i in range(steps(p, ny, ny//2, 0)):
        y = -h/2+(i+.5)*h/steps(p, ny, ny//2, 1)
        p.pipe([q(-w/2, y, r*1.8), q(-w/2+dome*1.2+.001, y, dome+r*1.8), q(w/2-dome*1.2-.001, y, dome+r*1.8), q(w/2, y, r*1.8)] if dome else [q(-w/2, y, r*1.8), q(w/2, y, r*1.8)], r, mat, tint, caps=False)
    if frame:
        p.pipe([q(-w/2, 0), q(-w/2, h/2), q(w/2, h/2), q(w/2, -h/2), q(-w/2, -h/2), q(-w/2, 0)], frame, mat, tint, bend=.02, caps=False)
    p.fine = was


def fan(p, at, axis, r, blades=5, mat='plastic', tint='34393c', hub=.25, pitch=(46, 24), wide=1., sweep=.35, seed=0., thick=.003):
    """The wheel alone: a hub with its cap and blades that twist, curve and sweep. The air comes out along the axis."""
    at, axis = Vector(at), Vector(axis).normalized()
    f, h = facing(axis), r*hub
    deep = h*.9
    p.lathe(at, axis, [(-deep*.6, h*.9), (-deep*.55, h), (deep*.35, h), (deep*.50, h*.9), (deep*.58, h*.55), (deep*.60, h*.3), (deep*.52, h*.26), (deep*.52, .001)], mat, tint, caps=False)
    nu, nv = steps(p, 7, 3, 2), steps(p, 5, 2, 1)
    for i in range(blades):
        a0 = seed+i*TAU/blades

        def spot(u, v, a0=a0):
            q = h*.96+(r*.985-h*.96)*u
            chord = r*wide*(TAU/blades)*(.42+.40*u-.10*u**3)*(1-.22*max(0, u-.75)**2*16*abs(v-.5)*.5)
            tilt = math.radians(pitch[0]+(pitch[1]-pitch[0])*u)
            along_, camber = (v-.5)*chord, .07*chord*(1-(2*v-1)**2)
            a = a0+sweep*u*u+(along_*math.cos(tilt)-camber*math.sin(tilt))/q
            return at+f @ Vector((math.cos(a)*q, along_*math.sin(tilt)+camber*math.cos(tilt), math.sin(a)*q))
        surface(p, spot, nu, nv, mat, tint, thick if p.detail < 2 else 0)


def throat(p, at, axis, r, deep, mat, tint, lip=.05, flange=None):
    """The ring a fan turns in, with its bell mouth outwards."""
    prof = [(-deep, r*1.0), (-deep*.25, r), (-deep*.05, r+lip*.22), (0, r+lip*.62), (.004, r+lip), (-.006, r+lip), (-deep*.12, r+lip*.45), (-deep*.32, r+.006), (-deep, r+.006)]
    p.lathe(at, axis, prof, mat, tint, 40, closed=True)


def guard(p, at, axis, r, rings=9, spokes=4, wire=.002, dome=.02, mat='lacquer', tint='cfd2d0', centre=.18, twist=0.):
    """Rings of wire on their spokes, bulging outwards."""
    at, axis, was = Vector(at), Vector(axis).normalized(), p.fine
    f = facing(axis)
    p.fine = True
    lift = lambda t: dome*(1-t**3)
    rings = steps(p, rings, rings//2, 0)
    for k in range(rings):
        t = centre+(1-centre)*(k+1)/rings
        p.lathe(at+axis*lift(t), axis, [(wire*math.sin(i*TAU/4), r*t+wire*math.cos(i*TAU/4)) for i in range(4 if p.detail == 0 else 3)], mat, tint, steps(p, 36, 18), closed=True, exact=True)
    p.lathe(at+axis*lift(centre), axis, [(-wire, .001), (-wire, r*centre), (wire, r*centre), (wire*1.6, r*centre*.8), (wire*1.6, .001)], mat, tint, caps=False)
    for i in range(spokes if p.detail < 2 else 0):
        pts = []
        for k in range(6):
            t = centre*.8+(1.02-centre*.8)*k/5
            a = i*TAU/spokes+.4+twist*t
            pts.append(at+f @ Vector((math.cos(a)*r*t, lift(min(t, 1))-wire*1.9, math.sin(a)*r*t)))
        p.pipe(pts, wire*1.35, mat, tint, bend=-1)
    p.fine = was


# ------------------------------------------------------------ cables and pipes --
def cable(p, a, b, r=.006, sag=.05, mat='rubber', tint=RUBBER, side=(0, 0, 0), n=9):
    """It hangs between its two ends."""
    a, b, side = Vector(a), Vector(b), Vector(side)
    n = steps(p, n, n//2+1, 3)
    p.pipe([a.lerp(b, k/n)+(side-Y*sag)*(4*k/n*(1-k/n)) for k in range(n+1)], r, mat, tint, bend=-1)


def curve(p, points, r, mat, tint, n=6):
    """A hose through its points, without corners."""
    q, out = [Vector(c) for c in points], []
    q = [q[0]*2-q[1]]+q+[q[-1]*2-q[-2]]
    n = steps(p, n, n//2, 1)
    for i in range(1, len(q)-2):
        for k in range(n):
            t = k/n
            out.append(.5*((2*q[i])+(q[i+1]-q[i-1])*t+(2*q[i-1]-5*q[i]+4*q[i+1]-q[i+2])*t*t+(3*q[i]-q[i-1]-3*q[i+1]+q[i+2])*t**3))
    p.pipe(out+[q[-2]], r, mat, tint, bend=-1)


def gland(p, at, axis, r=.008, mat='plastic', tint='3a3f43'):
    """Where a cable goes into a box: its nut, its dome."""
    at, axis = Vector(at), Vector(axis).normalized()
    p.lathe(at, axis, [(0, r*2.3), (r*1.1, r*2.3), (r*1.3, r*2.1)], mat, tint, 6, exact=True)
    p.lathe(at+axis*r*1.2, axis, [(0, r*1.95), (r*1.6, r*1.9), (r*2.5, r*1.35), (r*2.6, r*1.02)], mat, tint, caps=False)


def flange(p, at, axis, r, mat='steel', tint='9aa0a4', bolts=8, thick=.016):
    at, axis = Vector(at), Vector(axis).normalized()
    f = facing(axis)
    for s in (-1, 1):
        p.lathe(at+axis*s*thick*.58, axis, [(-thick/2, r*1.62), (thick/2, r*1.62)], mat, tint, bevel=.0015)
    for i in range(bolts):
        a = i*TAU/bolts
        q = at+f @ Vector((math.cos(a)*r*1.36, 0, math.sin(a)*r*1.36))
        for s in (-1, 1):
            p.bolts([q+axis*s*(thick*1.1+.003)], axis*s, min(.011, r*.13), 'galvanised', 'a9aeb2')


def saddle(p, at, axis, r, up=Y, foot=.02, mat='galvanised', tint=GALV):
    """A strap over a pipe, screwed down at both sides. `up`: away from what holds it."""
    at, axis, up = Vector(at), Vector(axis).normalized(), Vector(up).normalized()
    side = up.cross(axis).normalized()
    n, t, w = steps(p, 9, 5, 3), .002, .022
    pts = [at-side*(r+foot)-up*(r-.001), at-side*(r+t)-up*(r-.001)]+[at+(-side*math.cos(math.pi*k/n)+up*math.sin(math.pi*k/n))*(r+t) for k in range(n+1)]+[at+side*(r+t)-up*(r-.001), at+side*(r+foot)-up*(r-.001)]
    surface(p, lambda u, v: pts[round(u*(len(pts)-1))]+axis*(v-.5)*w, len(pts)-1, 1, mat, tint, .0018, soft=None)
    for s in (-1, 1):
        p.bolts([at+side*s*(r+foot*.62)-up*(r-.003)], up, .0045)


def insulated(p, points, r, mat='foil', tint='c9cdd0', band=None, every=.5):
    """A pipe in its jacket, with straps."""
    p.pipe(points, r, mat, tint, bend=r*2.4)
    pts = [Vector(q) for q in points]
    for a, b in zip(pts, pts[1:]):
        l, d = (b-a).length, (b-a).normalized()
        n = int((l-r*4)/every)
        for k in range(n+1 if l > r*5 else 0):
            q = a+d*(l/2+(k-n/2)*every)
            p.lathe(q, d, [(-.008, r*1.0), (-.008, r+.0025), (.008, r+.0025), (.008, r*1.0)], 'galvanised', band or GALV, caps=False)


# ---------------------------------------------------------------- small fittings --
def hinge(p, at, axis=Y, l=.07, r=.006, mat='galvanised', tint='9ba1a5'):
    at, axis = Vector(at), Vector(axis).normalized()
    for k in range(3):
        p.cyl(at+axis*(k-1)*l/3, axis, r, l/3-.001, mat, tint, bevel=.0008)
    p.cyl(at, axis, r*.6, l+.006, mat, tint, bevel=0)


def handle(p, at, rot=IDENT, l=.13, out=.035, r=.005, mat='steel', tint='b9bec2'):
    """A bent rod on two feet, upright in `rot`."""
    at = Vector(at)
    q = lambda y, z: at+rot @ Vector((0, y, z))
    p.pipe([q(-l/2, 0), q(-l/2, out), q(l/2, out), q(l/2, 0)], r, mat, tint, bend=out*.6)
    for s in (-1, 1):
        p.cyl(q(s*l/2, .0015), rot @ Z, r*1.9, .003, mat, tint, bevel=.0008)


def lock(p, at, rot=IDENT, r=.013, mat='chrome', tint='b4b9bc'):
    """A quarter turn: its cup, its slot."""
    at, n = Vector(at), rot @ Z
    p.lathe(at, n, [(0, r*1.25), (.003, r*1.25), (.0045, r*1.05), (.003, r*.95), (.003, .0005)], mat, tint, caps=False)
    p.box(at+n*.0036, (r*1.5, r*.32, .002), 'plastic', '1a1c1e', 0, rot @ turn(z=25))


def swing(p, at, rot=IDENT, l=.12, mat='plastic', tint='2a2e31'):
    """The handle of an electrical cabinet: its long plate, its lever, its keyhole."""
    at = Vector(at)
    p.outline(rr(.034, l*1.45, .014, 3), .008, at+rot @ Vector((0, 0, .004)), rot, mat, tint, .0015)
    p.outline(rr(.022, l*.92, .009, 3), .012, at+rot @ Vector((0, -l*.12, .015)), rot @ turn(x=-3), mat, tint, .003)
    p.cyl(at+rot @ Vector((0, l*.52, .010)), rot @ Z, .009, .006, 'chrome', 'b4b9bc', bevel=.001)


def caster(p, at, r=.05, yaw=0, tint='34383b'):
    """A wheel under its fork; `at` is the plate."""
    at, t = Vector(at), turn(y=yaw)
    q = lambda x, y, z: at+t @ Vector((x, y, z))
    p.box(q(0, -.003, 0), (r*1.5, .006, r*1.3), 'galvanised', GALV, .001, t)
    p.cyl(q(0, -.014, 0), Y, r*.5, .016, 'galvanised', GALV, bevel=.002)
    c = q(-r*.45, -r*1.05-.026, 0)
    for s in (-1, 1):
        p.outline([(-r*.75, -r*1.12), (-r*.2, -r*1.12), (r*.42, 0), (-r*.62, 0)], .003, q(0, -.022, s*r*.36), t, 'galvanised', GALV, .0006)
    ax = t @ Z
    p.lathe(c, ax, [(-r*.26, r*.72), (-r*.26, r*.94), (-r*.18, r), (r*.18, r), (r*.26, r*.94), (r*.26, r*.72)], 'rubber', tint)
    p.lathe(c, ax, [(-r*.2, r*.18), (-r*.2, r*.72), (r*.2, r*.72), (r*.2, r*.18)], 'plastic', '8b9093')
    p.cyl(c, ax, r*.12, r*.86, 'galvanised', '8d9396')
    p.floor = min(getattr(p, 'floor', 0), c.y-r)


def foot(p, at, h=.03, r=.022):
    """A levelling foot: pad, stem and nut. `at` is on the ground."""
    at = Vector(at)
    p.lathe(at, Y, [(0, r), (.006, r), (.012, r*.55), (.014, r*.3)], 'rubber', RUBBER)
    p.cyl(at+Y*(.012+h)/2, Y, r*.26, h, 'galvanised', GALV, bevel=0)
    p.lathe(at+Y*(h-.008), Y, [(0, r*.52), (.007, r*.52)], 'galvanised', GALV, 6, exact=True)


def plate(p, at, size, rot, name, back='c9ccca', rivets=True, mat='aluminium'):
    """A label on its metal, riveted."""
    at = Vector(at)
    p.outline(rr(size[0]+.006, size[1]+.006, .003, 2), .001, at+rot @ Vector((0, 0, .0005)), rot, mat, back, 0)
    p.picture(name, at+rot @ Vector((0, 0, .0013)), size, rot)
    if rivets and p.detail == 0:
        for x in (-1, 1):
            for y in (-1, 1):
                p.lathe(at+rot @ Vector((x*(size[0]/2-.004), y*(size[1]/2-.004), .001)), rot @ Z, [(0, .0024), (.001, .002), (.0014, .001)], 'aluminium', 'd4d7da', 8)


def screws(p, spots, axis, r=.0045, tint='a7acaf'):
    """Pan heads with their cross, for what is looked at closely."""
    if p.detail:
        return
    n = Vector(axis).normalized()
    for q in spots:
        p.lathe(Vector(q), n, [(0, r), (r*.35, r*.95), (r*.62, r*.62), (r*.62, .0004)], 'galvanised', tint, 10, caps=False)
        p.screw(q, axis, r)


# ------------------------------------------------------------------ soft things --
def cushion(p, at, size, rot=IDENT, mat='fabric', tint='8a8f8c', puff=.42, n=8, welt=None, sag=0.):
    """Stuffed: flat where it is wide, full at its middle, thin at its corners. `welt`: colour of the piping."""
    at, half = Vector(at), Vector(size)/2
    n = steps(p, n, n//2, 2)
    verts, faces, index = [], [], {}

    def spot(q):
        k = tuple(round(c, 5) for c in q)
        if k not in index:
            x, y, z = q
            s = Vector((x*math.sqrt(max(0, 1-y*y/2-z*z/2+y*y*z*z/3)), y*math.sqrt(max(0, 1-z*z/2-x*x/2+z*z*x*x/3)), z*math.sqrt(max(0, 1-x*x/2-y*y/2+x*x*y*y/3))))
            c = Vector(q).lerp(s, puff)
            c.y -= sag*(1-x*x)*(1-z*z)*(1 if y > 0 else 0)
            index[k] = len(verts)
            verts.append(at+rot @ Vector((c.x*half.x, c.y*half.y, c.z*half.z)))
        return index[k]
    for axis in range(3):
        for s in (-1, 1):
            for i in range(n):
                for j in range(n):
                    face = []
                    for a, b in ((i, j), (i+1, j), (i+1, j+1), (i, j+1)):
                        q = [0, 0, 0]
                        # Closer to the edges, where it bends.
                        q[axis], q[(axis+1) % 3], q[(axis+2) % 3] = s, math.sin((a/n-.5)*math.pi), math.sin((b/n-.5)*math.pi)
                        face.append(spot(q))
                    faces.append(face)
    p.shape(verts, faces, mat, tint, frame=rot, at=at, soft='all')
    if welt and p.detail < 2:
        r = min(half)*.045
        ring = []
        m = steps(p, 7, 3)
        for k, (sx, sz) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
            for i in range(m):
                t = math.sin((i/m-.5)*math.pi)
                x, z = ((-t, 1), (-1, -t), (t, -1), (1, t))[k]
                s = Vector((x*math.sqrt(1-z*z/2), 0, z*math.sqrt(1-x*x/2)))
                c = Vector((x, 0, z)).lerp(s, puff)
                ring.append(at+rot @ Vector((c.x*half.x*1.004, 0, c.z*half.z*1.004)))
        p.pipe(ring+[ring[0]], r, mat, welt, bend=r, caps=False)


def book(p, at, size, rot=IDENT, tint='7b2d26', page='e6dfcd'):
    """w: thickness, h: height, d: depth; the spine looks along z."""
    at, (w, h, d) = Vector(at), size
    q = lambda x, y, z: at+rot @ Vector((x, y, z))
    if p.detail == 2:
        return p.box(at, size, 'paper', tint, 0, rot)
    for s in (-1, 1):
        p.box(q(s*(w/2-.0012), 0, 0), (.0024, h, d), 'paper', tint, 0, rot)
    p.outline([(-w/2, -.002), (w/2, -.002), (w/2, .001), (w*.25, .004), (-w*.25, .004), (-w/2, .001)], h, q(0, 0, d/2), rot @ turn(x=-90), 'paper', tint, 0)
    p.box(q(0, 0, -.004), (w-.005, h-.008, d-.006), 'paper', page, 0, rot)


def flow(points, n=4, closed=True):
    """A smooth outline through a few points."""
    q, out, m = [Vector((*a, 0)) for a in points], [], len(points)
    for i in range(m if closed else m-1):
        a, b, c, d = ((q[(i+k) % m] for k in (-1, 0, 1, 2)) if closed else (q[min(max(i+k, 0), m-1)] for k in (-1, 0, 1, 2)))
        for j in range(n):
            t = j/n
            v = .5*((2*b)+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3)
            out.append((v.x, v.y))
    return out+([] if closed else [tuple(points[-1])])


def slat(p, a, b, w, t, mat='oak', tint='a5876a', up=Y, r=.006):
    """A board with its edges eased, along a line; `w` across, `t` thick."""
    a, b = Vector(a), Vector(b)
    f = along(a, b, up)
    p.outline(rr(w, t, min(r, t*.45), steps(p, 3, 1)), (b-a).length, (a+b)/2, f, mat, tint, .001 if p.detail == 0 else 0)


class _Strokes:
    """What hangul draws on, to keep its strokes."""
    def __init__(self):
        self.flat, self.rings = [], []

    def rectangle(self, b, fill=0):
        self.flat.append([(b[0], b[1]), (b[2], b[1]), (b[2], b[3]), (b[0], b[3])])

    def polygon(self, points, fill=0):
        self.flat.append(points)

    def ellipse(self, b, fill=0):
        e = ((b[0]+b[2])/2, (b[1]+b[3])/2, (b[2]-b[0])/2, (b[3]-b[1])/2)
        if fill:
            self.rings.append([e, None])
        else:
            self.rings[-1][1] = e


def letters(p, text, at, size, depth, rot=IDENT, tint='f1f1ec', glow=.9, side='8d9498', w=.105, gap=.04):
    """Raised letters: the face gives light, the rim is metal. `at` is their lower left corner, on what holds them."""
    from hangul import trace
    at, x = Vector(at), 0.
    for c in text:
        if c == ' ':
            x += size/3
            continue
        d = _Strokes()
        trace(d, c, 1000., w)
        q = lambda u, v, z: at+rot @ Vector((x+u/1000*size, (1-v/1000)*size, z))
        for flat in d.flat:
            for z0, z1, mat, col, g in ((0, depth-.004, 'aluminium', side, 0), (depth-.004, depth, 'glow', tint, glow)):
                n = len(flat)
                p.shape([q(u, v, z) for z in (z0, z1) for u, v in flat], [tuple(range(n)), tuple(range(n, 2*n))]+[(i, (i+1) % n, n+(i+1) % n, n+i) for i in range(n)], mat, col, 0, g, rot, at)
        for (cx, cy, rx, ry), inner in d.rings:
            n = steps(p, 40, 20, 10)
            ring = [(math.cos(i*TAU/n), math.sin(i*TAU/n)) for i in range(n)]
            jx, jy, sx, sy = inner or (cx, cy, 0, 0)
            for z0, z1, mat, col, g in ((0, depth-.004, 'aluminium', side, 0), (depth-.004, depth, 'glow', tint, glow)):
                if inner:
                    v = [q(cx+a*rx, cy+b*ry, z) for z in (z0, z1) for a, b in ring]+[q(jx+a*sx, jy+b*sy, z) for z in (z1, z0) for a, b in ring]
                    f = [(j*n+i, j*n+(i+1) % n, (j+1) % 4*n+(i+1) % n, (j+1) % 4*n+i) for j in range(4) for i in range(n)]
                else:
                    v = [q(cx+a*rx, cy+b*ry, z) for z in (z0, z1) for a, b in ring]
                    f = [tuple(range(n)), tuple(range(n, 2*n))]+[(i, (i+1) % n, n+(i+1) % n, n+i) for i in range(n)]
                p.shape(v, f, mat, col, 0, g, rot, at, soft='all')
        x += size*(1+gap)
    return x-size*gap
