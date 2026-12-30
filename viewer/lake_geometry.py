from lake_probe import chunks, r
from pathlib import Path
import struct
import shutil
target=Path('detail/original')
out=Path('assets/geo/Lobster')
out.mkdir(parents=True,exist_ok=True)
def split(k):
 data=(target/str(k)).read_bytes();o=0
 while o<len(data):
  n,i=struct.unpack_from('<II',data,o);end=o+8+n*32+i*2
  yield data[o+8:o+8+n*12],data[o:end]
  o=end
 assert o==len(data)
def records(k,groups):
 (out/str(k)).write_bytes(b''.join(groups))
trees={p for name,p,u,i in chunks(0) }
near={p for name,p,u,i in chunks(27)}
base=[];ribbons=[];shore=[]
for p,data in split(10):
 (base if p in trees else shore if p in near else ribbons).append(data)
assert (len(base),len(ribbons),len(shore))==(25,20,1)
records(10,base);records('10.edge',ribbons);records(24,shore)
horizon=[]
for name,p,u,ix in chunks(0):
 if 'HorizonCard' not in name: continue
 n=len(p)//12
 assert n*8==len(u) and max(memoryview(ix).cast('H'))<n
 horizon.append(struct.pack('<II',n,len(ix)//2)+p+struct.pack('<fff',0,0,1)*n+u+ix)
assert len(horizon)==3
records('12.horizon',horizon)
for index in (15,17,22,24,25):
 shutil.copyfile(r/f'KTX/Texture_{index}.ktx',out/f'{index}.ktx')
(out/'parts.txt').write_text('0 1 0\n2 3 0\n12 13 0\n4 5 0\n10 11 8\n12 13 9\n10 11 7\n24 25 7\n21 22 7\n14 15 7\n16 17 7\n')
