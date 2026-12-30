import json,shutil,struct,zipfile
from pathlib import Path
night_colors=set()
for source in ('environments','additional'):
 for bundle in Path('../export',source).glob('*/AssetData/*.reality'):
  if not (Path('assets/geo')/bundle.stem/'parts.txt').exists():continue
  with zipfile.ZipFile(bundle) as archive:
   for asset in json.loads(archive.read('assetMap.json'))['assets']:
    name=asset['metadata'].get('RTT_SourceFilename','').lower()
    if '_night_' not in name or not name.endswith(('_linear-srgb.ktx','_utility-srgb.ktx')):continue
    for file in asset['fileNames']:
     if file.startswith('Texture_'):night_colors.add(bundle.stem+'/'+file.split('.')[0][8:])
Path('assets/geo/night-colors.txt').write_text('\n'.join(sorted(night_colors))+'\n')
for p in Path('../export/environments').glob('*/AssetData/*_Spec.ktx'):
 parts=p.stem.split('_')
 if len(parts)!=3 or parts[1] not in ('Day','Night'):continue
 b=p.read_bytes()
 fmt,w,h,faces=struct.unpack_from('<I4xII8xI',b,28)
 print(p.stem,hex(fmt),w,h,faces)
 if faces!=6 or not 0x93b0<=fmt<=0x93dd:continue
 d=Path('assets/maps')/parts[0];d.mkdir(exist_ok=True,parents=True)
 shutil.copyfile(p,d/(parts[1]+'.ktx'))
for name,mode,pattern in [('Ibis','Day','Ibis_Day_IBL_Spec.ktx'),('Ibis','Night','Ibis_Night_IBL_*_Spec.ktx'),('Jellyfish','Sample','jellyfish_*_Spec.ktx')]:
 files=sorted(Path('../export/environments').glob('*/AssetData/**/Reflection/'+pattern))
 if files:
  d=Path('assets/maps')/name;d.mkdir(exist_ok=True,parents=True)
  shutil.copyfile(files[0],d/(mode+'.ktx'))
