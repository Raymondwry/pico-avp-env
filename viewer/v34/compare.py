from PIL import Image
from pathlib import Path
import statistics,shutil
for log,label in [('base','before'),('meter','after')]:
    d=Path('v34')/label
    d.mkdir(exist_ok=True)
    src=Path(next(x for x in Path('/tmp/'+log+'34.log').read_text().splitlines() if x.startswith('Screenshots:')).split()[1])
    for p in src.glob('*.png'):shutil.copy(p,d)
for key in ('Yak','Jaguar'):
    out=Image.new('RGB',(1200,555))
    for i,label in enumerate(('before','after')):
        img=Image.open(f'v34/{label}/{key}-Night.png').convert('RGB')
        out.paste(img.resize((600,555)),(i*600,0))
        print(key,label,[statistics.median(img.convert('L').crop((0,y,img.width,y+145)).getdata()) for y in (0,img.height-145)])
    out.save('v34/'+key+'.png')
