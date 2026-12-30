from PIL import Image, ImageDraw
import numpy as np
from pathlib import Path
canvas=Image.new('RGB',(1310,1560),(24,27,33))
draw=ImageDraw.Draw(canvas)
for i,(k,mode,title) in enumerate([('Yak','half','Yosemite'),('Lobster','half','Lake Vrangla'),('Yak','down','Yosemite ground')]):
 p=Path('v35/'+k+'.reality.'+mode)
 path=Path(open('/tmp/'+('angle' if mode=='down' else 'night')+'35.log').readline().split()[1])/(k+'-Night.png')
 ref=np.fromfile(p,'<f2').reshape(480,640,4)[:,:,:3].astype(float)
 pic=Image.open(path).convert('RGB').resize((640,480))
 scale=(np.median(np.asarray(pic))/255.)**2.2/np.median(ref)
 display=Image.fromarray((np.clip(ref*scale,0,1)**(1/2.2)*255).astype('uint8'))
 draw.text((12,i*520+9),title+'  |  RealityRenderer  (median matched, linear x%.2f)'%scale,fill='white')
 draw.text((665,i*520+9),'PICO Vulkan  |  Night',fill='white')
 canvas.paste(display,(10,i*520+30));canvas.paste(pic,(660,i*520+30))
canvas.save('v35/night.png');canvas.resize((524,624)).save('v35/np.png')
