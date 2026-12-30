import hashlib,zipfile
from pathlib import Path
for line in open('transfer.log'):
 if line.strip()=='DONE':break
 sha,n,p=line.strip().split(' ',2)
 f=Path('environments')/p
 assert f.stat().st_size==int(n) and hashlib.sha256(f.read_bytes()).hexdigest()==sha,p
 if p.endswith('.reality'):
  with zipfile.ZipFile(f) as z:
   assert z.read("assetMap.json")
   print(f.name,n,len(z.namelist()))
print('verified')
