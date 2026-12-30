from PIL import Image
import numpy as np
from pathlib import Path
import csv
folders=[Path(open(log).readline().split()[1]) for log in ['v35/first.log','/tmp/match35.log']]
def read(p):return np.array(Image.open(p).convert('RGB').resize((160,120)),float)
with open('v35/metrics.csv','w') as f:
 writer=csv.writer(f)
 writer.writerow(['Scene','Initial RGB MAE','Fitted RGB MAE','Initial median','Fitted median','Simulator median'])
 for p in sorted(Path('v35').glob('*.reality.png')):
  k=p.stem.split('.')[0]
  ref=read(p)
  if ref.max()<=4:continue
  paths=[x/(k+'-Sky.png') for x in folders]
  if not all(path.exists() for path in paths):continue
  images=list(map(read,paths))
  row=[k]+[round(abs(x-ref).mean(),2) for x in images]+[round(np.median(x),1) for x in images+[ref]]
  writer.writerow(row)
  print(row)
