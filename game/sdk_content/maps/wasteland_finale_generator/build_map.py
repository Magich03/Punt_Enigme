# Builds wasteland_finale_src.vmf: original BMF geometry, retextured with original PUNT materials,
# the Soviet base (huts, watchtower, brick HQ, buried buses, poles, trees) and a 3D skybox
# (mountains, panel blocks, distant village), plus the scripted ending entities.
import sys, os, re, math, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vmf, geom, hq
import brushes as B

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', '..', 'backup_drugi_agent_2026-12-18', 'original_bmf', 'wasteland_finale.BMF')
ENTS = os.path.join(HERE, 'agent_entities.txt')
OUT = sys.argv[1]
random.seed(1917)

root = vmf.parse(open(SRC).read())
world = root.all('world')[0]

# ------------------------------------------------------------------ 1. retexture the greybox
SNOW = 'NATURE/PUNTSNOW01B'
def inside(b, x0, y0, x1, y1, z0=-9999, z1=9999):
    return b[0] >= x0 and b[1] >= y0 and b[3] <= x1 and b[4] <= y1 and b[2] >= z0 and b[5] <= z1

def pick(b, n, mat, center):
    m = mat.upper()
    if m.startswith('TOOLS') or 'SNOW' in m or 'ROCK_WALL' in m or 'METALGRATE' in m or 'WATER' in m: return mat
    x, y, z = center
    if b[0] > -1600 and b[3] < 1500 and b[4] > -2100: return mat          # the narthex wreck area keeps its look
    up = n[2] > 0.7; down = n[2] < -0.7
    # buried buses (DEFAULT2 placeholders in the snow field)
    if 'DEFAULT2' in m and b[0] > 2200 and b[4] < -3000:
        return None   # handled per bus below
    # wooden vista deck and walkway
    if inside(b, 2670, -4500, 2800, -3660, 400):
        return 'PUNT/WASTELAND/HUT_FLOOR' if up else 'PUNT/WASTELAND/HUT_PLANKS_DARK'
    if inside(b, 2670, -4500, 2800, -3660, -200, 460):                      # posts under the deck
        return 'PUNT/WASTELAND/HUT_PLANKS_DARK'
    # barracks north-west
    if inside(b, 2530, -2850, 3100, -2550):
        if 'REFLECTIVITY_30' in m or (abs(n[2]) > 0.2 and abs(n[2]) < 0.98): return SNOW if n[2] > 0 else 'PUNT/WASTELAND/HUT_PLANKS_DARK'
        if up: return 'PUNT/WASTELAND/HUT_FLOOR'
        return 'PUNT/WASTELAND/HUT_PLANKS'
    # brick HQ (the big block south-east of the path)
    if inside(b, 3380, -5180, 3980, -3960):
        if up: return SNOW
        return 'PUNT/WASTELAND/BRICK_RED'
    # concrete landing blocks below the pipe
    if inside(b, 3190, -4490, 3530, -4090):
        return SNOW if up else 'CONCRETE/CONC_DRT_PNL2_M'
    # pipe and its casing
    if inside(b, 2230, -4600, 3400, -4490):
        return SNOW if up else 'PUNT/WASTELAND/CASING'
    # crashed debris in the north-east hollow: rusted sheet metal
    if inside(b, 3770, -2900, 4300, -2300):
        return SNOW if n[2] > 0.6 else 'PUNT/WASTELAND/RUST_DARK'
    # bunker interior and the tall retaining walls
    if up: return 'CONCRETE/CONC_DRT_BASE_M' if b[5] < 1000 else 'CONCRETE/CONC_DRT_PNL1_M'
    if down: return 'CONCRETE/CONC_CLN_BASE_M'
    if 'REFLECTIVITY_10' in m: return 'CONCRETE/CONC_DRT_PNL2_M'
    if 'METALWALL' in m: return mat
    return 'CONCRETE/CONC_DRT_PNL1_M'

bus_groups = []
def retexture(sol):
    b = geom.bbox(sol); bus = False
    for side, n, poly in geom.face_polys(sol):
        mat = side.get('material')
        if not poly: continue
        c = [sum(p[i] for p in poly) / len(poly) for i in range(3)]
        nm = pick(b, n, mat, c)
        if nm is None: bus = True; continue
        if nm != mat:
            side.set('material', nm)
            # world aligned axes at 0.25 so the new textures are not stretched by old dev scales
            sc = B.MATSCALE.get(nm.upper(), 0.25)
            u, v, s = B.tex_axes(n, sc)
            side.set('uaxis', '[%.5f %.5f %.5f 0] %g' % (u[0], u[1], u[2], sc)); side.set('vaxis', '[%.5f %.5f %.5f 0] %g' % (v[0], v[1], v[2], sc))
    if bus: bus_groups.append((b, sol))

for s in world.all('solid'): retexture(s)
for e in root.all('entity'):
    for s in e.all('solid'): retexture(s)

# buses: three stacked slabs per vehicle -> body / window band / roof (snow on top)
bus_groups.sort(key=lambda t: (round(t[0][0] / 200), round(t[0][1] / 120), t[0][2]))
clusters = []
for b, s in bus_groups:
    cx, cy = (b[0] + b[3]) / 2, (b[1] + b[4]) / 2
    for cl in clusters:
        if abs(cl[0] - cx) < 150 and abs(cl[1] - cy) < 90: cl[2].append((b, s)); break
    else: clusters.append([cx, cy, [(b, s)]])
for k, (cx, cy, parts) in enumerate(clusters):
    parts.sort(key=lambda t: t[0][2])
    paint = 'PUNT/WASTELAND/BUS_YELLOW' if k % 2 == 0 else 'PUNT/WASTELAND/BUS_BLUE'
    for i, (b, s) in enumerate(parts):
        for side, n, poly in geom.face_polys(s):
            if n[2] > 0.6: m = SNOW
            elif i == 1 and abs(n[2]) < 0.6: m = 'PUNT/WASTELAND/WINDOW_HQ'
            elif n[2] < -0.6: m = 'PUNT/WASTELAND/RUST_DARK'
            else: m = paint
            side.set('material', m)
            u, v, sc = B.tex_axes(n, 0.25)
            side.set('uaxis', '[%.5f %.5f %.5f 0] 0.25' % tuple(u)); side.set('vaxis', '[%.5f %.5f %.5f 0] 0.25' % tuple(v))
print('buses', len(clusters))

# ------------------------------------------------------------------ 2. open the sky shell to a 3D skybox: keep the box, sky stays toolsskybox
world.set('skyname', 'sky_puntrain_hdr')

new_world = []      # extra world brushes
details = []        # (list of solids) per func_detail entity
points = []         # point entities

def ground(x, y, r=64):
    lo, hi = hq.h(x, y, r)
    return (lo if lo is not None else 0.0), (hi if hi is not None else 0.0)

def fit(sol, mat, px=128.0):
    for side, n, poly in geom.face_polys(sol):
        if side.get('material') != mat or not poly: continue
        u, v, _ = B.tex_axes(n, 0.25)
        us = [sum(p[i] * u[i] for i in range(3)) for p in poly]; vs = [sum(p[i] * v[i] for i in range(3)) for p in poly]
        su = (max(us) - min(us)) / px; sv = (max(vs) - min(vs)) / px
        if su < 1e-3 or sv < 1e-3: continue
        side.set('uaxis', '[%.5f %.5f %.5f %.4f] %.5f' % (u[0], u[1], u[2], -min(us) / su, su))
        side.set('vaxis', '[%.5f %.5f %.5f %.4f] %.5f' % (v[0], v[1], v[2], -min(vs) / sv, sv))
    return sol
GLASS = 'PUNT/WASTELAND/WINDOW_GLASS'
def window(cx, cy, yaw, z0, w, h, depth_out, back='PUNT/WASTELAND/WINDOW_DARK', trim='PUNT/WASTELAND/PLASTER_SOVIET', sill=True, S=None):
    """window on a wall facing local +y of yaw (cx,cy on the wall plane): dark backing, framed glass, painted casing"""
    out = [] if S is None else S
    out.append(B.obox(cx, cy, z0, z0 + h, w / 2, 0.75, yaw, back))
    gx, gy = B.local(cx, cy, yaw, 0, 1.0)
    out.append(fit(B.obox(gx, gy, z0, z0 + h, w / 2, 0.25, yaw, lambda n, _y=yaw: GLASS if abs(n[2]) < 0.2 and (n[0] * -math.sin(math.radians(_y)) + n[1] * math.cos(math.radians(_y))) > 0.9 else 'TOOLS/TOOLSNODRAW'), GLASS))
    tx, ty = B.local(cx, cy, yaw, 0, depth_out / 2)
    snowtop = lambda n, _m=trim: SNOW if n[2] > 0.7 else _m
    for ex in (-1, 1):                                       # side casings
        sx, sy = B.local(cx, cy, yaw, ex * (w / 2 + 1.5), depth_out / 2)
        out.append(B.obox(sx, sy, z0 - 2, z0 + h + 2, 1.5, depth_out / 2, yaw, trim))
    out.append(B.obox(tx, ty, z0 + h, z0 + h + 3, w / 2 + 3, depth_out / 2, yaw, snowtop))          # head
    ox, oy = B.local(cx, cy, yaw, 0, depth_out / 2 + 0.5)
    out.append(B.obox(ox, oy, z0 + h + 3, z0 + h + 9, w / 2 + 5, depth_out / 2 + 0.5, yaw, snowtop))  # cornice / nalichnik top
    if sill:
        out.append(B.obox(ox, oy, z0 - 4, z0, w / 2 + 4, depth_out / 2 + 1.5, yaw, snowtop))
    return out

# ------------------------------------------------------------------ 3. huts
def hut(cx, cy, yaw, L, W, H, wall='PUNT/WASTELAND/HUT_PLANKS', lit=False, chimney=True):
    lo, hi = ground(cx, cy, int(max(L, W) * 0.6))
    z0 = hi - 6                     # floor sits on the highest snow under it
    S = []
    S.append(B.obox(cx, cy, lo - 96, z0 + 10, L / 2 + 6, W / 2 + 6, yaw, lambda n: SNOW if n[2] > 0.7 else 'PUNT/WASTELAND/HUT_PLANKS_DARK'))
    zt = z0 + 10 + H
    S.append(B.obox(cx, cy, z0 + 10, zt, L / 2, W / 2, yaw, wall))
    ridge = zt + W * 0.42
    S.append(B.gable(cx, cy, yaw, L, W / 2, zt, ridge, wall))
    roofm = lambda n: SNOW if n[2] > 0.45 else 'PUNT/WASTELAND/HUT_PLANKS_DARK'
    for sd in (1, -1):
        S.append(B.roof_slab(cx, cy, yaw, L, W / 2, zt - 4, ridge, 7, sd, roofm, overhang=14))
    # corner logs
    for lx in (-L / 2, L / 2):
        for ly in (-W / 2, W / 2):
            px, py = B.local(cx, cy, yaw, lx, ly)
            S.append(B.obox(px, py, z0 + 4, zt + 2, 5, 5, yaw, 'PUNT/WASTELAND/HUT_PLANKS_DARK'))
    # door on the front (local -y side), windows along both long sides
    dx, dy = B.local(cx, cy, yaw, -L * 0.22, -W / 2 - 1.5)
    S.append(B.obox(dx, dy, z0 + 10, z0 + 10 + 84, 22, 2, yaw, 'PUNT/WASTELAND/HUT_DOOR'))
    lintel_x, lintel_y = B.local(cx, cy, yaw, -L * 0.22, -W / 2 - 3)
    S.append(B.obox(lintel_x, lintel_y, z0 + 94, z0 + 100, 26, 3, yaw, 'PUNT/WASTELAND/HUT_PLANKS_DARK'))
    nwin = max(1, int(L / 96))
    for side in (-1, 1):
        for i in range(nwin):
            lx = -L / 2 + L * (i + 0.5) / nwin
            if side == -1 and abs(lx + L * 0.22) < 40: continue
            wx, wy = B.local(cx, cy, yaw, lx, side * (W / 2))
            window(wx, wy, yaw if side == 1 else yaw + 180, z0 + 48, 30, 40, 3.0, S=S)
    if chimney:
        hx, hy = B.local(cx, cy, yaw, L * 0.25, W * 0.12)
        S.append(B.obox(hx, hy, zt, ridge + 40, 11, 11, yaw, lambda n: SNOW if n[2] > 0.7 else 'PUNT/WASTELAND/BRICK_DARK'))
        if lit:
            points.append(B.entity('env_smokestack', {'origin': '%g %g %g' % (hx, hy, ridge + 44), 'targetname': 'chimney_smoke', 'InitialState': '1',
                'BaseSpread': '6', 'SpreadSpeed': '6', 'Speed': '28', 'StartSize': '14', 'EndSize': '70', 'Rate': '5', 'JetLength': '260',
                'WindAngle': '35', 'WindSpeed': '18', 'SmokeMaterial': 'particle/particle_smokegrenade.vmt', 'rendercolor': '150 152 156',
                'renderamt': '70', 'twist': '4', 'roll': '6', 'angles': '-90 0 0'}))
    details.append(S)
    return z0

# basin village (the valley seen from the vista) and huts behind the fence
HUTS = [
    (4560, -3880, 12, 288, 176, 104, 'PUNT/WASTELAND/HUT_PLANKS', True),
    (4790, -3420, -78, 256, 160, 96, 'PUNT/WASTELAND/HUT_PLANKS_YELLOW', False),
    (4430, -2720, 4, 320, 176, 104, 'PUNT/WASTELAND/HUT_PLANKS', True),
    (4820, -2830, 96, 224, 160, 96, 'PUNT/WASTELAND/HUT_PLANKS_GREEN', False),
    (3340, -2480, -6, 288, 176, 104, 'PUNT/WASTELAND/HUT_PLANKS_YELLOW', True),
    (4700, -4560, 30, 256, 160, 100, 'PUNT/WASTELAND/HUT_PLANKS', False),
]
for h in HUTS: hut(*h)

# ------------------------------------------------------------------ 4. watchtower behind the checkpoint
def watchtower(cx, cy, yaw):
    lo, hi = ground(cx, cy, 70)
    S = []; P = 'PUNT/WASTELAND/HUT_PLANKS_DARK'
    top = hi + 300
    for lx in (-40, 40):
        for ly in (-40, 40):
            px, py = B.local(cx, cy, yaw, lx * 1.12, ly * 1.12)
            S.append(B.obox(px, py, lo - 64, top, 5, 5, yaw, P))
    for z in (hi + 90, hi + 190):
        for ly in (-45, 45):
            px, py = B.local(cx, cy, yaw, 0, ly)
            S.append(B.obox(px, py, z, z + 7, 50, 3, yaw, P))
            px, py = B.local(cx, cy, yaw, ly, 0)
            S.append(B.obox(px, py, z, z + 7, 3, 50, yaw, P))
    S.append(B.obox(cx, cy, top, top + 10, 60, 60, yaw, lambda n: SNOW if n[2] > 0.7 else P))       # platform
    for ly in (-58, 58):                                                                           # railing walls
        px, py = B.local(cx, cy, yaw, 0, ly); S.append(B.obox(px, py, top + 10, top + 52, 60, 3, yaw, 'PUNT/WASTELAND/HUT_PLANKS'))
        px, py = B.local(cx, cy, yaw, ly, 0); S.append(B.obox(px, py, top + 10, top + 52, 3, 55, yaw, 'PUNT/WASTELAND/HUT_PLANKS'))
    for lx in (-56, 56):
        for ly in (-56, 56):
            px, py = B.local(cx, cy, yaw, lx, ly)
            S.append(B.obox(px, py, top + 10, top + 120, 3, 3, yaw, P))
    rm = lambda n: SNOW if n[2] > 0.45 else P
    for sd in (1, -1):
        S.append(B.roof_slab(cx, cy, yaw, 120, 62, top + 118, top + 158, 6, sd, rm, overhang=10))
    S.append(B.gable(cx, cy, yaw, 112, 56, top + 120, top + 156, 'PUNT/WASTELAND/HUT_PLANKS'))
    details.append(S)
    lx, ly = B.local(cx, cy, yaw, 0, -40)
    points.append(B.entity('light_spot', {'origin': '%g %g %g' % (cx, cy, top + 110), 'angles': '-65 %g 0' % (yaw - 90), '_light': '255 214 160 260',
                                         '_inner_cone': '22', '_cone': '38', '_exponent': '1', 'pitch': '-65', '_quadratic_attn': '1',
                                         '_fifty_percent_distance': '300', '_zero_percent_distance': '700'}))
watchtower(3560, -2690, 0)

# ------------------------------------------------------------------ 5. windows, cornice and banner on the brick HQ
def facade(x0, y0, x1, y1, normal, zbase, ztop, step=104, floor=112):
    S = []
    length = math.hypot(x1 - x0, y1 - y0); ux, uy = (x1 - x0) / length, (y1 - y0) / length
    nx, ny = normal
    n = int((length - 64) // step)
    off = (length - (n - 1) * step) / 2
    z = zbase + 48
    while z + 72 < ztop - 40:
        for i in range(n):
            d = off + i * step
            cx, cy = x0 + ux * d + nx * 1.0, y0 + uy * d + ny * 1.0
            yaw = math.degrees(math.atan2(uy, ux))
            S.append(B.obox(cx, cy, z, z + 68, 22, 1.0, yaw, 'PUNT/WASTELAND/WINDOW_HQ'))
            gx, gy = x0 + ux * d + nx * 2.2, y0 + uy * d + ny * 2.2
            S.append(fit(B.obox(gx, gy, z + 1, z + 67, 21, 0.25, yaw, lambda q, _n=(nx, ny): GLASS if (q[0] * _n[0] + q[1] * _n[1]) > 0.9 else 'TOOLS/TOOLSNODRAW'), GLASS))
            sx, sy = x0 + ux * d + nx * 4, y0 + uy * d + ny * 4
            S.append(B.obox(sx, sy, z - 7, z, 28, 4, yaw, lambda q: SNOW if q[2] > 0.7 else 'PUNT/WASTELAND/PLASTER_SOVIET'))
            S.append(B.obox(sx, sy, z + 68, z + 76, 27, 4, yaw, 'PUNT/WASTELAND/PLASTER_SOVIET'))
            for ex in (-24, 24):
                qx, qy = x0 + ux * (d + ex) + nx * 3, y0 + uy * (d + ex) + ny * 3
                S.append(B.obox(qx, qy, z, z + 68, 2, 3, yaw, 'PUNT/WASTELAND/PLASTER_SOVIET'))
        z += floor
    # cornice and plinth
    yaw = math.degrees(math.atan2(uy, ux)); mx, my = (x0 + x1) / 2 + nx * 6, (y0 + y1) / 2 + ny * 6
    S.append(B.obox(mx, my, ztop - 22, ztop - 6, length / 2 + 6, 6, yaw, lambda q: SNOW if q[2] > 0.7 else 'PUNT/WASTELAND/PLASTER_SOVIET'))
    S.append(B.obox(mx - nx * 2, my - ny * 2, zbase - 40, zbase + 22, length / 2 + 2, 4, yaw, 'PUNT/WASTELAND/BRICK_DARK'))
    details.append(S)
GZ = 58
facade(3520, -3968, 3968, -3968, (0, 1), GZ, 512)           # north face toward the path
facade(3392, -4416, 3392, -5168, (-1, 0), GZ, 512)          # west faces toward the pipe
facade(3520, -3968, 3520, -4416, (-1, 0), GZ, 512)
facade(3392, -4416, 3520, -4416, (0, 1), GZ, 512)

# ------------------------------------------------------------------ 6. telegraph poles with sagging wires, fence posts
POLES = [(4060, -4720), (4300, -4250), (4520, -3790), (4700, -3330), (4880, -2860), (5040, -2420)]
prev = None
for k, (px, py) in enumerate(POLES):
    lo, hi = ground(px, py, 24)
    S = [B.obox(px, py, lo - 48, hi + 360, 5, 5, 0, 'PUNT/WASTELAND/HUT_PLANKS_DARK'),
         B.obox(px, py, hi + 330, hi + 338, 4, 44, 0, 'PUNT/WASTELAND/HUT_PLANKS_DARK')]
    details.append(S)
    for j, oy in enumerate((-38, 38)):
        name = 'wire_%d_%d' % (k, j)
        kv = {'origin': '%g %g %g' % (px, py + oy, hi + 342), 'targetname': name, 'Slack': '90', 'Width': '0.7', 'Subdiv': '6',
              'TextureScale': '1', 'RopeMaterial': 'cable/cable.vmt', 'MoveSpeed': '64', 'Collide': '0', 'Type': '0'}
        if k + 1 < len(POLES): kv['NextKey'] = 'wire_%d_%d' % (k + 1, j)
        points.append(B.entity('move_rope' if k == 0 else 'keyframe_rope', kv))
# posts along the existing chain-link fence
for t in range(0, 7):
    x = 3072 + t * 32 * 7 / 1.0
    if x > 3712: break
    y = -2776 if x < 3296 else -2768 - (x - 3296) / 416 * 208
    lo, hi = ground(x, y, 16)
    details.append([B.obox(x, y, lo - 32, 330, 4, 4, 0, 'PUNT/WASTELAND/RUST_DARK')])

# ------------------------------------------------------------------ 7. snow banks hiding the shell edges (east and north) with trees
def bank_h(x, y):
    e = max(0.0, (x - 4900) / 252.0); nn = max(0.0, (y + 2420) / 212.0)
    t = min(1.0, max(e, nn))
    base = -110 if x > 4200 else 0
    return base + (250 - base) * (t ** 1.4) + 18 * math.sin(x * 0.011) * math.cos(y * 0.013)
for y0 in range(-5408, -2208, 400):
    y1 = min(-2208, y0 + 400)
    new_world.append(B.disp_box(4896, y0, 5152, y1, -340, -120, bank_h))
for x0 in range(3200, 4896, 424):
    x1 = min(4896, x0 + 424)
    new_world.append(B.disp_box(x0, -2432, x1, -2208, -340, -140, bank_h))

TREES = []
for i in range(26):
    x = random.uniform(4960, 5120); y = random.uniform(-5300, -2300); TREES.append((x, y))
for i in range(18):
    x = random.uniform(3250, 5100); y = random.uniform(-2360, -2240); TREES.append((x, y))
for i in range(10):
    x = random.uniform(2300, 3050); y = random.uniform(-2440, -2250); TREES.append((x, y))
for x, y in TREES:
    zz = bank_h(x, y) if (x > 4890 or y > -2432) else ground(x, y, 16)[1]
    points.append(B.entity('prop_static', {'origin': '%g %g %g' % (x, y, zz - 6), 'angles': '0 %d 0' % random.randint(0, 359),
                                          'model': 'models/props_foliage/tree%d.mdl' % random.randint(1, 4), 'solid': '0',
                                          'rendercolor': '%d %d %d' % ((205, 212, 210) if random.random() < 0.6 else (150, 165, 160)),
                                          'disableshadows': '0', 'fademindist': '-1', 'skin': '0'}))

# ------------------------------------------------------------------ 8. 3D skybox
SKY_ORIGIN = (7600.0, 6000.0, 0.0); SC = 16.0
def S2(x, y, z): return (SKY_ORIGIN[0] + x / SC, SKY_ORIGIN[1] + y / SC, SKY_ORIGIN[2] + z / SC)
sky = []
SX0, SY0, SX1, SY1, SZ0, SZ1 = 6880, 4320, 9600, 7440, -240, 2720
T = 32
sky += [B.box(SX0 - T, SY0 - T, SZ0 - T, SX1 + T, SY0, SZ1 + T, 'TOOLS/TOOLSSKYBOX'), B.box(SX0 - T, SY1, SZ0 - T, SX1 + T, SY1 + T, SZ1 + T, 'TOOLS/TOOLSSKYBOX'),
        B.box(SX0 - T, SY0, SZ0 - T, SX0, SY1, SZ1 + T, 'TOOLS/TOOLSSKYBOX'), B.box(SX1, SY0, SZ0 - T, SX1 + T, SY1, SZ1 + T, 'TOOLS/TOOLSSKYBOX'),
        B.box(SX0, SY0, SZ0 - T, SX1, SY1, SZ0, 'TOOLS/TOOLSSKYBOX'), B.box(SX0, SY0, SZ1, SX1, SY1, SZ1 + T, 'TOOLS/TOOLSSKYBOX')]
def world_ground(X, Y):
    """world z of the far terrain: rising banks, a valley to the east, mountains in the north"""
    h = 220 + 160 * math.sin(X / 2600.0) * math.cos(Y / 3100.0)
    # valley floor east of the base
    h -= 150 * math.exp(-((Y + 3000) / 2600.0) ** 2) * min(1.0, max(0.0, (X - 6000) / 4000.0))
    # northern mountain range, highest north-north-east (left side of the vista)
    m = min(1.15, max(0.0, (Y - 1500) / 9000.0))
    h += 9800 * (m ** 1.6) * (0.75 + 0.25 * math.sin(X / 3300.0 + 1.2)) * math.exp(-((X - 9000) / 15000.0) ** 2)
    # south-east hills
    h += 1600 * min(2.0, max(0.0, (-Y - 9000) / 8000.0)) ** 1.3
    return h
# ground tiles in sky space (256 sky units = 4096 world)
step = 192
for sx in range(SX0, SX1, step):
    for sy in range(SY0, SY1, step):
        X0w = (sx - SKY_ORIGIN[0]) * SC; Y0w = (sy - SKY_ORIGIN[1]) * SC
        X1w = (min(sx + step, SX1) - SKY_ORIGIN[0]) * SC; Y1w = (min(sy + step, SY1) - SKY_ORIGIN[1]) * SC
        # skip what lies inside the playable shell (it is never seen from the sky camera)
        if X1w <= 5152 and Y1w <= -2208 and X0w >= 1952 and Y0w >= -5408: continue
        hf = lambda x, y: SKY_ORIGIN[2] + world_ground((x - SKY_ORIGIN[0]) * SC, (y - SKY_ORIGIN[1]) * SC) / SC
        sol = B.disp_box(sx, sy, min(sx + step, SX1), min(sy + step, SY1), SZ0 + 8, SZ0 + 40, hf, power=4)
        for sd in sol.all('side'): sd.set('lightmapscale', '64')
        sky.append(sol)
# panel housing blocks (5, 9 and 12 storeys) east and north-east
def panel_block(X, Y, yaw, L, D, floors):
    out = []; Hh = floors * 100 + 40
    cx, cy, cz = S2(X, Y, 0); gz = SKY_ORIGIN[2] + (world_ground(X, Y) - 40) / SC
    out.append(B.obox(cx, cy, gz - 4, gz + Hh / SC, L / 2 / SC, D / 2 / SC, yaw,
                      lambda n: 'NATURE/PUNTSNOW01A' if n[2] > 0.7 else 'CONCRETE/CONC_CLN_PNL1_L', scale=0.25 / SC * 2, lightmap=64))
    for f in range(floors):
        z = gz + (f * 100 + 70) / SC
        for side in (-1, 1):
            wx, wy = B.local(cx, cy, yaw, 0, side * (D / 2 / SC + 0.15))
            out.append(B.obox(wx, wy, z, z + 34 / SC, (L / 2 - 40) / SC, 0.15, yaw, 'PUNT/WASTELAND/WINDOW_HQ', lightmap=64))
    return out
BLOCKS = [(9800, -5200, 8, 1500, 220, 9), (11200, -2600, -5, 1800, 220, 12), (10400, 200, 84, 1500, 220, 9),
          (12800, -6300, 30, 1500, 220, 12), (13600, -900, 0, 2000, 240, 9), (9200, 2600, 70, 1200, 200, 5),
          (14800, 2500, 12, 1800, 220, 12), (8300, -8200, 15, 1300, 220, 5)]
for b in BLOCKS: sky += panel_block(*b)
# distant huts in the valley
for i in range(26):
    X = random.uniform(5800, 12000); Y = random.uniform(-6500, 2600)
    if any(abs(X - b[0]) < 1300 and abs(Y - b[1]) < 900 for b in BLOCKS): continue
    cx, cy, cz = S2(X, Y, 0); gz = SKY_ORIGIN[2] + world_ground(X, Y) / SC
    yaw = random.choice((0, 90)) + random.uniform(-15, 15); Lh = random.uniform(220, 340) / SC; Wh = random.uniform(150, 190) / SC
    wall = random.choice(('PUNT/WASTELAND/HUT_PLANKS', 'PUNT/WASTELAND/HUT_PLANKS_DARK', 'PUNT/WASTELAND/HUT_PLANKS_YELLOW'))
    sky.append(B.obox(cx, cy, gz - 2, gz + 110 / SC, Lh / 2, Wh / 2, yaw, wall, scale=0.25 / SC * 4, lightmap=64))
    sky.append(B.gable(cx, cy, yaw, Lh + 1.5, Wh / 2 + 0.8, gz + 110 / SC, gz + (110 + Wh * SC * 0.45) / SC, lambda n: 'NATURE/PUNTSNOW01A' if n[2] > 0.3 else wall))
# brick factory with a striped chimney (north-east)
fx, fy, fz = S2(12500, 4200, 0); gz = SKY_ORIGIN[2] + world_ground(12500, 4200) / SC
sky.append(B.obox(fx, fy, gz - 3, gz + 420 / SC, 1400 / 2 / SC, 600 / 2 / SC, 20, lambda n: 'NATURE/PUNTSNOW01A' if n[2] > 0.7 else 'PUNT/WASTELAND/BRICK_RED', scale=0.25 / SC * 4, lightmap=64))
cxh, cyh = B.local(fx, fy, 20, 900 / 2 / SC, 0)
for k in range(6):
    z0 = gz + k * 520 / SC; mat = 'PUNT/WASTELAND/BRICK_RED' if k % 2 else 'PUNT/WASTELAND/PLASTER_SOVIET'
    sky.append(B.obox(cxh, cyh, z0, z0 + 520 / SC, (90 - k * 6) / SC, (90 - k * 6) / SC, 45, mat, lightmap=64))
sky_ents = [B.entity('sky_camera', {'origin': '%g %g %g' % SKY_ORIGIN, 'scale': '16', 'fogenable': '1', 'fogblend': '0', 'use_angles': '0',
                                    'fogcolor': '176 181 188', 'fogcolor2': '176 181 188', 'fogdir': '1 0 0', 'fogstart': '1500', 'fogend': '26000',
                                    'fogmaxdensity': '0.88', 'angles': '0 0 0'})]

# ------------------------------------------------------------------ 9. entities: agent's ending logic on top of the original brush entities
agent = []
t = open(ENTS, 'rb').read().replace(b'\0', b'').decode('latin1')
for blk in re.findall(r'\{([^{}]*)\}', t):
    agent.append(re.findall(r'"([^"]*)" "([^"]*)"', blk))
DROP_NAMES = {'checkpoint', 'flurries', 'exit_board', 'beacon', 'red_beacon', 'emergency_light'}
def kvget(kv, k):
    for a, b in kv:
        if a == k: return b
    return None
bmf_brush = {}
for e in root.all('entity'):
    if e.all('solid') and e.get('classname') not in ('func_detail',):
        bmf_brush[(e.get('classname'), e.get('origin'))] = e
keep_bmf = [e for e in root.all('entity') if e.get('classname') in ('func_detail', 'func_viscluster', 'env_cubemap', 'info_overlay')]
new_ents = []
for kv in agent:
    cls = kvget(kv, 'classname'); name = kvget(kv, 'targetname') or ''
    if cls == 'worldspawn':
        continue
    if name in DROP_NAMES: continue
    kv = [(a, b) for a, b in kv if not (a.startswith('On') and any(b.startswith(dn) for dn in DROP_NAMES))]
    model = kvget(kv, 'model') or ''
    e = vmf.Node('entity'); e.kv.append(('id', B.nid()))
    for a, b in kv:
        if a in ('hammerid',) or (a == 'model' and b.startswith('*')): continue
        if a.startswith('On'):
            continue
        e.kv.append((a, b))
    outs = [(a, b) for a, b in kv if a.startswith('On')]
    if outs:
        con = vmf.Node('connections'); con.kv = outs; e.ch.append(con)
    if model.startswith('*'):
        src = bmf_brush.get((cls, kvget(kv, 'origin')))
        if not src:
            print('!! no brushes for', cls, name, kvget(kv, 'origin')); continue
        e.ch += src.all('solid')
    if name in ('patrol_lead', 'patrol_cover'):
        e.set('model', 'models/characters/soldier/soldier.mdl'); e.set('lightingorigin', 'shack_sky_light')
        if name == 'patrol_lead': e.set('origin', '3662 -2988 74')
    if name == 'wasteland_haze':
        e.set('fogcolor', '176 181 188'); e.set('fogcolor2', '176 181 188'); e.set('fogstart', '380'); e.set('fogend', '5600'); e.set('fogmaxdensity', '0.82')
        e.set('farz', '-1')
    if cls == 'light_environment':
        e.set('_light', '206 212 222 210'); e.set('_ambient', '150 160 178 110'); e.set('pitch', '-58'); e.set('angles', '0 215 0')
        e.set('_lightHDR', '-1 -1 -1 1'); e.set('_ambientHDR', '-1 -1 -1 1'); e.set('SunSpreadAngle', '20')
    new_ents.append(e)
# connections in VMF use a different syntax: "target,input,param,delay,refire" with commas -> agent lump uses \x1b separators
for e in new_ents:
    for con in e.all('connections'):
        con.kv = [(a, b.replace('\x1b', ',')) for a, b in con.kv]

# ------------------------------------------------------------------ 10. assemble
det_ents = [B.entity('func_detail', {}, S) for S in details]
for s in new_world + sky: world.ch.append(s)
ents_out = keep_bmf + det_ents + new_ents + points + sky_ents
root.ch = [c for c in root.ch if c.name != 'entity'] + ents_out
open(OUT, 'w').write(vmf.dump(root))
print('ok', len(ents_out), 'entities', sum(len(S) for S in details), 'detail brushes', len(sky), 'sky brushes')
