import math,sys
sys.path.insert(0,r'C:/Users/huza/AppData/Local/Temp/claude/s/885761436865/scratchpad')
from mdl2smd import load
def mmul(a,b): return [[sum(a[i][k]*b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
def mT(a): return [list(r) for r in zip(*a)]
def mv(a,v): return [sum(a[i][k]*v[k] for k in range(3)) for i in range(3)]
def euler2m(x,y,z):
    cx,sx,cy,sy,cz,sz=math.cos(x),math.sin(x),math.cos(y),math.sin(y),math.cos(z),math.sin(z)
    Rx=[[1,0,0],[0,cx,-sx],[0,sx,cx]]; Ry=[[cy,0,sy],[0,1,0],[-sy,0,cy]]; Rz=[[cz,-sz,0],[sz,cz,0],[0,0,1]]
    return mmul(Rz,mmul(Ry,Rx))
def m2euler(m):
    # m = Rz*Ry*Rx
    sy=-m[2][0]; sy=max(-1,min(1,sy)); y=math.asin(sy)
    if abs(math.cos(y))>1e-6: x=math.atan2(m[2][1],m[2][2]); z=math.atan2(m[1][0],m[0][0])
    else: x=math.atan2(-m[1][2],m[1][1]); z=0
    return x,y,z
def axang(ax,deg):
    a=math.radians(deg); x,y,z=ax; n=math.sqrt(x*x+y*y+z*z); x,y,z=x/n,y/n,z/n; c,s=math.cos(a),math.sin(a); t=1-c
    return [[t*x*x+c,t*x*y-s*z,t*x*z+s*y],[t*x*y+s*z,t*y*y+c,t*y*z-s*x],[t*x*z-s*y,t*y*z+s*x,t*z*z+c]]
class Rig:
    def __init__(s,mdlpath):
        m=load(mdlpath); s.B=m['bones']; s.n=len(s.B); s.idx={b['name']:i for i,b in enumerate(s.B)}
        s.rest=s.fk({})
    def fk(s,deltas,rootoff=(0,0,0),restW=None):
        W=[None]*s.n
        for i,b in enumerate(s.B):
            L=euler2m(*b['rot']); p=list(b['pos'])
            if b['parent']<0:
                R=L; P=[p[j]+rootoff[j] for j in range(3)]
            else:
                pr,pp=W[b['parent']]; R=mmul(pr,L); P=[pp[j]+mv(pr,p)[j] for j in range(3)]
            if restW is not None and b['name'] in deltas:
                # parent motion relative to rest
                if b['parent']<0: Pm=[[1,0,0],[0,1,0],[0,0,1]]
                else: Pm=mmul(W[b['parent']][0],mT(restW[b['parent']][0]))
                D=deltas[b['name']]
                R=mmul(Pm,mmul(D,restW[i][0]))
            W[i]=(R,P)
        return W
    def pose(s,deltas,rootoff=(0,0,0)):
        return s.fk(deltas,rootoff,s.rest)
    def local(s,W,rootoff=(0,0,0)):
        out=[]
        for i,b in enumerate(s.B):
            R,P=W[i]
            if b['parent']<0: L=R; lp=[b['pos'][j]+rootoff[j] for j in range(3)]
            else:
                pr,pp=W[b['parent']]; L=mmul(mT(pr),R); lp=b['pos']
            out.append((lp,m2euler(L)))
        return out
if __name__=='__main__':
    r=Rig(sys.argv[1])
    for i,b in enumerate(r.B):
        print(i,b['name'],b['parent'],[round(v,1) for v in r.rest[i][1]])
