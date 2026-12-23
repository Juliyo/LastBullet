"""Outdoors: seats, planters and what grows in them, lights, signs. Metres."""
import math
from kit import Prop, turn, facing, Vector, X, Y, Z

OAK, DARKSTEEL, PALE = 'a5876a', '33393c', 'c4c2ba'


def bench(p, l=1.8):
    """Slats on two castings."""
    for x in (-l/2+.22, l/2-.22):
        p.outline([(-.24, 0), (-.18, 0), (-.13, .34), (.17, .34), (.21, 0), (.27, 0), (.22, .40), (.30, .80), (.25, .80), (.16, .42), (-.24, .40)], .055, (x, 0, 0), turn(y=90), 'lacquer', DARKSTEEL, .008)
        p.box((x, .01, .22), (.09, .02, .10), 'lacquer', DARKSTEEL, .003)
        p.box((x, .01, -.23), (.09, .02, .10), 'lacquer', DARKSTEEL, .003)
    for i in range(5):
        p.box((0, .425, .20-i*.085), (l, .035, .072), 'oak', OAK, .008, along='x')
    for i in range(3):
        h = .54+i*.10
        p.box((0, h, -.215-(h-.42)*.21), (l, .078, .03), 'oak', OAK, .008, turn(x=-12), along='x')
    p.bolts([(x, .446, .20-i*.085) for x in (-l/2+.22, l/2-.22) for i in range(5)], Y, .009)


def bench_long(p):
    """Granite with a seat of oak, for the plazas."""
    p.box((0, .19, 0), (2.4, .38, .52), 'granite', '9a9a96', .015)
    p.box((0, .03, 0), (2.3, .06, .42), 'granite', '4a4c4d', 0)
    for i in range(5):
        p.box((-.35, .405, .2-i*.1), (1.6, .04, .085), 'oak', OAK, .008, along='x')


# ------------------------------------------------------------------- growing --
def tuft(p, at, r, h, n, tint='c8d2a8', name='blades', count=8):
    at, spots = Vector(at), []
    n = (n, n//3, n//8)[p.detail]
    big = (1, 1.5, 2.4)[p.detail]
    for _ in range(n):
        a, d = p.random.uniform(0, 6.283), math.sqrt(p.random.random())*r
        out = Vector((math.cos(a), 0, math.sin(a)))
        way = (Y+out*(.15+.55*d/max(r, .01))*p.random.uniform(.4, 1.3)).normalized()
        yaw = p.random.uniform(0, 6.283)
        across = Vector((math.cos(yaw), 0, math.sin(yaw))).cross(way).normalized()
        spots.append((at+out*d, way, across*big, h*p.random.uniform(.6, 1.1), (Y*.9+out*.5).normalized()))
    p.leaves(spots, name, count, tint)


def crown(p, middle, size, n, leaf, name, count, tint, hollow=.55, ends=None):
    """Leaves in a cloud, thicker outside, lit as the round thing they make."""
    middle, size = Vector(middle), Vector(size)
    n, big = (n, n//4, n//14)[p.detail], (1, 1.75, 3.0)[p.detail]
    spots = []
    lumps = ends or [Vector((0, 0, 0))]
    while len(spots) < n:
        c = p.random.choice(lumps)
        d = Vector([p.random.gauss(0, 1) for _ in range(3)]).normalized()
        r = p.random.uniform(hollow, 1.)
        q = c+Vector((d.x*size.x, d.y*size.y, d.z*size.z))*r
        way = (d*.8+Vector([p.random.uniform(-.8, .8) for _ in range(3)])-Y*.25).normalized()
        across = way.cross(Vector([p.random.uniform(-1, 1) for _ in range(3)])).normalized()
        whole = (q*.55+d*.7+Y*.25).normalized()
        spots.append((middle+q, way, across, leaf*big*p.random.uniform(.7, 1.15), whole))
    p.leaves(spots, name, count, tint)


def limb(p, a, b, r, thin, crook=.12):
    a, b = Vector(a), Vector(b)
    l, pts = (b-a).length, [a]
    for k in (1, 2):
        pts.append(a.lerp(b, k/3)+Vector([p.random.uniform(-crook, crook)*l*.5 for _ in range(3)]))
    pts.append(b)
    p.pipe(pts, r, 'bark', '9a8a78', 12, r*6, thin=thin)


def tree(p, h=6.5, spread=2.6, leaves=5200, leaf=.17, name='maple', count=4, tint='dfe8c8'):
    p.random.seed(h)
    fork = h*.36
    limb(p, (0, -.1, 0), (.08, fork, -.05), h*.022, .72, .06)
    for i in range(5 if p.detail < 2 else 0):         # the flare of its roots
        a = i*1.26+.3
        limb(p, (math.cos(a)*.34, -.06, math.sin(a)*.34), (math.cos(a)*.07, .42, math.sin(a)*.07), .06, .8, .03)
    ends = []
    for i in range(6):
        a, up = i*2*math.pi/6+p.random.uniform(-.3, .3), p.random.uniform(.55, 1.)
        e = Vector((math.cos(a)*spread*.62*(1.25-up*.5), fork+(h-fork)*up*.78, math.sin(a)*spread*.62*(1.25-up*.5)))
        limb(p, (.06, fork-.12-.1*i, -.04), e, h*.011, .4)
        ends.append(e)
        if p.detail == 0:
            for _ in range(3):
                q = e+Vector([p.random.uniform(-.9, .9), p.random.uniform(-.1, .9), p.random.uniform(-.9, .9)])*spread*.33
                limb(p, e.lerp(Vector((.06, fork, -.04)), p.random.uniform(.0, .45)), q, h*.0045, .3, .2)
    middle = Vector((0, fork+(h-fork)*.55, 0))
    lumps = [(e-middle)*.95 for e in ends]+[Vector((0, h*.18, 0)), Vector((.2, .1, .1))]
    crown(p, middle, (spread*.47, spread*.40, spread*.47), leaves, leaf, name, count, tint, .45, lumps)


def tree_old(p):
    """The one of the court."""
    tree(p, 8.4, 4.0, 9500, .20, 'maple', 4, 'd2c6b0')


def tree_young(p):
    tree(p, 5.0, 1.9, 3400, .13, 'oval', 6, 'd0c6b2')


def shrub(p, r=.55, h=.8, n=900, leaf=.10, tint='c8c0a6'):
    for i in range(7 if p.detail < 2 else 0):
        a = i*.9
        limb(p, (math.cos(a)*.05, 0, math.sin(a)*.05), (math.cos(a)*r*.6, h*.7, math.sin(a)*r*.6), .012, .4)
    crown(p, (0, h*.52, 0), (r, h*.5, r), n, leaf, 'oval', 6, tint, .5)


def shrub_low(p):
    shrub(p, .42, .48, 620, .085, 'bdb79c')


def hedge(p):
    """Clipped, 1.2 m of it."""
    n = (1500, 420, 130)[p.detail]
    big = (1, 1.7, 2.8)[p.detail]
    spots = []
    p.box((0, .28, 0), (1.12, .5, .36), 'grass', '2f3a28', 0)
    for _ in range(n):
        side = p.random.choice((X, -X, Z, -Z, Z, -Z, Y, Y))
        q = Vector((p.random.uniform(-.6, .6), p.random.uniform(.05, .62), p.random.uniform(-.22, .22)))
        q = Vector((side.x*.6 if side.x else q.x, .62 if side.y else q.y, side.z*.22 if side.z else q.z))
        way = (side+Vector([p.random.uniform(-.8, .8) for _ in range(3)])).normalized()
        across = way.cross(Vector([p.random.uniform(-1, 1) for _ in range(3)])).normalized()
        spots.append((q-side*.03, way, across, .085*big*p.random.uniform(.7, 1.1), (side+Y*.3).normalized()))
    p.leaves(spots, 'oval', 6, 'aaa88c')


def grasses(p):
    tuft(p, (0, 0, 0), .16, .85, 170, 'd6c8a0')


def meadow(p):
    """Grass and daisies, to scatter."""
    tuft(p, (0, 0, 0), .5, .22, 240, 'bfb78e')
    spots = []
    for _ in range((26, 12, 0)[p.detail]):
        a, d = p.random.uniform(0, 6.283), math.sqrt(p.random.random())*.5
        q = Vector((math.cos(a)*d, p.random.uniform(.16, .26), math.sin(a)*d))
        yaw = p.random.uniform(0, 6.283)
        flat = Vector((math.cos(yaw), .25, math.sin(yaw))).normalized()
        spots.append((q-flat*.03, flat, flat.cross(Y).normalized(), .06, Y))
    if spots:
        p.leaves(spots, 'flowers', 6, 'f4f1ea')


def monstera(p, at=(0, 0, 0), h=1.1, n=15):
    """Large leaves on long stems: what survives indoors."""
    at = Vector(at)
    spots = []
    for i in range(n if p.detail < 2 else n*2//3):
        a, lean = i*2.4, .25+.75*i/n
        tip = at+Vector((math.cos(a)*lean*h*.42, h*(.98-.45*lean), math.sin(a)*lean*h*.42))
        if p.detail < 2:
            p.pipe([at+Vector((math.cos(a)*.03, 0, math.sin(a)*.03)), at.lerp(tip, .55)+Y*h*.12, tip], .008, 'plastic', '5d7a45', 6, .2)
        out = Vector((math.cos(a), -.35, math.sin(a))).normalized()
        spots.append((tip-out*.05, out, out.cross(Y).normalized(), .34*h*p.random.uniform(.8, 1.1), (Y+out*.3).normalized()))
    p.leaves(spots, 'oval', 6, 'a2aa8c')


# ---------------------------------------------------------------- its vessels --
def soil(p, at, size):
    p.box(at, size, 'gravel', '4a3d32', 0)


def planter(p, l=2.4, w=.7, h=.5):
    """Long, of pale concrete, with a joint at each end and its drain."""
    t = .07
    for s in (-1, 1):
        p.box((0, h/2, s*(w/2-t/2)), (l, h, t), 'cast', PALE, .012)
        p.box((s*(l/2-t/2), h/2, 0), (t, h, w-2*t), 'cast', PALE, .012)
    p.box((0, .03, 0), (l-.12, .06, w-.12), 'cast', '55565a', 0)
    soil(p, (0, h-.09, 0), (l-2*t, .04, w-2*t))
    r = p.random
    for i in range(4):
        x = -l/2+(i+.5)*l/4
        tuft(p, (x+r.uniform(-.1, .1), h-.08, r.uniform(-.08, .08)), .16, r.uniform(.5, .8), 60, 'cfc49c')
    for i in range(3):
        x = -l/2+.45+i*(l-.9)/2
        crown(p, (x, h+.13, r.uniform(-.05, .05)), (.26, .2, .22), 260, .08, 'oval', 6, 'b5b39a', .4)


def planter_box(p):
    """A cube with one large plant: 1.05 x .57 x 1.05 as cover."""
    w, d, h = 1.05, .57, .62
    p.box((0, h/2+.02, 0), (w, h, d), 'oak', '857060', .01, along='x')
    for s in (-1, 1):
        p.box((s*(w/2+.002), h/2+.02, 0), (.04, h+.02, d+.02), 'lacquer', DARKSTEEL, .004)
    p.box((0, h+.035, 0), (w+.03, .03, d+.03), 'lacquer', DARKSTEEL, .004)
    soil(p, (0, h+.045, 0), (w-.1, .02, d-.1))
    for x in (-.28, .28):
        monstera(p, (x, h+.05, 0), .75, 11)
    crown(p, (0, h+.16, 0), (.42, .16, .2), 240, .08, 'oval', 6, 'a8ab8e', .3)


def planter_low(p):
    """2.1 x 1.05 x .33 with ferns: it parts a room without closing it."""
    w, d, h = 2.1, 1.05, .33
    p.box((0, h/2, 0), (w, h, d), 'terrazzo', 'dcd8ce', .02)
    soil(p, (0, h+.005, 0), (w-.16, .02, d-.16))
    for i in range(5):
        tuft(p, (-.8+i*.4, h, p.random.uniform(-.2, .2)), .2, .5, 60, 'acae8c')
    crown(p, (-.3, h+.12, .1), (.6, .16, .3), 420, .09, 'oval', 6, 'a4a88a', .3)


def pot(p):
    """A round one with its plant."""
    p.lathe((0, 0, 0), Y, [(0, .17), (.02, .19), (.40, .25), (.43, .26), (.43, .23), (.38, .22)], 'plaster', 'd8d3c8', 28, .004, caps=False)
    p.cyl((0, .37, 0), Y, .225, .02, 'gravel', '4a3d32', 20, 0)
    monstera(p, (0, .38, 0), 1.15, 16)


def pots(p):
    """What a neighbour keeps by the door."""
    for x, z, r, h, c in ((-.3, 0, .15, .26, 'a5583a'), (.08, .12, .11, .2, '7c4a34'), (.36, -.05, .17, .3, '5e6d72')):
        p.lathe((x, 0, z), Y, [(0, r*.72), (h*.86, r), (h*.86, r*1.08), (h, r*1.08), (h, r*.92), (h*.8, r*.9)], 'plaster', c, 20, .003, caps=False)
        p.cyl((x, h*.86, z), Y, r*.9, .01, 'gravel', '4a3d32', 14, 0)
    tuft(p, (-.3, .22, 0), .09, .45, 60, 'b4c492')
    crown(p, (.08, .3, .12), (.14, .13, .14), 170, .06, 'oval', 6, 'bdb79c', .3)
    crown(p, (.36, .48, -.05), (.24, .24, .24), 330, .08, 'oval', 6, '9db58a', .4)


# -------------------------------------------------------------- light and way --
def lamp_post(p):
    p.box((0, .02, 0), (.32, .04, .32), 'lacquer', DARKSTEEL, .004)
    p.bolts([(x, .045, z) for x in (-.11, .11) for z in (-.11, .11)], Y, .014)
    p.lathe((0, 0, 0), Y, [(0, .075), (.55, .075), (.6, .05), (3.9, .04)], 'lacquer', DARKSTEEL, 16)
    p.box((0, .42, .072), (.08, .22, .01), 'lacquer', '4a5256', .003)
    p.pipe([(0, 3.8, 0), (0, 4.05, 0), (.75, 4.05, 0)], .03, 'lacquer', DARKSTEEL, 10, .2)
    p.box((.80, 4.04, 0), (.62, .06, .2), 'lacquer', DARKSTEEL, .015)
    p.box((.80, 4.005, 0), (.52, .01, .15), 'glow', 'fff1d8', 0, glow=1.2)
    p.lamp((.8, 3.95, 0), colour=(2.2, 1.8, 1.2), reach=6., cone=.3)


def bollard(p):
    p.cyl((0, .45, 0), Y, .06, .9, 'steel', 'c2c7c9', 18, .015)
    p.cyl((0, .72, 0), Y, .0615, .07, 'plastic', 'e9e6dc', 18, 0)
    p.cyl((0, .008, 0), Y, .09, .016, 'steel', '9aa0a4', 18, .004)


def bin_(p):
    """For litter, in two halves."""
    p.box((0, .43, 0), (.62, .74, .36), 'lacquer', '3c4a4f', .02)
    p.box((0, .03, 0), (.54, .06, .3), 'lacquer', '1f2426', 0)
    p.box((0, .84, 0), (.66, .06, .4), 'steel', 'b9bec0', .012)
    for s, c in ((-1, '2c7a4b'), (1, '3f78a8')):
        p.box((s*.155, .70, .182), (.24, .11, .012), 'black_glass', '121516', .002)
        p.box((s*.155, .44, .183), (.27, .36, .012), 'lacquer', c, .005)


def sign_stand(p, name='panel_books'):
    """An A board on the pavement."""
    for s in (-1, 1):
        r = turn(x=-s*11)
        c = Vector((0, .45, s*.10))
        p.box(c, (.62, .92, .025), 'lacquer', '2a2e30', .005, r)
        p.picture(name, c+r @ Vector((0, .27, s*.0135)), (.56, .16), r if s > 0 else r @ turn(y=180))
        p.picture('poster2' if s > 0 else 'poster0', c+r @ Vector((0, -.12, s*.0135)), (.29, .56), r if s > 0 else r @ turn(y=180))
    p.box((0, .3, 0), (.5, .012, .3), 'steel', '8f969a', 0)


def cone(p):
    p.box((0, .02, 0), (.38, .04, .38), 'rubber', '26282a', .01)
    p.lathe((0, .04, 0), Y, [(0, .145), (.24, .10)], 'plastic', 'e2551c', 20)
    p.lathe((0, .28, 0), Y, [(0, .10), (.14, .073)], 'plastic', 'ece9e0', 20)
    p.lathe((0, .42, 0), Y, [(0, .073), (.24, .028), (.26, .02)], 'plastic', 'e2551c', 20)


def extinguisher(p):
    """In its bracket, with the sign over it: its back is the wall."""
    p.cyl((0, .55, .12), Y, .08, .46, 'gloss', 'b71c14', 22, .02)
    p.lathe((0, .78, .12), Y, [(0, .08), (.05, .05), (.06, .025), (.10, .025)], 'gloss', 'b71c14', 18)
    p.box((0, .90, .13), (.03, .05, .12), 'plastic', '1b1d1f', .006)
    p.box((0, .94, .15), (.025, .015, .16), 'chrome', 'b9bdc0', .003, turn(x=-14))
    p.pipe([(0, .88, .19), (.10, .84, .2), (.115, .55, .16), (.105, .42, .15)], .011, 'rubber', '1b1d1f', 8, .08)
    p.box((0, .56, .202), (.10, .15, .002), 'plastic', 'e9e6dc', 0)
    p.box((0, .6, .02), (.05, .5, .04), 'steel', '9aa0a4', .003)
    p.box((0, 1.5, .012), (.5, .14, .022), 'aluminium', 'b4babd', .003)
    p.picture('label_fire', (0, 1.5, .0245), (.48, .12))


def name_sign(p, key, w=6.4):
    """The name of a building in its box of light; back to the wall."""
    h = w*170/1024
    p.box((0, 0, .11), (w+.10, h+.10, .18), 'aluminium', '4d555a', .012)
    p.picture('name_'+key, (0, 0, .203), (w, h), glow=.55)
    for x in (-w*.36, w*.36):
        p.box((x, h/2+.12, .05), (.08, .16, .10), 'lacquer', DARKSTEEL, .004)


def sign_gallery(p): name_sign(p, 'gallery')
def sign_court(p): name_sign(p, 'court', 5.)
def sign_data(p): name_sign(p, 'data')
def sign_clinic(p): name_sign(p, 'clinic')
def sign_works(p): name_sign(p, 'works')
def sign_cafe(p): name_sign(p, 'cafe', 4.6)


def hanging(p, key):
    """What says where to go, from the ceiling: its pivot is up there. .9 m down."""
    w, h = 1.6, .456
    for x in (-w*.38, w*.38):
        p.cyl((x, -.22, 0), Y, .006, .44, 'steel', '9aa0a4', 8, 0)
        p.cyl((x, -.006, 0), Y, .03, .012, 'steel', '9aa0a4', 12, 0)
    p.box((0, -.44-h/2, 0), (w+.04, h+.04, .06), 'aluminium', 'aab0b3', .006)
    p.picture('panel_'+key, (0, -.44-h/2, .0315), (w, h))
    p.picture('panel_'+key, (0, -.44-h/2, -.0315), (w, h), turn(y=180))


def hang_info(p): hanging(p, 'info')
def hang_exit(p): hanging(p, 'exit')
def hang_stairs(p): hanging(p, 'stairs')
def hang_store(p): hanging(p, 'store')
def hang_rest(p): hanging(p, 'rest')
def hang_wait(p): hanging(p, 'wait')
def hang_server(p): hanging(p, 'server')


def shop(p, key):
    """The sign of a shop, sticking out of the wall behind it."""
    w, h = 1.5, .428
    p.box((0, 0, .06), (w+.05, h+.05, .11), 'lacquer', '2a2e30', .008)
    p.picture('panel_'+key, (0, 0, .1165), (w, h), glow=.35)


def shop_books(p): shop(p, 'books')
def shop_bread(p): shop(p, 'bread')
def shop_glasses(p): shop(p, 'glasses')
def shop_paper(p): shop(p, 'paper')
def shop_flowers(p): shop(p, 'flowers')


def label(p, key, w=.6):
    p.box((0, 0, .006), (w, w/4, .012), 'aluminium', 'b4babd', .002)
    p.picture('label_'+key, (0, 0, .0125), (w-.01, w/4-.005))


def label_volt(p): label(p, 'volt')
def label_keep(p): label(p, 'keep')
def label_safety(p): label(p, 'safety', 1.6)
def label_works(p): label(p, 'works_', 1.6)


def paint(p, name, w, h):
    """On the floor: its pivot is there."""
    p.picture(name, (0, .006, 0), (w, h), turn(x=-90))


def paint_arrow(p): paint(p, 'paint_arrow', 1.6, 1.6)
def paint_hazard(p): paint(p, 'paint_hazard', 2.4, 1.2)
def paint_exit(p): paint(p, 'paint_word1', 1.8, 1.8)
def paint_stairs(p): paint(p, 'paint_word2', 1.8, 1.8)
def paint_info(p): paint(p, 'paint_word0', 1.8, 1.8)
def paint_works(p): paint(p, 'paint_word3', 1.8, 1.8)
def paint_ring(p): paint(p, 'paint_ring', 2.2, 2.2)
def paint_cross(p): paint(p, 'paint_cross', 4.8, 2.4)
def stain(p): paint(p, 'stain', 2.2, 1.1)


def vending(p):
    """Drinks, by the wall."""
    w, h, d = 1.1, 1.85, .72
    p.box((0, h/2+.05, 0), (w, h, d), 'lacquer', 'a92a22', .02)
    p.box((0, .03, 0), (w-.08, .06, d-.08), 'lacquer', '1c1f21', 0)
    p.box((-.12, 1.22, d/2+.002), (.78, 1.12, .02), 'glow', 'dfe9ee', .003, glow=.18)
    for r in range(4):
        y = .78+r*.28
        p.box((-.12, y-.015, d/2+.022), (.76, .016, .04), 'aluminium', 'c3c9cb', 0)
        for k in range(8 if p.detail < 2 else 0):
            c = p.random.choice(('d9d2b8', 'b5281e', '2c6fa8', '2f7a4b', 'e0a21c', '3a3f42'))
            p.cyl((-.45+k*.094, y+.075, d/2+.02), Y, .031, .15, 'gloss', c, 12, .004)
    p.box((-.12, 1.22, d/2+.05), (.80, 1.14, .008), 'plastic', '20262a', 0) if False else None
    for s in (-1, 1):
        p.box((-.12+s*.4, 1.22, d/2+.03), (.03, 1.16, .05), 'aluminium', '3b4347', .004)
        p.box((-.12, 1.22+s*.57, d/2+.03), (.82, .03, .05), 'aluminium', '3b4347', .004)
    p.box((.41, 1.35, d/2+.008), (.20, .5, .016), 'plastic', '22282b', .006)
    p.box((.41, 1.5, d/2+.018), (.13, .06, .006), 'glow', '6fe3a0', 0, glow=1.)
    p.box((-.08, .34, d/2+.006), (.62, .2, .02), 'black_glass', '101314', .008)
    p.picture('name_gallery', (0, 1.84, d/2+.004), (1.02, .169), glow=.4)


def fence_wood(p):
    """The lattice of the court."""
    for x in (-.88, .88):
        p.box((x, .55, 0), (.09, 1.1, .09), 'oak', '6b4027', .008, along='y')
        p.box((x, 1.115, 0), (.13, .03, .13), 'lacquer', '3b3833', .006)
    for y in (.12, .98):
        p.box((0, y, 0), (1.7, .06, .05), 'oak', '6b4027', .006, along='x')
    for k in range(11):
        p.box((-.75+k*.15, .55, 0), (.028, .82, .028), 'oak', '7a4a2c', .003, along='y')
    for y in (.38, .72):
        p.box((0, y, 0), (1.68, .028, .02), 'oak', '7a4a2c', .003, along='x')


def lantern(p):
    """Of paper, from the eaves."""
    p.cyl((0, -.12, 0), Y, .004, .24, 'steel', '3b3833', 6, 0)
    p.lathe((0, -.62, 0), Y, [(0, .09), (.03, .14), (.12, .185), (.20, .19), (.28, .185), (.37, .14), (.40, .09)], 'glow', 'ffe2b0', 22, glow=.55)
    p.lamp((0, -.5, 0), colour=(2.2, 1.25, .55), reach=3.4, cone=-2.)
    for y in (-.62, -.22):
        p.cyl((0, y, 0), Y, .095, .03, 'oak', '4a2e1c', 18, .004)
    if p.detail == 0:
        for k in range(1, 8):
            t = k/8
            p.ring((0, -.62+.4*t, 0), Y, .19*math.sin(math.pi*(.12+.76*t))**.45, .0025, 'oak', 'b98f5f', 22, 4)


def jars(p):
    """Glazed jars for sauces, on their stone, as every court has."""
    p.box((0, .06, 0), (1.9, .12, .9), 'granite', '9a9a96', .02)
    for x, z, s in ((-.6, -.05, 1.), (.02, .08, .82), (.52, -.12, .94), (-.22, -.28, .6), (.3, .28, .5)):
        h = .62*s
        p.lathe((x, .12, z), Y, [(0, .15*s), (.12*s, .23*s), (.30*s, .27*s), (.46*s, .23*s), (.54*s, .17*s), (.57*s, .19*s), (.60*s, .19*s)], 'gloss', '4a2a1c', 28)
        p.lathe((x, .12+.60*s, z), Y, [(0, .21*s), (.03*s, .21*s), (.09*s, .10*s), (.12*s, .04*s), (.15*s, .04*s)], 'gloss', '3d2317', 24)
