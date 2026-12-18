# brush geometry helpers for VMF/BMF solids
import math, re
import vmf

def plane_of(side):
    p = vmf.planepts(side.get('plane'))
    a, b, c = p
    u = [b[i] - a[i] for i in range(3)]; v = [c[i] - a[i] for i in range(3)]
    n = [u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0]]
    l = math.sqrt(sum(x*x for x in n)) or 1
    n = [x / l for x in n]
    # Hammer winding: normal computed this way points OUT of the brush? (VMF: (p1-p0)x(p2-p0) points inward) -> flip
    n = [-x for x in n]
    d = sum(n[i] * a[i] for i in range(3))
    return n, d

def clip(poly, n, d, eps=0.01):
    """keep part of poly with dot(n,p) <= d"""
    out = []
    for i in range(len(poly)):
        a = poly[i]; b = poly[(i + 1) % len(poly)]
        da = sum(n[k] * a[k] for k in range(3)) - d; db = sum(n[k] * b[k] for k in range(3)) - d
        if da <= eps: out.append(a)
        if (da < -eps and db > eps) or (da > eps and db < -eps):
            t = da / (da - db); out.append([a[k] + (b[k] - a[k]) * t for k in range(3)])
    return out

def face_polys(solid):
    sides = solid.all('side'); pl = [plane_of(s) for s in sides]
    res = []
    for i, (n, d) in enumerate(pl):
        # big quad on plane
        ax = 0 if abs(n[0]) < 0.6 else 1
        t = [0, 0, 0]; t[ax] = 1
        u = [n[1]*t[2]-n[2]*t[1], n[2]*t[0]-n[0]*t[2], n[0]*t[1]-n[1]*t[0]]; ul = math.sqrt(sum(x*x for x in u)); u = [x / ul for x in u]
        v = [n[1]*u[2]-n[2]*u[1], n[2]*u[0]-n[0]*u[2], n[0]*u[1]-n[1]*u[0]]
        c = [n[k] * d for k in range(3)]; S = 65536
        poly = [[c[k] + (u[k] * sx + v[k] * sy) * S for k in range(3)] for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for j, (n2, d2) in enumerate(pl):
            if j == i: continue
            poly = clip(poly, n2, d2)
            if len(poly) < 3: break
        res.append((sides[i], n, poly if len(poly) >= 3 else None))
    return res

def bbox(solid):
    pts = [p for s, n, poly in face_polys(solid) if poly for p in poly]
    return [min(p[i] for p in pts) for i in range(3)] + [max(p[i] for p in pts) for i in range(3)]

def disp_points(side, poly):
    """returns grid of displaced points (rows) for a displacement side or None"""
    di = side.all('dispinfo')
    if not di or not poly or len(poly) != 4: return None
    di = di[0]; power = int(di.get('power')); N = 2 ** power + 1
    sp = list(map(float, re.findall(r'[-\d.e]+', di.get('startposition'))))
    elev = float(di.get('elevation') or 0)
    # rotate poly so it starts at startposition
    k = min(range(4), key=lambda i: sum((poly[i][j] - sp[j]) ** 2 for j in range(3)))
    P = poly[k:] + poly[:k]
    P = [P[0]] + P[1:][::-1]
    rows_n = di.all('normals')[0]; rows_d = di.all('distances')[0]
    nrm = [list(map(float, rows_n.get('row%d' % r).split())) for r in range(N)]
    dst = [list(map(float, rows_d.get('row%d' % r).split())) for r in range(N)]
    off = None
    if di.all('offsets'):
        o = di.all('offsets')[0]; off = [list(map(float, o.get('row%d' % r).split())) for r in range(N)]
    grid = []
    for r in range(N):
        t = r / (N - 1); row = []
        # Hammer: rows go from P0->P1 edge? use P0->P3 for rows and P0->P1 for columns
        a = [P[0][j] + (P[1][j] - P[0][j]) * t for j in range(3)]
        b = [P[3][j] + (P[2][j] - P[3][j]) * t for j in range(3)]
        for c in range(N):
            s = c / (N - 1)
            p = [a[j] + (b[j] - a[j]) * s for j in range(3)]
            nn = nrm[r][c * 3:c * 3 + 3]; dd = dst[r][c]
            p = [p[j] + nn[j] * dd for j in range(3)]
            if off: p = [p[j] + off[r][c * 3 + j] for j in range(3)]
            row.append(p)
        grid.append(row)
    return grid
