import sys,json
sys.path.insert(0,'../export')
from unpack import *
for p in Path('../export/environments').glob('*/AssetData/*.reality'):
 z=zipfile.ZipFile(p);best=0
 for a in json.loads(z.read('assetMap.json'))['assets']:
  n=a['metadata'].get('RTT_SourceFilename','').lower()
  if not a['fileNames'] or 'texture' not in a['fileNames'][0] or ('skydome' not in n and n):continue
  f=z.getinfo('assets/'+a['fileNames'][0])
  if f.file_size<3000000:continue
  d=read(z,f);i=d.find(b'\xabKTX')
  if i<0:continue
  fmt,_,w,h,_,arr,faces,mips,k=struct.unpack_from('<9I',d,i+28)
  if faces!=6 or arr or fmt not in (37808,37812,37815):continue
  score=w+(5000 if 'day_night' in n else 0)
  if score<=best:continue
  best=score
  size=struct.unpack_from('<I',d,i+64+k)[0]
  print(p.stem,w,size,n[:36])
  data=bytearray(d[i:i+68+k+size*6]);assert len(data)==68+k+size*6
  struct.pack_into('<I',data,56,1)
  (Path('assets/maps')/p.stem/'Sky.ktx').write_bytes(data)
