from PIL import Image,ImageDraw
from pathlib import Path
d=Path('vk29')
b=Image.new('RGB',(1080,447),'#111820')
for i,(name,x,y) in enumerate([('panel',705,3005),('direct',850,2570)]):
 im=Image.open(d/name/'full.png')
 patch=im.crop((x,y,x+530,y+400))
 b.paste(patch,(5+i*540,40))
 ImageDraw.Draw(b).text((12+i*540,12),('Linear UNORM 8-bit' if not i else 'Vulkan 0.29 | sRGB')+'    3840 x 3552   |   1:1',fill='white')
b.save(d/'rock-comparison.png')
