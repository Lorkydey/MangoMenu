"""Convert the user-supplied ASCII FBX, preserving its UV seams and weighted bind pose.
Run locally: python bake_cj.py "<folder containing CarlJohnson-GTASA.FBX>" <output>
"""
import sys,struct,hashlib
from pathlib import Path
from PIL import Image
A=Path(sys.argv[1])
import re, numpy as np
s=(A/'CarlJohnson-GTASA.FBX').read_text(encoding="latin1")
def nums(key,chunk=s,dtype=float):
    m=re.search(r'(?m)^\s*'+key+r':[ \t]*([0-9eE.,+ \t-]+(?:\n[ \t]*,[0-9eE.,+ \t-]+)*)',chunk)
    if not m or not m[1].strip():return np.empty(0,dtype)
    return np.fromstring(''.join(m[1].split()),sep=',',dtype=dtype)
v=nums("Vertices").reshape(-1,3)
uv=nums("UV").reshape(-1,2)
tri=nums("PolygonVertexIndex",s,int).reshape(-1,3)
assert (tri[:,2]<0).all()
tri[:,2]=~tri[:,2]
tuv=nums("UVIndex",s,int).reshape(-1,3)
mat=nums("Materials",s,int)
nrm=nums("Normals").reshape(-1,3)
joints={}; weights={}
for name,body in re.findall(r'Deformer: "SubDeformer::Cluster (.*?)", "Cluster" \{(.*?)\n    \}',s,re.S):
    ids=nums('Indexes',body,int)
    wt=nums('Weights',body)
    if not len(ids):continue
    M=nums('Transform',body).reshape(4,4)
    joints[name]=np.linalg.inv(M)[3,:3]
    weights[name]=(ids,wt)

assert len(v)==1630 and len(tri)==2304 and np.array_equal(tri,tuv)
assert len(joints)==57 and len(mat)==len(tri) and len(uv)==len(v)
assert 0<=tri.min() and tri.max()<len(v) and 0<=mat.min() and mat.max()<=3
# The source binds the inner heel to the ground. Transfer it to that foot.
base=["pelvis","spine lower","spine middle","spine upper","head neck lower","head neck upper"]
for side in ("left","right"):
    base += ["arm "+side+" "+k for k in ("shoulder 1","shoulder 2","elbow","wrist")]
    base += ["leg "+side+" "+k for k in ("thigh","knee","ankle","toes")]
for side in ("left","right"):
    base += ["arm "+side+" finger "+k for k in ("1a","2a")]
W=np.zeros((len(v),len(base)))
for name,(idx,wt) in weights.items():
    if name=="root ground":
        W[idx,np.where(v[idx,0]>=0,12,20)]+=wt
        continue
    if "finger" in name:name=name[:-1]+"a"
    if name.startswith("head ") and "neck" not in name:name="head neck upper"
    W[idx,base.index(name)]+=wt
assert np.max(abs(W.sum(1)-1))<.001
idx=np.argsort(-W,axis=1,kind="stable")[:,:4]
val=np.take_along_axis(W,idx,axis=1)
assert np.max(1-val.sum(1))<.02
val/=val.sum(1,keepdims=True)
check=(v[:,None,:]*val[...,None]).sum(1)
assert np.allclose(check,v)
P=np.array([joints[n] for n in base])*.0254
def averaged_normals():
    N=np.zeros_like(v)
    np.add.at(N,tri.ravel(),nrm)
    return N/np.maximum(np.linalg.norm(N,axis=1,keepdims=True),.0001)
N=averaged_normals()
# Little endian. The record contains four influences per control point.
blob=bytearray(struct.pack("<4s4I",b"CJS1",len(v),len(tri),len(P),4)+P.astype('<f4').tobytes())
for p,n,t,b,w in zip(v*.0254,N,uv,idx,val):
    blob.extend(struct.pack("<8f4B4f",*p,*n,t[0],1-t[1],*b,*w))
for f,m in zip(tri,mat):blob.extend(struct.pack("<HHHH",*f,m))
for tex in ("upper body","head","shoes","legs"):
    with Image.open(A/(tex+".png")) as im:
        blob.extend(struct.pack('<II',*im.size)+im.convert("RGBA").tobytes())
out=Path(sys.argv[2])
out.parent.mkdir(parents=True,exist_ok=True)
out.write_bytes(blob)
print(len(v),"vertices,",len(tri),"triangles,",len(joints),"FBX clusters ->",len(P),"joints,",len(blob),"bytes",hashlib.sha256(blob).hexdigest())
