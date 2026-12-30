"""Compare matched 68-degree camera shots to RealityRenderer. Run from viewer."""
from PIL import Image, ImageDraw, ImageFont
from pathlib import Path
from statistics import median
import json
names=json.loads(Path('../export/names.json').read_text())
keys=['Beluga','Mole','Jaguar','Wolf','Moose','Hippo']
out=Image.new('RGB',(1440,64+len(keys)*394),'#10131c')
d=ImageDraw.Draw(out)
font=ImageFont.truetype('/System/Library/Fonts/Helvetica.ttc',21)
for c,label in enumerate(['RealityKit / visionOS 2.1 Simulator','PICO / Horizon 0.12','PICO / Horizon 0.13']):
 d.text((16+480*c,20),label,fill='white',font=font)
lines=[]
for row,k in enumerate(keys):
 im=Image.frombytes('RGBA',(640,480),Path('reference',k+'.reality.bgra').read_bytes(),'raw','BGRA').convert('RGB')
 old=Image.open('gles/qa12/v12/'+k+'false0.png').convert('RGB').transpose(Image.Transpose.FLIP_TOP_BOTTOM)
 # Map the earlier asymmetric projection into the intersection of both frusta.
 old=old.transform((640,480),Image.Transform.AFFINE,(.89934/.94,0,320*(1-.89934/.94),0,.67451/.68,480*(.58-.67451)/1.36),resample=Image.Resampling.BILINEAR)
 new=Image.open('gles/qa12/files/'+k+'false8.png').convert('RGB').transpose(Image.Transpose.FLIP_TOP_BOTTOM)
 y=64+394*row
 d.text((16,y),names[k],fill='#b1d4fc',font=font)
 for c,frame in enumerate([im,old,new]):
  out.paste(frame.crop((0,36,640,480)).resize((476,330)),(480*c,y+34))
 def lum(frame,lo,hi):
  return median(frame.crop((40,lo,600,hi)).convert('L').getdata())
 for region,lo,hi in [('upper',50,158),('lower',350,470)]:
  v=[lum(frame,lo,hi) for frame in [im,old,new]]
  lines.append([names[k],region,*v])
  print(k,region,*v)
out.save('reference/comparison-013.jpg',quality=94)
Path('reference/brightness.json').write_text(json.dumps(lines,indent=1))
for col in [3,4]:print('MAE',sum(abs(v[col]-v[2]) for v in lines)/len(lines))
