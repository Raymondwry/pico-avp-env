from vk_pack import *
import zipfile
base=zipfile.ZipFile('v34/updated.apk')
for f in SCENE.glob('*/scene.json'):
 key=f.parent.name
 if not any(d.get('variant') and d['flags'].get('isEnabled_sv')=='true' for d in json.loads(f.read_text())['draws']):continue
 file=f'assets/vk/{key}/draws.bin'
 if file not in base.namelist():continue
 pack_scene(key,json.load(open('night_exposure.json')))
 data=Path(file).read_bytes()
 for name in base.namelist():
  if name.startswith('assets/patch/'+key+'/mesh/'):
   data=data.replace(name[7:].replace('patch/','scene/').encode(),name[7:].encode())
 dest=Path('v35/stage')/file
 dest.parent.mkdir(exist_ok=True,parents=True);dest.write_bytes(data)
 print(key,len(data),base.getinfo(file).file_size)
