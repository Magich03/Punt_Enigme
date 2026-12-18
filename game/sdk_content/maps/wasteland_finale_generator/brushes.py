# VMF brush writers. All solids are convex hulls given as outward planes.
import math
import vmf, geom

_ids = [100000]
def nid():
    _ids[0] += 1
    return str(_ids[0])

def _cross(a, b): return [a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]]
def _norm(v):
    l = math.sqrt(sum(x*x for x in v)) or 1.0
    return [x / l for x in v]
def _dot(a, b): return sum(a[i]*b[i] for i in range(3))

def tex_axes(n, scale=0.25, align=None):
    """world-ish aligned axes; walls use the horizontal tangent so rotated walls are not stretched"""
    if abs(n[2]) > 0.7:
        if align is not None:
            u = [math.cos(align), math.sin(align), 0]; v = [math.sin(align), -math.cos(align), 0]
        else:
            u = [1, 0, 0]; v = [0, -1, 0]
    else:
        h = _norm([-n[1], n[0], 0]) if abs(n[2]) < 0.999 else [1, 0, 0]
        u = h
        v = _norm(_cross(n, u))       # points along the face, mostly down/up
        if v[2] > 0: v = [-x for x in v]
    return u, v, scale

MATSCALE = {'PUNT/WASTELAND/HUT_PLANKS': 0.125, 'PUNT/WASTELAND/HUT_PLANKS_DARK': 0.125, 'PUNT/WASTELAND/HUT_PLANKS_YELLOW': 0.125,
            'PUNT/WASTELAND/HUT_PLANKS_GREEN': 0.125, 'PUNT/WASTELAND/BRICK_RED': 0.125, 'PUNT/WASTELAND/BRICK_DARK': 0.125}
def side_node(n, p, mat, scale=0.25, align=None, lightmap=16):
    """n outward normal, p any point on plane"""
    n = _norm(n)
    t = [0, 0, 1] if abs(n[2]) < 0.9 else [1, 0, 0]
    u = _norm(_cross(t, n)); v = _cross(u, n)
    # u x v must equal -n  (VMF plane points: (b-a)x(c-a) points into the brush)
    if _dot(_cross(u, v), n) > 0: v = [-x for x in v]
    a = p; b = [p[i] + u[i] * 64 for i in range(3)]; c = [p[i] + v[i] * 64 for i in range(3)]
    s = vmf.Node('side')
    s.kv.append(('id', nid()))
    s.kv.append(('plane', '(%s) (%s) (%s)' % tuple(' '.join('%.4f' % x for x in q) for q in (a, b, c))))
    s.kv.append(('material', mat))
    if scale == 0.25: scale = MATSCALE.get(mat.upper(), scale)
    tu, tv, sc = tex_axes(n, scale, align)
    s.kv.append(('uaxis', '[%.5f %.5f %.5f 0] %g' % (tu[0], tu[1], tu[2], sc)))
    s.kv.append(('vaxis', '[%.5f %.5f %.5f 0] %g' % (tv[0], tv[1], tv[2], sc)))
    s.kv.append(('rotation', '0'))
    s.kv.append(('lightmapscale', str(lightmap)))
    s.kv.append(('smoothing_groups', '0'))
    return s

def solid(planes, mats, scale=0.25, align=None, lightmap=16):
    """planes: list of (outward normal, point); mats: material or function(normal)->material"""
    s = vmf.Node('solid'); s.kv.append(('id', nid()))
    for n, p in planes:
        m = mats(_norm(n)) if callable(mats) else mats
        sc = scale(m) if callable(scale) else scale
        s.ch.append(side_node(n, p, m, sc, align, lightmap))
    return s

def obox(cx, cy, z0, z1, sx, sy, yaw_deg, mats, scale=0.25, lightmap=16):
    """oriented box: center (cx,cy), half sizes sx (along yaw) sy, from z0 to z1"""
    a = math.radians(yaw_deg); f = [math.cos(a), math.sin(a), 0]; r = [-math.sin(a), math.cos(a), 0]
    c = [cx, cy, 0]
    P = [([0, 0, 1], [cx, cy, z1]), ([0, 0, -1], [cx, cy, z0]),
         (f, [c[0] + f[0] * sx, c[1] + f[1] * sx, z0]), ([-x for x in f], [c[0] - f[0] * sx, c[1] - f[1] * sx, z0]),
         (r, [c[0] + r[0] * sy, c[1] + r[1] * sy, z0]), ([-x for x in r], [c[0] - r[0] * sy, c[1] - r[1] * sy, z0])]
    return solid(P, mats, scale, align=a if abs(yaw_deg) > 0.01 else None, lightmap=lightmap)

def box(x0, y0, z0, x1, y1, z1, mats, scale=0.25, lightmap=16):
    return obox((x0 + x1) / 2, (y0 + y1) / 2, z0, z1, (x1 - x0) / 2, (y1 - y0) / 2, 0, mats, scale, lightmap)

def local(cx, cy, yaw, lx, ly):
    a = math.radians(yaw)
    return cx + lx * math.cos(a) - ly * math.sin(a), cy + lx * math.sin(a) + ly * math.cos(a)

def roof_slab(cx, cy, yaw, length, half_w, z_eave, z_ridge, thick, side, mats, overhang=10):
    """one slope of a gable roof; side=+1/-1 (which side of the ridge). ridge runs along local x."""
    a = math.radians(yaw); f = [math.cos(a), math.sin(a), 0]; r = [-math.sin(a) * side, math.cos(a) * side, 0]
    w = half_w + overhang
    slope = (z_ridge - z_eave) / half_w
    n_top = _norm([r[0] * slope, r[1] * slope, 1.0])
    ridge = [cx, cy, z_ridge + thick]
    P = [(n_top, ridge),
         ([-x for x in n_top], [ridge[0], ridge[1], ridge[2] - thick / max(0.2, n_top[2])]),
         ([-x for x in r], [cx, cy, z_ridge]),                                                  # ridge line plane
         (r, [cx + r[0] * w, cy + r[1] * w, z_eave]),                                           # eave edge
         (f, [cx + f[0] * (length / 2 + overhang), cy + f[1] * (length / 2 + overhang), 0]),
         ([-x for x in f], [cx - f[0] * (length / 2 + overhang), cy - f[1] * (length / 2 + overhang), 0])]
    return solid(P, mats, align=a)

def gable(cx, cy, yaw, length, half_w, z0, z_ridge, mats):
    """triangular gable prism filling the wall top between eave height z0 and ridge"""
    a = math.radians(yaw); f = [math.cos(a), math.sin(a), 0]; r = [-math.sin(a), math.cos(a), 0]
    slope = (z_ridge - z0) / half_w
    P = [([0, 0, -1], [cx, cy, z0]),
         (_norm([r[0] * slope, r[1] * slope, 1]), [cx, cy, z_ridge]),
         (_norm([-r[0] * slope, -r[1] * slope, 1]), [cx, cy, z_ridge]),
         (f, [cx + f[0] * length / 2, cy + f[1] * length / 2, 0]),
         ([-x for x in f], [cx - f[0] * length / 2, cy - f[1] * length / 2, 0])]
    return solid(P, mats, align=a)

def disp_box(x0, y0, x1, y1, zb, zt, hfun, mat='NATURE/PUNTSNOW01B', power=3):
    """box whose top face is a displacement; hfun(x,y) gives world z of the surface"""
    s = box(x0, y0, zb, x1, y1, zt, lambda n: mat if n[2] > 0.7 else 'TOOLS/TOOLSNODRAW')
    N = 2 ** power + 1
    for side, n, poly in geom.face_polys(s):
        if n[2] < 0.7: continue
        sp = min(poly, key=lambda p: (p[0], p[1]))
        k = poly.index(sp); P = poly[k:] + poly[:k]
        P = [P[0]] + P[1:][::-1]          # vbsp walks the face winding clockwise seen from above
        rows_d = []; maxd = 0
        for r in range(N):
            t = r / (N - 1)
            a = [P[0][j] + (P[1][j] - P[0][j]) * t for j in range(3)]
            b = [P[3][j] + (P[2][j] - P[3][j]) * t for j in range(3)]
            row = []
            for c in range(N):
                q = c / (N - 1)
                p = [a[j] + (b[j] - a[j]) * q for j in range(3)]
                row.append(hfun(p[0], p[1]) - p[2])
            rows_d.append(row)
        di = vmf.Node('dispinfo')
        di.kv += [('power', str(power)), ('startposition', '[%g %g %g]' % tuple(sp)), ('flags', '0'), ('elevation', '0'), ('subdiv', '0')]
        def blk(name, rows):
            b = vmf.Node(name)
            for i, rr in enumerate(rows): b.kv.append(('row%d' % i, ' '.join(rr)))
            return b
        di.ch.append(blk('normals', [['0 0 1'] * N for _ in range(N)]))
        di.ch.append(blk('distances', [['%.3f' % d for d in row] for row in rows_d]))
        di.ch.append(blk('offsets', [['0 0 0'] * N for _ in range(N)]))
        di.ch.append(blk('offset_normals', [['0 0 1'] * N for _ in range(N)]))
        di.ch.append(blk('alphas', [['0'] * N for _ in range(N)]))
        di.ch.append(blk('triangle_tags', [['9'] * (2 * (N - 1)) for _ in range(N - 1)]))
        av = vmf.Node('allowed_verts'); av.kv.append(('10', ' '.join(['-1'] * 10))); di.ch.append(av)
        side.ch.append(di)
    return s

def entity(classname, kv, solids=()):
    e = vmf.Node('entity'); e.kv.append(('id', nid())); e.kv.append(('classname', classname))
    for k, v in kv.items(): e.kv.append((k, str(v)))
    for s in solids: e.ch.append(s)
    return e
