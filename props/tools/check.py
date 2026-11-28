import numpy as np, sys, os
def read_stl(p):
    with open(p,'rb') as f:
        f.read(80); n=np.frombuffer(f.read(4),'<u4')[0]
        d=np.frombuffer(f.read(n*50),dtype=[('n','<f4',3),('v','<f4',(3,3)),('a','<u2')])
    return d['v']
for fn in sorted(os.listdir(sys.argv[1])):
    v=read_stl(os.path.join(sys.argv[1],fn)).reshape(-1,3).astype(np.float64)
    key=np.round(v*1e4).astype(np.int64)
    uniq,inv=np.unique(key,axis=0,return_inverse=True)
    F=inv.reshape(-1,3)
    deg=(F[:,0]==F[:,1])|(F[:,1]==F[:,2])|(F[:,0]==F[:,2])
    E=np.concatenate([F[:,[0,1]],F[:,[1,2]],F[:,[2,0]]])
    Es=np.sort(E,axis=1)
    _,cnt=np.unique(Es,axis=0,return_counts=True)
    # orientation: each directed edge should appear once
    _,dcnt=np.unique(E,axis=0,return_counts=True)
    P=v.reshape(-1,3,3)
    vol=np.einsum('ij,ij->i',P[:,0],np.cross(P[:,1],P[:,2])).sum()/6
    V=len(uniq);Ef=len(cnt);Fn=len(F)
    euler=V-Ef+Fn
    print(f"{fn:24s} faces {Fn:7d} degenerate {deg.sum():4d} edges!=2: {(cnt!=2).sum():4d} dup-directed: {(dcnt>1).sum():4d} volume {vol/1000:7.2f} cm3  euler {euler} (genus {(2-euler)//2 if euler<=2 else '-'})")
