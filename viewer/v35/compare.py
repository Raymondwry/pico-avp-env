from PIL import Image,ImageDraw
from pathlib import Path
import shutil
folder=Path(open('/tmp/match35.log').readline().split()[1])
keys='Beluga Wolf Jaguar Hippo Mole Moose Lobster Yak Starfish Ibis Jellyfish'.split()
canvas=Image.new('RGB',(680,278*len(keys)),(20,24,30))
draw=ImageDraw.Draw(canvas)
for i,k in enumerate(keys):
 y=i*278
 draw.text((10,y+6),k+'   |   visionOS 2.1 RealityRenderer',fill='white')
 draw.text((350,y+6),'PICO Vulkan   |   HDR',fill='white')
 ref=Path('v35/'+k+'.reality.png')
 if k in ('Yak','Lobster'):
  panel=Image.open('v35/night.png')
  top=30+(520 if k=='Lobster' else 0)
  for x in (10,660):canvas.paste(panel.crop((x,top,x+640,top+480)).resize((320,240)),(10 if x==10 else 350,y+28))
  draw.rectangle((0,y,679,y+25),fill=(20,24,30))
  draw.text((10,y+6),k+'   |   Simulator (median matched)',fill='white')
  draw.text((350,y+6),'PICO Vulkan   |   Night',fill='white')
  continue
 if ref.exists() and Image.open(ref).convert('L').getextrema()[1]>3:
  canvas.paste(Image.open(ref).resize((320,240)),(10,y+28))
 else:draw.text((20,y+120),'Blank reference' if ref.exists() else 'Unsupported .reality version',fill='orange')
 for path in folder.glob(k+'-*.png'):
  pic=Image.open(path).resize((640,480))
  pic.save('v35/'+k+'.pico.png')
  canvas.paste(pic.resize((320,240)),(350,y+28))
canvas.save('v35/comparison.png')
canvas.resize((340,1529)).crop((0,0,340,973)).save('v35/check.png')
