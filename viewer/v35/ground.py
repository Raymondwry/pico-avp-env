import json,struct
from pathlib import Path
d=Path('assets/scene/Yak')
for draw in json.load(open(d/'scene.json'))['draws']:
 b=(d/draw['file']).read_bytes();n,t=struct.unpack_from('<II',b)
 a=memoryview(b[8:8+n*12]).cast('f')
 if not n:continue
 bounds=[(round(min(a[j::3]),2),round(max(a[j::3]),2)) for j in range(3)]
 if bounds[1][0]<.5 and bounds[1][1]>-1 and all(bounds[j][0]<4 and bounds[j][1]>-4 for j in (0,2)):
  print(draw['file'],draw['variant'],bounds,[(k,v.split('.')[0]) for k,v in draw['textures'].items()][:3],draw['flags'].get('isEnabled_sv'))
