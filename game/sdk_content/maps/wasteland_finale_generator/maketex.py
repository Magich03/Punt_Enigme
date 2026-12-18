# Derived textures from PUNT originals: weathered horizontal siding (from wood/wooddoor01) and red brick (from bricks/bts_bricks_1)
import struct, numpy as np
from PIL import Image, ImageFilter
OUT = r'C:/Users/huza/Desktop/Punt/game/punt/materials/punt/wasteland/'
rng = np.random.default_rng(7)
def write_vtf(path, img):
    img = img.convert('RGBA'); w, h = img.size; mips = []
    while True:
        mips.append(img); 
        if w == 1 and h == 1: break
        w, h = max(1, w // 2), max(1, h // 2); img = img.resize((w, h), Image.LANCZOS)
    hdr = bytearray(80)
    struct.pack_into('<4sII I HHI HH', hdr, 0, b'VTF\0', 7, 2, 80, mips[0].size[0], mips[0].size[1], 0, 1, 0)
    struct.pack_into('<fff', hdr, 32, 0.4, 0.4, 0.4); struct.pack_into('<f', hdr, 48, 1.0)
    struct.pack_into('<i', hdr, 52, 12); hdr[56] = len(mips); struct.pack_into('<i', hdr, 57, -1); hdr[61] = 0; hdr[62] = 0; struct.pack_into('<H', hdr, 63, 1)
    body = b''
    for m in reversed(mips):
        a = np.asarray(m, dtype=np.uint8); body += a[:, :, [2, 1, 0, 3]].tobytes()
    open(path, 'wb').write(bytes(hdr) + body)

door = np.asarray(Image.open('texv/wooddoor01_full.png').convert('RGB'), dtype=np.float32)
# usable grain: inside the frame, left of the metal plate
H, W = door.shape[:2]
src = door[int(H * 0.03):int(H * 0.97), int(W * 0.04):int(W * 0.66)]
src = np.rot90(src)          # grain horizontal
lum = src.mean(axis=2)
def siding(tint, wear, paint=None, name='x'):
    S = 512; out = np.zeros((S, S, 3), np.float32); board = 64
    for b in range(S // board):
        y0 = b * board
        sy = rng.integers(0, src.shape[0] - board); sx = rng.integers(0, src.shape[1] - S) if src.shape[1] > S else 0
        piece = lum[sy:sy + board, sx:sx + S]
        if piece.shape[1] < S: piece = np.tile(piece, (1, S // piece.shape[1] + 1))[:, :S]
        g = (piece - piece.mean()) / (piece.std() + 1e-3)
        base = np.array(tint) * (0.92 + 0.16 * rng.random())
        col = base[None, None, :] * (1 + 0.16 * g[:, :, None])
        if paint is not None:     # paint layer worn off where the grain is dark
            keep = np.clip((g + wear) * 1.6, 0, 1)[:, :, None]
            col = col * (1 - keep) + np.array(paint)[None, None, :] * (0.95 + 0.1 * g[:, :, None]) * keep
        # clapboard shading: light top edge, shadowed lap at the bottom
        yy = np.arange(board)[:, None, None] / board
        shade = 1.0 + 0.10 * (1 - yy) - 0.38 * np.clip((yy - 0.86) / 0.14, 0, 1) ** 1.5
        col = col * shade
        # vertical butt joints between planks
        for j in range(rng.integers(0, 2)):
            x = rng.integers(40, S - 40); col[:, x:x + 2] *= 0.45
        out[y0:y0 + board] = col
    # grime: darker towards the bottom of the tile and random streaks
    streak = np.asarray(Image.fromarray((rng.random((8, 64)) * 255).astype(np.uint8)).resize((S, S), Image.BICUBIC), np.float32) / 255
    out *= (0.86 + 0.14 * streak)[:, :, None]
    write_vtf(OUT + name + '.vtf', Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)))
    print('wrote', name)
siding([118, 112, 104], 0, None, 'siding_grey')
siding([86, 74, 62], 0, None, 'siding_dark')
siding([110, 100, 88], 1.1, [170, 140, 80], 'siding_yellow')
siding([104, 96, 88], 1.0, [96, 112, 100], 'siding_green')

# brick: per brick colour variation from the original painted brick pattern
br = np.asarray(Image.open('texv/bricks_full.png').convert('L'), np.float32)
S = br.shape[0]
mortar = br < np.percentile(br, 30)
rowsum = mortar.mean(axis=1)
rows = [i for i in range(S) if rowsum[i] > 0.6]
# brick cells: row bands between horizontal mortar lines, split by vertical joints inside each band
lab = np.zeros((S, S), np.int32); n = 0
hm = rowsum > 0.5
bands = []; y = 0
while y < S:
    while y < S and hm[y]: y += 1
    y0 = y
    while y < S and not hm[y]: y += 1
    if y > y0: bands.append((y0, y))
for y0, y1 in bands:
    cm = mortar[y0:y1].mean(axis=0) > 0.6
    x = 0
    while x < S:
        while x < S and cm[x]: x += 1
        x0 = x
        while x < S and not cm[x]: x += 1
        if x > x0: n += 1; lab[y0:y1, x0:x] = n
pal = np.array([[128, 58, 42], [112, 50, 38], [140, 70, 50], [100, 46, 36], [124, 64, 52], [92, 52, 44]], np.float32)
cols = pal[rng.integers(0, len(pal), n + 1)] * (0.85 + 0.3 * rng.random((n + 1, 1)))
img = cols[lab]
g = (br - br.mean()) / (br.std() + 1e-3)
img = img * (1 + 0.06 * g[:, :, None])
img[mortar] = np.array([118, 112, 104]) * (0.9 + 0.1 * g[mortar][:, None])
soot = np.asarray(Image.fromarray((rng.random((6, 6)) * 255).astype(np.uint8)).resize((S, S), Image.BICUBIC), np.float32) / 255
img *= (0.8 + 0.2 * soot)[:, :, None]; img = img * 0.82 + img.mean(axis=2, keepdims=True) * 0.1
write_vtf(OUT + 'brick_soviet.vtf', Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).resize((512, 512), Image.LANCZOS))
print('brick cells', n)
