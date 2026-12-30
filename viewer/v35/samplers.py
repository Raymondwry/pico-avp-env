from vk_pack import *
import zipfile
base=zipfile.ZipFile('v34/updated.apk')
for path in SCENE.glob('*/scene.json'):
 key=path.parent.name
 file=f'assets/vk/{key}/draws.bin'
 if file not in base.namelist():continue
 data=base.read(file)
 for v in {d['variant'] for d in json.loads(path.read_text())['draws'] if d.get('variant')}:
  size,fields,_=push_fields(json.loads((VARIANTS/(v+'.meta.json')).read_text()))
  def blob(old):
   return struct.pack('<HH',size,len(fields))+b''.join(struct.pack('<BBBBHHI',a,b,c,0 if old and a==6 else d,e,f,g) for a,b,c,d,e,f,g in fields)
  data=data.replace(blob(True),blob(False))
 dest=Path('v35/bindings')/file
 dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(data)
 print(key,sum(x!=y for x,y in zip(data,base.read(file))))
