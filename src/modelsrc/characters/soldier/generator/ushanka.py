# Soviet ushanka built around Daniel's head (rest pose, model faces -Y). Returns [(mat,[(pos,normal),x3])]
import math
def _ring(cx,cy,rx,ry,z,seg,a0=0,a1=2*math.pi):
    return [(cx+rx*math.cos(a0+(a1-a0)*k/seg), cy+ry*math.sin(a0+(a1-a0)*k/seg), z) for k in range(seg+1)]
def _quad(t,mat,a,b,c,d,out=None):
    ux,uy,uz=[b[i]-a[i] for i in range(3)]; vx,vy,vz=[d[i]-a[i] for i in range(3)]
    n=[uy*vz-uz*vy,uz*vx-ux*vz,ux*vy-uy*vx]; l=math.sqrt(sum(x*x for x in n)) or 1; n=[x/l for x in n]
    if out is not None and sum(n[i]*(a[i]-out[i]) for i in range(3))<0:
        n=[-x for x in n]; b,d=d,b
    t.append((mat,[(a,n),(b,n),(c,n)])); t.append((mat,[(a,n),(c,n),(d,n)]))
def _wall(t,mat,r0,r1,center):
    for k in range(len(r0)-1): _quad(t,mat,r0[k],r0[k+1],r1[k+1],r1[k],center)
def build():
    t=[]; C=(0,-0.15,71.5); seg=28
    # crown: from brim up to a slightly domed top
    levels=[(69.6,4.45,5.25),(72.5,4.5,5.3),(74.6,4.3,5.1),(75.7,3.7,4.4),(76.3,2.4,2.9),(76.5,0.01,0.01)]
    rings=[_ring(0,-0.15,rx,ry,z,seg) for z,rx,ry in levels]
    for a,b in zip(rings,rings[1:]): _wall(t,'ushanka',a,b,C)
    # fur band around the brim (thick)
    inner=_ring(0,-0.15,4.55,5.35,69.3,seg); outer_lo=_ring(0,-0.15,5.2,6.0,69.3,seg); outer_hi=_ring(0,-0.15,5.15,5.95,71.6,seg); inner_hi=_ring(0,-0.15,4.55,5.35,71.6,seg)
    _wall(t,'ushanka',outer_lo,outer_hi,C); _wall(t,'ushanka',inner,outer_lo,(0,-0.15,60)); _wall(t,'ushanka',outer_hi,inner_hi,(0,-0.15,90))
    # front flap folded up (arc over the forehead)
    fr0=_ring(0,-0.15,5.25,6.05,71.2,14,math.radians(235),math.radians(305))
    fr1=_ring(0,-0.15,5.0,5.85,74.6,14,math.radians(237),math.radians(303))
    fr0b=_ring(0,-0.15,5.85,6.65,71.2,14,math.radians(235),math.radians(305))
    fr1b=_ring(0,-0.15,5.55,6.35,74.9,14,math.radians(237),math.radians(303))
    _wall(t,'ushanka',fr0b,fr1b,C); _wall(t,'ushanka',fr1,fr1b,(0,-0.15,90)); _wall(t,'ushanka',fr0,fr1,C)
    # ear flaps tied up along the sides
    for sx in (1,-1):
        a0,a1=(math.radians(-55),math.radians(55)) if sx>0 else (math.radians(125),math.radians(235))
        e0=_ring(0,-0.15,5.2,6.0,71.4,10,a0,a1); e1=_ring(0,-0.15,5.0,5.8,75.0,10,a0,a1)
        e0b=_ring(0,-0.15,5.8,6.6,71.4,10,a0,a1); e1b=_ring(0,-0.15,5.45,6.25,75.1,10,a0,a1)
        _wall(t,'ushanka',e0b,e1b,C); _wall(t,'ushanka',e1,e1b,(0,-0.15,90))
    # red star badge on the front flap
    cx,cy,cz=0.0,-6.75,73.0; R,r=0.95,0.4; n=(0,-1,0); pts=[]
    for k in range(10):
        a=math.pi/2+k*math.pi/5; rr=R if k%2==0 else r; pts.append((cx+rr*math.cos(a),cy,cz+rr*math.sin(a)))
    for k in range(10): t.append(('star',[((cx,cy-0.05,cz),n),(pts[(k+1)%10],n),(pts[k],n)]))
    return t
