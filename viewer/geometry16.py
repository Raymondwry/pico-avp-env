from pathlib import Path
import json,struct,lake_probe as lp
root=Path('assets/geo')
names=json.load(open('../export/names.json'))
materials=json.load(open('materials.json'))
for d in root.iterdir():
 if not d.is_dir():continue
 lp.r=Path('../export/Library')/names[d.name]
 rows=(d/'parts.txt').read_text().splitlines()
 a=json.load(open(lp.r/'RealityKit/assetMap.json'))['assets']
 for v in materials[d.name].get('materials',{}).values():
  t=v['textures']
  if not all(f'skydome_textureLayer{i}_static' in t for i in (1,2)):continue
  k,j=[int(t[f'skydome_textureLayer{i}_static'].split('.')[0].split('_')[1]) for i in (1,2)]
  if f'{k} {j} 2' in rows:continue
  ids=[int(x['fileNames'][0].split('.')[0][5:]) for x in a if x['fileNames'] and x['fileNames'][0].startswith('Mesh_') and 'skydome' in str(x['metadata']).lower()]
  assert len(ids)==1 and (d/str(k)).exists()
  data=bytearray()
  for _,p,u,t in lp.chunks(ids[0]):
   n=len(p)//12
   assert len(u)==n*8
   data+=struct.pack('<II',n,len(t)//2)+p+struct.pack('<fff',0,1,0)*n+u+t
  (d/f'{k}.dome').write_bytes(data)
  rows.append(f'{k} {j} 2')
  (d/'parts.txt').write_text('\n'.join(rows)+'\n')
 seen={};used=set()
 for row in reversed(rows):
  i,j,m=map(int,row.split())
  f=(Path('assets/desert') if d.name=='Jaguar' else d)/str(i)
  if m==2 and f.with_suffix('.dome').exists():f=f.with_suffix('.dome')
  if m==7 and f.with_suffix('.edge').exists():f=f.with_suffix('.edge')
  if m==9:f=f.with_suffix('.horizon')
  b=f.read_bytes();off=0;out=bytearray()
  while off<len(b):
   n,count=struct.unpack_from('<II',b,off);end=off+8+n*32+count*2
   assert end<=len(b)
   key=(b[off+8:off+8+n*12],b[end-count*2:end])
   if key in seen and n>10:
    print('duplicate',f,seen[key],n)
    assert f==seen[key] and b[off:end] in out or (str(f)=='assets/geo/Beluga/0' and seen[key].name=='29')
   else:out.extend(b[off:end]);seen[key]=f
   off=end
  if out!=b:
   assert out
   f.write_bytes(out)
