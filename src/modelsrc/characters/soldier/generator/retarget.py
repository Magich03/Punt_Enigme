# Retargets PUNT's original hand-made lobbylady escort walk/stand (src/modelsrc/characters/lobbylady)
# onto Daniel's j: rig (legs, pelvis, spine, neck). Arms stay on the rifle IK in soldier_build.
import re, math, os
from rig import euler2m, mmul, mT, mv, axang

SRC = os.environ.get('LOBBY_SRC', r'C:/Users/huza/Desktop/Punt/src/modelsrc/characters/lobbylady/')
MAP = {'lobbylady_ROOT': 'j:pelvis', 'lobbylady_spine_1': 'j:spine_1', 'lobbylady_spine_2': 'j:spine_2', 'lobbylady_spine_3': 'j:spine_3',
       'lobbylady_spine_4': 'j:spine_4', 'lobbylady_neck': 'j:neck', 'lobbylady_neck_head': 'j:neck_head'}
for s in 'lr':
    for b in ('thigh', 'calf', 'foot', 'foot_toe'):
        MAP['lobbylady_leg_%s_%s' % (s, b)] = 'j:leg_%s_%s' % (s, b)

def read(fn):
    T = open(fn).read().split('\n'); nodes = {}; par = {}
    i = T.index('nodes') + 1
    while T[i] != 'end':
        m = re.match(r'(\d+) "([^"]+)" (-?\d+)', T[i]); k = int(m.group(1)); nodes[k] = m.group(2); par[k] = int(m.group(3)); i += 1
    fr = []; i = T.index('skeleton') + 1
    while T[i] != 'end':
        if T[i].startswith('time'): cur = {}; fr.append(cur)
        else:
            p = T[i].split(); cur[int(p[0])] = list(map(float, p[1:7]))
        i += 1
    return nodes, par, fr

def world(nodes, par, f):
    W = {}
    for i in sorted(nodes):
        L = euler2m(*f[i][3:6]); P = f[i][:3]
        if par[i] < 0: W[i] = (L, P)
        else:
            R0, P0 = W[par[i]]; W[i] = (mmul(R0, L), [P0[j] + mv(R0, P)[j] for j in range(3)])
    return W

def rot_angle_axis(R):
    c = max(-1.0, min(1.0, (R[0][0] + R[1][1] + R[2][2] - 1) / 2)); a = math.acos(c)
    if a < 1e-6: return 0.0, (0, 0, 1)
    x, y, z = R[2][1] - R[1][2], R[0][2] - R[2][0], R[1][0] - R[0][1]; n = math.sqrt(x * x + y * y + z * z) or 1
    return math.degrees(a), (x / n, y / n, z / n)
def rscale(R, s):
    a, ax = rot_angle_axis(R)
    return axang(ax, a * s)

nodes, par, REF = read(SRC + 'escort_reference.smd')
NAME = {v: k for k, v in nodes.items()}
WREF = world(nodes, par, REF[0])
Q = axang((0, 0, 1), 90)          # lobbylady faces -X, Daniel faces -Y
QT = mT(Q)

def heading(W):
    """yaw (deg) of the lobbylady pelvis forward axis relative to the reference"""
    r = NAME['lobbylady_ROOT']; M = mmul(W[r][0], mT(WREF[r][0]))
    f = mv(M, [-1, 0, 0]); return math.degrees(math.atan2(f[1], f[0])) - 180.0

class Clip:
    def __init__(self, fn, fps):
        n, p, fr = read(SRC + fn); assert n == nodes
        self.fps = fps; self.W = [world(nodes, par, f) for f in fr]
        hs = [heading(W) for W in self.W]
        # remove the constant facing of the clip (walk was authored along Y)
        sx = sum(math.cos(math.radians(h)) for h in hs); sy = sum(math.sin(math.radians(h)) for h in hs)
        self.yaw = math.degrees(math.atan2(sy, sx)); Z = axang((0, 0, 1), -self.yaw)
        self.W = [{k: (mmul(Z, R), mv(Z, P)) for k, (R, P) in W.items()} for W in self.W]
        r = NAME['lobbylady_ROOT']
        self.p0 = [sum(W[r][1][j] for W in self.W) / len(self.W) for j in range(3)]
        self.n = len(self.W) - 1 if fn.endswith('walk.smd') else len(self.W)   # walk: last frame == first
    def deltas(self, u, amp=None, root_amp=1.0):
        """u: cycle position 0..1. amp: dict daniel bone -> 0..1 scaling of its delta. returns (D, root offset)"""
        x = (u % 1.0) * self.n; i0 = int(x) % self.n; i1 = (i0 + 1) % self.n; t = x - int(x)
        out = {}
        for ln, dn in MAP.items():
            k = NAME[ln]; pk = par[k]
            Ms = []
            for W in (self.W[i0], self.W[i1]):
                M = mmul(W[k][0], mT(WREF[k][0]))
                if dn != 'j:pelvis':
                    Mp = mmul(W[pk][0], mT(WREF[pk][0])); M = mmul(mT(Mp), M)
                Ms.append(M)
            # interpolate the two frames
            Dl = mmul(Ms[0], rscale(mmul(mT(Ms[0]), Ms[1]), t))
            D = mmul(Q, mmul(Dl, QT))
            if amp and dn in amp: D = rscale(D, amp[dn])
            out[dn] = D
        r = NAME['lobbylady_ROOT']
        P = [self.W[i0][r][1][j] * (1 - t) + self.W[i1][r][1][j] * t - self.p0[j] for j in range(3)]
        P = mv(Q, P)
        dz = (self.p0[2] - WREF[r][1][2]) * 0.92
        return out, (P[0] * root_amp, P[1] * root_amp * 0.3, (P[2] * root_amp + dz))
    def foot_events(self):
        """cycle positions (0..1) of right and left heel strikes: lowest, most forward foot"""
        res = {}
        for s in 'rl':
            k = NAME['lobbylady_leg_%s_foot' % s]
            best = max(range(self.n), key=lambda i: -mv(Q, self.W[i][k][1])[1] * 1.0 - abs(self.W[i][k][1][2] - 4.3) * 3)
            res[s] = best / self.n
        return res

WALK = Clip('escort_walk.smd', 25.92)
STAND = Clip('escort_stand.smd', 12.0)
if __name__ == '__main__':
    print('walk yaw', round(WALK.yaw, 1), 'events', WALK.foot_events(), 'stand yaw', round(STAND.yaw, 1))
    for u in (0, 0.25, 0.5, 0.75):
        D, P = WALK.deltas(u); print(u, [round(v, 2) for v in P], {k: round(rot_angle_axis(v)[0], 1) for k, v in D.items() if 'thigh' in k or 'calf' in k})
