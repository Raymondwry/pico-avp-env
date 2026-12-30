import numpy as np
from PIL import Image
from pathlib import Path
for p in Path('v35').glob('*.reality.*'):
 if p.suffix not in ('.half','.down'):continue
 x=np.fromfile(p,'<f2').reshape(480,640,4)[:,:,:3].astype(float)
 if x.max()<=0:continue
 # Relative luminance preview, not a calibrated headset display transform.
 scale=.18/np.median(x)
 print(p,scale)
 im=Image.fromarray((np.clip(x*scale,0,1)**(1/2.2)*255).astype('uint8'))
 im.save(str(p)+'.png')
 if p.suffix=='.down':im.resize((320,240)).save('v35/snow.png')
