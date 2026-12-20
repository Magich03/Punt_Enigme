# Builds the winter soldier model sources from PUNT's original Daniel model.
# usage: python soldier_build.py <daniel.mdl> <decompiled smd dir> <out dir> [preview]
import sys, os, math, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rig import Rig, mmul, mT, mv, euler2m, m2euler, axang
import retarget as RT
import gait as GT

MDL, SMDDIR, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
MODE = sys.argv[4] if len(sys.argv) > 4 else 'all'
PREVIEW = MODE == 'preview'
os.makedirs(OUT, exist_ok=True)
rig = Rig(MDL)
B = rig.B
I = rig.idx
REST = rig.rest
ID3 = [[1, 0, 0], [0, 1, 0], [0, 0, 1]]

def norm(v):
    l = math.sqrt(sum(x * x for x in v)) or 1.0
    return [x / l for x in v]
def sub(a, b): return [a[i] - b[i] for i in range(3)]
def add(a, b): return [a[i] + b[i] for i in range(3)]
def scl(a, s): return [x * s for x in a]
def dot(a, b): return sum(a[i] * b[i] for i in range(3))
def cross(a, b): return [a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]]
def align(a, b):
    a = norm(a); b = norm(b); ax = cross(a, b); s = math.sqrt(dot(ax, ax)); c = dot(a, b)
    if s < 1e-8: return [r[:] for r in ID3]
    return axang(ax, math.degrees(math.atan2(s, c)))
def frame(x, z):
    # rotation whose columns are x, y=z cross x, z (orthonormalized)
    x = norm(x); y = norm(cross(z, x)); z = cross(x, y)
    return [[x[0], y[0], z[0]], [x[1], y[1], z[1]], [x[2], y[2], z[2]]]
def lerp(a, b, t): return a + (b - a) * t
def smooth(t): t = max(0.0, min(1.0, t)); return t * t * (3 - 2 * t)
def lerpv(a, b, t): return [lerp(a[i], b[i], t) for i in range(3)]
def rx(d): return axang((1, 0, 0), d)
def ry(d): return axang((0, 1, 0), d)
def rz(d): return axang((0, 0, 1), d)

# ---------------------------------------------------------------- rest data (model faces -Y, left = +X)
def wpos(name, W=None): return (W or REST)[I['j:' + name]][1]
SH_R, SH_L = wpos('arm_r_upper1'), wpos('arm_l_upper1')
UPPER = math.dist(SH_R, wpos('arm_r_forearm_1'))
FORE = math.dist(wpos('arm_r_forearm_1'), wpos('arm_r_hand'))

# ---------------------------------------------------------------- rifle (rifle space: +X muzzle, +Y left, +Z up, origin = pistol grip)
def box(c, s, mat, rot=None):
    hx, hy, hz = s[0] / 2, s[1] / 2, s[2] / 2
    P = [[-hx,-hy,-hz],[hx,-hy,-hz],[hx,hy,-hz],[-hx,hy,-hz],[-hx,-hy,hz],[hx,-hy,hz],[hx,hy,hz],[-hx,hy,hz]]
    if rot: P = [mv(rot, p) for p in P]
    P = [add(p, c) for p in P]
    F = [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
    tris = []
    for f in F:
        a, b, c2, d = [P[k] for k in f]
        n = norm(cross(sub(b, a), sub(d, a)))
        for t in ((a, b, c2), (a, c2, d)):
            tris.append((mat, [(p, n) for p in t]))
    return tris
def cyl(p0, p1, r, mat, seg=10):
    ax = norm(sub(p1, p0)); up = [0, 0, 1] if abs(ax[2]) < 0.9 else [1, 0, 0]
    u = norm(cross(ax, up)); w = cross(ax, u); tris = []
    for k in range(seg):
        a0 = 2 * math.pi * k / seg; a1 = 2 * math.pi * (k + 1) / seg
        d0 = add(scl(u, math.cos(a0)), scl(w, math.sin(a0))); d1 = add(scl(u, math.cos(a1)), scl(w, math.sin(a1)))
        q = [add(p0, scl(d0, r)), add(p1, scl(d0, r)), add(p1, scl(d1, r)), add(p0, scl(d1, r))]
        tris.append((mat, [(q[0], d0), (q[1], d0), (q[2], d1)])); tris.append((mat, [(q[0], d0), (q[2], d1), (q[3], d1)]))
        tris.append((mat, [(p1, ax), (q[2], ax), (q[1], ax)])); tris.append((mat, [(p0, scl(ax, -1)), (q[0], scl(ax, -1)), (q[3], scl(ax, -1))]))
    return tris
def rifle_tris():
    t = []
    M, W, D = 'rifle_metal', 'rifle_wood', 'rifle_dark'
    t += box([3.2, 0, 1.6], [9.5, 1.15, 2.1], M)                    # receiver
    t += box([3.0, 0, 2.85], [8.5, 0.95, 0.45], D)                  # dust cover
    t += cyl([7.8, 0, 1.9], [21.0, 0, 1.9], 0.28, D)                # barrel
    t += cyl([7.8, 0, 2.55], [14.0, 0, 2.55], 0.33, M)              # gas tube
    t += box([10.4, 0, 1.75], [5.2, 1.45, 1.35], W)                 # lower handguard
    t += box([10.6, 0, 2.6], [4.4, 1.15, 0.7], W)                   # upper handguard
    t += box([20.2, 0, 2.55], [0.5, 0.35, 0.9], D)                  # front sight
    t += box([1.1, 0, -1.4], [1.4, 0.95, 3.6], W, rx(0) and ry(-18))   # pistol grip
    t += box([5.2, 0, -1.6], [1.7, 0.85, 3.4], D, ry(-24))          # magazine
    t += box([6.4, 0, -3.9], [1.6, 0.85, 2.0], D, ry(-38))          # magazine curve
    t += box([-4.4, 0, 0.6], [7.6, 1.25, 2.3], W, ry(10))           # stock
    t += box([-8.25, 0, -0.1], [0.6, 1.35, 3.0], D, ry(10))         # butt plate
    return t
import agent_rifle
AGENT_RIFLE = os.environ.get('AGENT_RIFLE')
if AGENT_RIFLE:
    _AR, _ = agent_rifle.load(AGENT_RIFLE, os.environ['AGENT_RIFLE_VTF'])
    rifle_tris = lambda: _AR
RIFLE_GRIP = [0, 0, 0]
RIFLE_GUARD = [8.4, 0, 1.2] if AGENT_RIFLE else [10.4, 0, 0.9]
RIFLE_BUTT = [-8.4, 0, 0.2]

# ---------------------------------------------------------------- poses
FWD = [0, -1, 0]; LEFT = [1, 0, 0]; UP = [0, 0, 1]
def rifle_rot(pitch=0.0, yaw=0.0, roll=0.0):
    # rifle +X forward (model -Y), +Y = model +X (left), +Z up; then pitch (muzzle up +), yaw (muzzle to left +), roll
    base = [[0, 1, 0], [-1, 0, 0], [0, 0, 1]]   # columns: rifle X->(0,-1,0), rifle Y->(1,0,0), Z->Z
    base = [[base[r][c] for c in range(3)] for r in range(3)]
    base = [[0, 1, 0], [-1, 0, 0], [0, 0, 1]]
    R = mmul(base, mmul(rz(yaw), mmul(ry(-pitch), rx(roll))))
    return R
POSES = {
    # grip position (model space), rifle rotation params, spine lean, head pitch
    'low':  dict(grip=[-5.2, -8.5, 45.5], rot=(-38, 22, -12), lean=2, head=4),
    'port': dict(grip=[-4.6, -7.0, 49.0], rot=(-20, 30, -20), lean=1, head=2),
    'aim':  dict(grip=[-3.4, -8.2, 59.0], rot=(1.5, 2, -6), lean=7, head=9),
    # butt stroke in one vertical plane: rifle swung upright in front of the chest, then the butt arcs forward-up into the face
    'wind': dict(grip=[-3.6, -5.0, 49.5], rot=(72, 4, -4), lean=-3, head=7),
    'cock': dict(grip=[-3.6, -2.5, 47.5], rot=(62, 4, -4), lean=-6, head=8),
    'strike': dict(grip=[-2.2, -19.5, 65.5], rot=(166, 2, -2), lean=16, head=10),
    'recoil': dict(grip=[-2.6, -16.5, 63.5], rot=(158, 2, -2), lean=12, head=9),
}
def blend_pose(a, b, t):
    A, Bp = POSES[a] if isinstance(a, str) else a, POSES[b] if isinstance(b, str) else b
    return dict(grip=lerpv(A['grip'], Bp['grip'], t), rot=tuple(lerp(A['rot'][k], Bp['rot'][k], t) for k in range(3)),
                lean=lerp(A['lean'], Bp['lean'], t), head=lerp(A['head'], Bp['head'], t))

HAND_R_M = None  # hand orientation relative to rifle, computed once
def hand_frames():
    # right hand: fingers (rest -X) wrap the grip -> rifle (0.15,-0.25,-1) ; palm (rest -Z) -> rifle +Y (towards the rifle)
    # these are expressed as rotations G such that G * rest_dir = desired (in rifle space)
    r_f = norm([0.35, -0.2, -1.0]); r_p = norm([0, 1.0, 0.0])
    Gr = mmul(frame(r_f, cross(r_f, r_p)), mT(frame([-1, 0, 0], cross([-1, 0, 0], [0, 0, -1]))))
    l_f = norm([0.1, -1.0, 0.25]); l_p = norm([0, 0.2, 1.0])
    Gl = mmul(frame(l_f, cross(l_f, l_p)), mT(frame([1, 0, 0], cross([1, 0, 0], [0, 0, -1]))))
    return Gr, Gl, r_f, l_f
GR, GL, R_FING, L_FING = hand_frames()

def ik(S, T, a, b, pole):
    d = sub(T, S); L = math.sqrt(dot(d, d)); L = max(1e-3, min(L, a + b - 0.05)); dn = norm(d)
    T = add(S, scl(dn, L))
    cosA = (a * a + L * L - b * b) / (2 * a * L); cosA = max(-1, min(1, cosA)); sinA = math.sqrt(1 - cosA * cosA)
    pn = norm(sub(pole, scl(dn, dot(pole, dn))))
    E = add(S, add(scl(dn, a * cosA), scl(pn, a * sinA)))
    return E, T

FINGERS_R = [n for n in I if n.startswith('j:arm_r_hand_f')]
FINGERS_L = [n for n in I if n.startswith('j:arm_l_hand_f')]

def solve(pose, legs=None, root=(0, 0, 0), breathe=0.0, look=0.0):
    """returns world transforms for a pose dict."""
    D = {}
    lean = pose['lean']
    D['j:spine_2'] = rx(lean * 0.4 + breathe)
    D['j:spine_3'] = rx(lean * 0.35)
    D['j:spine_4'] = mmul(rz(look * 0.4), rx(lean * 0.25 - breathe * 0.5))
    D['j:neck_head'] = mmul(rz(look * 0.6), mmul(rx(pose['head'] - lean * 0.6), ry(-4 if pose is POSES.get('aim') else 0)))
    if legs:
        for k, v in legs.items():
            D[k] = mmul(v, D[k]) if k in D else v
    # first pass: torso and legs so shoulders are known
    W = rig.pose(D, root)
    Rr = rifle_rot(*pose['rot'])
    # grip is defined relative to the torso: move it with spine_4 motion
    sp = I['j:spine_4']; Ms = mmul(W[sp][0], mT(REST[sp][0]))
    gp = add(W[sp][1], mv(Ms, sub(pose['grip'], REST[sp][1])))
    Rr = mmul(Ms, Rr)
    guard = add(gp, mv(Rr, RIFLE_GUARD))
    wr = sub(gp, mv(Rr, scl(R_FING, 3.0)))       # wrist sits behind the palm
    wl = sub(guard, mv(Rr, scl(L_FING, 2.8)))
    for side, target, G, pole in (('r', wr, GR, [-1.0, 0.6, -1.0]), ('l', wl, GL, [0.9, 0.2, -1.0])):
        up, fo, ha = 'j:arm_%s_upper1' % side, 'j:arm_%s_forearm_1' % side, 'j:arm_%s_hand' % side
        S = W[I[up]][1]
        E, T = ik(S, target, UPPER, FORE, mv(Ms, pole))
        u0 = sub(REST[I[fo]][1], REST[I[up]][1])
        par = B[I[up]]['parent']; Pm = mmul(W[par][0], mT(REST[par][0]))
        D[up] = align(u0, mv(mT(Pm), sub(E, S)))
        W = rig.pose(D, root)
        f0 = sub(REST[I[ha]][1], REST[I[fo]][1]); Pm = mmul(W[I[up]][0], mT(REST[I[up]][0]))
        D[fo] = align(f0, mv(mT(Pm), sub(T, E)))
        W = rig.pose(D, root)
        Pm = mmul(W[I[fo]][0], mT(REST[I[fo]][0]))
        D[ha] = mmul(mT(Pm), mmul(Rr, G))
        W = rig.pose(D, root)
    # finger curl
    for n in FINGERS_R + FINGERS_L:
        seg = n[-1]; thumb = n[-2] == '0'
        amt = (28 if thumb else 62) if seg != '1' else (18 if thumb else 48)
        D[n] = ry(-amt if '_r_' in n else amt)
    W = rig.pose(D, root)
    return D, W, gp, Rr

def walk_legs(c, amp=1.0, stride=24.0):
    s = math.sin(c); co = math.cos(c)
    L = {}
    for side, ph in (('r', 0.0), ('l', math.pi)):
        sw = math.sin(c + ph); vel = math.cos(c + ph)
        thigh = -stride * sw * amp
        knee = (8 + 46 * max(0.0, vel) ** 1.6) * amp + 4
        foot = -(thigh + knee) * 0.85 + (6 * min(0, sw) * amp)
        L['j:leg_%s_thigh' % side] = rx(thigh)
        L['j:leg_%s_calf' % side] = rx(knee)
        L['j:leg_%s_foot' % side] = rx(foot)
    return L
def stand_legs(bend=6.0, wide=0.0):
    L = {}
    for side, sg in (('r', 1), ('l', -1)):
        L['j:leg_%s_thigh' % side] = mmul(ry(-wide * sg), rx(-bend))
        L['j:leg_%s_calf' % side] = rx(bend * 2)
        L['j:leg_%s_foot' % side] = rx(-bend)
    return L
AMP_WALK = {'j:pelvis': 0.55, 'j:spine_1': 0.5, 'j:spine_2': 0.45, 'j:spine_3': 0.45, 'j:spine_4': 0.4, 'j:neck': 0.3, 'j:neck_head': 0.3}
AMP_STAND = {k: 0.5 for k in RT.MAP.values()}
def mix_d(A, Bd, t):
    out = {}
    for k in set(A) | set(Bd):
        a = A.get(k, ID3); b = Bd.get(k, ID3)
        out[k] = mmul(a, RT.rscale(mmul(mT(a), b), t))
    return out
def clip_body(t_walk_u, env, legamp=1.0, t_idle=0.0, idle_amp=1.0):
    """walk cycle position u (0..1, right heel strike at 0), blended with the original stand clip by env"""
    amp = dict(AMP_WALK)
    for k in RT.MAP.values():
        if 'leg' in k: amp[k] = legamp
    Dw, Pw = RT.WALK.deltas(t_walk_u, amp)
    Ds, Ps = RT.STAND.deltas((t_idle * RT.STAND.fps / RT.STAND.n) % 1.0, {k: v * idle_amp for k, v in AMP_STAND.items()}, 0.5)
    D = mix_d(Ds, Dw, env)
    P = tuple(lerp(Ps[j], Pw[j], env) for j in range(3))
    return D, P
def bob(c, amp=1.0): return (0, 0, -0.9 * amp * abs(math.cos(c)) - 0.6 * amp)

# ---------------------------------------------------------------- output (rotate model so it faces +X)
GROT = ID3   # SMD forward stays -Y: studiomdl itself turns it to face +X (as the agent's sentry rig does)
def local_frames(W, root=(0, 0, 0)):
    out = []
    for i, b in enumerate(B):
        R, P = W[i]
        if b['parent'] < 0:
            R2 = mmul(GROT, R); P2 = mv(GROT, P)
            out.append((P2, m2euler(R2)))
        else:
            pr, pp = W[b['parent']]
            out.append((b['pos'], m2euler(mmul(mT(pr), R))))
    return out
def nodes_block():
    return ['version 1', 'nodes'] + ['%d "%s" %d' % (i, b['name'], b['parent']) for i, b in enumerate(B)] + ['end']
def write_anim(name, frames):
    L = nodes_block() + ['skeleton']
    for t, W in enumerate(frames):
        L.append('time %d' % t)
        for i, (p, r) in enumerate(local_frames(W)):
            L.append('%d %.5f %.5f %.5f %.6f %.6f %.6f' % (i, p[0], p[1], p[2], r[0], r[1], r[2]))
    L.append('end')
    open(os.path.join(OUT, name + '.smd'), 'w').write('\n'.join(L) + '\n')

# reference: Daniel's skeleton and hands, re-dressed as a Soviet winter soldier (greatcoat, belt kit, ushanka, scarf)
import garments
DROP = {'head_hair', 'body_misc_buckle', 'body_shoelace', 'body_misc_tabs'}
MATMAP = {'head': 'skin', 'head_eye_left': 'eye', 'head_eye_right': 'eye', 'head_teeth': 'teeth', 'head_tongue': 'teeth',
          'body_shoes': 'boots', 'arms': 'gloves'}
GROUPS = {'head': {'skin', 'eye', 'teeth', 'scarf', 'ushanka', 'fur', 'star'}, 'gloves': {'gloves'},
          'rifle': {'rifle_metal', 'rifle_wood', 'rifle_dark', 'rifle_sling'}}
def group_of(mat):
    for g, ms in GROUPS.items():
        if mat in ms: return g
    return 'coat'
def write_reference():
    body = garments.Body(SMDDIR)
    head = ['version 1'] + nodes_block()[1:] + ['skeleton', 'time 0']
    for i, (p, r) in enumerate(local_frames(REST)):
        head.append('%d %.5f %.5f %.5f %.6f %.6f %.6f' % (i, p[0], p[1], p[2], r[0], r[1], r[2]))
    head += ['end', 'triangles']
    out = {g: list(head) for g in ('head', 'coat', 'gloves', 'rifle')}
    def emit(mat, verts):
        L = out[group_of(mat)]; L.append(mat)
        for v, n, w, uv in verts:
            v = mv(GROT, v); n = mv(GROT, n)
            L.append('0 %.5f %.5f %.5f %.5f %.5f %.5f %.4f %.4f %d %s' % (v[0], v[1], v[2], n[0], n[1], n[2], uv[0], uv[1], len(w),
                     ' '.join('%d %.4f' % (I[b], x) for b, x in w)))
    for mat, vs in body.tris:
        if mat in DROP: continue
        if mat == 'body_jumpsuit':
            zc = sum(v[0][2] for v in vs) / 3.0
            nm = garments.jumpsuit_material(zc)
            emit(nm, [([v[0][j] + v[1][j] * garments.inflate_amount(v[0]) for j in range(3)], v[1], v[3], v[2]) for v in vs])
        elif mat == 'body_shoes':
            emit('boots', [([v[0][j] + v[1][j] * 0.25 for j in range(3)], v[1], v[3], v[2]) for v in vs])
        else:
            emit(MATMAP.get(mat, mat), [(v[0], v[1], v[3], v[2]) for v in vs])
    for mat, vs in garments.build(body) + garments.head_kit(body):
        emit(mat, vs)
    # rifle in aim pose -> bind space of the right hand
    D, W, grip, Rr = solve(POSES['aim'], stand_legs())
    h = I['j:arm_r_hand']; Rh, Ph = W[h]; R0, P0 = REST[h]
    toBind = mmul(R0, mT(Rh))
    for mat, vs in rifle_tris():
        vv = []
        for p, n in vs:
            wp = add(grip, mv(Rr, p)); wn = mv(Rr, n)
            vv.append((add(P0, mv(toBind, sub(wp, Ph))), mv(toBind, wn), [('j:arm_r_hand', 1.0)], [(p[0] + 9) / 30.0, (p[2] + 4) / 8.0]))
        emit(mat, vv)
    for g, L in out.items():
        L.append('end')
        open(os.path.join(OUT, 'soldier_%s.smd' % g), 'w').write('\n'.join(L) + '\n')

# ---------------------------------------------------------------- sequences
IDLE_N = int(round(RT.STAND.n / RT.STAND.fps * 30))
IDLE_G = GT.Gait(rig, [], lambda t: 0.0, track=6.8)
IDLE_G2 = GT.Gait(rig, [], lambda t: 0.0, track=8.0)
def seq_idle():
    fr = []
    for f in range(IDLE_N + 1):
        t = f / 30.0; b = math.sin(t / (IDLE_N / 30.0) * 4 * math.pi) * 1.0
        D, root = walk(IDLE_G, t, 0.6)
        D, W, _g, _r = solve(POSES['low'], D, root=root, breathe=b); fr.append(W)
    return fr
def seq_cover_idle():
    fr = []
    for f in range(IDLE_N + 1):
        t = f / 30.0; b = math.sin(t / (IDLE_N / 30.0) * 6 * math.pi) * 0.5
        D, root = walk(IDLE_G2, t, 0.35)
        D, W, _g, _r = solve(POSES['aim'], D, root=root, breathe=b); fr.append(W)
    return fr
FPS = 30
def keyed(t, keys):
    # keys: list of (time, pose)
    for k in range(len(keys) - 1):
        t0, p0 = keys[k]; t1, p1 = keys[k + 1]
        if t0 <= t <= t1: return blend_pose(p0, p1, smooth((t - t0) / max(1e-6, t1 - t0)))
    return blend_pose(keys[-1][1], keys[-1][1], 0)
def step_u(t, S, hold=0.62):
    """walk cycle position for footstep times S (each step = half cycle) and blend weight"""
    if t <= S[0]:
        return 0.5 * (t - S[0]) / 0.5, smooth(1 - (S[0] - t) / 0.45)
    if t >= S[-1]:
        return 0.5 * (len(S) - 1) + 0.5 * min(1.0, (t - S[-1]) / 0.5) * 0.0, smooth(1 - (t - S[-1]) / 0.4)
    k = max(j for j in range(len(S)) if S[j] <= t); gap = S[k + 1] - S[k]
    if gap < 0.9: return 0.5 * (k + (t - S[k]) / gap), 1.0
    # long pause: finish the step, stand, start again
    u = 0.5 * (k + min(1.0, (t - S[k]) / hold)) if t < S[k + 1] - hold else 0.5 * (k + 1 - (S[k + 1] - t) / hold)
    env = max(smooth(1 - (t - S[k]) / 0.45), smooth(1 - (S[k + 1] - t) / 0.45))
    return u, env
INT_STEPS = [6.30, 6.84, 7.38, 9.70]
def int_dist(t):
    # three measured paces in with the rifle up (stops at ~52 from the player), then one long lunge into the blow
    d = 11.0 * max(0.0, min(3.0, (t - (INT_STEPS[0] - 0.27)) / 0.54))
    return d + 18.0 * smooth((t - 9.46) / 0.30)
def seq_intercept():
    # lead soldier: alarm 1.06, safety 2.52, chamber 2.83, advance 5.78-8.48, butt strike 9.46-9.82
    keys = [(0, 'low'), (1.3, 'low'), (2.4, 'port'), (2.9, 'aim'), (9.02, 'aim'), (9.34, 'wind'), (9.60, 'cock'), (9.78, 'strike'), (9.96, 'recoil'), (10.2, 'recoil')]
    g = GT.Gait(rig, INT_STEPS, int_dist, track=7.0, lift=0.8)
    fr = []
    for f in range(307):
        t = f / FPS
        pose = keyed(t, keys)
        if 2.6 < t < 2.83: pose = dict(pose, grip=add(pose['grip'], [0, 0, 0.8 * math.sin((t - 2.6) / 0.23 * math.pi)]))
        D, root = walk(g, t, 0.25, 0.6, rooty=-int_dist(t))
        D, W, _g, _r = solve(pose, D, root=root, look=0)
        fr.append(W)
    return fr
def seq_cover():
    keys = [(0, 'low'), (0.6, 'low'), (1.4, 'port'), (2.0, 'aim'), (10.2, 'aim')]
    fr = []
    for f in range(307):
        t = f / FPS
        pose = keyed(t, keys)
        sway = math.sin(t * 1.3) * 0.5
        pose = dict(pose, grip=add(pose['grip'], [sway * 0.3, 0, sway * 0.2]))
        Dl, root = walk(IDLE_G2, t, 0.3)
        D, W, _g, _r = solve(pose, Dl, root=root, look=0); fr.append(W)
    return fr
ESC_STEPS = [16.16, 16.51, 16.86, 17.21, 17.56, 17.91, 18.25, 18.60, 18.95, 19.30, 19.65, 20.00, 20.35, 20.69, 21.04, 21.39, 21.74, 22.08, 22.43, 22.78,
    23.12, 23.47, 23.82, 24.16, 24.51, 24.86, 25.21, 25.55, 25.90, 26.38, 26.87, 27.36, 27.86, 28.35, 28.84, 29.33, 29.82, 30.32, 30.81, 31.30,
    31.79, 32.28, 32.77, 33.27, 33.76, 34.25, 34.74, 35.23, 35.73, 36.22, 36.71, 37.20, 37.69, 38.19, 38.68, 39.17, 39.56, 39.97, 40.32, 40.76,
    41.21, 41.66, 42.11, 42.56, 43.01, 43.46, 44.28, 44.43, 44.89, 45.25, 45.61, 45.96, 46.32, 46.68, 47.04, 47.40, 47.75, 48.11, 48.47, 48.83,
    49.18, 49.54, 49.90, 50.26, 50.62, 50.97, 51.33, 51.69, 52.00, 52.31, 52.61, 52.92, 53.23, 53.54, 53.84, 54.15, 54.46, 54.76, 55.07, 55.38,
    55.69, 55.99, 56.30, 56.61, 56.92, 57.22, 57.53, 57.84, 58.14, 58.45, 58.76, 59.07, 59.37, 59.68]
ESC_PATH = [(10.00, (2752, -3962, 448)), (16.60, (2752, -3962, 448)), (17.25, (2753, -3964, 448)), (18.25, (2756, -3990, 448)), (19.65, (2754, -4064, 512)),
    (23.90, (2750, -4423, 512)), (24.65, (2749, -4486, 512)), (25.28, (2751, -4530, 502)), (25.93, (2786, -4544, 492)), (28.50, (2895, -4544, 449)),
    (35.00, (3166, -4544, 344)), (38.55, (3316, -4544, 285)), (39.20, (3342, -4535, 274)), (39.97, (3342, -4490, 256)), (40.33, (3341, -4466, 256)),
    (43.39, (3326, -4303, 256)), (43.61, (3325, -4289, 256)), (44.28, (3324, -4230, 101)), (44.87, (3323, -4204, 100)), (45.85, (3294, -4136, 94)),
    (47.15, (3284, -4044, 78)), (48.75, (3297, -3931, 61)), (50.45, (3320, -3808, 41)), (51.69, (3393, -3718, 31)), (52.74, (3426, -3630, 31)),
    (54.07, (3454, -3505, 49)), (55.74, (3465, -3349, 56)), (56.96, (3480, -3240, 59)), (57.65, (3530, -3188, 59)), (58.75, (3622, -3159, 61)),
    (59.36, (3672, -3140, 81)), (59.78, (3680, -3122, 74)), (60.00, (3680, -3122, 74))]
# ---- gunpoint start: he waits covering the player, barks, jabs the rifle at him, turns and leads (path retimed to 36 s)
ESC_GO = 18.55
# hold at the foot of the ramp (where the original walk had him at 18.25) and keep the original timing from 19.65 on,
# so the player stays ~120 units behind him once he leads
ESC_PATH = [(10.00, (2756, -3990, 448)), (ESC_GO, (2756, -3990, 448))] + [(t, p) for t, p in ESC_PATH if t >= 19.6]
ESC_STEPS = [18.40, 18.68, 18.98, 19.30] + [t for t in ESC_STEPS if t >= 19.6]
POSES['jab'] = dict(grip=[-3.4, -15.5, 57.5], rot=(-5, 2, -6), lean=11, head=10)
ESC_KEYS = [(10.0, 'aim'), (17.85, 'aim'), (18.02, 'jab'), (18.20, 'aim'), (18.40, 'aim'), (18.95, 'port'), (19.75, 'low'), (61.0, 'low')]
def body_idle(t, amp):
    D, P = RT.STAND.deltas((t * RT.STAND.fps / RT.STAND.n) % 1.0, {k: amp for k in ('j:pelvis', 'j:spine_1', 'j:spine_2', 'j:spine_3', 'j:spine_4', 'j:neck', 'j:neck_head')}, 0.0)
    return {k: v for k, v in D.items() if 'leg' not in k}
def walk(g, t, idle_amp=0.35, sway=1.0, rooty=0.0):
    F, D, drop, targets = g.pose(t, sway, extra=body_idle(t, idle_amp), rootxy=(0.0, rooty))
    D = g.solve_legs(F, D, drop, targets)
    return D, (0.0, rooty, -drop)
def seq_escort():
    g = GT.Gait(rig, ESC_STEPS, GT.path_distance(ESC_PATH))
    fr = []
    for f in range(1001):
        t = 10.0 + f / 20.0
        D, root = walk(g, t, 0.3)
        D, W, _g, _r = solve(keyed(t, ESC_KEYS), D, root=root, breathe=0.3 * math.sin(t * 2.0)); fr.append(W)
    return fr

def write_qc():
    qc = '''$modelname "characters/soldier/soldier.mdl"
$body "head" "soldier_head.smd"
$body "coat" "soldier_coat.smd"
$body "gloves" "soldier_gloves.smd"
$body "rifle" "soldier_rifle.smd"
$cdmaterials "models/characters/soldier/"
$surfaceprop "flesh"
$bbox -16 -16 0 16 16 72
$cbox -16 -16 0 16 16 72
$illumposition 0 0 36
$sequence sentry_idle "sentry_idle.smd" fps 30 loop
$sequence intercept "intercept.smd" fps 30
$sequence cover "cover.smd" fps 30
$sequence cover_idle "cover_idle.smd" fps 30 loop
$sequence escort "escort.smd" fps 20
'''
    open(os.path.join(OUT, 'soldier.qc'), 'w').write(qc)

if __name__ == '__main__':
    if PREVIEW:
        import preview
        for nm, pose, legs in (('low', 'low', stand_legs()), ('aim', 'aim', stand_legs(9, 4)), ('strike', 'strike', stand_legs())):
            D, W, _g, _r = solve(POSES[pose], legs)
            preview.render(rig, W, SMDDIR, os.path.join(OUT, 'pv_' + nm), rifle_tris(), _g, _r, __import__('ushanka').build())
        sys.exit()
    write_reference(); write_qc()
    if MODE == 'ref': print('ref ok'); sys.exit()
    write_anim('sentry_idle', seq_idle()); write_anim('cover_idle', seq_cover_idle())
    write_anim('cover', seq_cover()); write_anim('intercept', seq_intercept()); write_anim('escort', seq_escort())
    print('ok')
