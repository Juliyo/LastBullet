"""What several weapons share, each time with its own measures."""
import math

from kit import round_corners


def oct_(w, low, high, c, c2=None):
    """A section with its corners cut, seen from the front."""
    c2 = c if c2 is None else c2
    return [(-w, low+c2), (-w+c2, low), (w-c2, low), (w, low+c2), (w, high-c), (w-c, high), (-w+c, high), (-w, high-c)]


def oval(a, b0, b1, n=20, square=2.6):
    """A rounded section: half width a, from b0 to b1."""
    ring = []
    for i in range(n):
        t = 2*math.pi*(i+.5)/n
        c, s = math.cos(t), math.sin(t)
        c, s = abs(c)**(2/square)*(1 if c > 0 else -1), abs(s)**(2/square)*(1 if s > 0 else -1)
        ring.append((a*c, (b0+b1)/2+(b1-b0)/2*s))
    return ring


def grip(g, dy=0., dz=0., stuff='rubber', cap='polymer', pads=9):
    """The pistol grip every hand of the game is posed on."""
    rows = [(.0560, .0145, -.0400, .0230), (.0460, .0145, -.0360, .0165), (.0340, .0142, -.0350, .0105), (.0200, .0146, -.0385, .0080), (.0050, .0150, -.0440, .0030),
            (-.0100, .0150, -.0505, -.0025), (-.0250, .0150, -.0575, -.0090), (-.0360, .0152, -.0630, -.0135), (-.0410, .0150, -.0640, -.0160)]
    g.loft('grip', [(y+dy, oval(a, b0+dz, b1+dz)) for y, a, b0, b1 in rows], stuff, bevel=0, axis='y')
    g.loft('cap', [(y+dy, oval(a, b0+dz, b1+dz)) for y, a, b0, b1 in ((-.0410, .0158, -.0655, -.0150), (-.0455, .0158, -.0665, -.0165), (-.0475, .0145, -.0655, -.0180))], cap, bevel=.0008, axis='y')
    for i in range(pads):
        y = .0330-i*.0072
        z0, z1 = -.0270-i*.0031, -.0030-i*.0021
        g.both(g.slab('pad', [(z0+dz, y+dy), (z1+dz, y+dy), (z1+dz-.0022, y+dy-.0046), (z0+dz-.0022, y+dy-.0046)], .0132, .0156, stuff, bevel=.0007, corner=.0008))


def shift(side, dy, dz):
    return [(p[0]+dz, p[1]+dy, *p[2:]) for p in side]


def trigger(g, dy=0., dz=0., stuff='accent', bow='polymer', wide=.0062):
    b = g.slab('bow', shift([(.0050, .0540), (.0960, .0540), (.0960, .0400), (.0880, .0260, .010), (.0420, .0225, .006), (.0180, .0290, .010), (.0060, .0420)], dy, dz), -wide, wide, bow, bevel=.0012)
    g.minus(b, g.slab('finger', shift([(.0170, .0600), (.0905, .0600), (.0905, .0400), (.0850, .0300, .008), (.0430, .0265, .006), (.0225, .0330, .008), (.0130, .0460)], dy, dz), -.02, .02, bevel=0))
    g.slab('trigger', shift([(.0375, .0640), (.0480, .0640), (.0500, .0520, .010), (.0560, .0370, .003), (.0520, .0350, .002), (.0445, .0450, .012), (.0400, .0560)], dy, dz), -.0036, .0036, stuff, 'Trigger', .0009, corner=.001)


def cartridge(g, at, long=.040, r=.0044, part='Magazine', sides=16, ball='copper', turn=None):
    """A round that looks ahead: rim, case, shoulder and ball."""
    x, y, z = at
    a = g.turned('case', [(0, r), (.0010, r*1.09), (.0016, r*.91), (.0024, r), (long*.70, r*.98), (long*.76, r*.70)], (x, y, z), stuff='brass', part=part, sides=sides, bevel=0)
    b = g.turned('ball', [(long*.75, r*.66), (long*.86, r*.58), (long*.95, r*.30), (long, r*.08)], (x, y, z), stuff=ball, part=part, sides=sides, bevel=0)
    if turn:
        g.turn(a, turn, at)
        g.turn(b, turn, at)
    return a, b


def case(g, long=.030, r=.0050):
    """What flies out of the port, about its own middle."""
    h = long/2
    g.turned('empty', [(-h, r*.88), (-h+.0015, r), (-h+.0025, r), (-h+.0033, r*.84), (-h+.0045, r), (h*.45, r*.96), (h*.7, r*.72), (h, r*.70)], stuff='brass', part='Shell', sides=20, bevel=0)


def butt(g, z, low, high, wide=.0165, ribs=9, deep=.020):
    """A rubber pad with its tread."""
    m = (low+high)/2
    g.slab('butt', [(z, low, .004), (z, high, .004), (z-deep*.9, high-.001, .008), (z-deep, m, .040), (z-deep*.9, low+.001, .008)], -wide, wide, 'rubber', bevel=.0030, segments=3)
    step = (high-low-.016)/ribs
    for i in range(ribs):
        g.box('tread', (-wide*.9, low+.010+i*step, z-deep-.0012), (wide*.9, low+.010+i*step+step*.3, z-deep+.003), 'rubber', bevel=.0007)


def look(g, **finish):
    """Its own colours: name=(colour, roughness, metal, wear, (under, roughness, metal))."""
    g.marks.append(dict(kind='look', look=finish))
