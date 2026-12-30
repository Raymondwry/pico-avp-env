import sys,struct,re,statistics
sys.path.insert(0,'imgtools')
import texture2ddecoder as tex
from pathlib import Path
blocks=[(4,4),(5,4),(5,5),(6,5),(6,6),(8,5),(8,6),(8,8),(10,5),(10,6),(10,8),(10,10),(12,10),(12,12)]
def sample(f):
 with f.open('rb') as r:
  h=struct.unpack('<13I',r.read(64)[12:])
  w,y=h[6:8]
  r.seek(h[-1],1)
  for level in range(h[-2]):
   n=struct.unpack('<I',r.read(4))[0]
   if max(w,y)<=128 or level==h[-2]-1:break
   r.seek((n+3)&~3,1)
   w,y=max(1,w//2),max(1,y//2)
  return tex.decode_astc(r.read(n),w,y,*blocks[h[4]-37840])
def light_range(f,a):
 pixels=sample(f)
 values=[]
 for n in range(0,len(pixels),4):
  if not any(pixels[n:n+3]):continue
  values.append(sum(t*max(0,((pixels[n+2-c]/255+.055)/1.055)**2.4*a[c]+a[c+3]) for c,t in enumerate((.213,.715,.072))))
 if not values:return (0,0)
 values.sort()
 return statistics.median(values),values[int(.99*len(values))]
def median_light(f,a):return light_range(f,a)[0]

if __name__=='__main__':
 stats={}
 for k,i,j,v in re.findall(r'case "(\w+)/(\d+)/(\d+)":return new float\[\]\{(.*?)\}',Path('SourceMaterials.java').read_text()):
  a=[float(x[:-1]) for x in v.split(',')]
  y=median_light(Path(f'assets/geo/{k}/{j}.ktx'),a)*a[6]
  stats.setdefault(k,[]).append(round(y,5))
 for k,v in stats.items():print(k,v)
