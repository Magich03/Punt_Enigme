import struct,sys,math,os
def cstr(d,o): return d[o:d.index(b'\0',o)].decode('latin1')
def load(path):
    d=open(path,'rb').read()
    ver=struct.unpack_from('<i',d,4)[0]; sh=4 if ver==51 else 0
    H=lambda off,fmt='<i': struct.unpack_from(fmt,d,off+sh)
    nb,bi=H(156,'<2i'); nt,ti,ncd,cdi=H(204,'<4i'); nsr,nsf,si,nbp,bpi=H(220,'<5i')
    bones=[]
    for i in range(nb):
        b=bi+i*216; ni,par=struct.unpack_from('<2i',d,b)
        pos=struct.unpack_from('<3f',d,b+32); quat=struct.unpack_from('<4f',d,b+44); rot=struct.unpack_from('<3f',d,b+60)
        p2b=struct.unpack_from('<12f',d,b+96)
        bones.append(dict(name=cstr(d,b+ni),parent=par,pos=pos,rot=rot,quat=quat,p2b=p2b))
    tex=[cstr(d,ti+i*64+struct.unpack_from('<i',d,ti+i*64)[0]) for i in range(nt)]
    cds=[cstr(d,struct.unpack_from('<i',d,cdi+4*i)[0]) for i in range(ncd)]
    skins=[struct.unpack_from('<%dh'%nsr,d,si+f*nsr*2) for f in range(nsf)]
    bps=[]
    for i in range(nbp):
        b=bpi+i*16; ni,nm,base,mi=struct.unpack_from('<4i',d,b); models=[]
        for j in range(nm):
            m=b+mi+j*148; name=d[m:m+64].split(b'\0')[0].decode()
            nmesh,meshi,nv,vi=struct.unpack_from('<4i',d,m+72)
            meshes=[]
            for k in range(nmesh):
                me=m+meshi+k*116; mat,_,mnv,voff=struct.unpack_from('<4i',d,me); meshes.append(dict(mat=mat,nv=mnv,voff=voff))
            models.append(dict(name=name,nv=nv,vi=vi,meshes=meshes))
        bps.append(dict(name=cstr(d,b+ni),models=models))
    return dict(ver=ver,bones=bones,tex=tex,cds=cds,skins=skins,bps=bps,data=d)
def load_vvd(path):
    v=open(path,'rb').read()
    _,_,_,nlod=struct.unpack_from('<4i',v,0); nlv=struct.unpack_from('<8i',v,16); nfix,fixst,vst,tst=struct.unpack_from('<4i',v,48)
    raw=[struct.unpack_from('<3f3BB3f3f2f',v,vst+i*48) for i in range(nlv[0] if nfix==0 else (tst-vst)//48)]
    if nfix:
        out=[]
        for i in range(nfix):
            lod,src,n=struct.unpack_from('<3i',v,fixst+i*12)
            if lod>=0: out+=raw[src:src+n]
        raw=out
    return raw
def load_vtx(path,mdl):
    x=open(path,'rb').read()
    ver,vcs,mbs,mbt,mbv,chk,nlod,mro,nbp,bpo=struct.unpack_from('<iiHHiiiiii',x,0)
    res=[]
    for i in range(nbp):
        bp=bpo+i*8; nm,mo=struct.unpack_from('<2i',x,bp); rm=[]
        for j in range(nm):
            mh=bp+mo+j*8; nl,lo=struct.unpack_from('<2i',x,mh)
            lh=mh+lo; nmesh,meo,sw=struct.unpack_from('<2if',x,lh); ms=[]
            for k in range(nmesh):
                me=lh+meo+k*9; nsg,sgo,fl=struct.unpack_from('<2iB',x,me); tris=[]
                SG=33 if sgsize==33 else 25
                for g in range(nsg):
                    sg=me+sgo+g*SG; nv,vo,ni,io,ns,so=struct.unpack_from('<6i',x,sg)
                    verts=[struct.unpack_from('<4BH3b',x,sg+vo+q*9)[4] for q in range(nv)]
                    idx=struct.unpack_from('<%dH'%ni,x,sg+io)
                    for t in range(0,ni,3): tris.append((verts[idx[t]],verts[idx[t+1]],verts[idx[t+2]]))
                ms.append(tris)
            rm.append(ms)
        res.append(rm)
    return res
sgsize=int(os.environ.get('SG','25'))
def write_ref(base,out,bodypart_filter=None):
    mdl=load(base+'.mdl'); vv=load_vvd(base+'.vvd'); vt=load_vtx(base+'.dx90.vtx',mdl)
    B=mdl['bones']; files={}
    for bi_,bp in enumerate(mdl['bps']):
        for mi_,m in enumerate(bp['models']):
            if not m['meshes']: continue
            lines=['version 1','nodes']+['%d "%s" %d'%(i,b['name'],b['parent']) for i,b in enumerate(B)]+['end','skeleton','time 0']
            lines+=['%d %f %f %f %f %f %f'%((i,)+b['pos']+b['rot']) for i,b in enumerate(B)]+['end','triangles']
            mstart=m['vi']//48
            for k,me in enumerate(m['meshes']):
                tex=mdl['tex'][mdl['skins'][0][me['mat']]]
                for tri in vt[bi_][mi_][k]:
                    lines.append(tex)
                    for vid in (tri[0],tri[2],tri[1]):
                        r=vv[mstart+me['voff']+vid]
                        w=r[0:3]; bn=r[3:6]; n=r[6]; p=r[7:10]; nn=r[10:13]; uv=r[13:15]
                        ws=' '.join('%d %f'%(bn[q],w[q]) for q in range(n))
                        lines.append('0 %f %f %f %f %f %f %f %f %d %s'%(p+nn+(uv[0],1-uv[1],n,ws)))
            lines.append('end')
            fn='%s_%s.smd'%(bp['name'],m['name'].replace('.smd','').replace('/','_').replace('\\','_'))
            open(os.path.join(out,fn),'w').write('\n'.join(lines)+'\n'); files[fn]=(bp['name'],m['name'])
    return mdl,files
if __name__=='__main__':
    mdl,files=write_ref(sys.argv[1],sys.argv[2])
    print('ver',mdl['ver'],'bones',len(mdl['bones']),'tex',mdl['tex'],'cd',mdl['cds'])
    for f,v in files.items(): print(f,v)
