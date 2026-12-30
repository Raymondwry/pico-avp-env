import sys,struct
sys.path.insert(0,'imgtools')
from PIL import Image,ImageDraw
import texture2ddecoder as tex
from pathlib import Path
out=Image.new('RGB',(600,900));draw=ImageDraw.Draw(out)
for i,d in enumerate(sorted(Path('assets/maps').iterdir())):
 p=d/'Day.ktx' if (d/'Day.ktx').exists() else d/'Sample.ktx'
 b=p.read_bytes();w=struct.unpack_from('<I',b,36)[0];j=64+struct.unpack_from('<I',b,60)[0];n=struct.unpack_from('<I',b,j)[0];a={0:4,7:8,4:6}[b[28]-176]
 draw.text((0,i*100),d.name)
 for k in [0,1,4,5]:
  raw=tex.decode_astc(b[j+4+n*k:j+4+n*(k+1)],w,w,a,a)
  im=Image.frombytes('RGBA',(w,w),raw,'raw','BGRA').convert('RGB').point(lambda x:int(255*(x/255)**0.55))
  out.paste(im.resize((100,100)),(90+[0,1,4,5].index(k)*100,i*100))
out.save('check.jpg')
