from pathlib import Path
import plistlib,hashlib,subprocess,zipfile,concurrent.futures,json
root=Path('additional');root.mkdir(exist_ok=True)
catalog=plistlib.loads(next(Path('environments').glob('*.xml')).read_bytes())['Assets']
names=dict(Bat='Morning Light',Beluga='Bora Bora',Finch='Fall Light',Hippo='Haleakalā',Ibis='Thórsmörk',Jaguar='Joshua Tree',Jellyfish='Jupiter',Lobster='Lake Vrangla',Mole='Mount Hood',Moose='The Moon',Sparrow='Spring Light',Starfish='Cinema',Swan='Summer Light',Wolf='White Sands',Wren='Winter Light',Yak='Yosemite')
Path('names.json').write_text(json.dumps(names,indent=2,ensure_ascii=False))
def fetch(a):
 key=a['EnvironmentKey'];url=a['__BaseURL']+a['__RelativePath']
 if key not in ['Wolf','Starfish','Bat','Finch','Swan','Sparrow','Wren']:return
 assert url.startswith('https://updates.cdn-apple.com/')
 f=root/(key+'.zip')
 if not f.exists() or f.stat().st_size!=a['_DownloadSize']:
  r=subprocess.run(['curl','-fsSL','--retry','2','--max-time','600','-C','-','-o',str(f),url])
  if r.returncode:print(key,'download failed',flush=True);return
 print(key,f.stat().st_size,hashlib.sha1(f.read_bytes()).digest()==a['_Measurement'],flush=True)
 assert f.stat().st_size==a['_DownloadSize']
 with zipfile.ZipFile(f) as z:
  print(key,len(z.namelist()),[x for x in z.namelist() if x.endswith('.reality')][:3],flush=True)
  assert z.testzip()==None
  z.extractall(root/key)
with concurrent.futures.ThreadPoolExecutor(4) as pool:list(pool.map(fetch,catalog))
