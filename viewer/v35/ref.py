from PIL import Image
from pathlib import Path
out=Image.new('RGB',(540,405))
for i,p in enumerate(sorted(Path('v35').glob('*.bgra'))):
 im=Image.frombytes('RGB',(640,480),p.read_bytes(),'raw','BGRX')
 print(p.name,im.convert('L').getextrema())
 im.save(p.with_suffix('.png'))
 out.paste(im.resize((180,135)),(180*(i%3),135*(i//3)))
out.save('v35/ref.png')
