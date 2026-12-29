"""Real movement for the pilots: python tools/personajes/mocap.py DIR

DIR holds the BVH files of the 100STYLE dataset (Ian Mason, CC BY 4.0; see
docs/personajes/LICENCIAS.md): 100STYLE/<Style>/<Style>_<XX>.bvh. For each way
of moving it looks for the stride that goes straightest and closes best,
makes it a loop that starts as the left foot lands, and puts it on the 65
bones of the game. The clips of the Universal Animation Library (Quaternius,
CC0) come along for what the dataset does not have. Everything ends in
art/tp/anim.json and anim.bin.

A clip: rotations of every bone in its parent (x y z w) and the place of the
pelvis, per frame. `stride` is what a loop travels, in metres of the library.
"""
import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import rig_outfits as ual
from gltf_read import Glb

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT/'art'/'tp'
N = 33                                   # frames of a stride, the last one as the first
UP = np.array([0., 1., 0.])

NAMES = {'pelvis': 'Hips', 'spine_01': 'Chest', 'spine_02': 'Chest3', 'spine_03': 'Chest4', 'neck_01': 'Neck', 'Head': 'Head'}
for a, b in (('l', 'Left'), ('r', 'Right')):
    NAMES.update({f'clavicle_{a}': b+'Collar', f'upperarm_{a}': b+'Shoulder', f'lowerarm_{a}': b+'Elbow', f'hand_{a}': b+'Wrist',
                  f'thigh_{a}': b+'Hip', f'calf_{a}': b+'Knee', f'foot_{a}': b+'Ankle', f'ball_{a}': b+'Toe'})
# Bones whose rest does not point where the BVH's does are first turned onto it.
AIMS = {f'{a}_{s}': f'{b}_{s}' for s in 'lr' for a, b in (('upperarm', 'lowerarm'), ('lowerarm', 'hand'), ('thigh', 'calf'), ('calf', 'foot'))}


def rot(axis, deg):
    a = np.radians(deg)
    c, s, o, i = np.cos(a), np.sin(a), np.zeros_like(a), np.ones_like(a)
    m = {'X': [i, o, o, o, c, -s, o, s, c], 'Y': [c, o, s, o, i, o, -s, o, c], 'Z': [c, -s, o, s, c, o, o, o, i]}[axis]
    return np.stack(m, -1).reshape(a.shape+(3, 3))


def to_quat(m):
    m = np.asarray(m)
    q = np.empty(m.shape[:-2]+(4,))
    t = np.stack([1+m[..., 0, 0]-m[..., 1, 1]-m[..., 2, 2], 1-m[..., 0, 0]+m[..., 1, 1]-m[..., 2, 2],
                  1-m[..., 0, 0]-m[..., 1, 1]+m[..., 2, 2], 1+m[..., 0, 0]+m[..., 1, 1]+m[..., 2, 2]], -1)
    k = t.argmax(-1)
    x = np.stack([t[..., 0], m[..., 0, 1]+m[..., 1, 0], m[..., 0, 2]+m[..., 2, 0], m[..., 2, 1]-m[..., 1, 2]], -1)
    y = np.stack([m[..., 0, 1]+m[..., 1, 0], t[..., 1], m[..., 1, 2]+m[..., 2, 1], m[..., 0, 2]-m[..., 2, 0]], -1)
    z = np.stack([m[..., 0, 2]+m[..., 2, 0], m[..., 1, 2]+m[..., 2, 1], t[..., 2], m[..., 1, 0]-m[..., 0, 1]], -1)
    w = np.stack([m[..., 2, 1]-m[..., 1, 2], m[..., 0, 2]-m[..., 2, 0], m[..., 1, 0]-m[..., 0, 1], t[..., 3]], -1)
    q = np.where((k == 0)[..., None], x, np.where((k == 1)[..., None], y, np.where((k == 2)[..., None], z, w)))
    return q/np.linalg.norm(q, axis=-1, keepdims=True)


def to_mat(q):
    x, y, z, w = np.moveaxis(q, -1, 0)
    return np.stack([1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w), 2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w),
                     2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)], -1).reshape(q.shape[:-1]+(3, 3))


def slerp(a, b, t):
    d = (a*b).sum(-1, keepdims=True)
    b = np.where(d < 0, -b, b)
    d = np.clip(np.abs(d), 0, 1)
    th = np.arccos(d)
    s = np.sin(th)
    near = s < 1e-4
    s = np.where(near, 1, s)
    q = np.where(near, a+(b-a)*t, (np.sin((1-t)*th)*a+np.sin(t*th)*b)/s)
    return q/np.linalg.norm(q, axis=-1, keepdims=True)


class Bvh:
    def __init__(self, path):
        lines = path.read_text().splitlines()
        self.names, self.parent, self.offset, order, stack = [], [], [], [], []
        for i, line in enumerate(lines):
            w = line.split()
            if not w:
                continue
            if w[0] in ('ROOT', 'JOINT', 'End'):
                self.names.append(w[1] if w[0] != 'End' else self.names[stack[-1]]+'End')
                self.parent.append(stack[-1] if stack else -1)
                self.offset.append(None)
                order.append([])
                stack.append(len(self.names)-1)
            elif w[0] == 'OFFSET':
                self.offset[stack[-1]] = [float(x) for x in w[1:]]
            elif w[0] == 'CHANNELS':
                order[stack[-1]] = w[2:]
            elif w[0] == '}':
                stack.pop()
            elif w[0] == 'MOTION':
                break
        self.offset = np.array(self.offset)/100
        data = np.array([l.split() for l in lines[i+3:] if l.strip()], float)
        self.index = {n: k for k, n in enumerate(self.names)}
        n = len(data)
        self.world = np.zeros((n, len(self.names), 3, 3))
        self.at = np.zeros((n, len(self.names), 3))
        c = 0
        for k in range(len(self.names)):
            r, move = np.broadcast_to(np.eye(3), (n, 3, 3)), None
            for ch in order[k]:
                if ch.endswith('rotation'):
                    r = r @ rot(ch[0], data[:, c])
                else:
                    move = np.zeros((n, 3)) if move is None else move
                    move[:, 'XYZ'.index(ch[0])] = data[:, c]/100
                c += 1
            p = self.parent[k]
            if p < 0:
                self.world[:, k], self.at[:, k] = r, move
            else:
                self.world[:, k] = self.world[:, p] @ r
                self.at[:, k] = self.at[:, p]+np.einsum('nij,j->ni', self.world[:, p], self.offset[k])

    def heading(self):
        """Where the hips and the shoulders face, on the ground."""
        a = self.at[:, self.index['LeftHip']]-self.at[:, self.index['RightHip']]
        b = self.at[:, self.index['LeftShoulder']]-self.at[:, self.index['RightShoulder']]
        a = a/np.linalg.norm(a, axis=1, keepdims=True)+b/np.linalg.norm(b, axis=1, keepdims=True)
        f = np.cross(a, UP)
        return np.unwrap(np.arctan2(f[:, 0], f[:, 2]))


def mirrored(b):
    """The same take seen in a mirror: left is right."""
    class M(Bvh):
        def __init__(self):
            pass
    m, flip = M(), np.diag([-1., 1., 1.])
    m.names, m.parent, m.offset, m.index = b.names, b.parent, b.offset, b.index
    other = [b.index[n.replace('Left', '#').replace('Right', 'Left').replace('#', 'Right')] for n in b.names]
    m.world = flip @ b.world[:, other] @ flip
    m.at = b.at[:, other] @ flip
    return m


def smooth(x, k):
    w = np.hanning(k+2)[1:-1]
    w /= w.sum()
    pad = np.pad(x, [(k//2, k//2)]+[(0, 0)]*(x.ndim-1), 'edge')
    return np.apply_along_axis(lambda v: np.convolve(v, w, 'valid'), 0, pad)


def landings(b, side, way):
    """Frames where a foot starts to hold: it is furthest along the travel."""
    foot = (b.at[:, b.index[side+'Ankle']]+b.at[:, b.index[side+'Toe']])/2-b.at[:, 0]
    s = smooth((foot*way).sum(1)[:, None], 9)[:, 0]
    peak = [i for i in range(6, len(s)-6) if s[i] == s[i-6:i+7].max() and s[i] > .03]
    out = []
    for i in peak:
        if out and i-out[-1] < 18:
            if s[i] > s[out[-1]]:
                out[-1] = i
            continue
        out.append(i)
    return out


def loops(b, start, stop, want, tolerance=.5):
    """The best stride whose travel, seen from the body, goes `want` (radians
    to the left of ahead)."""
    head = smooth(b.heading()[:, None], 25)[:, 0]
    hips = b.at[:, 0]
    speed = smooth(np.gradient(hips, axis=0)*60, 41)
    way = speed*[1, 0, 1]
    way = way/np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-6)
    marks = [i for i in landings(b, 'Left', way) if start < i < stop]
    found = []
    for i, j in zip(marks, marks[1:]):
        if not 24 <= j-i <= 100:
            continue
        move = (hips[j]-hips[i])*[1, 0, 1]
        far = np.linalg.norm(move)
        turned = head[j]-head[i]
        mean = head[i:j].mean()
        angle = np.angle(np.exp(1j*(np.arctan2(move[0], move[2])-mean-want)))
        if far < .5 or abs(angle) > tolerance:
            continue
        path = np.linalg.norm(np.diff(hips[i:j+1]*[1, 0, 1], axis=0), axis=1).sum()
        pose = b.at[:, :]-b.at[:, :1]*[1, 0, 1]
        def local(k):
            return pose[k] @ rot('Y', np.degrees(-head[k])).T
        gap = np.linalg.norm(local(i)-local(j), axis=1).mean()
        # Both feet the same: the right one lands halfway.
        cost = gap*8+abs(turned)*1.6+(path/far-1)*3+abs(angle)*1.5
        found.append((cost, i, j, far/(j-i)*60, turned, angle, gap))
    found.sort()
    return found


class Target:
    def __init__(self):
        self.glb = Glb(ual.UAL)
        self.sk = ual.Skeleton(self.glb)
        self.moving = Glb(ual.UAL_RM)
        self.rest = self.sk.world
        idle = ual.sample(self.glb, self.sk, 'Idle_Loop')[0][0]
        self.idle = to_mat(idle)

    def put(self, b, frames):
        """The 65 bones, in the world of the BVH (its first frame's heading
        already undone by the caller through b.world and b.at)."""
        sk, n = self.sk, len(frames)
        world = np.zeros((n, len(sk.names), 3, 3))
        local = np.zeros_like(world)
        for k, name in enumerate(sk.names):
            p = sk.parent[k]
            if name == 'root':
                local[:, k] = sk.local[k][:3, :3]
                world[:, k] = local[:, k]
                continue
            if name in NAMES:
                s = b.index[NAMES[name]]
                r = b.world[frames, s]
                rest = self.rest[k][:3, :3]
                if name in AIMS:
                    child = sk.index[AIMS[name]]
                    mine = self.rest[child][:3, 3]-self.rest[k][:3, 3]
                    theirs = b.offset[b.parent.index(s)]
                    rest = ual.turn_between(mine, theirs) @ rest
                world[:, k] = r @ rest
                local[:, k] = np.swapaxes(world[:, p], 1, 2) @ world[:, k]
            else:
                local[:, k] = self.idle[k]
                world[:, k] = world[:, p] @ local[:, k]
        # The actor watched the floor and the way ahead; a pilot watches the
        # aim. The mean of the head and the chest goes, how they move stays.
        for name, pitch in (('spine_03', -8.), ('neck_01', -4.), ('Head', 0.)):
            k = sk.index[name]
            d = world[:, k] @ self.rest[k][:3, :3].T
            mean = d.mean(0)
            u, _, v = np.linalg.svd(mean)
            mean = u @ np.diag([1, 1, np.linalg.det(u @ v)]) @ v
            world[:, k] = rot('X', np.array(-pitch)) @ mean.T @ d @ self.rest[k][:3, :3]
        for k in range(1, len(sk.names)):
            if sk.names[k] in NAMES:
                local[:, k] = np.swapaxes(world[:, sk.parent[k]], 1, 2) @ world[:, k]
        leg = (self.rest[sk.index['thigh_l'], 1, 3]-self.rest[sk.index['foot_l'], 1, 3])
        theirs = -(b.offset[b.index['LeftKnee'], 1]+b.offset[b.index['LeftAnkle'], 1])
        return local, b.at[frames, 0]*(leg/theirs), leg/theirs

    def pelvis(self, at):
        """The place of the pelvis as its parent, the root bone, has it: the
        BVH measures its hips where the legs start."""
        i = self.sk.index
        root = self.sk.world[0][:3, :3]
        hip = (self.sk.world[i['thigh_l']][:3, 3]+self.sk.world[i['thigh_r']][:3, 3])/2-self.sk.world[i['pelvis']][:3, 3]
        return (at-hip) @ root


def resample(q, p, m):
    t = np.linspace(0, len(q)-1, m)
    a = np.minimum(t.astype(int), len(q)-2)
    u = (t-a)[:, None]
    return slerp(q[a], q[a+1], u[..., None]), p[a]+(p[a+1]-p[a])*u


def cut(b, target, i, j, frames=N, turn=0., still=False):
    """The loop from i to j: straight ahead, without its advance, closed."""
    raw = b.heading()
    head = smooth(raw[:, None], 25)[:, 0]
    k = np.arange(i, j+1)
    u = (k-i)/(j-i)
    # The slow drift of the heading goes; the swing of the hips stays.
    line = head[i]+(head[j]-head[i])*u
    if still:
        line = np.full(len(k), head[i:j].mean())
    un = rot('Y', np.degrees(-line+turn))
    class S:
        pass
    s = S()
    s.index, s.parent, s.offset = b.index, b.parent, b.offset
    s.world = np.einsum('nij,nkjl->nkil', un, b.world[k])
    hips = b.at[k, 0]
    advance = hips[0]+(hips[-1]-hips[0])*u[:, None]
    side = np.einsum('nij,nj->ni', un, (hips-advance)*[1, 0, 1])
    side -= side.mean(0)
    s.at = np.zeros((len(k), 1, 3))
    s.at[:, 0] = side+hips*[0, 1, 0]
    local, at, scale = target.put(s, np.arange(len(k)))
    q = to_quat(local)
    # What is left between the last frame and the first is shared out.
    e = (u-.5)[:, None, None]
    first, last = q[0], q[-1]
    middle = slerp(first, last, .5)
    for n in range(len(k)):
        # towards the middle by as much as this end is away from it
        w = u[n]
        ghost = slerp(first, last, w)
        fix = to_mat(middle) @ np.swapaxes(to_mat(ghost), -1, -2)
        q[n] = to_quat(fix @ to_mat(q[n]))
    at = at-(at[0]+(at[-1]-at[0])*u[:, None])+(at[0]+at[-1])/2
    q, at = resample(q, at, frames)
    q[-1], at[-1] = q[0], at[0]
    stride = np.linalg.norm((b.at[j, 0]-b.at[i, 0])*[1, 0, 1])*scale
    return q, target.pelvis(at), float(stride), (j-i)/60


def rolled(a, k):
    k %= len(a)-1
    return np.concatenate([np.roll(a[:-1], -k, 0), a[k:k+1]])


def forward(sk, q, pelvis):
    m = to_mat(q)
    w, p = np.zeros_like(m), np.zeros(q.shape[:2]+(3,))
    for k in range(len(sk.names)):
        o = np.broadcast_to(sk.local[k][:3, 3], (len(q), 3)) if sk.names[k] != 'pelvis' else pelvis
        a = sk.parent[k]
        if a < 0:
            w[:, k] = m[:, k]
        else:
            w[:, k] = w[:, a] @ m[:, k]
            p[:, k] = p[:, a]+np.einsum('nij,nj->ni', w[:, a], o)
    return w, p


def holds(sk, q, pelvis, stride, way):
    """When each foot is on the ground: (start, end) of the phase, and how far
    it slides meanwhile, in metres."""
    _, p = forward(sk, q[:-1], pelvis[:-1])
    n = len(p)
    out = []
    for s in 'lr':
        ball = p[:, sk.index['ball_'+s]]
        ankle = p[:, sk.index['foot_'+s]]
        low = np.minimum(ball[:, 1]-ball[:, 1].min(), (ankle[:, 1]-ankle[:, 1].min()))
        along = (ball*way).sum(1)
        v = (np.roll(along, -1)-np.roll(along, 1))/2*n          # metres a loop
        on = (v < -.45*stride) & (ball[:, 1] < ball[:, 1].min()+.05)
        # the longest run of frames, around the end
        best = (0, 0)
        for a in range(n):
            m = 0
            while m < n and on[(a+m) % n]:
                m += 1
            if m > best[1]:
                best = (a, m)
        a, m = best
        idx = [(a+t) % n for t in range(m)]
        slip = np.ptp(np.array([along[x]+stride*t/n for t, x in enumerate(idx)])) if m > 1 else 0
        out.append((round(a/n, 4), round(((a+m) % n)/n, 4), round(float(slip), 3)))
    return out


def main():
    root = Path(sys.argv[1])/'100STYLE'
    cuts = {}
    rows = (root.parent/'Frame_Cuts.csv' if (root.parent/'Frame_Cuts.csv').exists() else root/'Frame_Cuts.csv').read_text().splitlines()
    names = rows[0].split(',')
    for r in rows[1:]:
        v = r.split(',')
        cuts[v[0]] = dict(zip(names[1:], v[1:]))
    target = Target()
    sk = target.sk
    clips = []

    def add(name, q, pelvis, stride, length, way=(0, 0, 1), loop=True, lead=0.):
        feet = holds(sk, q, pelvis, stride, np.array(way, float)) if stride > 0 else []
        clips.append(dict(name=name, q=q, pelvis=pelvis, stride=stride, length=length, way=way, feet=feet, loop=loop, lead=lead))
        print(f'{name:18s} {length:.2f} s, stride {stride:.2f} m, {stride/length:.2f} m/s', feet, flush=True)

    ways = {'F': 0., 'B': np.pi, 'L': np.pi/2, 'R': -np.pi/2}
    for style, tag in (('Neutral', ''), ('Heavyset', 'Heavy')):
        have = {}
        for code in ('FW', 'BW', 'SW', 'FR', 'BR', 'SR', 'ID'):
            path = root/style/f'{style}_{code}.bvh'
            if path.exists():
                have[code] = Bvh(path)
        for gait, codes in (('Walk', ('FW', 'BW', 'SW', 'SW')), ('Run', ('FR', 'BR', 'SR', 'SR'))):
            for (d, angle), code in zip(ways.items(), codes):
                b = have.get(code)
                if b is None:
                    continue
                span = int(cuts[style][code+'_START']), int(cuts[style][code+'_STOP'])
                if d in 'LR':
                    # To the left from whichever side has the best stride...
                    found = [(*loops(v, *span, ways['L'])[:1], v) for v in (b, mirrored(b))]
                    found = sorted((f for f in found if len(f) == 2), key=lambda f: f[0][0])
                    b = found[0][1]
                    found = [f[0] for f in found]
                    if d == 'R':
                        # ...and to the right the same one in a mirror.
                        b, found = mirrored(b), [(c, i, j, v, -t, -o, g) for c, i, j, v, t, o, g in found[:1]]
                else:
                    found = loops(b, *span, angle)
                if not found:
                    print('NOTHING', style, code, d)
                    continue
                cost, i, j, speed, turned, off, gap = found[0]
                print(f'   {style} {code} {d}: {len(found)} strides, cost {cost:.2f}, turn {np.degrees(turned):.0f}, off {np.degrees(off):.0f}, gap {gap*100:.1f} cm')
                way = (np.sin(angle), 0, np.cos(angle))
                # What it goes aside of its way, the body turns.
                q, p, stride, length = cut(b, target, i, j, turn=-off)
                if d == 'R':
                    # The stride begins with the left foot here too.
                    k = int(round(holds(sk, q, p, stride, np.array(way))[0][0]*(N-1)))
                    q, p = rolled(q, k), rolled(p, k)
                add(tag+gait+d, q, p, stride, length, way=tuple(round(float(x), 3) for x in way))
        b = have['ID']
        s0, s1 = int(cuts[style]['ID_START']), int(cuts[style]['ID_STOP'])
        pose = b.at-b.at[:, :1]*[1, 0, 1]
        v = np.gradient(pose, axis=0)
        best = min(((np.linalg.norm(pose[i]-pose[j], axis=1).mean()+np.linalg.norm(v[i]-v[j], axis=1).mean()*8, i, j)
                    for i in range(s0, s1-200, 6) for j in range(i+200, min(i+360, s1), 6)))
        q, p, _, length = cut(b, target, best[1], best[2], frames=int((best[2]-best[1])/3)+1, still=True)
        add(tag+'Idle', q, p, 0., length)
    # What the library has and the dataset does not.
    for clip, name, loop in (('Walk_Loop', 'Walk', True), ('Jog_Fwd_Loop', 'Jog', True), ('Sprint_Loop', 'Sprint', True), ('Crouch_Idle_Loop', 'Low', True), ('Jump_Start', 'JumpStart', False), ('Jump_Loop', 'Fall', True), ('Jump_Land', 'Land', False),
                             ('Death01', 'Death', False), ('Hit_Chest', 'HitChest', False), ('Hit_Head', 'HitHead', False), ('Interact', 'Interact', False),
                             ('Dance_Loop', 'Dance', True), ('Fixing_Kneeling', 'Kneel', True), ('Idle_Talking_Loop', 'Talk', True)):
        q, pelvis, _, length = ual.sample(target.glb, sk, clip)
        stride = 0.
        lead = 0.
        if clip in ('Walk_Loop', 'Jog_Fwd_Loop', 'Sprint_Loop'):
            _, _, go, _ = ual.sample(target.moving, ual.Skeleton(target.moving), clip)
            stride = float(np.linalg.norm(go[-1]-go[0]))
            # From where the left foot lands, like the others.
            _, p = forward(sk, q[:-1], pelvis[:-1])
            k = int(p[:, sk.index['ball_l'], 2].argmax())
            q, pelvis, lead = rolled(q, k), rolled(pelvis, k), k/(len(q)-1)
        add(name, q, pelvis, stride, length, loop=loop, lead=lead)
    OUT.mkdir(parents=True, exist_ok=True)
    blob, meta, offset = [], [], 0
    for c in clips:
        q = c['q'].copy()
        for k in range(1, len(q)):                        # the short way round
            q[k] *= np.where((q[k]*q[k-1]).sum(-1, keepdims=True) < 0, -1, 1)
        data = np.hstack([np.round(q*32767).reshape(len(q), -1), np.round(c['pelvis']*8192)]).astype('<i2')
        meta.append(dict(name=c['name'], frames=len(q), length=round(c['length'], 4), stride=round(c['stride'], 4),
                         way=[float(x) for x in c['way']], feet=[f[:2] for f in c['feet']], loop=c['loop'], lead=round(c['lead'], 4), offset=offset))
        offset += data.size
        blob.append(data.ravel())
    (OUT/'anim.bin').write_bytes(np.concatenate(blob).tobytes())
    (OUT/'anim.json').write_text(json.dumps(dict(bones=sk.names, clips=meta, source=[
        '100STYLE dataset, Ian Mason, CC BY 4.0 (retargeted, looped)', 'Universal Animation Library, Quaternius, CC0 1.0']), indent=1))
    print('WROTE', len(clips), 'clips', offset*2//1024, 'KiB')


if __name__ == '__main__':
    main()
