import sys,struct,statistics
from pathlib import Path
sys.path.insert(0,'.')
from check_radiance import tex,blocks
for f in sorted(Path('assets/maps').glob('*/Sky.ktx')):
 b=f.read_bytes();fmt,_,w,h=struct.unpack_from('<4I',b,28);o=64+struct.unpack_from('<I',b,60)[0];n=struct.unpack_from('<I',b,o)[0]
 def mean(v):return round(statistics.mean(v[1::400]))
 def sample(i):
  off=o+4+i*n
  a=tex.decode_astc(b[off:off+n],w,h,*blocks[fmt-37808])
  return mean(a[:w*h*2]),mean(a[w*h*2:])
 print(f.parent.name,[sample(i) for i in [0,2,3,4]])
