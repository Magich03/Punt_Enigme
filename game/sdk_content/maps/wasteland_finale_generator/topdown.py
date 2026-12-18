import vmf, geom, numpy as np, struct, zlib, sys
r=vmf.parse(open(__import__('os').path.join(__import__('os').path.dirname(__import__('os').path.abspath(__file__)),'..','..','backup_drugi_agent_2026-12-18','original_bmf','wasteland_finale.BMF')).read())
sols=[s for s in r.all('world')[0].all('solid')]+[s for e in r.all('entity') if e.get('classname') in('func_detail','func_brush') for s in e.all('solid')]
X0,Y0,X1,Y1,S=1900,-5450,5200,-2150,4
W=(X1-X0)//S; H=(Y1-Y0)//S
zb=np.full((H,W),-9999.0); col=np.zeros((H,W,3),np.uint8)
ok=bad=0
def mcol(m):
    m=m.upper()
    if 'SNOW' in m: return (235,235,240)
    if 'ROCK' in m: return (130,110,90)
    if 'REFLECTIVITY' in m: return (200,120,120)
    if 'METAL' in m: return (90,90,100)
    if 'DEFAULT' in m: return (120,200,120)
    return (255,0,255)
def tri_fill(P,c):
    xs=[(p[0]-X0)/S for p in P]; ys=[(Y1-p[1])/S for p in P]; zs=[p[2] for p in P]
    x0=max(0,int(min(xs)));x1=min(W-1,int(max(xs))+1);y0=max(0,int(min(ys)));y1=min(H-1,int(max(ys))+1)
    if x1<x0 or y1<y0: return
    gx,gy=np.meshgrid(np.arange(x0,x1+1)+0.5,np.arange(y0,y1+1)+0.5)
    den=(ys[1]-ys[2])*(xs[0]-xs[2])+(xs[2]-xs[1])*(ys[0]-ys[2])
    if abs(den)<1e-9: return
    w0=((ys[1]-ys[2])*(gx-xs[2])+(xs[2]-xs[1])*(gy-ys[2]))/den; w1=((ys[2]-ys[0])*(gx-xs[2])+(xs[0]-xs[2])*(gy-ys[2]))/den; w2=1-w0-w1
    m=(w0>=-0.01)&(w1>=-0.01)&(w2>=-0.01); z=w0*zs[0]+w1*zs[1]+w2*zs[2]
    sub=zb[y0:y1+1,x0:x1+1]; upd=m&(z>sub); sub[upd]=z[upd]
    cs=col[y0:y1+1,x0:x1+1]; cs[upd]=c
for s in sols:
    for side,n,poly in geom.face_polys(s):
        if not poly: bad+=1; continue
        ok+=1
        mat=side.get('material')
        if mat.upper().startswith('TOOLS') or 'METALGRATE' in mat.upper(): continue
        g=geom.disp_points(side,poly)
        if g:
            for a in range(len(g)-1):
                for b in range(len(g)-1):
                    tri_fill([g[a][b],g[a+1][b],g[a+1][b+1]],mcol(mat)); tri_fill([g[a][b],g[a+1][b+1],g[a][b+1]],mcol(mat))
        elif n[2]>0.2:
            for k in range(1,len(poly)-1): tri_fill([poly[0],poly[k],poly[k+1]],mcol(mat))
print(ok,bad)
np.save("zb.npy",zb)
z=zb.copy(); z[z<-9000]=np.nan
lo,hi=np.nanmin(z),np.nanmax(z); print('z',lo,hi)
shade=np.nan_to_num((z-(-150))/(700),nan=0).clip(0,1)
img=(col*(0.35+0.65*shade[...,None])).astype(np.uint8)
# grid lines every 256
for gx in range(X0-X0%256+256,X1,256): img[:,(gx-X0)//S]=(60,60,200) if gx%1024==0 else (40,40,40)
for gy in range(Y0-Y0%256+256,Y1,256): img[(Y1-gy)//S,:]=(60,60,200) if gy%1024==0 else (40,40,40)
# markers
for (x,y,c) in [(2740,-3808,(255,255,0)),(3662,-3072,(255,0,0)),(3662,-2971,(255,128,0)),(3884,-3072,(0,255,255)),(3344,-4232,(255,255,0)),(3531,-3116,(255,255,0))]:
    px=(x-X0)//S; py=(Y1-y)//S; img[py-3:py+4,px-3:px+4]=c
raw=b''.join(b'\0'+img[y].tobytes() for y in range(H))
def ch(t,d): return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d)&0xffffffff)
open('top.png','wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',W,H,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw))+ch(b'IEND',b''))
