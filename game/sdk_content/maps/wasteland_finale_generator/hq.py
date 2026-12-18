import numpy as np
zb=np.load(__file__.replace('hq.py','zb.npy')); X0,Y0,X1,Y1,S=1900,-5450,5200,-2150,4
def h(x,y,r=24):
    px=int((x-X0)/S); py=int((Y1-y)/S); rr=r//S
    sub=zb[max(0,py-rr):py+rr+1,max(0,px-rr):px+rr+1]
    v=sub[sub>-9000]
    return (float(v.min()),float(v.max())) if v.size else (None,None)
