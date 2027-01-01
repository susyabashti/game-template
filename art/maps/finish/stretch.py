"""Finds where the picture of a surface is stretched, such as round corners: python3 -I stretch.py MAP.glb ['{"cobbles": 4}']

Each line is a material, how much of it is stretched, and where the most is. After it can stand how many metres the picture of a
material should cover, where the usual size in the map is not the right one. Patterns that run one way, such as planks, show up
here without being wrong, so look before changing anything.
"""
import json,struct,sys,numpy as np,collections
f=sys.argv[1]; r=open(f,'rb').read(); n=struct.unpack_from('<I',r,12)[0]; d=json.loads(r[20:20+n]); b=r[28+n:]
T={5126:'f4',5123:'u2',5125:'u4',5121:'u1',5122:'i2',5120:'i1'};C={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}
def acc(i):
    a=d['accessors'][i]; v=d['bufferViews'][a['bufferView']]; c=C[a['type']]; t=np.dtype(T[a['componentType']]); o=v.get('byteOffset',0)+a.get('byteOffset',0); s=v.get('byteStride',0) or t.itemsize*c
    raw=np.frombuffer(b,np.uint8,count=s*(a['count']-1)+t.itemsize*c,offset=o)
    q=np.lib.stride_tricks.as_strided(raw,(a['count'],t.itemsize*c),(s,1)).copy().view(t).reshape(-1,c).astype('f8')
    if a.get('normalized'): q/=np.iinfo(t).max
    return q
def mat(n):
    if 'matrix' in n: return np.array(n['matrix']).reshape(4,4).T
    m=np.eye(4); 
    if 'rotation' in n:
        x,y,z,w=n['rotation']; m[:3,:3]=[[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]]
    m[:3,:3]=m[:3,:3]*np.array(n.get('scale',[1,1,1])); m[:3,3]=n.get('translation',[0,0,0]); return m
M0=json.loads(sys.argv[2]) if len(sys.argv)>2 else {}
tot=collections.Counter(); bad=collections.defaultdict(list)
def walk(i,M):
    n=d['nodes'][i]; M=M@mat(n)
    if 'mesh' in n:
        for p in d['meshes'][n['mesh']]['primitives']:
            if 'TEXCOORD_0' not in p['attributes'] or 'material' not in p: continue
            name=d['materials'][p['material']]['name']
            P=acc(p['attributes']['POSITION'])@M[:3,:3].T+M[:3,3]; U=acc(p['attributes']['TEXCOORD_0']); t=acc(p['indices']).astype(int).reshape(-1,3)
            e1,e2=P[t[:,1]]-P[t[:,0]],P[t[:,2]]-P[t[:,0]]; u1,u2=U[t[:,1]]-U[t[:,0]],U[t[:,2]]-U[t[:,0]]
            nn=np.cross(e1,e2); A=np.linalg.norm(nn,axis=1)/2
            det=u1[:,0]*u2[:,1]-u1[:,1]*u2[:,0]; det=np.where(abs(det)<1e-12,1e-12,det)
            du=(e1*u2[:,1:2]-e2*u1[:,1:2])/det[:,None]; dv=(e2*u1[:,0:1]-e1*u2[:,0:1])/det[:,None]
            a,c,g=(du*du).sum(1),(dv*dv).sum(1),(du*dv).sum(1)
            big=np.sqrt((a+c)/2+np.sqrt(((a-c)/2)**2+g*g)); small=np.sqrt(np.maximum((a+c)/2-np.sqrt(((a-c)/2)**2+g*g),1e-12))
            med=M0.get(name.split(':')[0],None) or np.median(small); tot[name]+=A.sum()
            q=(big/med>2.8)&(A>1e-7)
            for m,ar in zip(P[t[q]].mean(1),A[q]): bad[name].append((*m,ar))
    for c in n.get('children',[]): walk(c,M)
for i in d['scenes'][0]['nodes']: walk(i,np.eye(4))
for k in sorted(bad,key=lambda k:-sum(x[3] for x in bad[k])):
    q=np.array(bad[k]); s=q[:,3].sum()
    if s<.3 or k.startswith('far'): continue
    cells=collections.Counter()
    for x in q: cells[tuple(int(v) for v in np.round(x[:3]/2)*2)]+=x[3]
    print(f"{k:16} {s:7.1f} of {tot[k]:7.0f} m2 ", ' '.join(f"{c}:{v:.1f}" for c,v in cells.most_common(8)))
