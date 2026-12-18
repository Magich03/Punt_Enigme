# renders soldier_*.smd (from soldier_build ref) in a pose: python preview2.py <outdir> <pose> <png>
import sys, os, math, glob, struct, zlib
sys.argv, args = sys.argv[:4] + ['x'], sys.argv[1:]
OUTD, POSE, PNG = args
sys.argv = ['x', r'C:/Users/huza/Desktop/Punt/game/punt/models/characters/daniel/daniel.mdl', 'soldier', OUTD, 'lib']
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'soldier_build.py')).read().split("if __name__ == '__main__':")[0]
g = {'__file__': os.path.abspath('soldier_build.py'), '__name__': 'lib'}
exec(src, g)
solve, POSES, stand_legs, rig, mv, mmul, mT, GROT = g['solve'], g['POSES'], g['stand_legs'], g['rig'], g['mv'], g['mmul'], g['mT'], g['GROT']
legs = stand_legs(9, 4) if POSE == 'aim' else stand_legs()
if POSE == 'walk': legs = g['walk_legs'](1.2, 1.0, 22); POSE = 'low'
D, W, gp, Rr = solve(POSES[POSE], legs)
rest = rig.rest; M = []
for i in range(rig.n):
    M.append((mmul(W[i][0], mT(rest[i][0])), W[i][1], rest[i][1]))
GI = mT(GROT)
COL = {'skin': (170, 130, 110), 'eye': (230, 230, 230), 'teeth': (200, 200, 190), 'scarf': (95, 92, 86), 'ushanka': (88, 84, 78), 'fur': (110, 104, 96),
       'star': (200, 20, 15), 'coat': (98, 92, 80), 'trousers': (80, 80, 62), 'boots': (35, 32, 30), 'belt': (60, 40, 25), 'brass': (170, 140, 60),
       'pouch': (100, 95, 66), 'pogon': (80, 85, 60), 'gloves': (50, 48, 42), 'rifle_metal': (70, 70, 75), 'rifle_wood': (130, 80, 45),
       'rifle_dark': (40, 40, 42), 'rifle_sling': (90, 95, 70)}
tris = []
for fn in glob.glob(os.path.join(OUTD, 'soldier_*.smd')):
    T = open(fn).read().split('\n'); k = T.index('triangles') + 1
    while k + 3 < len(T) and T[k] != 'end':
        vs = []
        for q in (1, 2, 3):
            p = T[k + q].split(); v = mv(GI, list(map(float, p[1:4]))); n = int(p[9])
            o = [0, 0, 0]
            for j in range(n):
                b = int(p[10 + 2 * j]); w = float(p[11 + 2 * j]); R, P, P0 = M[b]
                r = mv(R, [v[0] - P0[0], v[1] - P0[1], v[2] - P0[2]])
                for c in range(3): o[c] += w * (r[c] + P[c])
            vs.append(o)
        tris.append((T[k], vs)); k += 4
W_, H = 300, 380; imgs = []
for yaw in (0, 90, 35, 180):
    cy, sy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    img = bytearray(b'\x2a\x2c\x34' * (W_ * H)); zb = [-1e9] * (W_ * H); sc = H / 82.0
    for mat, (a, b, c) in tris:
        P = [(p[0] * cy + p[1] * sy, -p[0] * sy + p[1] * cy, p[2]) for p in (a, b, c)]
        u = [P[1][j] - P[0][j] for j in range(3)]; v = [P[2][j] - P[0][j] for j in range(3)]
        n = [u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0]]; ln = math.sqrt(sum(x*x for x in n)) or 1
        sh = 0.3 + 0.55 * abs(n[1] / ln) + 0.15 * max(0, n[2] / ln)
        base = COL.get(mat, (255, 0, 255)); col = bytes(min(255, int(x * sh)) for x in base)
        sx = [W_ / 2 + p[0] * sc for p in P]; sz = [H - 6 - p[2] * sc for p in P]; dz = [-p[1] for p in P]
        x0 = max(0, int(min(sx))); x1 = min(W_ - 1, int(max(sx)) + 1); y0 = max(0, int(min(sz))); y1 = min(H - 1, int(max(sz)) + 1)
        den = (sz[1]-sz[2])*(sx[0]-sx[2]) + (sx[2]-sx[1])*(sz[0]-sz[2])
        if abs(den) < 1e-9: continue
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                w0 = ((sz[1]-sz[2])*(x-sx[2]) + (sx[2]-sx[1])*(y-sz[2])) / den; w1 = ((sz[2]-sz[0])*(x-sx[2]) + (sx[0]-sx[2])*(y-sz[2])) / den; w2 = 1 - w0 - w1
                if w0 < 0 or w1 < 0 or w2 < 0: continue
                d = w0*dz[0] + w1*dz[1] + w2*dz[2]; kk = y * W_ + x
                if d > zb[kk]: zb[kk] = d; img[kk*3:kk*3+3] = col
    imgs.append(img)
raw = b''.join(b'\0' + b''.join(bytes(im[y*W_*3:(y+1)*W_*3]) for im in imgs) for y in range(H))
def ch(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
open(PNG, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', W_ * 4, H, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw)) + ch(b'IEND', b''))
print('ok', len(tris))
