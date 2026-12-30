import sys,json,re,collections,subprocess
import numpy as np
import trimesh
sys.path.insert(0,'../export')
from unpack import *

def native_terrain(path, terrain):
 data=json.loads(subprocess.check_output(['swift','terrain.swift',str(path)]))
 groups=collections.defaultdict(list)
 for name in sorted(data):
  if not data[name]:raise ValueError(name)
  for part in data[name]:
   pos=np.asarray(part['positions'],dtype='<f4').reshape(-1,3)
   normals=np.asarray(part['normals'],dtype='<f4').reshape(-1,3)
   uv=np.asarray(part['uv'],dtype='<f4').reshape(-1,2)
   idx=np.asarray(part['indices'],dtype=np.int64).reshape(-1,3)
   if not (0<len(pos)==len(uv)<=65536 and len(normals) in (0,len(pos)) and 0<=idx.min() and idx.max()<len(pos)):
    raise ValueError(f'Invalid RealityKit buffers: {name}')
   if not all(np.isfinite(a).all() for a in (pos,normals,uv)):raise ValueError(name)
   # Never weld UV seams or close intentional boundaries between terrain tiles.
   mesh=trimesh.Trimesh(vertices=pos,faces=idx,process=False)
   idx=idx[mesh.nondegenerate_faces() & mesh.unique_faces()]
   if not idx.size:raise ValueError(f'Empty terrain: {name}')
   if not len(normals):
    normals=np.zeros_like(pos)
    a,b,c=pos[idx].transpose(1,0,2)
    np.add.at(normals,idx,np.cross(b-a,c-a)[:,None,:])
    normals/=np.maximum(np.linalg.norm(normals,axis=1,keepdims=True),1e-20)
   key=part['material'] if path.stem=='Ibis' else name
   groups[terrain[key]].append(struct.pack('<II',len(pos),idx.size)+pos.tobytes()+
                               normals.tobytes()+uv.tobytes()+idx.astype('<u2').tobytes())
 return groups
def block(d,i,key):
 j=d.index(key,i)+len(key)
 if modern:
  n=d[j+1]-144
  if n<=0:return d[j+2:j+2+n+32]
  if n==3:n=4
  assert 1<=n<=4
  size=int.from_bytes(d[j+2:j+2+n],'little');j+=2+n
 else:size=struct.unpack_from('<I',d,j)[0];j+=4
 return d[j:j+size]
def select(name,id):
 n=name.lower()
 if s=='Moose':
  if n.startswith('l0'):return 2*int(n[-1])
  return (8 if 'rock' in n else 12) if 'plane' in n and 'l1' in n else 15 if 'rock' in n else 17 if 'l1' in n else 19
 if s=='Lobster':
  if 'waterplane' in n or 'reflection' in n or 'horizon' in n:return
  return 10 if 'tree' in n else 0 if 'l0' in n else 2 if 'l1' in n else 12 if 'l2' in n else 4
 if 'square_' in n:
  return dict(Yak=[30,32,34,36],Hippo=[7,9,11,13],Mole=[10,12,14,16],Beluga=[16,19,21,23])[s][int(n.split('square_')[1][0])]
 if s=='Yak':return {'ground':25,'mountain':38}[n.split('/')[-2]]
 if s=='Hippo':return 1 if 'rockcard' in n else 3 if 'rocks_l0' in n else 5 if 'rocks' in n else 15
 if s=='Mole':return None if 'waterplane' in n else 8
 if s=='Beluga':return 0
native_only={'--jellyfish':'Jellyfish','--ibis':'Ibis'}.get(sys.argv[1] if len(sys.argv)>1 else '')
for path in Path('../export/environments').glob(f'*/AssetData/{native_only or "*"}.reality'):
 s=path.stem;modern=s in ('Jellyfish','Ibis')
 z=zipfile.ZipFile(path)
 def get(f):return read(z,z.getinfo('assets/'+f))
 if s=='Jellyfish':
  assets=json.loads(z.read('assetMap.json'))['assets']
  refs=[assets[j]['fileNames'][0] for j in assets[0]['internalDependencies']]
  terrain={}
  for mat,mesh in zip(refs,refs[1:]):
   if not mat.startswith('Material_') or not mesh.startswith('Mesh_'):continue
   match=re.search(rb'TextureAlbedoRoughness.{0,16}?Texture_(\d+)\.',get(mat),re.S)
   if not match:continue
   mid=int(mesh.split('.')[0][5:]);tid=int(match[1])
   if terrain.setdefault(mid,tid)!=tid:raise ValueError((mesh,mat,tid))
  if set(terrain)!=set(range(11,16)):raise ValueError(terrain)
  terrain={name:terrain[mid] for mid,name in enumerate(('l1_sss','l1_ice','l2_sss','l1','l0'),11)}
 elif s=='Ibis':
  terrain={}
  assets=json.loads(z.read('assetMap.json'))['assets']
  for a in assets:
   if not a['fileNames'] or not a['fileNames'][0].endswith('.compiledmaterial'):continue
   mat=re.search(rb'unlit_(?:opaque|transparent)_\w+',get(a['fileNames'][0]))
   if not mat:continue
   textures=[int(f.split('.')[0][8:]) for j in a['internalDependencies'] for f in assets[j]['fileNames'] if f.startswith('Texture_')]
   # The common mask and light-spill inputs are not day/night albedo.
   day,*_,night=[i for i in textures if i not in (5,18,47)]
   if night!=day+1:raise ValueError((mat[0],textures))
   terrain[mat[0].decode()]=day
 root=Path('assets/geo')/s;root.mkdir(parents=True,exist_ok=True)
 groups=collections.defaultdict(list);skipped=0
 if modern:
  groups=native_terrain(path,terrain)
  if s=='Jellyfish':
   from orbit import bake
   bake(path.parent,root)
   for index in (1,2,8,9,10,11,12,13):
    raw=get(f'Texture_{index}.compiledtexture')
    image=raw[raw.index(b'\xabKTX'):]
    fmt,_,w,h,_,arr,faces,levels,meta=struct.unpack_from('<9I',image,28)
    if faces!=(1 if index==1 else 6) or w!=h or arr or not levels:raise ValueError(index)
    end=64+meta
    for _ in range(levels):end+=4+faces*struct.unpack_from('<I',image,end)[0]
    if end>len(image):raise ValueError(f'Truncated texture {index}')
    (root/f'{index}.ktx').write_bytes(image[:end])
 elif s=='Jaguar':
  for k in [18,20,22,24,26,29,31,33,37,40,43,5]:groups[k]=[]
 else:
  palms={}
  if s=='Beluga':
   for a in json.loads(z.read('assetMap.json'))['assets']:
    if not a['fileNames']:continue
    f=a['fileNames'][0];name=a['metadata'].get('RTT_SourceFilename','').lower()
    if f.startswith('Mesh') and ('tree_' in name or 'palms_' in name):
     palms[int(f[5:-13])]=48 if 'palms_' in name else 35
  for mid in dict(Moose=[0],Lobster=[0],Mole=[29,15,0],Beluga=[12,*palms],Hippo=[1],Yak=[71,42])[s]:
   d=get('Mesh_%d.compiledmesh'%mid)
   for m in re.finditer(b'indexTriangles',d):
    i=m.start()
    name=(re.findall(rb'[a-zA-Z_0-9]{5,}',d[i-190:i]) or [b''])[0] if modern else d[i-190:i-112].split(b'/')[-1].split(b'\0')[-1]
    try:
     k={(15,'Mole'):6,(0,'Mole'):0,(42,'Yak'):7}.get((mid,s))
     if mid in palms:k=palms[mid]
     if s=='Yak' and mid==71:name=d[i-190:i-112].split(b'\0')[-1]
     if k==None:k=select(name.decode(errors='ignore'),mid)
     if k==None:continue
     idx=block(d,i,b'indexTriangles');pos=block(d,i,b'vertexPosition');uv=block(d,i,b'vertexUV')
     if len(idx)%6 or len(pos)%12 or len(pos)//12!=len(uv)//8 or max(memoryview(idx).cast('H'))>=len(pos)//12:raise ValueError()
     groups[k].append((pos,uv,idx))
    except (IndexError,ValueError,AssertionError):skipped+=1
 records=[]
 for k,parts in groups.items():
  if parts:
   with open(root/str(k),'wb') as out:
    if modern:out.writelines(parts)
    else:
     for pos,uv,idx in parts:out.write(struct.pack('<II',len(pos)//12,len(idx)//2)+pos+uv+idx)
  def texture(index):
   b=get('Texture_%d.compiledtexture'%index);i=b.find(b'\xabKTX')
   if i<0:return False
   b=b[i:];fmt,_,w,h,_,arr,faces,levels,meta=struct.unpack_from('<9I',b,28)
   if faces!=1 or arr or not (37808<=fmt<=37821 or 37840<=fmt<=37853):return False
   j=64+meta
   for level in range(levels):j+=4+struct.unpack_from('<I',b,j)[0]
   assert j<=len(b)
   (root/(str(index)+'.ktx')).write_bytes(b[:j]);return True
  night=k+1
  if s!='Jaguar' and not texture(k):print('unsupported',s,k);continue
  if s=='Jellyfish' or not texture(night):night=k
  plant=k in dict(Ibis=[3,32,41,43],Beluga=[35,48],Jaguar=[40,43,5],Lobster=[10],Yak=[7],Hippo=[1],Mole=[0,6]).get(s,[])
  mode={41:6,43:6,58:2}.get(k,int(plant)) if s=='Ibis' else int(plant)
  records.append('%d %d %d'%(k,night,mode))
 parts_path=root/'parts.txt'
 if parts_path.exists():
  for line in parts_path.read_text().splitlines():
   toks=line.split()
   if len(toks)==3 and toks[2]=='2' and all(r.split()[0]!=toks[0] for r in records):
    records.append(line.strip())
 order={'2':0,'0':1,'1':2,'3':3,'4':4,'5':5}
 parts_path.write_text('\n'.join(sorted(records,key=lambda x:order.get(x.split()[-1],9)))+'\n')
 print(s,skipped,sum(map(len,groups.values())),records)
if not native_only:Path('assets/.geo_v2').unlink(missing_ok=True)
