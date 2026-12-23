"""The grey sweep on which every prop is photographed (LB_STUDIO, see proving.cpp)."""
import math


def backdrop(p):
    n, v, f = 64, [], []
    for r, y in ((0, 0), (9, 0), (14, 0)):
        for i in range(n):
            a = i*2*math.pi/n
            v.append((math.cos(a)*r, y, math.sin(a)*r))
    for j in range(2):
        for i in range(n):
            a, b = j*n+i, j*n+(i+1) % n
            f.append((a, b, b+n, a+n))
    p.shape(v[n:], [tuple(range(n))]+[tuple(q-n for q in x) for x in f[n:]], 'glow', '9a9a98', glow=.0001)
