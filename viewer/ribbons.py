"""Restore missing background submeshes with the same atlas/edge loader as lake terrain."""
import lake_probe as lp,struct,shutil
from pathlib import Path
def restore(scene,name,k,solid,edge):
 lp.r=Path('../export/Library')/name
 geo=Path('assets/geo')/scene
 base=Path('assets/desert') if scene=='Jaguar' else geo
 rows=geo/'parts.txt'
 lines=[r for r in rows.read_text().splitlines() if r.split()[0]!=str(k)]
 for i in [k,k+1]:
  shutil.copyfile(lp.r/f'KTX/Texture_{i}.ktx',geo/f'{i}.ktx')
 if geo!=base:shutil.copyfile(geo/f'{k}.ktx',base/f'{k}.ktx')
 for group,mode in [(solid,8),(edge,7)]:
  if not group:continue
  data=bytearray()
  for mid in group:
   for _,p,u,t in lp.chunks(mid):
    n=len(p)//12
    assert len(u)==8*n and max(x[0] for x in struct.iter_unpack('<H',t))<n
    data+=struct.pack('<II',n,len(t)//2)+p+struct.pack('<fff',0,1,0)*n+u+t
  (base/(str(k)+('.edge' if solid and mode==7 else ''))).write_bytes(data)
  lines.append(f'{k} {k+1} {mode}')
 rows.write_text('\n'.join(lines)+'\n')
restore('Beluga','Bora Bora',29,[14,339,341],[29,55,76,177,343])
restore('Jaguar','Joshua Tree',47,[],[7,8,10,12,14,19,37,43,56,61])
