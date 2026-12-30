import shutil,plistlib
exec(open('scenes.py').read().split('for path')[0])
modern=False
base=Path('../export/additional')
for s in ['Starfish','Wolf']:
 z=zipfile.ZipFile(base/s/'AssetData'/(s+'.reality'))
 def get(f):return read(z,z.getinfo('assets/'+f))
 root=Path('assets/geo')/s;root.mkdir(parents=True,exist_ok=True)
 maps=Path('assets/maps')/s;maps.mkdir(exist_ok=True,parents=True)
 for mode in ['Day','Night']:shutil.copyfile(base/s/'AssetData'/(s+'_'+mode+'_Spec.ktx'),maps/(mode+'.ktx'))
 groups=collections.defaultdict(list)
 for mid in ([0,1,2,3] if s=='Wolf' else [0,1]):
  d=get('Mesh_%d.compiledmesh'%mid)
  for m in re.finditer(b'indexTriangles',d):
   i=m.start();name=d[i-190:i-112].split(b'/')[-1].decode()
   k=1
   if s=='Wolf':
    if mid==0:k=0
    elif mid!=1:k=32 if mid==2 else 35
    elif 'L0' in name:k=[2,7,9,11][int(name[-1])]
    elif 'L1' in name:k={0:13,60:17,120:23,180:25,240:27,300:20}[int(name.split('_')[-1])]
    else:k=29
   idx=block(d,i,b'indexTriangles');pos=block(d,i,b'vertexPosition');uv=block(d,i,b'vertexUV')
   assert len(idx)%6==0 and len(pos)//12==len(uv)//8 and max(memoryview(idx).cast('H'))<len(pos)//12
   groups[k].append((pos,uv,idx))
 records=[]
 for k,parts in groups.items():
  with open(root/str(k),'wb') as out:
   for pos,uv,idx in parts:out.write(struct.pack('<II',len(pos)//12,len(idx)//2)+pos+uv+idx)
  nk=k if s=='Wolf' and k==0 else k+1 if s=='Wolf' else k
  for j in set([k,nk]):
   f=Path('../export/Library')/('Cinema' if s=='Starfish' else 'White Sands')/'KTX'/('Texture_%d.ktx'%j)
   t=f.read_bytes()
   print(s,j,struct.unpack_from('<9I',t,28))
   (root/(str(j)+'.ktx')).write_bytes(t)
  records.append('%d %d %d'%(k,nk,k==0 or k>=32))
 (root/'parts.txt').write_text('\n'.join(records))
 if s=='Wolf':
  t=Path('../export/Library/White Sands/KTX/Texture_39.ktx').read_bytes()
  (maps/'Sky.ktx').write_bytes(t[:92+6*struct.unpack_from('<I',t,88)[0]])
  # Shared dune material inputs: cloud shadows, glint normal/roughness, glint cubemap.
  for j in (4,5,6):
   (root/(str(j)+'.ktx')).write_bytes(Path('../export/Library/White Sands/KTX/Texture_%d.ktx'%j).read_bytes())
