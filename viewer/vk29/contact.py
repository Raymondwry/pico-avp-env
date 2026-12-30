from pathlib import Path
from PIL import Image,ImageDraw
out=Image.new('RGB',(960,4*246),'#19252c')
for j,p in enumerate(sorted(Path('vk29/qa').glob('*.jpg'))):
 im=Image.open(p)
 im.thumbnail((320,220))
 x=(j%3)*320;y=(j//3)*246
 out.paste(im,(x,y+20))
 ImageDraw.Draw(out).text((x,y+3),p.stem,fill='white')
out.crop((0,0,960,(j//3+1)*246)).save('vk29/contact.jpg',quality=94)
