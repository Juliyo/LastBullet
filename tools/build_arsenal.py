"""The arsenal: five game-show weapons, chunky and colour-blocked, in Blender 4.5 LTS.

blender -b --factory-startup --python-exit-code 1 --python tools/build_arsenal.py
Axes as every view model: +Z is the muzzle, +Y up, the gun centred on X = 0.
The origin is the top of the pistol grip, where the right hand closes; the
renderer's sockets and sights (renderer.cpp, kArsenal) are in these units, one
of which is about a fifth of a metre.
"""
import sys
from pathlib import Path
from math import pi, cos, sin
sys.path.insert(0, str(Path(__file__).resolve().parent))

import bpy
from mathutils import Matrix
import mesh_kit
from mesh_kit import (WHITE, CERAMIC, YELLOW, ORANGE, DARK, GUNMETAL, BLACK, ICE, HOT, RUBBER, STRIPE, X, Y, Z,
                      finish, box, cyl, prism_x, rings)

mesh_kit.OUT = mesh_kit.ROOT / 'art' / 'arsenal'
mesh_kit.OUT.mkdir(exist_ok=True)
SHELL = finish('e6e9ec')          # polymer
INK = finish('1d232c')
STEEL = finish('3a4450', 2)
LENS = finish('ff6a2a', 6)        # red dot
GRIP = finish('2a2f37', 3)
SIDES = (-1, 1)


def save(name):
    mesh_kit.export(name, fit=False, assembled=True)


def side(contour, width, color, bevel=.03, x=0.):
    """A slab of the side profile: contour of (y, z) points, extruded across X."""
    prism_x(x, width, contour, color, bevel)


def pistol_grip(width=.34, rake=.32, length=1.0, color=GRIP):
    """Below the origin and raked back, with finger grooves and a base plate."""
    back, drop = sin(rake)*length, cos(rake)*length
    side([(.02, .26), (.02, -.26), (-drop, -.26-back), (-drop, .14-back)], width, color, .06)
    for i in range(3):
        k = (i+1)/4
        box((0, -drop*k, .2-back*k), (width+.02, .06, .1), INK, .02)
    box((0, -drop-.04, -.06-back), (width+.06, .1, .5), ORANGE, .03)


def trigger(z0, z1, y=0.):
    box((0, y-.26, (z0+z1)/2), (.1, .06, z1-z0), INK, .01)
    box((0, y-.14, z1), (.1, .3, .06), INK, .01)
    box((0, y-.1, z0+.18), (.06, .2, .05), HOT, 0, Matrix.Rotation(.3, 3, 'X'))


def muzzle(z, radius, y, length=.32, color=STEEL):
    cyl((0, y, z+length/2), Z, radius, length, color, .03, 12)
    for k in range(3):
        box((0, y, z+.07+k*.1), (radius*2.3, .05, .05), INK, 0)


def red_dot(z, y, length=.5):
    """An open frame: the eye looks through it, the dot floats in the middle."""
    box((0, y+.03, z), (.34, .06, length), INK, .02)
    for s in SIDES:
        box((s*.15, y+.25, z), (.05, .44, length), INK, .02)
    box((0, y+.49, z), (.34, .06, length), ORANGE, .02)
    box((0, y+.25, z+length/2-.01), (.035, .035, .01), LENS, 0)


def rail(z0, z1, y):
    box((0, y+.03, (z0+z1)/2), (.22, .06, z1-z0), STEEL, .01)
    n = int((z1-z0)/.16)
    for i in range(n):
        box((0, y+.08, z0+.08+i*(z1-z0-.16)/max(1, n-1)), (.24, .05, .07), INK, 0)


# --------------------------------------------------------------------- pistol --
# A compact service pistol: a white slide over a dark frame.
side([(.42, -.38), (.42, 1.02), (.18, 1.08), (.12, 1.08), (.12, -.38)], .3, SHELL, .05)
for i in range(5):
    box((0, .28, -.3+i*.07), (.32, .18, .03), INK, 0)
box((0, .45, .95), (.08, .07, .1), INK, .01)
box((0, .45, -.3), (.2, .07, .08), INK, .01)
box((.155, .27, .45), (.01, .05, .6), ORANGE, 0)
box((-.155, .27, .45), (.01, .05, .6), ORANGE, 0)
side([(.14, -.3), (.14, .96), (-.06, .96), (-.12, .7), (-.06, -.3)], .27, DARK, .04)
cyl((0, .26, 1.08), Z, .07, .04, INK, 0, 10)
pistol_grip(.3, .22, .68)
trigger(.12, .5, .02)
save('Pistol')

# ---------------------------------------------------------------------- rifle --
# The assault rifle: a white upper and stock, a dark lower, an orange magazine.
side([(.0, -.55), (.0, 1.0), (.3, 1.0), (.3, -.55)], .4, DARK, .05)                        # lower
side([(.3, -.7), (.3, 1.55), (.78, 1.55), (.78, -.5), (.66, -.7)], .46, SHELL, .06)         # upper
side([(.36, 1.55), (.36, 3.1), (.74, 3.1), (.74, 1.55)], .42, DARK, .06)                   # handguard
for k in range(5):
    box((0, .55, 1.8+k*.27), (.44, .1, .12), ORANGE, 0)
cyl((0, .55, 3.4), Z, .08, .6, STEEL, .02, 12)
muzzle(3.66, .14, .55)
rail(-.4, 1.5, .78)
red_dot(.35, .84)
side([(.68, -.7), (.68, -1.0), (.62, -2.2), (.18, -2.2), (.1, -1.6), (.36, -.7)], .38, SHELL, .06)  # stock
box((0, .42, -2.25), (.42, .58, .12), RUBBER, .04)
box((0, .52, -1.55), (.4, .1, .5), YELLOW, 0)
side([(.02, .32), (.02, .86), (-.9, 1.02), (-.98, .56)], .3, DARK, .04)                    # magazine
box((0, -.97, .79), (.36, .12, .52), ORANGE, .03, Matrix.Rotation(-.16, 3, 'X'))
pistol_grip(.34, .3)
trigger(.15, .55)
box((0, .26, 2.55), (.3, .14, .55), INK, .03)                                                # stub foregrip
side([(.36, 2.25), (.36, 2.75), (-.35, 2.68), (-.35, 2.38)], .26, GRIP, .05)
save('Rifle')

# --------------------------------------------------------------------- sniper --
# A long bolt rifle: a white chassis, a fluted dark barrel and a big scope.
side([(.0, -.6), (.0, 2.0), (.48, 2.0), (.56, 1.7), (.56, -.6)], .42, SHELL, .06)            # chassis
for z in (.3, .9, 1.5):
    box((0, .26, z), (.44, .12, .3), DARK, 0)
cyl((0, .44, 2.0+1.9), Z, .1, 3.8, DARK, .02, 10)
for k in range(6):
    box((0, .44, 2.3+k*.5), (.22, .22, .06), STEEL, 0)
muzzle(5.8, .17, .44, .45, INK)
box((0, .62, .25), (.3, .14, 1.7), STEEL, .02)
rings((0, 1.12, .25), Z, [(-1.15, .26), (-.85, .26), (-.55, .17), (.55, .17), (.85, .3), (1.25, .3)], INK, 20, .02)
cyl((0, 1.12, 1.52), Z, .27, .02, LENS, 0, 20)
for z in (-.25, .75):
    box((0, .86, z), (.22, .32, .14), STEEL, .02)
cyl((0, 1.45, .2), Y, .09, .14, YELLOW, .02, 12)
cyl((.33, 1.12, .2), X, .09, .14, YELLOW, .02, 12)
cyl((.32, .52, -.35), X, .05, .34, STEEL, 0, 8)                                              # bolt
cyl((.5, .52, -.35), X, .1, .1, ORANGE, .02, 10)
side([(.5, -.6), (.6, -1.0), (.7, -2.4), (.12, -2.4), (.05, -1.8), (.3, -.6)], .38, SHELL, .06)  # stock
box((0, .82, -1.6), (.3, .16, .9), DARK, .04)                                                # cheek riser
box((0, .41, -2.45), (.42, .62, .12), RUBBER, .04)
box((0, .3, -1.1), (.4, .08, .7), YELLOW, 0)
side([(.0, .5), (.0, .9), (-.55, .88), (-.6, .52)], .28, DARK, .04)                          # magazine
for s in SIDES:
    cyl((s*.1, .2, 2.0), Z, .04, .9, STEEL, 0, 6)                                             # folded bipod
pistol_grip(.34, .36)
trigger(.15, .52)
save('Sniper')

# -------------------------------------------------------------------- shotgun --
# A pump gun: dark receiver, a white stock, an orange ribbed pump.
side([(.0, -.6), (.0, 1.0), (.62, 1.0), (.66, .6), (.66, -.6)], .44, DARK, .06)              # receiver
box((.225, .36, .2), (.01, .22, .9), SHELL, 0)
box((-.225, .36, .2), (.01, .22, .9), SHELL, 0)
box((.226, .36, .2), (.01, .06, .9), ORANGE, 0)
cyl((0, .44, 2.4), Z, .14, 2.8, STEEL, .02, 14)
cyl((0, .1, 2.0), Z, .13, 2.0, DARK, .02, 14)
cyl((0, .44, 3.82), Z, .19, .14, INK, .02, 14)
box((0, .62, 3.6), (.08, .1, .12), HOT, 0)
box((0, .16, 1.9), (.4, .36, 1.0), ORANGE, .06)                                              # pump
for k in range(6):
    box((0, .16, 1.47+k*.17), (.43, .3, .05), INK, 0)
rail(-.3, .9, .66)
side([(.6, -.6), (.6, -.95), (.5, -2.2), (.0, -2.2), (-.05, -1.6), (.2, -.6)], .38, SHELL, .06)  # stock
box((0, .25, -2.25), (.42, .6, .12), RUBBER, .04)
box((0, .45, -1.4), (.4, .08, .5), YELLOW, 0)
for k in range(4):
    cyl((.2, .1, -1.35+k*.18), X, .06, .1, ORANGE, 0, 8)                                      # side saddle
pistol_grip(.34, .34)
trigger(.15, .55)
save('Shotgun')

# -------------------------------------------------------------------- machine --
# The heavy's rotary gun: a boxy white body, six barrels, an ammunition can.
side([(-.1, -.9), (-.1, 1.3), (.9, 1.3), (1.0, 1.0), (1.0, -.7), (.8, -.9)], .74, SHELL, .07)  # body
box((.375, .5, .2), (.01, .5, 1.6), DARK, 0)
box((-.375, .5, .2), (.01, .5, 1.6), DARK, 0)
for k in range(4):
    box((.38, .5, -.4+k*.38), (.02, .38, .12), ORANGE, 0)
cyl((0, .45, 1.45), Z, .42, .3, INK, .03, 20)
for i in range(6):
    a = i*pi/3
    cyl((cos(a)*.2, .45+sin(a)*.2, 2.75), Z, .075, 2.6, STEEL, 0, 10)
for z in (2.2, 3.4, 4.0):
    cyl((0, .45, z), Z, .34, .14, DARK, .02, 20)
cyl((0, .45, 4.1), Z, .1, .12, HOT, 0, 10)
side([(1.0, -.4), (1.3, -.3), (1.3, .9), (1.0, 1.0)], .16, DARK, .03)                         # carry handle
box((0, 1.33, .3), (.2, .08, 1.2), ORANGE, .02)
box((-.62, .1, .3), (.5, .8, .9), YELLOW, .06)                                                # ammunition can
box((-.88, .1, .3), (.02, .5, .6), INK, 0)
for k in range(5):
    box((-.37+.0, .62+k*.06, .3), (.06, .05, .2), STEEL, 0)
pistol_grip(.36, .22)
trigger(.15, .55, -.1)
side([(.3, 2.0), (.3, 2.4), (-.55, 2.35), (-.55, 2.05)], .3, GRIP, .05)                      # front handle
side([(.9, -.9), (.75, -1.5), (.1, -1.5), (-.1, -.9)], .5, DARK, .06)                          # butt
box((0, .4, -1.55), (.56, .8, .1), RUBBER, .03)
save('Machine')

# ---------------------------------------------------------------------- burst --
# The light's burst gun: short and stubby, a yellow body over a dark lower,
# a vertical grip up front, a long magazine and a stubby folding stock.
side([(.0, -.7), (.0, 1.35), (.3, 1.35), (.3, -.7)], .38, DARK, .05)                        # lower
side([(.3, -.8), (.3, 1.9), (.74, 1.9), (.8, 1.4), (.8, -.5), (.62, -.8)], .44, YELLOW, .06)  # upper
box((.225, .55, .5), (.01, .16, 1.6), INK, 0)
box((-.225, .55, .5), (.01, .16, 1.6), INK, 0)
for k in range(3):
    box((0, .52, 1.95+k*.14), (.46, .3, .06), INK, 0)                                         # cooling fins
cyl((0, .52, 2.5), Z, .09, .7, STEEL, .02, 12)
muzzle(2.72, .13, .52, .26)
rail(-.5, 1.3, .8)
red_dot(.25, .86, .42)
side([(.02, .3), (.02, .62), (-1.15, .78), (-1.2, .46)], .26, DARK, .04)                      # magazine
box((0, -1.2, .62), (.3, .1, .4), ORANGE, .03, Matrix.Rotation(-.14, 3, 'X'))
side([(.0, 1.38), (.0, 1.72), (-.72, 1.66), (-.72, 1.44)], .24, GRIP, .05)                    # vertical grip
box((0, -.74, 1.55), (.28, .08, .3), ORANGE, .02)
side([(.62, -.8), (.62, -1.55), (.42, -1.6), (.36, -.8)], .3, INK, .04)                        # folding stock
box((0, .42, -1.62), (.34, .44, .1), RUBBER, .03)
pistol_grip(.32, .3, .9)
trigger(.15, .5)
save('Burst')

# --------------------------------------------------------------------- rocket --
# The heavy's launcher: a fat white tube on the shoulder, an orange warhead
# peeking out of the front, a flared exhaust and a flip-up frame sight.
TUBE = .62                                                                                    # axis height
rings((0, TUBE, 0), Z, [(-2.7, .42), (-2.45, .5), (-2.2, .4), (-1.9, .36), (2.4, .36), (2.6, .41), (2.9, .41)],
      SHELL, 24, .02)
cyl((0, TUBE, -2.68), Z, .3, .06, INK, 0, 20)                                                 # exhaust throat
for z in (-1.4, .1, 1.7):
    cyl((0, TUBE, z), Z, .39, .2, DARK, .02, 24)                                              # bands
cyl((0, TUBE, 2.95), Z, .3, .12, INK, 0, 20)
rings((0, TUBE, 2.95), Z, [(0, .28), (.35, .26), (.75, .16), (1.0, .04)], ORANGE, 16, .01)    # warhead
cyl((0, TUBE, 3.0), Z, .2, .1, HOT, 0, 14)
for s in SIDES:
    box((s*.37, TUBE, .6), (.04, .14, 2.2), YELLOW, 0)                                         # warning stripes
box((0, TUBE+.4, .3), (.16, .12, 1.4), STEEL, .02)                                            # sight rail
for z in (-.1, .9):                                                                           # open frame sights
    box((0, TUBE+.49, z), (.36, .06, .05), INK, .01)
    box((0, TUBE+.75, z), (.36, .06, .05), INK, .01)
    for s in SIDES:
        box((s*.15, TUBE+.62, z), (.06, .32, .05), INK, .01)
box((0, TUBE+.74, .9), (.04, .05, .06), LENS, 0)
box((0, .12, .55), (.3, .34, 1.8), DARK, .03)                                                 # spine to the grips
pistol_grip(.34, .26, .9)
trigger(.15, .55, .02)
side([(.22, 1.55), (.22, 1.95), (-.6, 1.9), (-.6, 1.62)], .28, GRIP, .05)                    # front grip
box((0, TUBE-.18, -1.6), (.5, .2, .8), RUBBER, .04)                                           # shoulder pad
save('Rocket')

# --------------------------------------------------------------------- healer --
# The medium's healing beam: a stubby projector, a glass tank of green fluid on
# top and a dish at the front. White and mint, never mistaken for a gun.
MINT = finish('5cffb4', 6)
side([(.0, -.7), (.0, 1.2), (.6, 1.3), (.66, .9), (.66, -.7)], .5, SHELL, .07)               # body
for s in SIDES:
    box((s*.255, .33, .25), (.01, .2, 1.2), MINT, 0)
cyl((0, .38, 1.55), Z, .3, .5, DARK, .03, 20)                                                 # emitter
rings((0, .38, 1.8), Z, [(0, .26), (.18, .4), (.26, .44)], SHELL, 24, .01)                   # dish
cyl((0, .38, 2.03), Z, .3, .04, MINT, 0, 24)
cyl((0, .38, 2.06), Z, .1, .1, finish('ffffff', 6), 0, 12)
for k in range(3):
    cyl((0, .38, 1.38+k*.14), Z, .33, .04, MINT, 0, 20)
cyl((0, .98, .2), Z, .24, 1.1, finish('9effd4', 17), 0, 18)                                    # glass tank
cyl((0, .98, .2), Z, .17, 1.12, MINT, 0, 16)                                                  # fluid
for z in (-.38, .78):
    cyl((0, .98, z), Z, .27, .1, DARK, .02, 18)
box((0, .72, .2), (.2, .16, .9), STEEL, .02)
box((0, 1.27, .2), (.08, .1, .3), INK, .01)                                                   # sight blade
side([(.6, -.7), (.6, -1.0), (.5, -1.6), (.05, -1.6), (-.05, -1.1), (.2, -.7)], .4, SHELL, .06)  # short stock
box((0, .28, -1.65), (.44, .5, .1), RUBBER, .03)
box((0, .4, -1.2), (.42, .08, .4), MINT, 0)
pistol_grip(.34, .3, .9)
trigger(.15, .55)
side([(.04, 1.0), (.04, 1.35), (-.6, 1.3), (-.6, 1.05)], .28, GRIP, .05)                      # front grip
save('Healer')

# ----------------------------------------------------------------- dome shell --
# What the heavy throws: a squat canister with a cyan band, about a hand wide.
cyl((0, 0, 0), Y, .17, .26, SHELL, .05, 16)
cyl((0, 0, 0), Y, .18, .07, finish('3ee6ff', 6), 0, 16)
cyl((0, .16, 0), Y, .09, .06, INK, .02, 12)
cyl((0, -.15, 0), Y, .12, .04, DARK, .01, 12)
save('DomeShell')
