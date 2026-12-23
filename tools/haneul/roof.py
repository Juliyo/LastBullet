"""What stands on the roofs: air, water, power and aerials. All in metres."""
import math
from kit import IDENT, Prop, turn, facing, Vector, X, Y, Z
from parts import *

WHITE, CREAM, GREY, STEEL, DARK, GALV = 'e4e4de', 'd8d3c4', '9aa0a2', 'aab0b4', '2c3033', 'c2c8cb'


def condenser(p, fans=1, tint=WHITE):
    """The outer half of a split cooler: 940 x 740 x 360, or 1360 with two fans. Folded sheet, wire guard, coil behind."""
    w, d, h, b = .94, .36, .74 if fans == 1 else 1.36, .13
    f, top = d/2, b+h
    lid = 'dcdcd6' if tint == WHITE else tint
    for s in (-1, 1):                               # on its feet: block, rubber, channel
        p.box((s*.32, .040, 0), (.15, .08, .46), 'concrete', 'aaa79f', .010)
        for z in (-.16, .16):
            p.lathe((s*.32, .080, z), Y, [(0, .026), (.006, .028), (.016, .022), (.026, .028), (.030, .026)], 'rubber', RUBBER)
            p.bolts([(s*.32, .132, z)], Y, .007)
        section(p, (s*.32, .119, -.21), (s*.32, .119, .21), 'C', .05, .02, .003, 'galvanised', GALV)
        p.grime((s*.32, .02, 0), .22, .7)
    # Floor pan, front with its throats, sides, back frame and lid: each its own sheet.
    rbox(p, (0, b+.018, 0), (w, .036, d), 'lacquer', tint, .022, .002)
    face = .62
    left = -w/2+face/2+.006
    holes = [(0, (i-(fans-1)/2)*.62, .262) for i in range(fans)]
    panel(p, (left, b+h/2+.008, f-.003), (face-.004, h-.056), .0045, 'lacquer', tint, holes, r=.006, bevel=.0014)
    rx, rw = -w/2+face+(w-face)/2, w-face-.004
    rbox(p, (rx, b+h/2+.008, f-.028), (rw, h-.056, .052), 'lacquer', tint, .018, .002, axis='y')
    p.seam((left+face/2, b+.04, f), (left+face/2, top-.03, f), .004, .003)
    for x in (-w/2+.011, w/2-.011):
        rbox(p, (x, b+h/2, f-.022), (.022, h-.03, .044), 'lacquer', tint, .014, .001)
        rbox(p, (x, b+h/2, -f+.016), (.022, h-.03, .032), 'lacquer', tint, .008, .001)
    p.box((w/2-.003, b+h/2, .0), (.005, h-.04, d-.05), 'lacquer', tint, .001)
    rbox(p, (0, top-.008, 0), (w+.012, .022, d+.012), 'lacquer', lid, .026, .003)
    p.box((0, top+.0035, 0), (w-.12, .003, d-.12), 'lacquer', lid, .0014)
    for i in range(fans):
        c = Vector((left, b+h/2+.008+(i-(fans-1)/2)*.62, f))
        throat(p, c+Z*.001, Z, .256, .085, 'plastic', '2a2e31', .020)
        fan(p, c-Z*.055, Z, .243, 3, 'plastic', '3b4144', .27, (40, 20), .92, .55, i)
        p.cyl(c-Z*.135, Z, .055, .06, 'aluminium', '8d9396', bevel=.006)
        p.box(c-Z*.15, (.035, .60, .012), 'galvanised', '8f969a', .001)
        guard(p, c+Z*.004, Z, .270, 13, 8, .0017, .024, 'plastic', 'e6e6e1' if tint == WHITE else 'c9ccca', .15, .7)
        p.grime(c, .30, .35)
    # The coil goes round the back and one side, behind its wire net.
    p.box((-.012, b+h/2, -f+.020), (w-.09, h-.07, .026), 'fins', 'aeb4b6', 0)
    p.box((-w/2+.020, b+h/2, .0), (.026, h-.07, d-.09), 'fins', 'aeb4b6', 0)
    grille(p, (-.01, b+h/2, -f+.001), (w-.05, h-.05), turn(y=180), 9, 13 if fans == 1 else 24, .0014, 'galvanised', 'c3c8ca', .0022)
    grille(p, (-w/2-.001, b+h/2, 0), (d-.06, h-.05), turn(y=-90), 4, 13 if fans == 1 else 24, .0014, 'galvanised', 'c3c8ca', .0022)
    p.box((0, b+h/2, -.09), (w-.08, h-.08, .004), 'plastic', '15171a', 0)
    # The door of the valves: pressed handle, screws, plates.
    vx = rx
    rbox(p, (vx, top-.16, f-.0005), (.13, .034, .006), 'plastic', '2a2e31', .015, .001, axis='z')
    plate(p, (vx, top-.30, f-.0015), (.15, .094), IDENT, 'plate_ac')
    p.picture('warn_volt', (vx-.05, top-.40, f-.0008), (.05, .05))
    p.picture('sticker_red', (vx+.035, top-.40, f-.0008), (.096, .032))
    p.picture('label_care', (vx, top-.095, f-.0008), (.14, .035))
    screws(p, [(vx+x, y, f-.0015) for x in (-.125, .125) for y in (b+.055, top-.05)]+[(left+x, y, f) for x in (-.29, .29) for y in (b+.04, top-.045)], Z, .0045)
    screws(p, [(s*(w/2+.006), top-.010, z) for s in (-1, 1) for z in (-.12, .12)], X, .004)
    # Valves, lagged pipes, cable in its gland, drain.
    rbox(p, (w/2+.022, b+.17, .02), (.05, .26, .19), 'lacquer', tint, .012, .002)
    p.seam((w/2+.048, b+.17, -.07), (w/2+.048, b+.17, .11), .003, .002)
    for s, r, y in ((-1, .0105, .13), (1, .007, .20)):
        z = .02+s*.038
        p.cyl((w/2+.055, b+y, z), X, r*1.5, .022, 'chrome', 'c9a05a', bevel=.002)
        p.lathe((w/2+.064, b+y, z), X, [(0, r*2.1), (.014, r*2.1), (.016, r*1.7)], 'chrome', 'c9a05a', 6, exact=True)
        path = [(w/2+.07, b+y, z), (w/2+.135+s*.012, b+y, z), (w/2+.135+s*.012, .075, z), (w/2+.135+s*.012, .055, -.5)]
        p.pipe(path, r+.011, 'rubber', 'd9d6ca', bend=.055)
        q = Vector((w/2+.135+s*.012, 0, z))
        for k in range(steps(p, 7, 0)):                  # the tape wound round them
            p.lathe(q+Y*(.10+k*.014), Y+X*.25, [(-.008, r+.0112), (-.007, r+.0122), (.007, r+.0122), (.008, r+.0112)], 'vinyl', 'eceae2', caps=False)
    gland(p, (w/2+.047, b+h*.52, .07), X, .006)
    curve(p, [(w/2+.06, b+h*.52, .07), (w/2+.11, b+h*.50, .07), (w/2+.16, b+.30, .06), (w/2+.165, .12, .0), (w/2+.17, .03, -.16), (w/2+.16, .02, -.5)], .0062, 'rubber', '24272a')
    for z in (-.30, -.44):
        saddle(p, (w/2+.135, .058, z), Z, .036, Y, .018)
    p.pipe([(-.25, b+.002, .05), (-.25, .06, .05), (-.25, .012, .10), (-.25, .012, .34)], .009, 'plastic', '9fb0a8', bend=.03)
    p.drip((-.25, b+.02, f), .05, .12, .8, .3)
    for x in (vx-.125, vx+.125, left-.29):
        p.rusty((x, b+.05, f), .012, .8)
        p.drip((x, b+.05, f), .010, .05, .7, .8)
    p.rusty((w/2, b+.02, f), .05, .7)
    p.rusty((-w/2, b+.02, f), .04, .7)
    p.drip((-w/2+.1, top-.02, f), .03, .25, .35)
    p.drip((w/2-.05, top-.02, f), .03, .30, .4)
    p.dent((vx+.06, b+.17, f), .05, .003)


def condenser2(p):
    condenser(p, 2)


AMBER = 'd9a11c'


def chiller(p):
    """An air-cooled water chiller, 4.2 x 2.1 x 2.3: frame of channel, coils in V, three fans, two
    compressors over the shell of the evaporator, its board at one end."""
    p.size = 2048
    w, d = 4.2, 2.1
    frame, zinc, copper = '4c5458', 'b4babd', 'c07a4e'
    out = d/2-.06
    for z in (-1, 1):
        section(p, (-w/2, .205, z*out), (w/2, .205, z*out), 'C', .07, .15, .008, 'lacquer', frame, bevel=.002)
        for x in (-1.9, -.65, .65, 1.9):          # springs on their plinths
            p.box((x, .045, z*out), (.26, .09, .26), 'concrete', 'aaa79f', .014)
            p.box((x, .094, z*out), (.16, .008, .13), 'galvanised', zinc, .001)
            p.lathe((x, .098, z*out), Y, [(0, .034), (.026, .034), (.026, .028), (.030, .028)], 'rubber', RUBBER)
            p.bolts([(x+s*.06, .102, z*out+t*.045) for s in (-1, 1) for t in (-1, 1)], Y, .008)
            p.grime((x, .02, z*out), .2, .8)
        for x in (-1.3, 1.3):                       # holes to lift it by
            p.lathe((x, .205, z*(out+.036)), Z*z, [(0, .036), (.004, .036), (.004, .026), (-.004, .026)], 'lacquer', '2a2f32', caps=False)
    for x in (-w/2+.035, -.70, .70, w/2-.035):
        section(p, (x, .205, -out), (x, .205, out), 'C', .06, .14, .007, 'lacquer', frame)
    p.box((0, .287, 0), (w-.04, .006, d-.06), 'chequer', '9aa1a4', 0)
    # Posts and top frame.
    for x in (-w/2+.04, -.70, .70, w/2-.04):
        for z in (-1, 1):
            section(p, (x, .29, z*(d/2-.05)), (x, 2.0, z*(d/2-.05)), 'box', .07, .07, .004, 'lacquer', AMBER, Z)
            p.bolts([(x, .33, z*(d/2-.0145)), (x, 1.93, z*(d/2-.0145))], Z*z, .008)
            p.rusty((x, .30, z*(d/2-.02)), .06, .7)
    for x in (-1.37, 0, 1.37):
        for s in (-1, 1):
            r = turn(x=s*17)
            q = lambda a, y, z, x=x, r=r, s=s: Vector((x, 1.18, s*.62))+r @ Vector((a, y, s*z))
            p.box(q(0, 0, 0), (1.22, 1.46, .066), 'fins', 'b4b9bb', 0, r)
            for a in (-.635, .635):
                section(p, q(a, -.76, 0), q(a, .76, 0), 'C', .05, .085, .003, 'galvanised', zinc, X*-a)
            for y in (-.75, .75):
                p.box(q(0, y, 0), (1.27, .035, .085), 'galvanised', zinc, .002, r)
            n = steps(p, 9, 4, 0)
            for k in range(n):                    # the bends of its tubes
                y = .66-k*1.32/max(1, n-1)
                p.pipe([q(.655, y+.028, .012), q(.695, y+.028, .012), q(.695, y-.028, .012), q(.655, y-.028, .012)], .0075, 'steel', copper, bend=.03)
            p.pipe([q(-.68, -.70, -.02), q(-.68, .70, -.02)], .021, 'steel', copper)
            for y in (-.5, 0, .5):
                p.pipe([q(-.68, y, -.02), q(-.65, y, 0)], .009, 'steel', copper)
            p.grime(q(0, -.6, .04), .5, .6)
            p.dent(q(.2, .1, .034), .10, .006)
    # Deck of the fans, folded, with real holes, joints between its three sheets.
    top = 2.06
    for x in (-1.37, 0, 1.37):
        panel(p, (x, top+.055, 0), (1.394, d-.004), .004, 'lacquer', AMBER, [(0, 0, .60)], turn(x=-90))
        throat(p, (x, top+.17, 0), Y, .575, .20, 'galvanised', 'aeb4b7', .035)
        p.lathe((x, top+.055, 0), Y, [(0, .635), (.010, .635), (.012, .600), (.012, .582)], 'galvanised', 'aeb4b7', caps=False)
        fan(p, (x, top+.07, 0), Y, .555, 7, 'lacquer', 'c5cac9', .20, (42, 20), .80, .45, x)
        p.cyl((x, top-.10, 0), Y, .10, .20, 'lacquer', '3a4043', bevel=.012)
        for k in range(steps(p, 14, 0)):
            a = k*TAU/14
            p.box((x+math.cos(a)*.105, top-.10, math.sin(a)*.105), (.014, .16, .004), 'lacquer', '3a4043', 0, turn(y=-math.degrees(a)))
        for a in (0, 1, 2):
            v = Vector((math.cos(a*TAU/3+.5), 0, math.sin(a*TAU/3+.5)))
            p.beam(Vector((x, top-.05, 0))+v*.09, Vector((x, top-.05, 0))+v*.60, .035, .012, 'galvanised', zinc, .001)
        guard(p, (x, top+.178, 0), Y, .595, 11, 8, .0026, .035, 'lacquer', '2b3033', .14)
        for a in range(8):
            v = Vector((math.cos(a*TAU/8+.4), 0, math.sin(a*TAU/8+.4)))
            p.bolts([Vector((x, top+.068, 0))+v*.618], Y, .006)
        p.grime((x, top+.06, .6), .4, .5)
        p.drip((x-.5, top+.02, d/2), .05, .3, .6)
    for x in (-.685, .685):
        p.box((x, top+.060, 0), (.05, .006, d-.01), 'lacquer', AMBER, .001)
        p.bolts([(x, top+.064, z*.31) for z in range(-3, 4)], Y, .005)
    for z in (-1, 1):
        rbox(p, (0, top-.005, z*(d/2-.02)), (w, .12, .04), 'lacquer', AMBER, .006, .002, axis='x')
        p.seam((-.685, top-.06, z*d/2), (-.685, top+.05, z*d/2), .005, .004)
        p.seam((.685, top-.06, z*d/2), (.685, top+.05, z*d/2), .005, .004)
        p.box((-1.37, top-.005, z*(d/2+.001)), (.9, .035, .003), 'lacquer', '2b3033', 0)
        for x in (-1.95, 1.95):                    # lifting eyes
            p.box((x, top+.085, z*(d/2-.10)), (.012, .07, .09), 'steel', '8f969a', .003)
            p.ring((x, top+.115, z*(d/2-.10)), X, .026, .009, 'steel', '8f969a')
    for x in (-w/2+.01, w/2-.01):
        rbox(p, (x, top-.005, 0), (.02, .12, d-.08), 'lacquer', AMBER, .006, .002, axis='z')
    # Compressors, in their jackets, over the lagged shell.
    for x in (-1.15, .15):
        p.cyl((x, .78, .10), X, .165, .56, 'lacquer', '3b4448', bevel=.02)
        for a, r in ((-.30, .185), (-.12, .180), (.20, .180), (.30, .150)):
            p.cyl((x+a, .78, .10), X, r, .035, 'lacquer', '3b4448', bevel=.006)
        for k in range(steps(p, 10, 0)):
            a = k*TAU/10
            p.bolts([(x-.322, .78+math.sin(a)*.158, .10+math.cos(a)*.158)], -X, .010)
        p.box((x+.02, .97, .10), (.22, .10, .18), 'lacquer', '2d3336', .008)
        gland(p, (x+.13, .97, .10), X, .011)
        curve(p, [(x+.15, .97, .10), (x+.30, .99, .08), (x+.42, 1.10, .02), (x+.48, 1.5, 0), (x+.6, 1.95, 0)], .012, 'rubber', '24272a')
        for z in (-.02, .22):
            section(p, (x-.22, .63, z), (x-.22, .29, z), 'L', .05, .05, .006, 'lacquer', frame, X)
            section(p, (x+.22, .63, z), (x+.22, .29, z), 'L', .05, .05, .006, 'lacquer', frame, X)
        p.pipe([(x-.26, .96, .10), (x-.26, 1.18, .10), (x-.26, 1.18, -.12), (x-.26, 1.88, -.12), (x+.5, 1.93, -.12)], .034, 'steel', copper, bend=.09)
        flange(p, (x-.26, .985, .10), Y, .032, bolts=6)
        p.pipe([(x+.27, .66, .10), (x+.40, .60, .10), (x+.40, .60, -.28)], .042, 'rubber', '26292b', bend=.08)
        p.lathe((x+.40, .90, .30), Y, [(-.26, .05), (-.24, .075), (.20, .075), (.24, .04), (.27, .012)], 'lacquer', '3b4448')
        p.cyl((x-.05, 1.045, .10), Y, .028, .03, 'chrome', 'c0c4c6', bevel=.002)
        p.picture('gauge0', (x+.13, 1.06, .191), (.06, .06))
        p.lathe((x+.13, 1.06, .17), Z, [(0, .03), (.018, .034), (.024, .034), (.024, .030), (.019, .030)], 'chrome', 'b4b9bc', caps=False)
        p.pipe([(x+.13, 1.03, .175), (x+.13, 1.01, .15)], .005, 'steel', copper)
    p.cyl((-.35, .53, -.34), X, .195, 2.85, 'rubber', '2b2f31', bevel=.03)
    for x in (-1.55, -.95, -.35, .25, .85):
        p.lathe((x, .53, -.34), X, [(-.011, .195), (-.011, .199), (.011, .199), (.011, .195)], 'aluminium', 'b9bec0', caps=False)
    for x in (-1.3, .6):
        p.box((x, .34, -.34), (.10, .11, .34), 'lacquer', frame, .006)
    plate(p, (-.65, .60, -.34-.193), (.20, .125), turn(y=180, x=-18), 'plate_motor')
    # Water in and out, lagged, with grooved couplings, valves and their arrows.
    for z, c in ((-.45, '2166a8'), (.42, 'c2371f')):
        p.pipe([(-w/2+.45, .53, -.34+.12*(z > 0)), (-w/2+.10, .53, z), (-w/2-.17, .53, z)], .062, 'foil', 'c3c8ca', bend=.16)
        flange(p, (-w/2-.19, .53, z), X, .058, 'steel', '8f969a')
        p.cyl((-w/2-.05, .53, z), X, .076, .045, 'lacquer', 'b5301f', bevel=.006)
        for s in (-1, 1):
            p.box((-w/2-.05, .53, z+s*.086), (.04, .035, .035), 'lacquer', 'b5301f', .005)
            p.bolts([(-w/2-.05, .553, z+s*.090)], Y, .007)
        p.cyl((-w/2+.10, .53, z), X, .064, .06, 'vinyl', c, bevel=0)
        p.lathe((-w/2+.02, .60, z), Y, [(0, .012), (.05, .012), (.05, .02), (.07, .02)], 'chrome', 'c9a05a')
        p.picture('gauge1', (-w/2-.006, .70, z), (.07, .07), turn(y=-90))
        p.lathe((-w/2+.02, .70, z), -X, [(0, .036), (.022, .040), (.028, .040), (.028, .036), (.022, .036)], 'chrome', 'b4b9bc', caps=False)
        p.rusty((-w/2-.19, .46, z), .07, .8)
    # The board: two doors, seals, swing handles, screen, breaker, plates, vents, beacon.
    x0, h0 = w/2+.13, 1.60
    rbox(p, (x0, .32+h0/2, 0), (.26, h0, 1.16), 'lacquer', AMBER, .012, .003)
    p.box((x0, .32+h0+.012, 0), (.30, .024, 1.20), 'lacquer', AMBER, .006)
    side = turn(y=90)
    for z in (-.29, .29):
        rbox(p, (x0+.139, .32+h0/2, z), (.020, h0-.07, .555), 'lacquer', AMBER, .006, .003, axis='x')
        p.box((x0+.1295, .32+h0/2, z), (.004, h0-.08, .54), 'rubber', '17191b', 0)
        for y in (.52, 1.12, 1.74):
            hinge(p, (x0+.142, y, z*1.965), Y, .08, .008)
        swing(p, (x0+.149, 1.16, z*.15), side, .13)
    louvre(p, (x0+.150, .56, .29), (.34, .20), 9, 'lacquer', AMBER, side, 36, .012, .014)
    louvre(p, (x0+.150, .56, -.29), (.34, .20), 9, 'lacquer', AMBER, side, 36, .012, .014)
    rbox(p, (x0+.150, 1.58, .29), (.012, .23, .32), 'plastic', '1f2326', .012, .003, axis='x')
    p.picture('panel_machine', (x0+.1565, 1.58, .29), (.27, .18), side, .75)
    for k, c in enumerate(('2c8a4c', 'd8a312', 'c2371f')):
        p.lathe((x0+.149, 1.40, .21+k*.08), X, [(0, .017), (.006, .017), (.007, .013), (.013, .012), (.014, .001)], 'plastic', c, caps=False)
    p.cyl((x0+.155, 1.40, -.29), X, .040, .014, 'plastic', 'e3b51e', bevel=.002)
    p.box((x0+.168, 1.40, -.29), (.018, .022, .07), 'plastic', 'c2371f', .004)
    p.picture('warn_volt', (x0+.1495, 1.62, -.29), (.15, .15), side)
    p.picture('label_volt', (x0+.1495, 1.80, -.29), (.30, .075), side)
    plate(p, (x0+.149, .86, -.29), (.20, .125), side, 'plate_motor')
    p.picture('tag_check', (x0+.1498, .88, .29), (.09, .135), side)
    p.lathe((x0, .32+h0+.024, .46), Y, [(0, .032), (.02, .032), (.022, .028)], 'plastic', '1f2326')
    p.lathe((x0, .32+h0+.046, .46), Y, [(0, .027), (.06, .027), (.075, .018), (.08, .001)], 'glow', 'ff9a2a', glow=.7, caps=False)
    for k in range(3):
        gland(p, (x0-.04+k*.06, .32, .3), -Y, .012)
        curve(p, [(x0-.04+k*.06, .30, .3), (x0-.04+k*.06, .18, .3), (x0-.10+k*.05, .06, .35), (x0-.06+k*.05, .02, .62), (x0+.02+k*.04, .018, .98)], .012, 'rubber', '24272a')
    p.grime((x0+.14, .36, 0), .5, .7)
    for z in (-.5, .5):
        p.drip((x0+.149, 1.89, z*.9), .03, .45, .5)
        p.rusty((x0+.14, .37, z), .05, .8)
    p.dent((x0+.149, .62, -.05), .08, .004)


def blower(p):
    """A centrifugal extractor: snail of sheet with its flanges, the wheel seen in its mouth, motor, belt guard."""
    p.size = 1024
    p.box((0, .07, 0), (2.1, .14, 1.5), 'concrete', 'a8a59d', .018)
    dark, c, w, zinc = '3d4a50', '2f8f8a', .62, 'b4babd'
    for z in (-.5, .5):
        section(p, (-.95, .235, z), (.95, .235, z), 'C', .06, .13, .007, 'lacquer', dark)
        for x in (-.8, .8):
            p.lathe((x, .14, z), Y, [(0, .045), (.010, .048), (.022, .04), (.032, .045)], 'rubber', RUBBER)
            p.bolts([(x, .178, z)], Y, .009)
    for x in (-.9, .1, .9):
        section(p, (x, .235, -.5), (x, .235, .5), 'C', .05, .12, .006, 'lacquer', dark)
    n, pts = steps(p, 44, 22, 12), []
    for i in range(n+1):
        a = math.radians(103-283*i/n)
        r = .47+.29*i/n
        pts.append((-math.cos(a)*r, math.sin(a)*r+1.08))
    pts += [(pts[-1][0], 1.98), (pts[-1][0]-.62, 1.98), (pts[0][0]+.03, pts[0][1]+.10)]
    m, wall = len(pts), .006
    # The shell between its two cheeks; the cheek in front is open.
    rim = lambda k: [(x*(1+k), (y-1.08)*(1+k)+1.08) for x, y in pts]
    v = [Vector((x, y, .12+s*w/2)) for s in (-1, 1) for x, y in pts]
    p.shape(v+[q*1 for q in v], [(i, i+1, m+i+1, m+i) for i in range(m-1) if i != m-3]+[(m-1, 0, m, 2*m-1)], 'lacquer', c, soft='all')
    mouth = p.around(.37)
    for s in (-1, 1):
        panel(p, (0, 0, .12+s*w/2), (1, 1), wall, 'lacquer', c, [(0, 1.08, .37)] if s > 0 else [(0, 1.08, .05)], IDENT, outer=pts, bevel=.0015)
        edge = rim(.045)
        p.pipe([Vector((x, y, .12+s*(w/2+.006))) for x, y in edge[:-3]], .012, 'lacquer', c, bend=-1)
        for i in range(0, m-4, 3):
            x, y = rim(.022)[i]
            p.bolts([(x, y, .12+s*(w/2+.005))], Z*s, .007)
    for k in range(3):                                # stiffeners across its back
        i = int((.30+.22*k)*n)
        a, b = Vector((*pts[i], .12-w/2)), Vector((*pts[i], .12+w/2))
        out = Vector((pts[i][0], pts[i][1]-1.08, 0)).normalized()
        section(p, a+out*.018, b+out*.018, 'L', .036, .036, .004, 'lacquer', c, out)
    # Wheel: a squirrel cage of forward blades.
    for k in range(steps(p, 30, 15, 0)):
        a = k*TAU/steps(p, 30, 15, 1)
        q = Vector((math.cos(a)*.335, 1.08+math.sin(a)*.335, .10))
        p.box(q, (.055, .004, .50), 'galvanised', '9aa1a5', 0, turn(z=math.degrees(a)+32))
    p.cyl((0, 1.08, -.14), Z, .36, .008, 'galvanised', '8d9498', bevel=0)
    p.lathe((0, 1.08, .35), Z, [(-.01, .30), (-.01, .365), (.004, .365), (.004, .30)], 'galvanised', '9aa1a5', closed=True)
    p.cyl((0, 1.08, -.05), Z, .055, .22, 'steel', '8f969a', bevel=.006)
    p.cyl((0, 1.08, -.18), Z, .025, .95, 'steel', 'a4abae', bevel=.003)
    p.lathe((0, 1.08, .12+w/2), Z, [(-.03, .31), (.0, .335), (.05, .35), (.10, .385), (.13, .43), (.134, .43), (.10, .39), (.05, .356), (.0, .372), (0, .42), (-.004, .42), (-.03, .32)], 'galvanised', zinc, closed=True)
    guard(p, (0, 1.08, .12+w/2+.134), Z, .425, 9, 6, .0024, .022, 'galvanised', 'c3c8ca', .16)
    # The mouth above: its flange, its flexible joint, a rain cap propped open.
    tx = pts[n][0]-.31
    for y in (1.985, 2.10):
        panel(p, (tx, y, .12), (.72, w+.10), .006, 'galvanised', zinc, [(0, 0, .61, w-.01)], turn(x=-90), bevel=.001)
        p.bolts([(tx+a*.335, y+.004, .12+b*.32) for a in (-1, -.33, .33, 1) for b in (-1, 1)], Y, .006)
    rbox(p, (tx, 2.043, .12), (.625, .10, w+.005), 'weave', '2b2f31', .02, 0)
    p.box((tx-.02, 2.215, .12), (.74, .010, w+.10), 'galvanised', zinc, .002, turn(z=14))
    for z in (-.33, .33):
        p.pipe([(tx-.33, 2.10, .12+z), (tx-.33, 2.13, .12+z)], .008, 'galvanised', zinc)
        p.pipe([(tx+.30, 2.10, .12+z), (tx+.33, 2.29, .12+z)], .007, 'galvanised', zinc)
    # Bearings, belt behind its guard of folded sheet, motor on its rails.
    for z in (-.30, -.52):
        p.box((0, .975, z), (.20, .05, .07), 'lacquer', dark, .008)
        p.lathe((0, 1.08, z), Z, [(-.032, .07), (-.026, .082), (.026, .082), (.032, .07)], 'lacquer', dark)
        p.bolts([(s*.075, 1.002, z) for s in (-1, 1)], Y, .009)
        p.lathe((0, 1.16, z), Y, [(0, .006), (.012, .006), (.018, .003)], 'chrome', 'c9a05a')
    p.box((0, .615, -.41), (.26, .67, .34), 'lacquer', dark, .01)
    axis = Vector((.78, .58, 0))-Vector((0, 1.08, 0))
    ang = math.degrees(math.atan2(axis.y, axis.x))
    mid = Vector((.39, .83, -.645))
    rbox(p, mid, (axis.length+.42, .36, .11), 'lacquer', 'd8a01c', .17, .004, turn(z=ang), 'z')
    p.box(mid-Z*.057, (axis.length+.1, .16, .003), 'steel', '4a4f52', 0, turn(z=ang))
    grille(p, mid-Z*.060, (axis.length+.1, .16), turn(z=ang) @ turn(y=180), 22, 5, .0016, 'galvanised', 'b4babd', .003)
    p.picture('label_danger', mid+turn(z=ang) @ Vector((-.1, .115, -.0562)), (.24, .06), turn(z=ang) @ turn(y=180))
    motor(p, Vector((.78, .58, -.28)), .15, .44)
    for z in (-.42, -.14):
        section(p, (.55, .42, z), (1.0, .42, z), 'strut', .05, .03, .003, 'galvanised', zinc)
    p.box((.78, .365, -.28), (.46, .09, .40), 'lacquer', dark, .006)
    curve(p, [(.90, .74, -.18), (1.0, .74, -.16), (1.02, .5, -.1), (.98, .22, .05), (.98, .16, .4), (.96, .155, .74)], .011, 'rubber', '24272a')
    plate(p, (-.12, .74, .12+w/2+.0035), (.16, .10), IDENT, 'plate_motor')
    p.outline([(-.15, .035), (.10, .035), (.10, .075), (.19, 0), (.10, -.075), (.10, -.035), (-.15, -.035)], .002, (.05, 1.62, .12+w/2+.0045), turn(z=20), 'plastic', 'f0ece0', 0)
    p.weld((pts[n][0], 1.2, .12+w/2), (pts[n][0], 1.95, .12+w/2), .006)
    p.grime((0, .2, 0), 1.0, .5)
    p.grime((0, 1.08, .43), .42, .5)
    p.drip((tx, 1.97, .12+w/2), .10, .45, .8, .2)
    for x in (-.5, .4):
        p.rusty((x, .60, .43), .05, .8)


def motor(p, c, r=.15, l=.44, tint='4d5a60', axis=Z):
    """Totally enclosed: fins, terminal box, cowl of its fan, feet, eye."""
    f = facing(axis)
    q = lambda a, h, b: c+f @ Vector((a, h, b))
    p.cyl(c, axis, r*.90, l*.74, 'lacquer', tint, bevel=.004)
    n = steps(p, 32, 12, 0)
    for k in range(n):
        a = k*TAU/n
        p.box(q(math.cos(a)*r*.95, 0, math.sin(a)*r*.95), (r*.16, l*.66, .0045), 'lacquer', tint, 0, f @ turn(y=-math.degrees(a)))
    p.lathe(q(0, l*.37, 0), axis, [(0, r*.98), (.018, r*.98), (.034, r*.78), (.045, r*.36), (.075, r*.33)], 'lacquer', tint)
    p.lathe(q(0, -l*.37, 0), -Vector(axis), [(0, r*1.0), (l*.16, r*1.0), (l*.20, r*.90), (l*.20, .001)], 'lacquer', tint, caps=False)
    p.cyl(q(0, l*.52, 0), axis, r*.13, l*.18, 'steel', 'b0b6b9', bevel=.002)
    top = c+Y*(r*1.12)
    p.box(top+Vector(axis)*l*.05, (r*.72, r*.42, r*.72), 'lacquer', tint, .006)
    p.box(top+Vector(axis)*l*.05+Y*r*.23, (r*.76, r*.06, r*.76), 'lacquer', tint, .003)
    gland(p, top+Vector(axis)*l*.05+X*r*.36, X, .010)
    for s in (-1, 1):
        for t in (-1, 1):
            p.box(c+Vector(axis)*t*l*.24+X*s*r*.72-Y*r*.93, (r*.42, r*.14, l*.12) if abs(Vector(axis).z) > .5 else (l*.12, r*.14, r*.42), 'lacquer', tint, .004)
            p.bolts([c+Vector(axis)*t*l*.24+X*s*r*.78-Y*r*.85], Y, .007)


def crimped(p, c, size, rot, mat='galvanised', tint=GALV):
    """A sheet of a duct with its cross creases, that keep it from drumming: x, y in `rot`."""
    w, h = size
    v = [c+rot @ Vector(q) for q in ((-w/2, -h/2, 0), (w/2, -h/2, 0), (w/2, h/2, 0), (-w/2, h/2, 0), (0, 0, .010))]
    p.shape(v, [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)], mat, tint, frame=rot, at=c, kind='open')


def flanges(p, x, h, w, y0=0., axis=X, both=True):
    """The slip frame between two lengths of duct: two angles, corner pieces, bolts and clips."""
    axis = Vector(axis)
    f = turn(y=90) if abs(axis.x) > .5 else turn(x=-90)
    for s in ((-1, 1) if both else (1,)):
        c = Vector((x, y0+h/2, 0))+axis*s*.013 if abs(axis.x) > .5 else Vector((x, y0, 0))+axis*s*.013
        panel(p, c, (w+.066, h+.066), .003, 'galvanised', 'aeb5b8', [(0, 0, w-.004, h-.004)], f, bevel=0)
        for a, b, l, r in ((0, h/2+.0, w, 0), (0, -h/2, w, 0), (w/2, 0, h, 90), (-w/2, 0, h, 90)):
            p.box(c+f @ Vector((a+(math.copysign(.0315, a) if a else 0), b+(math.copysign(.0315, b) if b else 0), .010*s)), (l+.06, .003, .020), 'galvanised', 'aeb5b8', 0, f @ turn(z=r))
    c = Vector((x, y0+h/2, 0)) if abs(axis.x) > .5 else Vector((x, y0, 0))
    p.box(c, (.010, h+.03, w+.03) if abs(axis.x) > .5 else (h+.03, .010, w+.03), 'rubber', '2a2c2e', 0)
    for a in (-1, 1):
        for b in (-1, 1):
            q = c+f @ Vector((a*(w/2+.018), b*(h/2+.018), 0))
            p.box(q, (.034, .034, .034), 'galvanised', '9aa1a5', .002, f)
            for s in (-1, 1):
                p.bolts([q+axis*s*.021], axis*s, .0065)
    if p.detail == 0:
        for k in (-.25, .25):
            for a, b, r in ((k*w, h/2+.020, 0), (k*w, -h/2-.020, 0), (w/2+.020, k*h, 90), (-w/2-.020, k*h, 90)):
                p.box(c+f @ Vector((a, b, 0)), (.05, .028, .040), 'galvanised', '8d9498', .002, f @ turn(z=r))


def duct(p, length=2.4, w=.8, h=.7):
    """Two lengths of rectangular duct, 800 x 700: creased sheet, folded seams, bolted flanges."""
    mid = Vector((0, h/2, 0))
    for x0 in (-length/4, length/4):
        l = length/2-.03
        for s in (-1, 1):
            crimped(p, Vector((x0, h/2, s*w/2)), (l, h), turn(y=0 if s > 0 else 180))
            crimped(p, Vector((x0, h/2+s*h/2, 0)), (l, w), turn(x=-90*s))
        for s in (-1, 1):                              # the lock seam of its corners
            p.box((x0, h-.006, s*(w/2+.003)), (l, .022, .005), 'galvanised', 'b4babd', .001)
            p.weld((x0-l/2, .012, s*w/2), (x0+l/2, .012, s*w/2), .004)
    if p.detail < 2:
        flanges(p, 0, h, w)
    else:
        p.box((0, h/2, 0), (.035, h+.06, w+.06), 'galvanised', 'aeb5b8', 0)
    for s in (-1, 1):
        x = s*(length/2-.014)
        panel(p, (x, h/2, 0), (w+.066, h+.066), .003, 'galvanised', 'aeb5b8', [(0, 0, w-.004, h-.004)], turn(y=90))
        for a in (-1, 1):
            for b in (-1, 1):
                p.box((x, h/2+a*(h/2+.018), b*(w/2+.018)), (.018, .034, .034), 'galvanised', '9aa1a5', .002)
                p.bolts([(x-s*.012, h/2+a*(h/2+.018), b*(w/2+.018))], X*-s, .0065)
    # A door to look in, its latches; a test plug; the flow and what it carries.
    rbox(p, (.62, .36, w/2+.012), (.36, .28, .016), 'galvanised', 'c4cacd', .02, .002, axis='z')
    p.box((.62, .36, w/2+.006), (.38, .30, .006), 'rubber', '26282a', .001)
    for x in (.62-.15, .62+.15):
        lock(p, (x, .36, w/2+.020), IDENT, .014)
    p.lathe((-.35, .5, w/2), Z, [(0, .016), (.012, .016), (.014, .010)], 'plastic', '2f3437')
    p.picture('strip_water', (-.62, .20, w/2+.0085), (.48, .03))
    p.dent((-.75, .42, w/2), .10, .006)
    p.dent((.2, h, .1), .14, .006)
    p.dent((.3, .4, -w/2), .12, .006)
    for x in (-1.0, -.1, .35, 1.05):
        p.drip((x, h, w/2), .03, .35, .5)
        p.drip((x+.1, h, -w/2), .03, .3, .5, .2)
    p.grime((0, .02, w/2), .3, .5)


def duct_leg(p):
    """A frame of channel on rubber feet, tied by its brace, with the saddle where the duct rests."""
    zinc = 'a9b0b3'
    for z in (-.46, .46):
        rbox(p, (0, .028, z), (.22, .056, .22), 'rubber', '2a2d2f', .02, .006)
        p.box((0, .060, z), (.15, .008, .15), 'galvanised', zinc, .001)
        section(p, (0, .062, z), (0, .60, z), 'strut', .041, .041, .0025, 'galvanised', zinc, X)
        p.bolts([(a*.055, .066, z+b*.055) for a in (-1, 1) for b in (-1, 1)], Y, .006)
        for s in (-1, 1):
            p.outline([(0, 0), (.07, 0), (0, .07)], .004, (s*.0235, .063, z), turn(y=0 if s > 0 else 180), 'galvanised', zinc, .0005)
        p.box((0, .575, z), (.052, .09, .052), 'galvanised', '9aa1a5', .001)
        p.bolts([(.028, .56, z), (.028, .60, z)], X, .006)
        p.rusty((0, .07, z), .05, .7)
    section(p, (0, .62, -.53), (0, .62, .53), 'strut', .041, .041, .0025, 'galvanised', zinc)
    for z in (-.531, .531):
        p.box((0, .62, z), (.043, .043, .004), 'plastic', 'c2371f', .001)
    p.beam((.024, .16, -.44), (.024, .57, .44), .035, .004, 'galvanised', zinc, .0008)
    p.bolts([(.027, .16, -.44), (.027, .57, .44)], X, .006)
    p.box((0, .6445, 0), (.05, .008, .84), 'rubber', '1f2122', .001)
    for z in (-.44, .44):                              # angles that keep it in place
        section(p, (-.03, .665, z), (.03, .665, z), 'L', .04, .04, .003, 'galvanised', zinc)


def duct_elbow(p):
    """A bend of five gores from running along x to coming down through the roof, with its flashing."""
    r, w, h, n = .18, .8, .7, steps(p, 8, 4, 2)
    turnings = [i*math.pi/2/n for i in range(n+1)]
    c0 = Vector((0, h/2-(r+h/2), 0))
    ring = lambda a, q, z: c0+Vector((math.sin(a)*q, math.cos(a)*q, z))
    v, f = [], []
    for a in turnings:
        v += [ring(a, r, -w/2), ring(a, r+h, -w/2), ring(a, r+h, w/2), ring(a, r, w/2)]
    for i in range(n):
        f += [(4*i+k, 4*i+(k+1) % 4, 4*i+4+(k+1) % 4, 4*i+4+k) for k in range(4)]
    p.shape(v, f, 'galvanised', GALV)
    if p.detail < 2:
        for k in (1, 3, 5, 7) if n == 8 else (1, 3):  # the standing seams of its gores
            a = turnings[k]
            for q, z, s, t in ((r+h+.006, 0, (.006, .014, w+.02), 0), (r-.006, 0, (.006, .014, w+.02), 0)):
                p.box(ring(a, q, z), s, 'galvanised', 'aeb5b8', .001, turn(z=-math.degrees(a)))
            for z in (-w/2-.005, w/2+.005):
                p.box(ring(a, r+h/2, z), (.006, h, .012), 'galvanised', 'aeb5b8', .001, turn(z=-math.degrees(a)))
    for s in (-1, 1):
        crimped(p, Vector((-.30, h/2, s*w/2)), (.60, h), turn(y=0 if s > 0 else 180))
        crimped(p, Vector((-.30, h/2+s*h/2, 0)), (.60, w), turn(x=-90*s))
    flanges(p, -.014, h, w, both=True)
    panel(p, (-.586, h/2, 0), (w+.066, h+.066), .003, 'galvanised', 'aeb5b8', [(0, 0, w-.004, h-.004)], turn(y=90))
    x, low = r+h/2, -.93
    rbox(p, (x, (c0.y+low)/2, 0), (h, c0.y-low, w), 'galvanised', GALV, .003, 0)
    flanges(p, x, h, w, c0.y-.03, Y)
    p.outline([(-.48, 0), (-.46, .05), (-.36, .09), (.36, .09), (.46, .05), (.48, 0)], .96, (x, low+.25, 0), IDENT, 'galvanised', 'aeb5b8', .003)
    p.box((x, low+.33, 0), (h+.02, .03, w+.02), 'rubber', '26282a', .008)
    for s in (-1, 1):
        p.drip((x+h/2, .2, s*.3), .05, .5, .6)
        p.drip((.2, h/2, s*w/2), .05, .5, .5, .2)
    p.dent(ring(.8, r+h*.6, w/2), .12, .008)


def duct_mouth(p):
    """The end of a duct: rain hood, deep slats and a net against birds."""
    zinc = GALV
    for z in (-.499, .499):
        crimped(p, Vector((0, .45, z)), (.70, .90), turn(y=0 if z > 0 else 180))
    crimped(p, Vector((-.35, .45, 0)), (1.0, .90), turn(y=-90))
    p.box((0, .004, 0), (.70, .008, 1.0), 'galvanised', zinc, 0)
    for z in (-.49, .49):
        section(p, (.345, 0, z), (.345, .90, z), 'L', .05, .05, .004, 'galvanised', 'aeb5b8', X)
    panel(p, (.351, .46, 0), (1.03, .93), .004, 'aluminium', 'b9bfc2', [(0, 0, .91, .80)], turn(y=90), bevel=.001)
    louvre(p, (.372, .46, 0), (.90, .79), 9, 'aluminium', 'c1c7ca', turn(y=90), 42, .055, .028, None)
    p.box((.300, .46, 0), (.004, .80, .91), 'plastic', '1b1d1f', 0)
    grille(p, (.312, .46, 0), (.90, .79), turn(y=90), 26, 22, .0011, 'galvanised', '8d9498', 0)
    p.outline([(-.41, .895), (-.41, .87), (-.402, .87), (-.402, .90), (.60, .905), (.655, .86), (.661, .865), (.606, .915), (-.41, 1.02)], 1.12, (0, 0, 0), IDENT, 'galvanised', 'b4bbbe', .001)
    for z in (-.50, .50):
        p.beam((.36, .62, z), (.60, .88, z), .025, .004, 'galvanised', 'aeb5b8', .001)
        p.bolts([(.375, .64, z+math.copysign(.004, z)), (.585, .865, z+math.copysign(.004, z))], Z*math.copysign(1, z), .006)
    screws(p, [(.353, y, s*.49) for y in (.06, .32, .60, .86) for s in (-1, 1)], X, .005)
    panel(p, (-.366, .37, 0), (.866, .766), .003, 'galvanised', 'aeb5b8', [(0, 0, .79, .69)], turn(y=-90))
    for a in (-1, 1):
        for b in (-1, 1):
            p.box((-.366, .37+a*.368, b*.418), (.018, .034, .034), 'galvanised', '9aa1a5', .002)
    plate(p, (.0, .30, .509), (.16, .10), IDENT, 'plate_motor')
    p.drip((.2, .88, .5), .06, .5, .7, .2)
    p.drip((-.2, .88, .5), .05, .4, .5)
    p.drip((.35, .06, .2), .06, .05, .8)
    p.dent((.05, .62, .5), .10, .008)
    p.grime((.36, .06, 0), .5, .6)


def turbine(p):
    """A wind extractor over its shaft: curved vanes riveted to their rings, neck, curb and side vents."""
    p.box((0, .42, 0), (.95, .84, .95), 'plaster', 'd2cec2', .015)
    p.box((0, .885, 0), (1.14, .07, 1.14), 'concrete', 'aca89e', .010)
    p.box((0, .845, 0), (1.06, .02, 1.06), 'concrete', '8d8a82', 0)
    p.box((0, .03, 0), (.99, .10, .99), 'coating', '8fb5a0', .012)
    for r in (0, 90, 180, 270):
        t = turn(y=r)
        louvre(p, t @ Vector((0, .5, .482)), (.48, .32), 6, 'lacquer', 'a9afb1', t, 40, .03, .03, DARK)
        screws(p, [t @ Vector((a*.255, .5+b*.175, .499)) for a in (-1, 1) for b in (-1, 1)], t @ Z, .005)
        p.drip(t @ Vector((.12, .33, .475)), .05, .28, .8, .25)
        p.drip(t @ Vector((-.32, .84, .475)), .06, .5, .6)
        p.grime(t @ Vector((0, .08, .475)), .5, .6)
    panel(p, (0, .925, 0), (.72, .72), .004, 'aluminium', 'b9bfc2', [(0, 0, .245)], turn(x=-90), bevel=.001)
    p.bolts([(a*.31, .929, b*.31) for a in (-1, 1) for b in (-1, 1)], Y, .009)
    p.lathe((0, .925, 0), Y, [(0, .30), (.012, .262), (.20, .252), (.212, .262), (.222, .262), (.222, .247), (0, .243)], 'aluminium', 'bfc5c8', closed=True)
    p.lathe((0, 1.02, 0), Y, [(-.006, .256), (0, .2635), (.006, .256)], 'aluminium', 'aab0b3', caps=False)
    prof = lambda t: (-.185+.385*t, .205+.135*math.sin(math.pi*(t*.86+.10))**.8)
    n = steps(p, 26, 15, 0)
    if n:
        p.lathe((0, 1.33, 0), Y, [(prof(k/5)[0], prof(k/5)[1]*.62) for k in range(6)], 'aluminium', '3a3f42', caps=False)
        for i in range(n):
            a = i*TAU/n

            def vane(u, v, a=a):
                y, r = prof(u)
                b = a+v*TAU/n*1.55
                q = r-.050*(1-v)**1.4+.012*math.sin(v*math.pi)
                return (math.cos(b)*q, 1.33+y, math.sin(b)*q)
            surface(p, vane, steps(p, 7, 4), steps(p, 3, 1), 'aluminium', 'd2d7d9', .0016 if p.detail == 0 else 0)
            if p.detail == 0:
                for t in (.03, .97):
                    y, r = prof(t)
                    b = a+.9*TAU/n*1.55
                    p.lathe((math.cos(b)*(r+.001), 1.33+y, math.sin(b)*(r+.001)), (math.cos(b), 0, math.sin(b)), [(0, .0045), (.002, .0035), (.003, .001)], 'aluminium', 'b4babd', 7)
    else:
        p.lathe((0, 1.33, 0), Y, [prof(k/4) for k in range(5)], 'aluminium', 'b4babd')
    p.lathe((0, 1.33+prof(0)[0], 0), Y, [(-.012, .196), (-.012, .216), (.010, .214), (.010, .196)], 'aluminium', 'c9ced1', closed=True)
    y, r = prof(1)
    p.lathe((0, 1.33+y, 0), Y, [(-.006, r+.006), (.010, r+.008), (.022, r*.8), (.040, r*.4), (.046, .03), (.060, .028), (.068, .012), (.068, .001)], 'aluminium', 'c9ced1', caps=False)
    p.rusty((0, .93, .30), .10, .4)


def tank(p):
    """The yellow water tank of every roof there: 3 t of ribbed plastic on its stand, with lid, float, level and drains."""
    p.size = 1024
    c, grey, zinc = 'd9a92b', '6f787c', 'a9b0b3'
    for x in (-.62, .62):
        for z in (-.62, .62):
            section(p, (x, .02, z), (x, .47, z), 'L', .08, .08, .008, 'lacquer', grey, X)
            p.box((x, .012, z), (.20, .014, .20), 'galvanised', zinc, .002)
            p.box((x, .003, z), (.30, .05, .30), 'concrete', 'aaa79f', .01)
            p.bolts([(x+a*.07, .032, z+b*.07) for a in (-1, 1) for b in (-1, 1)], Y, .009)
            p.rusty((x, .06, z), .09, .9)
    for s in (-.62, .62):
        section(p, (-.71, .50, s), (.71, .50, s), 'C', .05, .08, .006, 'lacquer', grey)
        section(p, (s, .50, -.60), (s, .50, .60), 'C', .05, .08, .006, 'lacquer', grey)
        p.beam((s, .08, -.58), (s, .44, .56), .04, .006, 'lacquer', grey, .001)
        p.beam((-.58, .08, s), (.56, .44, s), .04, .006, 'lacquer', grey, .001)
    for k in (-.3, 0, .3):
        section(p, (k, .50, -.60), (k, .50, .60), 'C', .04, .07, .005, 'lacquer', grey)
    p.box((0, .553, 0), (1.5, .022, 1.5), 'chequer', '868d90', .002)
    prof = [(0, .74), (.012, .79), (.045, .815)]
    for k in range(5):
        y = .08+k*.27
        prof += [(y, .82), (y+.165, .82), (y+.182, .812), (y+.196, .794), (y+.226, .794), (y+.240, .812)]
    prof += [(1.43, .82), (1.475, .812), (1.51, .785), (1.60, .66), (1.70, .50), (1.735, .43), (1.745, .36)]
    p.lathe((0, .565, 0), Y, prof, 'plastic', c, 48)
    p.lathe((0, 2.305, 0), Y, [(-.01, .34), (.03, .34), (.034, .30), (.05, .30)], 'plastic', c, caps=False)
    p.lathe((0, 2.335, 0), Y, [(0, .325), (.0, .355), (.065, .352), (.080, .335), (.092, .28), (.115, .10), (.118, .001)], 'plastic', 'b8871c', caps=False)
    for k in range(steps(p, 24, 0)):
        a = k*TAU/24
        p.box((math.cos(a)*.354, 2.367, math.sin(a)*.354), (.010, .055, .022), 'plastic', 'b8871c', .002, turn(y=-math.degrees(a)))
    for a in (.5, 2.6, 4.7):                            # clips of the lid, moulded gussets of the shoulder
        v = Vector((math.cos(a), 0, math.sin(a)))
        p.box(v*.36+Y*2.36, (.02, .09, .04), 'galvanised', zinc, .002, turn(y=-math.degrees(a)))
    for k in range(8):
        a = k*TAU/8+.2
        v = Vector((math.cos(a), 0, math.sin(a)))
        p.beam(v*.775+Y*2.09, v*.52+Y*2.255, .035, .022, 'plastic', c, .006)
    p.seam((.0, .60, .821), (.0, 2.0, .821), .006, -.0015)
    p.seam((.0, .60, -.821), (.0, 2.0, -.821), .006, -.0015)
    # The sight glass, the name, the plate.
    p.pipe([(.36, .86, .735), (.375, .86, .775), (.375, 1.86, .775), (.36, 1.86, .735)], .011, 'black_glass', '9fb4b0', bend=.02)
    for y in (.86, 1.86):
        p.cyl((.363, y, .75), Vector((.44, 0, .90)), .022, .05, 'plastic', '2f3437', bevel=.003)
    plate(p, (-.02, 1.10, .826), (.24, .15), turn(), 'plate_water', rivets=False)
    # Pipes: in with its float valve, out with valve and union, overflow, drain.
    p.pipe([(.76, .70, .10), (1.0, .70, .10), (1.0, .09, .10), (1.35, .09, .10)], .032, 'galvanised', 'b4babd', bend=.07)
    p.lathe((.815, .70, .10), X, [(0, .07), (.018, .07), (.018, .052), (.05, .052)], 'plastic', '2f3437')
    for y in (.36, .54):
        p.lathe((1.0, y, .10), Y, [(-.022, .046), (.022, .046)], 'galvanised', 'a4abae', 8, exact=True)
    p.lathe((1.0, .45, .10), Y, [(-.05, .038), (-.03, .046), (.03, .046), (.05, .038)], 'lacquer', '2f5f8f')
    p.cyl((1.055, .45, .10), X, .012, .05, 'chrome', 'c9a05a', bevel=.001)
    p.box((1.085, .47, .10), (.012, .13, .022), 'lacquer', 'b2261d', .004, turn(x=20))
    p.pipe([(.70, 1.94, .3), (1.0, 1.94, .3), (1.0, .06, .3), (1.35, .06, .3)], .026, 'plastic', '8f9698', bend=.06)
    p.lathe((.755, 1.94, .3), X, [(0, .055), (.014, .055), (.014, .042), (.04, .042)], 'plastic', '2f3437')
    for y in (.8, 1.4):
        p.beam((.80, y, .3), (.99, y, .3), .025, .006, 'galvanised', zinc, .001)
        p.lathe((1.0, y, .3), Y, [(-.012, .0275), (-.012, .031), (.012, .031), (.012, .0275)], 'galvanised', zinc, closed=True)
    p.pipe([(.55, .62, -.55), (.66, .62, -.66), (.66, .12, -.66), (.72, .03, -.95)], .02, 'plastic', '8f9698', bend=.05)
    curve(p, [(.33, 2.30, .1), (.5, 2.33, .05), (.75, 2.12, -.05), (.86, 1.9, -.08), (.86, 1.0, -.08), (.9, .3, -.1), (1.1, .02, -.2)], .008, 'rubber', '1e2022')
    # Ladder, standing off the tank.
    for z in (-.18, .18):
        section(p, (-.90, .02, z), (-.90, 2.12, z), 'L', .035, .035, .004, 'galvanised', 'b4babd', X)
        for y in (.62, 1.9):
            p.beam((-.90, y, z), (-.79, y, z*1.0), .03, .005, 'galvanised', 'b4babd', .001)
    for k in range(7):
        p.cyl((-.90, .25+k*.28, 0), Z, .012, .355, 'galvanised', 'b4babd', bevel=0)
    for k in range(7):
        a = k*.9
        p.drip((math.cos(a)*.82, 2.02, math.sin(a)*.82), .05, .5, .55)
        p.grime((math.cos(a)*.80, .60, math.sin(a)*.80), .25, .6)
    p.drip((.80, .68, .1), .03, .14, .8, .6)


def antenna(p):
    """A mast of 5.8 m with two aerials, amplifier, lightning rod and guys on their turnbuckles."""
    zinc = 'b9bfc3'
    p.box((0, .1, 0), (.6, .2, .6), 'concrete', 'a8a59d', .018)
    p.box((0, .206, 0), (.30, .012, .30), 'galvanised', zinc, .002)
    p.bolts([(a*.11, .213, b*.11) for a in (-1, 1) for b in (-1, 1)], Y, .012)
    for k in range(4):
        p.outline([(.034, 0), (.13, 0), (.034, .16)], .008, (0, .212, 0), turn(y=k*90), 'galvanised', zinc, .001)
    p.lathe((0, .2, 0), Y, [(0, .035), (2.9, .035), (2.9, .041), (3.05, .041), (3.05, .028), (5.6, .026), (5.605, .001)], 'galvanised', zinc, caps=False)
    p.bolts([(0, 3.13, .042), (0, 3.21, .042)], Z, .008)
    p.lathe((0, 3.42, 0), Y, [(-.02, .03), (-.02, .05), (.02, .05), (.02, .03)], 'galvanised', '9aa1a5', closed=True)
    for i in range(3):
        a = i*TAU/3+.4
        v = Vector((math.cos(a), 0, math.sin(a)))
        q, top = v*1.5+Y*.12, v*.07+Y*3.42
        p.ring(top-v*.005, Y, .014, .004, 'galvanised', zinc)
        d = (top-q).normalized()
        p.pipe([q+d*.42, top], .0035, 'steel', '8d9498', bend=-1, caps=False)
        p.pipe([q, q+d*.12], .006, 'galvanised', zinc)                  # turnbuckle
        p.pipe([q+d*.30, q+d*.43], .006, 'galvanised', zinc)
        side = d.cross(Y).normalized()
        for s in (-1, 1):
            p.pipe([q+d*.11+side*s*.011, q+d*.31+side*s*.011], .0045, 'galvanised', zinc)
        for s in (.11, .31):
            p.cyl(q+d*s, d, .017, .03, 'galvanised', zinc, bevel=.003)
        for k in range(3):
            p.box(q+d*(.47+k*.05), (.018, .016, .022), 'galvanised', '9aa1a5', .003, facing(d))
        p.box(v*1.5+Y*.04, (.18, .10, .18), 'concrete', 'a5a29a', .012)
        p.ring(v*1.5+Y*.105, side, .022, .007, 'galvanised', zinc)
        p.rusty(v*1.5+Y*.09, .05, .8)
    for y, a, size in ((5.45, 20, 1.), (4.62, 65, .8)):                 # Yagis: boom, dipole, reflector, insulators
        r = turn(y=a)
        c = Vector((0, y, .045)) if a == 20 else Vector((0, y, -.045))
        at = lambda x, u, z: c+r @ Vector((x, u, z))
        section(p, at(-.42*size, 0, 0), at(1.05*size, 0, 0), 'box', .022, .022, .002, 'aluminium', 'c4cacc')
        for x in (-.425*size, 1.055*size):
            p.box(at(x, 0, 0), (.008, .025, .025), 'plastic', DARK, .001, r)
        for k in range(11):
            x, l = -.22+k*.122*size, (.60-.030*k)*size
            if k == 1:
                p.pipe([at(x, .03, -l/2), at(x, .03, l/2), at(x+.02, .055, l/2), at(x+.02, .055, -l/2), at(x, .03, -l/2)], .0055, 'aluminium', 'c4cacc', bend=.03)
                p.box(at(x, .045, 0), (.07, .05, .08), 'plastic', DARK, .008, r)
                continue
            p.cyl(at(x, .016, 0), r @ Z, .0045, l, 'aluminium', 'c4cacc', bevel=0)
            p.box(at(x, .016, 0), (.018, .014, .026), 'plastic', DARK, .002, r)
        for k in range(5):
            p.cyl(at(-.40*size, -.16+k*.08, 0), r @ Z, .0045, .62*size, 'aluminium', 'c4cacc', bevel=0)
        for s in (-1, 1):
            p.cyl(at(-.40*size, 0, s*.18*size), Y, .006, .36, 'aluminium', 'c4cacc', bevel=0)
        p.box((0, y, 0), (.075, .07, .012), 'galvanised', zinc, .002, r)
        for s in (-1, 1):
            p.pipe([at(-.034, s*.022, .01), at(-.034, s*.022, -.075), at(.034, s*.022, -.075), at(.034, s*.022, .01)], .004, 'galvanised', zinc, bend=.03)
        curve(p, [at(-.10, .03, .0), at(-.08, -.10, .0), Vector((0, y-.22, .04)), Vector((.02, y-.5, .035))], .0045, 'rubber', '1e2022')
    p.cyl((0, 6.0, 0), Y, .007, .42, 'steel', 'c4a070', bevel=0)
    p.lathe((0, 6.2, 0), Y, [(0, .007), (.06, .0006)], 'steel', 'c4a070')
    # Box with its door, cables down the mast in their ties.
    rbox(p, (.095, 1.5, 0), (.12, .30, .22), 'plastic', 'cdcfca', .012, .004, axis='z')
    p.seam((.156, 1.36, -.1), (.156, 1.64, -.1), .003, .002)
    lock(p, (.1555, 1.5, .085), turn(y=90), .008)
    p.picture('warn_volt', (.1558, 1.56, -.02), (.06, .06), turn(y=90))
    for y in (1.42, 1.58):
        p.lathe((0, y, 0), Y, [(-.009, .035), (-.009, .039), (.009, .039), (.009, .035)], 'galvanised', zinc, closed=True)
    for k in range(3):
        gland(p, (.07+k*.028, 1.35, 0), -Y, .005)
    for k, z in enumerate((.0, .014)):
        curve(p, [(.02, 5.0-k*.8, .036), (.030, 4.0, .034+z*.3), (.045, 2.6, .022+z), (.050, 1.9, .015+z), (.07+k*.028, 1.70, 0), (.07+k*.028, 1.65, 0)], .0045, 'rubber', '1e2022')
    curve(p, [(.126, 1.34, 0), (.13, 1.1, .01), (.055, .8, .02), (.05, .3, .03), (.2, .22, .08), (.33, .16, .12), (.36, .03, .14), (.8, .012, .2)], .006, 'rubber', '1e2022')
    curve(p, [(.036, 3.0, 0), (.042, 1.0, -.01), (.05, .3, -.02), (.32, .18, -.05), (.36, .02, -.08), (.9, .012, -.1)], .005, 'rubber', '3f7a3a')
    for y in (.6, 2.2, 2.7, 3.7, 4.2):
        p.lathe((.004, y, .004), Y, [(-.004, .036), (-.004, .052 if y < 3 else .040), (.004, .052 if y < 3 else .040), (.004, .036)], 'plastic', DARK, closed=True)
    p.drip((0, .2, .28), .08, .12, .8, .7)
    p.rusty((0, .21, 0), .16, .6)


def dish(p, r=.55):
    """An offset dish of pressed steel: rolled rim, ribs behind, arm, converter, mount with its scales."""
    zinc, white = 'b9bfc3', 'dcdcd6'
    p.box((0, .05, 0), (.5, .1, .5), 'concrete', 'a8a59d', .014)
    p.box((0, .105, 0), (.24, .010, .24), 'galvanised', zinc, .001)
    p.bolts([(a*.085, .110, b*.085) for a in (-1, 1) for b in (-1, 1)], Y, .010)
    p.pipe([(0, .105, -.10), (0, .55, -.10), (0, .86, -.10)], .030, 'galvanised', zinc)
    p.lathe((0, .86, -.10), Y, [(0, .031), (.006, .026), (.008, .001)], 'plastic', DARK, caps=False)
    for s in (-1, 1):
        p.pipe([(s*.17, .115, .12), (s*.02, .56, -.09)], .011, 'galvanised', zinc)
    aim = Vector((0, .42, 1)).normalized()
    f, c = facing(aim), Vector((0, .98, .10))
    n, m = steps(p, 40, 20, 12), steps(p, 9, 4, 2)

    def bowl(u, v, back=0.):
        a, q = u*TAU, max(.0001, v)
        y = (q*q)*r*.30-back*(1-.0*q)
        return c+f @ Vector((math.cos(a)*q*r*.94, y, math.sin(a)*q*r*1.03))
    surface(p, bowl, n, m, 'lacquer', white, .005, around=True)
    if p.detail < 2:
        rim = [bowl(k/n, 1.004) for k in range(n)]
        p.pipe(rim+[rim[0]], .009, 'lacquer', white, bend=-1, caps=False)
    for k in range(steps(p, 8, 0)):                    # pressed ribs
        a = k/8+.06
        p.pipe([bowl(a, v, .008) for v in (.32, .5, .7, .9)], .010, 'lacquer', white, bend=-1)
    p.seam(bowl(0, .5), bowl(.5, .5), .004, .001)
    # Mount: back plate, U bracket with slots, bolts, clamp on the pole.
    back = c-aim*.03
    rot = f @ turn(x=-90)
    rbox(p, back, (.22, .22, .012), 'galvanised', zinc, .03, .002, rot, 'z')
    p.bolts([back+rot @ Vector((a*.08, b*.08, .04)) for a in (-1, 1) for b in (-1, 1)], aim, .006)
    for s in (-1, 1):
        p.outline([(-.02, -.10), (.09, -.07), (.135, -.02), (.135, .05), (.09, .07), (-.02, .09)], .004, (s*.052, .87, -.03), turn(y=90), 'galvanised', zinc, .001)
        p.bolts([(s*.056, .87, -.10), (s*.056, .93, -.09), (s*.056, .86, -.02)], X*s, .008)
    p.box((0, .80, -.10), (.105, .05, .085), 'galvanised', '9aa1a5', .004)
    # Arm and converter.
    foot, tip = bowl(.75, 1.02), c+f @ Vector((0, r*.98, -r*.55))
    knee = foot+aim*.02-Y*.03
    section(p, back-Y*.10, knee, 'box', .024, .024, .002, 'galvanised', zinc)
    section(p, knee, tip-aim*.02, 'box', .024, .024, .002, 'galvanised', zinc)
    look = (c-tip).normalized()
    p.lathe(tip, look, [(-.10, .02), (-.08, .028), (-.01, .028), (.0, .022), (.03, .022), (.036, .034), (.062, .036), (.064, .001)], 'plastic', 'd4d5cf', caps=False)
    p.lathe(tip, look, [(-.03, .031), (-.03, .035), (.005, .035), (.005, .031)], 'plastic', DARK, closed=True)
    p.cyl(tip-look*.07-Y*.035, Y, .006, .03, 'chrome', 'c9a05a', bevel=.001)
    curve(p, [tip-look*.07-Y*.05, tip-Y*.09-aim*.03, knee.lerp(tip, .5)-Y*.022, knee-Y*.02, back-Y*.16, Vector((.035, .55, -.10)), Vector((.05, .16, -.08)), Vector((.16, .108, .02)), Vector((.27, .06, .08)), Vector((.33, .012, .1)), Vector((.6, .01, .12))], .0045, 'rubber', '1e2022')
    for y in (.35, .62):
        p.lathe((.004, y, -.10), Y, [(-.004, .030), (-.004, .043), (.004, .043), (.004, .030)], 'plastic', DARK, closed=True)
    p.drip(bowl(.25, .95), .03, .4, .4, .1)
    p.drip((0, .10, .25), .06, .08, .8, .6)
    p.rusty(back, .1, .7)
    p.grime(bowl(.75, .8), .3, .5)


LINES = ((-.34, .085, 'foil', 'c3c9cb'), (-.08, .085, 'foil', 'c3c9cb'), (.16, .06, 'lacquer', '2c7a4b'))


def stand(p, x, wide=1.):
    """Rubber foot, channel and a strap over each line."""
    rbox(p, (x, .04, 0), (.15, .08, wide), 'rubber', '2a2d2f', .03, .008, axis='z')
    section(p, (x, .1005, -wide*.49), (x, .1005, wide*.49), 'strut', .041, .041, .0025, 'galvanised', 'aab1b4')
    for z in (-wide*.49, wide*.49):
        p.box((x, .1005, z*1.004), (.043, .043, .004), 'plastic', 'c2371f', .001)
    for z, r, *_ in LINES:
        saddle(p, (x, .1215+r, z), X, r+.0035, Y, .022)
    for z, r in ((.34, .022), (.42, .017)):
        saddle(p, (x, .1215+r, z), X, r, Y, .015)


def pipes(p, length=3.):
    """Two lagged lines of chilled water, the fire main and two conduits, on low stands. 3 m."""
    for x in (-length/2+.35, length/2-.35):
        stand(p, x)
        p.grime((x, .03, .5), .15, .7)
    for z, r, m, c in LINES:
        p.cyl((0, .1215+r, z), X, r, length, m, c, bevel=0)
    for z in (-.34, -.08):                                # the jacket: laps with their screws, straps
        for k in range(3):
            x = -1.0+k+(.2 if z > -.2 else 0)
            p.lathe((x, .2065, z), X, [(-.025, .0852), (-.025, .0872), (.012, .0880), (.022, .0868), (.024, .0852)], 'foil', 'b9bfc2', caps=False)
            for a in range(steps(p, 6, 0)):
                v = Vector((0, math.cos(a*TAU/6+.3), math.sin(a*TAU/6+.3)))
                p.lathe(Vector((x-.008, .2065, z))+v*.0872, v, [(0, .004), (.002, .003), (.0025, .0005)], 'galvanised', '8d9498', 7, caps=False)
        for x in (-.6, .4, 1.3):
            p.lathe((x, .2065, z), X, [(-.0065, .0852), (-.0065, .0868), (.0065, .0868), (.0065, .0852)], 'galvanised', 'a4abae', caps=False)
            p.box((x, .2065+.0885, z), (.018, .006, .022), 'galvanised', '8d9498', .001)
        p.seam((-1.5, .2065+.070, z+.050), (1.5, .2065+.070, z+.050), .004, -.001)
        p.dent((.75 if z < -.2 else -.3, .28, z+.03), .06, .008)
        p.dent((-.8 if z < -.2 else 1.1, .24, z-.07), .05, .006)
        # What flows, and which way, on a band round them.
        p.picture('strip_water', (.12, .2065, z+.0868), (.56, .035), IDENT)
    for x in (-.55, .95):                                 # the grooved couplings of the main
        p.lathe((x, .1815, .16), X, [(-.028, .062), (-.026, .073), (.026, .073), (.028, .062)], 'lacquer', 'a83226')
        for s in (-1, 1):
            p.box((x, .1815, .16+s*.080), (.034, .028, .030), 'lacquer', 'a83226', .005)
            p.bolts([(x, .1985, .16+s*.082)], Y, .0065)
    p.picture('strip_fire', (.2, .1815, .2212), (.52, .034), IDENT)
    for z, r in ((.34, .022), (.42, .017)):
        p.cyl((0, .1215+r, z), X, r, length, 'galvanised', 'b4babd', bevel=0)
        for x in (-.25, 1.2):
            p.lathe((x, .1215+r, z), X, [(-.035, r+.004), (.035, r+.004)], 'galvanised', 'a4abae', bevel=.0015)
            p.lathe((x+.022, .1215+r*2+.003, z), Y, [(0, .0035), (.004, .0035)], 'galvanised', '8d9498', 6, exact=True)
    for x in (-1.1, -.2, .7):
        p.drip((x, .24, .22), .02, .06, .6, .6)


def pipes_bend(p):
    """The same lines turning up at the end of the run, into a wall through their plates."""
    for z, r, m, c in LINES:
        x, y, h = .3, .1215+r, 1.1+z*.4
        p.pipe([(-.6, y, z), (x, y, z), (x, h, z), (x+.62, h, z)], r, m, c, bend=.22)
        p.lathe((x+.605, h, z), X, [(0, r+.055), (.006, r+.055), (.010, r+.048), (.010, r)], 'galvanised', 'aab1b4', caps=False)
        p.lathe((x+.60, h, z), X, [(-.012, r+.002), (-.004, r+.014), (.004, r+.018)], 'rubber', '3a3d3f', caps=False)
        p.bolts([Vector((x+.612, h+math.cos(a)*(r+.040), z+math.sin(a)*(r+.040)))-X*.018 for a in (.8, 2.35, 3.95, 5.5)], -X, .005)
        if m == 'foil':                                   # the gores of its elbows
            for cx, cy, a0, s in ((x-.22, y+.22, -90, 1), (x+.22, h-.22, 180, -1)):
                for k in range(steps(p, 4, 0)):
                    a = math.radians(a0+s*(k+.5)*22.5)
                    c_ = Vector((cx+math.cos(a)*.22, cy+math.sin(a)*.22, z))
                    p.lathe(c_, Vector((-math.sin(a), math.cos(a), 0)), [(-.006, r+.0002), (-.003, r+.003), (.003, r+.003), (.006, r+.0002)], 'foil', 'aab0b3', caps=False)
            for q, d in ((Vector((-.35, y, z)), X), (Vector((x, .55, z)), Y), (Vector((x+.45, h, z)), X)):
                p.lathe(q, d, [(-.0065, r), (-.0065, r+.002), (.0065, r+.002), (.0065, r)], 'galvanised', 'a4abae', caps=False)
        else:
            for q, d in ((Vector((.05, y, z)), X), (Vector((x, .38, z)), Y), (Vector((x, h-.26, z)), Y)):
                p.lathe(q, d, [(-.028, r+.002), (-.026, r+.013), (.026, r+.013), (.028, r+.002)], 'lacquer', 'a83226')
    for z, r in ((.34, .022), (.42, .017)):
        p.pipe([(-.6, .1215+r, z), (.3, .1215+r, z), (.3, .9, z), (.92, .9, z)], r, 'galvanised', 'b4babd', bend=.1)
        p.lathe((.905, .9, z), X, [(0, r+.018), (.008, r+.018)], 'galvanised', 'a4abae', 8, exact=True)
    # The frame that holds them upright.
    section(p, (.355+.045, .70, -.46), (.355+.045, .70, .47), 'strut', .041, .041, .0025, 'galvanised', 'aab1b4', -X)
    for z in (-.44, .46):
        section(p, (.42, .0, z), (.42, .72, z), 'strut', .041, .041, .0025, 'galvanised', 'aab1b4', X)
        p.box((.42, .005, z), (.14, .010, .14), 'galvanised', '9aa1a5', .001)
        p.bolts([(.42+a*.05, .011, z+b*.05) for a in (-1, 1) for b in (-1, 1)], Y, .006)
    p.drip((.92, 1.0, -.1), .1, .05, .5)


def valve(p):
    """A pair of gate valves in the lagged lines: bodies, bonnets, yokes, spoked wheels, tags."""
    for i, z in enumerate((-.34, -.08)):
        c = Vector((0, .2065, z))
        body = '24606e'
        p.lathe(c, X, [(-.155, .062), (-.12, .066), (-.075, .092), (0, .104), (.075, .092), (.12, .066), (.155, .062)], 'lacquer', body, caps=False)
        for s in (-1, 1):
            flange(p, c+X*s*.172, X, .088, 'lacquer', body, 8, .018)
            p.lathe(c+X*s*.205, X*s, [(0, .090), (.02, .088), (.05, .0875)], 'foil', 'b9bfc2', caps=False)
        p.lathe(c+Y*.05, Y, [(0, .078), (.055, .070), (.065, .098), (.083, .098), (.083, .001)], 'lacquer', body, caps=False)
        p.lathe(c+Y*.135, Y, [(0, .098), (.018, .098), (.026, .070), (.075, .042), (.12, .036), (.13, .046), (.145, .046), (.145, .001)], 'lacquer', body, caps=False)
        p.bolts([c+Vector((math.cos(a*TAU/6)*.084, .158, math.sin(a*TAU/6)*.084)) for a in range(6)], Y, .009)
        for s in (-1, 1):
            p.pipe([c+Vector((s*.030, .27, 0)), c+Vector((s*.042, .33, 0)), c+Vector((s*.018, .40, 0))], .009, 'lacquer', body)
        p.cyl(c+Y*.37, Y, .009, .22, 'chrome', 'c4b48a', bevel=.001)
        w = c+Y*.405
        p.lathe(w, Y, [(-.018, .022), (.012, .022), (.018, .016)], 'lacquer', 'b2261d')
        p.ring(w, Y, .105, .0095, 'lacquer', 'b2261d', 32, 8)
        for k in range(5):
            v = Vector((math.cos(k*TAU/5+i), 0, math.sin(k*TAU/5+i)))
            p.pipe([w+v*.018, w+v*.06+Y*.010, w+v*.10], .0065, 'lacquer', 'b2261d')
        p.lathe(w+Y*.018, Y, [(0, .013), (.009, .013)], 'galvanised', 'a4abae', 6, exact=True)
        p.pipe([c+Vector((.02, .27, .045)), c+Vector((.03, .21, .085))], .0012, 'galvanised', 'a4abae')
        p.picture('tag_check', c+Vector((.03, .155, .118)), (.06, .09), turn(x=-14), double=True)
        p.rusty(c+Y*.14, .09, .7)
        for s in (-1, 1):
            p.rusty(c+X*s*.17-Y*.08, .07, .8)
        p.grime(c-Y*.08, .12, .6)


def railing(p, length=2.4):
    """Galvanised tube, 1.10 high: welded knees, base plates with anchors, kick plate."""
    zinc = 'c4cacd'
    for x in (-length/2, 0, length/2):
        p.cyl((x, .54, 0), Y, .0213, 1.08, 'galvanised', zinc, bevel=0)
        p.box((x, .005, 0), (.13, .010, .13), 'galvanised', 'b4babd', .001)
        p.lathe((x, .010, 0), Y, [(0, .029), (.007, .0215)], 'galvanised', 'a4abae', caps=False)
        for a in (-1, 1):
            for b in (-1, 1):
                p.bolts([(x+a*.045, .012, b*.045)], Y, .0075)
                if p.detail == 0:
                    p.cyl((x+a*.045, .026, b*.045), Y, .0045, .02, 'galvanised', 'a4abae', bevel=0)
        for y, r in ((1.1, .0243), (.62, .017)):
            p.lathe((x, y, 0), X, [(-.028, r), (-.024, r+.0025), (.024, r+.0025), (.028, r)], 'galvanised', 'b4babd', caps=False)
        p.lathe((x, 1.068, 0), Y, [(0, .0215), (.012, .027)], 'galvanised', 'a4abae', caps=False)
        p.beam((x, .09, .0235), (x, .09, .0275), .05, .09, 'galvanised', 'a4abae', .001)
        p.bolts([(x, .075, .034), (x, .105, .034)], Z, .005)
        p.rusty((x, .01, 0), .07, .8)
        p.drip((x, .01, .065), .03, .01, .5, .8)
    for y, r in ((1.1, .0243), (.62, .017)):
        p.cyl((0, y, 0), X, r, length, 'galvanised', zinc, bevel=0)
    p.box((0, .09, .030), (length-.006, .12, .004), 'galvanised', 'c0c6c8', .001)
    for y in (.148, .032):
        p.box((0, y, .026), (length-.006, .004, .010), 'galvanised', 'c0c6c8', .001)
    p.dent((.6, 1.1, .02), .06, .004)
    p.dent((-.7, .09, .032), .08, .005)


def screen(p, length=2.4, h=2.):
    """Aluminium louvres that hide the machines from the street: posts, blades in their clips, struts."""
    alu = 'd4d8d6'
    for x in (-length/2+.04, length/2-.04):
        section(p, (x, .01, 0), (x, h, 0), 'box', .08, .10, .004, 'lacquer', 'c9cdcb', Z)
        rbox(p, (x, h+.006, 0), (.086, .014, .106), 'plastic', '3a3e41', .008, .002)
        p.box((x, .007, 0), (.20, .014, .24), 'galvanised', 'aab1b4', .001)
        p.bolts([(x+a*.07, .015, b*.09) for a in (-1, 1) for b in (-1, 1)], Y, .009)
        section(p, (x, h*.72, -.055), (x, .05, -.62), 'box', .045, .045, .003, 'galvanised', 'aab1b4', Z)
        for y, z in ((h*.72, -.055), (.05, -.62)):
            p.box((x, y, z), (.062, .11, .05), 'galvanised', '9aa1a5', .002)
            p.bolts([(x+s*.032, y, z) for s in (-1, 1)], X, .008)
        p.box((x, .007, -.64), (.18, .014, .16), 'galvanised', 'aab1b4', .001)
        p.bolts([(x+a*.06, .015, -.64+b*.05) for a in (-1, 1) for b in (-1, 1)], Y, .008)
        p.rusty((x, .02, 0), .10, .7)
    n = (15, 15, 8)[p.detail]
    step = (h-.18)/n
    for k in range(n):                                 # each blade an aerofoil, extruded
        y = .14+(k+.5)*step
        w = step*1.12
        prof = [(-w/2, 0), (-w*.42, .007), (-w*.15, .013), (w*.2, .011), (w*.5, .002), (w*.5, -.002), (w*.2, -.007), (-w*.15, -.009), (-w*.42, -.006)] if p.detail == 0 else [(-w/2, -.004), (-w/2, .006), (w/2, .003), (w/2, -.003)]
        p.outline(prof, length-.17, (0, y, 0), turn(x=0) @ turn(y=90) @ turn(z=48), 'lacquer', alu, 0)
        if p.detail == 0:
            for s in (-1, 1):
                p.box((s*(length/2-.084), y, 0), (.006, w*.62, .07), 'plastic', '3a3e41', .001, turn(x=-42))
    p.box((0, .075, 0), (length-.16, .035, .07), 'lacquer', alu, .002)
    p.box((0, h-.018, 0), (length-.16, .035, .07), 'lacquer', alu, .002)
    section(p, (0, .09, -.045), (0, h-.03, -.045), 'box', .035, .035, .003, 'lacquer', 'c9cdcb', Z)
    for x in (-.8, .1, .7):
        p.drip((x, h-.04, .04), .05, .6, .4)


def solar(p):
    """Two modules of 1.02 x 1.68 on a rack of channel, held down by blocks."""
    r, c = turn(x=-26), Vector((0, .62, 0))
    at = lambda x, y, z: c+r @ Vector((x, y, z))
    alu, zinc = 'c9cdd0', 'b4babd'
    flat = r @ turn(x=-90)                       # x across, y up the slope, z out of the glass
    for i in (-1, 1):
        m = lambda x, y, z, i=i: at(i*.53+x, y, -z)
        panel(p, m(0, 0, 0), (1.02, 1.68), .035, 'aluminium', alu, [(0, 0, .996, 1.656)], flat, bevel=.0012)
        panel(p, m(0, -.0165, 0), (1.0, 1.66), .002, 'aluminium', alu, [(0, 0, .95, 1.61)], flat)
        p.picture('solar', m(0, .0125, 0), (.998, 1.658), flat)
        p.box(m(0, .008, 0), (.998, 1.658, .004), 'plastic', 'e8e9e6', 0, flat)
        for x, z in ((-.36, .3), (.0, .3), (.36, .3)):        # the boxes of the diodes, below
            rbox(p, m(x, -.003, z), (.09, .06, .018), 'plastic', DARK, .008, .002, flat, 'z')
        for s, e in ((-1, .10), (1, -.10)):
            cable(p, m(s*.36, -.012, .3), m(s*.44, -.03, e), .0032, .05)
        for x in (-.505, .505):
            for z in (-.836, .836):
                p.screw(m(x, .0175, z), flat @ Z, .003)
        p.grime(m(0, .0175, -.83), .25, .8)
        p.drip(m(.2, .0175, -.80), .05, .3, .5)
    for z in (-.46, .46):                           # rails, with their clamps and their ends
        section(p, at(-1.12, -.040, z), at(1.12, -.040, z), 'strut', .041, .041, .0025, 'aluminium', 'c1c6c9', r @ Y)
        for x in (-1.121, 1.121):
            p.box(at(x, -.040, z), (.004, .043, .043), 'plastic', DARK, .001, r)
        for x in (-1.052, 0, 1.052):
            p.box(at(x, .0195, z), (.034 if x else .038, .004, .05), 'aluminium', 'd0d4d6', .001, r)
            p.box(at(x*1.008, 0, z), (.012, .038, .045), 'aluminium', 'd0d4d6', .001, r)
            p.bolts([at(x, .0235, z)], r @ Y, .005)
    cable(p, at(-.9, -.065, .42), at(.95, -.065, .42), .0035, .03, side=(0, 0, .01), n=16)
    for x in (-.6, -.15, .3, .7):
        p.box(at(x, -.062, .43), (.005, .02, .03), 'plastic', DARK, 0, r)
    for x in (-.8, .8):                             # the two frames
        a, b = at(x, -.085, -.80), at(x, -.085, .80)
        section(p, a, b, 'strut', .041, .041, .0025, 'galvanised', zinc, r @ Y)
        low, high = (a, b) if a.y < b.y else (b, a)
        base = lambda z: Vector((x, .102, z))
        section(p, base(low.z-.04*(1 if high.z > 0 else -1)), base(high.z*.95), 'strut', .041, .041, .0025, 'galvanised', zinc)
        leg = Vector((x+.043, high.y-.02, high.z*.93))
        section(p, (x+.043, .10, high.z*.93), leg, 'C', .036, .041, .003, 'galvanised', zinc, X)
        section(p, (x-.043, .10, 0), at(x-.043, -.09, high.z*.55), 'C', .036, .041, .003, 'galvanised', zinc, X)
        p.beam((x+.043, .13, low.z*.4), (x+.043, high.y*.72, high.z*.90), .03, .004, 'galvanised', zinc, .001)
        for q, n in ((leg-Y*.025, X), (Vector((x+.043, .115, high.z*.93)), X), (at(x-.043, -.105, high.z*.55), -X), (Vector((x-.043, .115, 0)), -X)):
            p.bolts([q+n*.021], n, .007)
        for z in (low.z*.90, high.z*.90):           # ballast, cast with its chamfer and its lifting slots
            p.box((x, .040, z), (.30, .08, .30), 'concrete', 'aaa79f', .012)
            p.box((x, .0835, z), (.10, .006, .12), 'galvanised', zinc, .001)
            p.bolts([(x+s*.035, .088, z+t*.045) for s in (-1, 1) for t in (-1, 1)], Y, .006)
            p.grime((x, .01, z), .2, .7)
            p.rusty((x, .085, z), .05, .5)
    cable(p, at(.95, -.065, .42), (1.0, .02, .75), .005, .06)
    cable(p, (.8, .12, .62), (.98, .02, .72), .004, .03, tint='5a7a2c')


def cabinet(p, w=.8, h=1.75, d=.38, tint='b9bfbd', b=.12):
    """An electrical board for outdoors: plinth, two doors with their seal, hinges, swing handle, vents, roof, conduits."""
    f, top, side = d/2, b+h, turn()
    p.box((0, b/2, 0), (w+.06, b, d+.06), 'concrete', 'a8a59d', .012)
    p.box((0, b+.022, 0), (w-.01, .044, d-.01), 'lacquer', '33393c', .002)
    rbox(p, (0, b+.044+(h-.044)/2, 0), (w, h-.044, d), 'lacquer', tint, .012, .003)
    rbox(p, (0, top+.018, .012), (w+.09, .026, d+.12), 'lacquer', tint, .012, .004)
    p.box((0, top+.004, .012), (w+.05, .008, d+.08), 'lacquer', '6f7678', 0)
    p.outline([(-w/2-.045, 0), (w/2+.045, 0), (0, .035)], d+.12, (0, top+.030, .012), IDENT, 'lacquer', tint, .002)
    for s in (-1, 1):
        x, dw = s*w/4, w/2-.012
        p.box((x, b+.044+(h-.06)/2, f+.0015), (dw-.012, h-.09, .005), 'rubber', '1d1f21', 0)
        rbox(p, (x, b+.044+(h-.06)/2, f+.013), (dw, h-.066, .020), 'lacquer', tint, .006, .003, axis='z')
        p.box((x, b+.044+(h-.06)/2, f+.0235), (dw-.10, h-.46, .003), 'lacquer', tint, .0012)
        for y in (.28, h/2, h-.22):
            hinge(p, (s*(w/2-.006), b+y, f+.024), Y, .085, .0075)
        louvre(p, (x, top-.16, f+.027), (dw-.13, .10), 6, 'lacquer', tint, IDENT, 38, .010, .010, '15171a')
        louvre(p, (x, b+.15, f+.027), (dw-.13, .10), 6, 'lacquer', tint, IDENT, 38, .010, .010, '15171a')
        screws(p, [(x+q*(dw/2-.018), y, f+.0235) for q in (-1, 1) for y in (b+.085, top-.045)], Z, .004)
        p.rusty((x+s*dw*.4, b+.07, f+.02), .05, .8)
        p.drip((x+s*.05, top-.02, f+.023), .03, .4, .45, .1)
        crease = s*(w/2)
        p.seam((crease, b+.2, -f+.06), (crease, top-.1, -f+.06), .006, .003)
        p.seam((crease, b+.2, f-.06), (crease, top-.1, f-.06), .006, .003)
    swing(p, (.034, b+h*.52, f+.0235), IDENT, .13)
    p.picture('warn_volt', (-w/4, b+h*.70, f+.0256), (.15, .15))
    p.picture('label_volt', (-w/4, b+h*.70-.115, f+.0256), (.22, .055))
    plate(p, (w/4+.02, b+h*.72, f+.0252), (.17, .106), IDENT, 'plate_power')
    p.picture('tag_check', (w/4+.06, b+h*.42, f+.0256), (.08, .12))
    for k, x in enumerate((-.24, -.14, .16)):
        if x > -w/2+.05 and x < w/2-.05:
            p.lathe((x, top+.045, -.05), Y, [(0, .034), (.012, .034), (.012, .028), (.03, .028)], 'galvanised', 'a4abae')
            p.pipe([(x, top+.05, -.05), (x, top+.20, -.05), (x, top+.20, -f-.10)], .021, 'galvanised', 'b4babd', bend=.07)
    p.dent((w/2, b+h*.4, .05), .10, .005)
    p.dent((-w/4+.05, b+h*.28, f+.023), .07, .003)
    p.grime((0, b+.03, f), .5, .7)


def hatch(p):
    """The way up for the caretakers: curb with its flashing, a lid of chequer plate on hinges, padlock."""
    zinc = GALV
    p.box((0, .19, 0), (1.2, .38, 1.2), 'plaster', 'd2cec2', .015)
    p.box((0, .035, 0), (1.26, .09, 1.26), 'coating', '8fb5a0', .02)
    for r in (0, 90, 180, 270):
        t = turn(y=r)
        p.box(t @ Vector((0, .395, .622)), (1.28, .10, .008), 'galvanised', zinc, .002, t)
        p.box(t @ Vector((0, .3445, .630)), (1.28, .006, .020), 'galvanised', zinc, .001, t @ turn(x=30))
        screws(p, [t @ Vector((x, .385, .627)) for x in (-.5, -.17, .17, .5)], t @ Z, .006)
        p.drip(t @ Vector((.3, .34, .60)), .06, .25, .7, .2)
        p.drip(t @ Vector((-.35, .34, .60)), .05, .2, .5)
        p.grime(t @ Vector((0, .10, .61)), .5, .6)
    p.box((0, .447, 0), (1.27, .008, 1.27), 'galvanised', zinc, .002)
    p.box((0, .456, 0), (1.17, .012, 1.17), 'rubber', '1d1f21', 0)
    p.box((0, .466, 0), (1.18, .010, 1.18), 'chequer', '9aa1a4', .002)
    for r in (0, 90, 180, 270):
        t = turn(y=r)
        p.box(t @ Vector((0, .452, .592)), (1.186, .036, .006), 'galvanised', 'aab1b4', .001, t)
    for x in (-.4, .4):
        hinge(p, (x, .474, -.606), X, .13, .013)
        p.box((x, .474, -.55), (.10, .006, .11), 'galvanised', 'aab1b4', .001)
        p.bolts([(x+a*.03, .478, -.545+c*.028) for a in (-1, 1) for c in (-1, 1)], Y, .006)
    p.pipe([(-.12, .471, .40), (-.12, .525, .40), (.12, .525, .40), (.12, .471, .40)], .009, 'steel', 'b0b6b9', bend=.03)
    for x in (-.12, .12):
        p.box((x, .4735, .40), (.05, .005, .06), 'galvanised', 'aab1b4', .001)
    p.box((0, .4735, .545), (.055, .005, .12), 'galvanised', 'aab1b4', .001)
    p.box((0, .43, .601), (.055, .085, .005), 'galvanised', 'aab1b4', .001)
    p.pipe([(-.013, .400, .621), (-.013, .428, .621), (.013, .428, .621), (.013, .400, .621)], .0035, 'chrome', 'c4c8ca', bend=.013)
    rbox(p, (0, .385, .621), (.044, .036, .018), 'chrome', 'b99a52', .006, .002, axis='z')
    p.picture('label_keep', (0, .4715, 0), (.52, .13), turn(x=-90))
    p.rusty((0, .47, .55), .08, .7)
    p.dent((.3, .47, -.1), .14, .006)


def tray(p, length=3.):
    """A ladder of cables: rolled sides with their slots, rungs, splice plates, cables tied in bundles."""
    zinc = 'b9bfc2'
    for s in (-1, 1):
        z = s*.206
        section(p, (-length/2, .05, z), (length/2, .05, z), 'C', .022, .10, .0022, 'galvanised', zinc, Y*1) if s < 0 else section(p, (length/2, .05, z), (-length/2, .05, z), 'C', .022, .10, .0022, 'galvanised', zinc)
        for x in (-length/2+.055, length/2-.055):
            p.box((x, .05, z-s*.0135), (.11, .07, .003), 'galvanised', 'a4abae', .0008)
            for a in (-1, 1):
                p.bolts([(x+a*.032, .05+b*.018, z-s*.016) for b in (-1, 1)], Z*-s, .0045)
    for k in range(steps(p, 12, 10, 0)):
        x = -length/2+(k+.5)*length/steps(p, 12, 10, 1)
        section(p, (x, .013, -.197), (x, .013, .197), 'strut', .030, .018, .0018, 'galvanised', zinc)
    if p.detail == 2:
        p.box((0, .012, 0), (length, .016, .40), 'galvanised', '6a7074', 0)
    n = steps(p, 10, 5, 2)
    rows = ((-.155, .019, '1d1f21', 0), (-.113, .017, '1d1f21', 0), (-.077, .015, '243c78', 0), (-.045, .013, '243c78', 0), (-.012, .017, '1d1f21', 0), (.026, .018, 'b4531f', 0), (.062, .013, 'c9ccc8', 0), (.092, .014, '3f7a3a', 0), (.128, .018, '1d1f21', 0), (.163, .014, 'c9ccc8', 0),
            (-.134, .014, '1d1f21', .032), (-.06, .012, '8a8f92', .026), (.045, .012, 'c9b33a', .029), (.110, .013, '1d1f21', .029))
    for i, (z, r, c, up) in enumerate(rows if p.detail < 2 else rows[:10:2]):
        q = p.random.uniform(0, 6)
        pts = [(-length/2+k*length/n, .023+r+up+.003*math.sin(k*1.7+q)*(0 < k < n), z+.007*math.sin(k*1.1+q)*(0 < k < n)) for k in range(n+1)]
        p.pipe(pts, r, 'rubber', c, bend=-1)
    if p.detail == 0:
        for x in (-.95, -.1, .8):                         # ties across them
            surface(p, lambda u, v, x=x: (x+(v-.5)*.007, .024+.058*math.sin(math.pi*u)**.35, -.178+.36*u), 14, 1, 'plastic', '17191a', .0015)
        p.picture('tag_check', (.30, .064, -.01), (.045, .068), turn(x=-80), double=True)
    p.dent((.5, .05, .217), .05, .004)
    for x in (-1.1, .4):
        p.rusty((x, .01, .21), .04, .6)


def coping(p, length=2.4):
    """The metal cap of a parapet: folded, falling inwards, with its drips and the cover of its joint."""
    prof = [(-.250, -.045), (-.250, .010), (.250, .030), (.254, .026), (.254, -.078), (.262, -.090), (.259, -.093), (.250, -.081), (.250, .024), (-.246, .005), (-.246, -.042), (-.254, -.053), (-.257, -.050)]
    cut = [(-z, y) for z, y in prof]
    p.outline(cut, length-.006, (0, 0, 0), turn(y=90), 'aluminium', 'b4babc', .0012)
    wide = [(-(z*1.012), y+(.0035 if y > 0 else 0)) for z, y in prof]
    p.outline(wide, .10, (length/2, 0, 0), turn(y=90), 'aluminium', 'a4abae', .0012)
    screws(p, [(length/2+x, .0195+z*.04+.0045, z) for x in (-.03, .03) for z in (-.16, .16)], Y, .006)
    p.box((0, -.01, 0), (length-.02, .02, .44), 'boards', '6b5a45', 0)
    for x in (-.9, -.2, .5):
        p.drip((x, .02, .254), .04, .09, .7)
        p.grime((x+.2, .012, -.1), .2, .5)
    p.dent((.45, .02, .05), .10, .004)
