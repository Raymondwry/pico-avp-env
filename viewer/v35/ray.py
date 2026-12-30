import numpy as np,struct,json
from pathlib import Path
d=Path('assets/scene/Yak')
for item in json.load(open(d/'scene.json'))['draws'][:213]:
 b=(d/item['file']).read_bytes()
 n,t=struct.unpack_from('<II',b)
 pos=np.frombuffer(b,'<f4',n*3,8).reshape(-1,3)
 idx=np.frombuffer(b,'<u2',t,8+n*32).reshape(-1,3)
 uv=np.frombuffer(b,'<f4',n*2,8+n*24).reshape(-1,2)
 for x,z in [(2,-2),(2.6,-2.6),(3,-3),(1,-1),(4,-4)]:
  p=pos[:,[0,2]][idx]
  mask=((p.min(1)<[x,z])&(p.max(1)>[x,z])).all(1)
  for tri in idx[mask]:
   try:w=np.linalg.solve(np.vstack((pos[tri][:,[0,2]].T,np.ones(3))),[x,z,1])
   except:continue
   if min(w)>-1e-5 and abs(w@pos[tri,1])<1:print(x,item['file'],round(w@pos[tri,1],3),np.round(w@uv[tri],3))
