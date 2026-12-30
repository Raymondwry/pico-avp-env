import sys,json,re,collections
sys.path.insert(0,'../export')
from unpack import *
for path in sorted(Path('../export/environments').glob('*/AssetData/*.reality')):
 if path.stem=='Jaguar':continue
 z=zipfile.ZipFile(path);print(path.stem)
 for a in json.loads(z.read('assetMap.json'))['assets']:
  if not a['fileNames']:continue
  f=a['fileNames'][0];n=a['metadata'].get('RTT_SourceFilename','')
  if f.startswith('Texture') and 'night' not in n.lower() and z.getinfo('assets/'+f).file_size>150000:print(f.split('.')[0][8:],n.lower().split('tex_')[-1].split('_utility')[0][:32],end=';')
 print()
 for f in sorted([f for f in z.infolist() if f.filename.endswith('compiledmesh')],key=lambda x:-x.file_size)[:3]:
  d=read(z,f);i=d.find(b'indexTriangles');print(f.filename[12:-13],len(d)//1000,d.count(b'indexTriangles'),d[i-180:i-112].split(b'/')[-1].split(b'\0')[-1][:48])
