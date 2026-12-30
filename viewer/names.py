import sys,json,re,collections
sys.path.insert(0,'../export')
from unpack import *
for path in sorted(Path('../export/environments').glob('*/AssetData/*.reality')):
 if path.stem=='Jaguar':continue
 z=zipfile.ZipFile(path);print(path.stem)
 f=max([f for f in z.infolist() if f.filename.endswith('compiledmesh')],key=lambda x:x.file_size)
 d=read(z,f)
 print(sorted(set(re.sub(r'\d+$','',d[m.start()-190:m.start()-112].split(b'/')[-1].split(b'\0')[-1].decode(errors='ignore')) for m in re.finditer(b'indexTriangles',d)))[:30] if path.stem not in ('Ibis','Jellyfish') else d[d.index(b'indexTriangles'):d.index(b'indexTriangles')+28])
