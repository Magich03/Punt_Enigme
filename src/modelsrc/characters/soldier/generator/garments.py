# Soviet winter kit built over Daniel's rest mesh (model faces -Y, left = +X, z up).
# Garment triangles are returned as (mat, [(pos, normal, weights) x3]); weights = [(bone_name, w), ...]
import math, glob, os

def _norm(v):
    l = math.sqrt(sum(x * x for x in v)) or 1.0
    return [x / l for x in v]
def _sub(a, b): return [a[i] - b[i] for i in range(3)]
def _cross(a, b): return [a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]]

class Body:
    """Daniel's decompiled reference triangles + a coarse spatial grid for weight lookup."""
    def __init__(self, smddir):
        self.tris = []
        for fn in sorted(glob.glob(os.path.join(smddir, '*.smd'))):
            T = open(fn).read().split('\n')
            k = T.index('nodes') + 1; names = {}
            while T[k] != 'end':
                p = T[k].split('"'); names[int(p[0])] = p[1]; k += 1
            k = T.index('triangles') + 1
            while k + 3 < len(T) and T[k] != 'end':
                vs = []
                for q in (1, 2, 3):
                    p = T[k + q].split(); n = int(p[9])
                    vs.append((list(map(float, p[1:4])), list(map(float, p[4:7])), [float(p[7]), float(p[8])],
                               [(names[int(p[10 + 2 * j])], float(p[11 + 2 * j])) for j in range(n)]))
                self.tris.append((T[k], vs)); k += 4
        self.pts = {}
        for mat, vs in self.tris:
            if mat in ('body_jumpsuit', 'head'):
                for v in vs:
                    self.pts.setdefault(mat, []).append((v[0], v[3]))

    def weights(self, p, src=('body_jumpsuit',), k=10, maxb=3):
        cand = []
        for s in src: cand += self.pts[s]
        best = sorted(cand, key=lambda c: (c[0][0]-p[0])**2 + (c[0][1]-p[1])**2 + (c[0][2]-p[2])**2)[:k]
        acc = {}
        for q, w in best:
            d = math.sqrt((q[0]-p[0])**2 + (q[1]-p[1])**2 + (q[2]-p[2])**2) + 0.3
            for b, x in w: acc[b] = acc.get(b, 0) + x / d
        return _top(acc, maxb)

def _top(acc, maxb=3):
    it = sorted(acc.items(), key=lambda a: -a[1])[:maxb]
    s = sum(x for _, x in it) or 1.0
    return [(b, x / s) for b, x in it]
def mix(wa, wb, t):
    acc = {}
    for b, x in wa: acc[b] = acc.get(b, 0) + x * (1 - t)
    for b, x in wb: acc[b] = acc.get(b, 0) + x * t
    return _top(acc)

# ------------------------------------------------------------------ primitives
def ring(z, cy, rx, ry, seg, a0=0.0, a1=2 * math.pi, cx=0.0):
    return [(cx + rx * math.cos(a0 + (a1 - a0) * i / seg), cy + ry * math.sin(a0 + (a1 - a0) * i / seg), z) for i in range(seg + 1)]

def loft(rings, mat, center_fn, out, wfn, uv=(1.0, 1.0)):
    """connect successive rings; normals point away from center_fn(z)."""
    for r in range(len(rings) - 1):
        A, Bq = rings[r], rings[r + 1]
        for i in range(len(A) - 1):
            quad = [A[i], A[i + 1], Bq[i + 1], Bq[i]]
            n = _norm(_cross(_sub(quad[1], quad[0]), _sub(quad[3], quad[0])))
            c = center_fn(quad[0][2])
            if sum(n[j] * (quad[0][j] - c[j]) for j in range(3)) < 0:
                quad = [quad[0], quad[3], quad[2], quad[1]]
            vs = []
            for q in quad:
                rn = _norm([q[0] - c[0], q[1] - c[1], 0.25 * (q[2] - c[2])])
                vs.append((list(q), rn, wfn(q), [uv[0] * math.atan2(q[1] - c[1], q[0] - c[0]) / math.pi, uv[1] * q[2] / 12.0]))
            out.append((mat, [vs[0], vs[1], vs[2]])); out.append((mat, [vs[0], vs[2], vs[3]]))

def box(c, s, mat, out, wts, rotz=0.0):
    hx, hy, hz = s[0] / 2, s[1] / 2, s[2] / 2
    cs, sn = math.cos(math.radians(rotz)), math.sin(math.radians(rotz))
    def T(p): return [c[0] + p[0] * cs - p[1] * sn, c[1] + p[0] * sn + p[1] * cs, c[2] + p[2]]
    P = [T(p) for p in [[-hx,-hy,-hz],[hx,-hy,-hz],[hx,hy,-hz],[-hx,hy,-hz],[-hx,-hy,hz],[hx,-hy,hz],[hx,hy,hz],[-hx,hy,hz]]]
    for f in [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]:
        a, b, cc, d = [P[k] for k in f]
        n = _norm(_cross(_sub(b, a), _sub(d, a)))
        uvs = [[0, 0], [1, 0], [1, 1], [0, 1]]
        q = [(a, n, wts, uvs[0]), (b, n, wts, uvs[1]), (cc, n, wts, uvs[2]), (d, n, wts, uvs[3])]
        out.append((mat, [q[0], q[1], q[2]])); out.append((mat, [q[0], q[2], q[3]]))

# ------------------------------------------------------------------ the kit
def jumpsuit_material(z):
    if z < 25.5: return 'boots'
    if z < 41.0: return 'trousers'
    return 'coat'
def inflate_amount(p):
    x, y, z = p
    if z < 20.5: return 0.45
    if z < 25.5: return -0.2
    if z < 41.0: return -0.6                     # trousers stay well inside the skirt
    if abs(x) > 9.0 and z > 52: return 0.75      # sleeves
    return 1.0

def build(body):
    out = []
    W = lambda src: (lambda q: body.weights(q, src))
    pelvis = [('j:pelvis', 1.0)]
    # ---- greatcoat skirt (waist -> mid calf), flared, front/back a little flatter
    lv = [(42.5, 2.0, 7.25, 5.15), (40.0, 1.9, 7.6, 5.4), (37.0, 1.5, 8.6, 6.0), (34.0, 1.1, 10.0, 6.4),
          (29.0, 1.0, 10.7, 6.9), (23.0, 1.2, 11.2, 6.9), (17.5, 1.4, 11.8, 7.3)]
    seg = 36
    rings = [ring(z, cy, rx, ry, seg) for z, cy, rx, ry in lv]
    def skirt_w(q):
        z = q[2]
        knn = body.weights((q[0] * 0.8, q[1] * 0.7, max(z, 29.0)))
        t = max(0.0, min(1.0, (42.5 - z) / 25.0))
        return mix(pelvis, knn, 0.9 * t)
    loft(rings, 'coat', lambda z: (0, 1.5, z), out, skirt_w, (2.0, 1.0))
    # hem: a thicker turned edge
    hem2 = ring(17.0, 1.45, 11.9, 7.4, seg)
    loft([rings[-1], hem2], 'coat', lambda z: (0, 1.5, z + 3), out, skirt_w)
    # ---- belt with buckle and magazine pouches
    belt = [ring(39.6, 1.9, 7.95, 5.75, seg), ring(42.2, 1.95, 7.7, 5.55, seg)]
    loft(belt, 'belt', lambda z: (0, 1.9, z), out, lambda q: body.weights(q))
    box([0.0, -4.1, 40.9], [2.7, 0.5, 2.2], 'brass', out, pelvis)
    for sx in (-1, 1):
        box([sx * 4.2, -4.35, 38.9], [3.4, 1.7, 4.6], 'pouch', out, pelvis, rotz=sx * 24)
        box([sx * 4.2, -4.45, 41.3], [3.6, 2.0, 0.6], 'pouch', out, pelvis, rotz=sx * 24)   # flap
    # ---- collar: fitted ring around the neck of the coat
    col = [ring(58.8, 1.9, 6.3, 5.4, seg), ring(61.6, 1.6, 5.7, 5.05, seg), ring(62.9, 1.8, 6.05, 5.45, seg)]
    loft(col, 'coat', lambda z: (0, 1.7, 58.0), out, lambda q: body.weights(q))
    # ---- buttons down the front and cuffs
    for z in (44.5, 48.0, 51.5, 55.0, 58.0):
        near = [q for q, w in body.pts['body_jumpsuit'] if abs(q[2] - z) < 2.0 and abs(q[0] + 1.2) < 3.0 and q[1] < 0]
        p = (-1.2, min(q[1] for q in near) - 1.15, z)
        box(list(p), [0.75, 0.35, 0.75], 'brass', out, body.weights(p))
    # ---- shoulder boards (pogony)
    for sx in (-1, 1):
        near = [q for q, w in body.pts['body_jumpsuit'] if abs(q[0] - sx * 6.6) < 0.8 and abs(q[1] - 1.0) < 1.5]
        p = (sx * 6.6, 1.0, max(q[2] for q in near) + 1.15)
        box(list(p), [4.2, 2.2, 0.35], 'pogon', out, body.weights(p))
    return out

def head_kit(body):
    """ushanka with flaps down + scarf over the lower face; all bound to the head/neck."""
    out = []
    hw = lambda q: body.weights(q, ('head', 'body_jumpsuit'))
    head = [('j:neck_head', 1.0)]
    seg = 32
    # scarf / bashlyk wrap: chin and mouth covered up to under the eyes
    sc = [(59.6, 0.9, 5.1, 4.9), (61.5, 0.4, 4.6, 5.0), (63.5, -0.2, 4.25, 5.25), (65.4, -0.45, 4.35, 5.55), (66.7, -0.5, 4.45, 5.6)]
    loft([ring(z, cy, rx, ry, seg) for z, cy, rx, ry in sc], 'scarf', lambda z: (0, 0, z), out,
         lambda q: mix(hw(q), head, max(0.0, min(1.0, (q[2] - 61.0) / 4.0))), (3.0, 1.0))
    # ushanka crown
    C = (0, -0.15, 71.5)
    lv = [(69.4, 4.5, 5.3), (72.5, 4.55, 5.35), (74.6, 4.35, 5.15), (75.7, 3.75, 4.45), (76.3, 2.45, 2.95), (76.5, 0.01, 0.01)]
    loft([ring(z, -0.15, rx, ry, seg) for z, rx, ry in lv], 'ushanka', lambda z: C, out, lambda q: head)
    # fur band
    band = [ring(69.2, -0.15, 5.25, 6.05, seg), ring(71.7, -0.15, 5.2, 6.0, seg)]
    loft(band, 'fur', lambda z: (0, -0.15, z), out, lambda q: head)
    # front flap folded up over the forehead with the red star
    fr = [ring(71.0, -0.15, 5.6, 6.4, 14, math.radians(232), math.radians(308)),
          ring(75.0, -0.15, 5.3, 6.1, 14, math.radians(235), math.radians(305))]
    loft(fr, 'fur', lambda z: C, out, lambda q: head)
    # ear flaps tied up along the sides of the crown, short back flap over the nape
    for a0, a1 in ((math.radians(-58), math.radians(52)), (math.radians(128), math.radians(238))):
        e0 = ring(71.2, -0.15, 5.25, 6.05, 12, a0, a1); e1 = ring(75.0, -0.15, 4.95, 5.75, 12, a0, a1)
        e0b = ring(71.2, -0.15, 5.9, 6.7, 12, a0, a1); e1b = ring(75.1, -0.15, 5.45, 6.25, 12, a0, a1)
        loft([e0b, e1b], 'fur', lambda z: C, out, lambda q: head)
        loft([e1, e1b], 'fur', lambda z: (0, -0.15, 90.0), out, lambda q: head)
    bk = [ring(69.6, -0.15, 5.1, 5.9, 12, math.radians(48), math.radians(132)), ring(66.4, -0.2, 5.0, 5.75, 12, math.radians(52), math.radians(128))]
    loft(bk, 'fur', lambda z: (0, -0.2, 68.0), out, lambda q: head)
    # star
    cx, cy, cz = 0.0, -6.55, 73.1; R, r = 0.95, 0.4; n = [0, -1, 0]; pts = []
    for k in range(10):
        a = math.pi / 2 + k * math.pi / 5; rr = R if k % 2 == 0 else r
        pts.append([cx + rr * math.cos(a), cy, cz + rr * math.sin(a)])
    for k in range(10):
        out.append(('star', [([cx, cy - 0.05, cz], n, head, [0.5, 0.5]), (pts[(k + 1) % 10], n, head, [0, 0]), (pts[k], n, head, [1, 1])]))
    return out
