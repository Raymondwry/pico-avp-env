from PIL import Image
import numpy as np
from pathlib import Path
pairs=[]
for p in Path('v35').glob('*.reality.png'):
 q=p.with_name(p.name.replace('reality','pico'))
 if not q.exists():continue
 a,b=[np.array(Image.open(path).convert('RGB').resize((160,120)),float) for path in (p,q)]
 if a.max()<4 or abs(np.median(a)-np.median(b))>50:continue
 print(p.stem,int(np.median(a)),int(np.median(b)))
 pairs.append((a,b))
a,b=np.stack(pairs,axis=1)
for t in range(8,256,16):
 x=a[abs(b-t)<4];print(t,round(np.median(x)),end='; ')
