# converts the other agent's AK mesh into rifle-space triangles for soldier_build (origin = pistol grip, +X muzzle, +Z up)
import struct,sys,collections
def load(smd,vtf,scale=0.88,grip=(-1.0,0.0,-2.3)):
    d=open(vtf,'rb').read(); w,h=struct.unpack_from('<HH',d,16); fmt=struct.unpack_from('<i',d,52)[0]
    bpp=3 if fmt==2 else 4; img=d[len(d)-w*h*bpp:]
    def tex(u,v):
        x=int((u%1.0)*(w-1)); y=int(((1-v)%1.0)*(h-1)); o=(y*w+x)*bpp; return img[o],img[o+1],img[o+2]
    L=open(smd).read().split('\n'); i=L.index('triangles')+1; tris=[]; stats=collections.Counter()
    while i+3<len(L) and L[i]!='end':
        vs=[]; uvs=[]
        for q in (1,2,3):
            p=L[i+q].split(); v=list(map(float,p[1:4])); n=list(map(float,p[4:7])); uvs.append((float(p[7]),float(p[8])))
            vs.append(([ (v[j]-grip[j])*scale for j in range(3)],n))
        u=sum(a for a,b in uvs)/3; v=sum(b for a,b in uvs)/3
        r,g,b=tex(u,v)
        if r>g+12 and g>b+4 and r>70: mat='rifle_wood'
        elif max(r,g,b)<60: mat='rifle_dark'
        elif abs(r-g)<10 and abs(g-b)<10: mat='rifle_metal'
        else: mat='rifle_sling'
        stats[mat]+=1
        tris.append((mat,[(vs[0][0],vs[0][1]),(vs[1][0],vs[1][1]),(vs[2][0],vs[2][1])]))
        i+=4
    return tris,stats
if __name__=='__main__':
    t,s=load(sys.argv[1],sys.argv[2]); print(len(t),s)
