import sys,re,collections
sys.path.insert(0,'../export')
from unpack import *
z=zipfile.ZipFile(next(Path('../export/environments').rglob('Jaguar.reality')))
def asset(name):return read(z,z.getinfo('assets/'+name))
d=asset('Mesh_3.compiledmesh')
groups=collections.defaultdict(list)
def block(d,i,key):
 j=d.index(key,i)+len(key)
 n=struct.unpack_from('<I',d,j)[0]
 return d[j+4:j+4+n]
def parse(d,base=None):
 for m in re.finditer(b'indexTriangles',d):
  i=m.start()
  name=d[i-190:i-112].split(b'/')[-1].decode(errors='ignore')
  key=name.split('_Shadowed')[0].split('_Sunny')[0]
  tex=base or dict(L0_heroRock_piece0=18,L0_heroRock_piece1=20,L1_rocks_section0=22,L1_rocks_section1=24,L1_terrain=26,L2_terrain=29,L3_Mountain=31,PlaneRegion_rocks=33,PlaneRegion_terrain=37)[key]
  idx=block(d,i,b'indexTriangles');pos=block(d,i,b'vertexPosition');uv=block(d,i,b'vertexUV')
  assert len(pos)//12==len(uv)//8 and max(memoryview(idx).cast('H'))<len(pos)//12,(name,len(pos),len(uv))
  groups[tex].append((pos,uv,idx))
parse(d)
for k in range(4,76):
 a=asset('Mesh_%d.compiledmesh'%k)
 j=a.find(b'indexTriangles');name=a[j-190:j-112].split(b'/')[-1]
 if b'vegetation' in name:parse(a,40 if b'PlaneRegion' in name else 43)
parse(asset('Mesh_2.compiledmesh'),5)
root=Path('assets/desert');root.mkdir(exist_ok=True)
for k,parts in groups.items():
 with open(root/str(k),'wb') as out:
  for pos,uv,idx in parts:
   out.write(struct.pack('<II',len(pos)//12,len(idx)//2)+pos+uv+idx)
 print(k,len(parts),sum(len(t[2])//6 for t in parts))
for k in [*groups,1]:
 t=asset('Texture_%d.compiledtexture'%k);i=t.index(b'\xabKTX');t=t[i:]
 n=struct.unpack_from('<I',t,88)[0]
 (root/(str(k)+'.ktx')).write_bytes(t[:92+n*6] if k==1 else t)

t=asset('Texture_28.compiledtexture')
i=t.index(b'\xabKTX')+68
(root/'shadow').write_bytes(bytes(max(0,min(255,round(v*255))) for v, in struct.iter_unpack('<e6x',t[i:i+8388608])))
