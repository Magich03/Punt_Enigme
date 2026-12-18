import re
class Node:
    def __init__(s,name): s.name=name; s.kv=[]; s.ch=[]
    def get(s,k,d=None):
        for a,b in s.kv:
            if a==k: return b
        return d
    def set(s,k,v):
        for i,(a,b) in enumerate(s.kv):
            if a==k: s.kv[i]=(k,v); return
        s.kv.append((k,v))
    def all(s,name): return [c for c in s.ch if c.name==name]
tok=re.compile(r'"((?:[^"\\]|\\.)*)"|([{}])|([^\s{}"]+)')
def parse(text):
    root=Node('root'); st=[root]; pend=[]
    for m in tok.finditer(text):
        q,br,w=m.groups()
        if br=='{':
            n=Node(pend.pop() if pend else ''); st[-1].ch.append(n); st.append(n); pend=[]
        elif br=='}':
            st.pop(); pend=[]
        else:
            v=q if q is not None else w
            pend.append(v)
            if len(pend)==2 and q is not None and m.group(1) is not None and isinstance(pend[0],str):
                # key value pair only if both quoted
                pass
            if len(pend)==2:
                st[-1].kv.append((pend[0],pend[1])); pend=[]
    return root
def dump(n,ind=0,out=None):
    out=out if out is not None else []
    t='\t'*ind
    for c in n.ch if n.name=='root' else []: pass
    if n.name=='root':
        for c in n.ch: dump(c,0,out)
        return ''.join(out)
    out.append(t+n.name+'\n'+t+'{\n')
    for k,v in n.kv: out.append(t+'\t"%s" "%s"\n'%(k,v))
    for c in n.ch: dump(c,ind+1,out)
    out.append(t+'}\n')
    return out
def planepts(s):
    return [tuple(map(float,p.split())) for p in re.findall(r'\(([^)]*)\)',s)]
