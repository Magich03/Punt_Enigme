import math,glob,os,struct,zlib
from rig import mmul,mT,mv
_cache={}
def load_tris(smddir):
    if smddir in _cache: return _cache[smddir]
    tris=[]
    for fn in sorted(glob.glob(os.path.join(smddir,'*.smd'))):
        T=open(fn).read().split('\n'); k=T.index('triangles')+1
        while k+3<len(T) and T[k]!='end':
            vs=[]
            for q in (1,2,3):
                p=T[k+q].split(); n=int(p[9]); w=[(int(p[10+2*j]),float(p[11+2*j])) for j in range(n)]
                vs.append((list(map(float,p[1:4])),w))
            tris.append((T[k],vs)); k+=4
    _cache[smddir]=tris; return tris
COL={'head':(70,70,72),'head_hair':(60,60,62),'body_jumpsuit':(110,118,95),'arms':(55,55,55),'body_shoes':(40,40,40),'rifle_metal':(80,80,85),'rifle_wood':(120,75,40),'rifle_dark':(45,45,48),'rifle_sling':(90,95,70),'ushanka':(85,78,68),'star':(200,20,15)}
def render(rig,W,smddir,outbase,rifle,gp,Rr,extra=()):
    rest=rig.rest; M=[]
    for i in range(rig.n):
        R=mmul(W[i][0],mT(rest[i][0])); M.append((R,W[i][1],rest[i][1]))
    def skin(v,w):
        o=[0,0,0]
        for b,wt in w:
            R,P,P0=M[b]; d=[v[j]-P0[j] for j in range(3)]; r=mv(R,d)
            for j in range(3): o[j]+=wt*(r[j]+P[j])
        return o
    tris=[(m,[skin(v,w) for v,w in vs]) for m,vs in load_tris(smddir)]
    hb=rig.idx['j:neck_head']
    for m,vs in extra: tris.append((m,[skin(list(p),[(hb,1.0)]) for p,n in vs]))
    for m,vs in rifle: tris.append((m,[[gp[j]+mv(Rr,p)[j] for j in range(3)] for p,n in vs]))
    W_=360;H=420;imgs=[]
    for yaw in (0,90,45):
        cy,sy=math.cos(math.radians(yaw)),math.sin(math.radians(yaw))
        img=bytearray(W_*H*3); zb=[-1e9]*(W_*H)
        for k in range(W_*H): img[k*3:k*3+3]=b'\x2a\x2c\x34'
        sc=H/80.0
        for mat,(a,b,c) in tris:
            P=[(p[0]*cy+p[1]*sy, -p[0]*sy+p[1]*cy, p[2]) for p in (a,b,c)]
            # screen x = P[0], depth = P[1]? view from -Y (front) when yaw=0 : depth=-y
            u=[P[1][j]-P[0][j] for j in range(3)]; v=[P[2][j]-P[0][j] for j in range(3)]
            n=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]]; ln=math.sqrt(sum(x*x for x in n)) or 1
            sh=0.35+0.65*abs(n[1]/ln)
            base=COL.get(mat,(150,140,130)); col=bytes(min(255,int(x*sh)) for x in base)
            sx=[W_/2+p[0]*sc for p in P]; sz=[H-6-p[2]*sc for p in P]; dz=[-p[1] for p in P]
            x0=max(0,int(min(sx)));x1=min(W_-1,int(max(sx))+1);y0=max(0,int(min(sz)));y1=min(H-1,int(max(sz))+1)
            den=(sz[1]-sz[2])*(sx[0]-sx[2])+(sx[2]-sx[1])*(sz[0]-sz[2])
            if abs(den)<1e-9: continue
            for y in range(y0,y1+1):
                for x in range(x0,x1+1):
                    w0=((sz[1]-sz[2])*(x-sx[2])+(sx[2]-sx[1])*(y-sz[2]))/den; w1=((sz[2]-sz[0])*(x-sx[2])+(sx[0]-sx[2])*(y-sz[2]))/den; w2=1-w0-w1
                    if w0<0 or w1<0 or w2<0: continue
                    d=w0*dz[0]+w1*dz[1]+w2*dz[2]; k=y*W_+x
                    if d>zb[k]: zb[k]=d; img[k*3:k*3+3]=col
        imgs.append(img)
    WW=W_*3
    raw=b''.join(b'\0'+b''.join(bytes(im[y*W_*3:(y+1)*W_*3]) for im in imgs) for y in range(H))
    def ch(t,d): return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d)&0xffffffff)
    open(outbase+'.png','wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',WW,H,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw))+ch(b'IEND',b''))
