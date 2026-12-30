from pathlib import Path
import re,struct,json,sys
r=Path('../export/Library/Lake Vrangla')
def block(d,i,key):
 j=d.index(key,i)+len(key)
 return d[j+4:j+4+struct.unpack_from('<I',d,j)[0]]
def chunks(mid):
 d=(r/f'RealityKit/assets/Mesh_{mid}.compiledmesh').read_bytes()
 for m in re.finditer(b'indexTriangles',d):
  i=m.start()
  yield (re.findall(rb'[a-zA-Z_0-9/]{5,}',d[i-270:i])[-1].decode(),*[block(d,i,k) for k in [b'vertexPosition',b'vertexUV',b'indexTriangles']])
if __name__=='__main__':
 sys.path.insert(0,'imgtools')
 from PIL import Image
 from check_radiance import tex,blocks
 for j in [4,10,12,24,27,6]:
  b=(r/f'KTX/Texture_{j}.ktx').read_bytes()
  fmt,_,w,h,_,_,faces,levels,meta=struct.unpack_from('<9I',b,28)
  print(j,fmt,w,h,levels)
  o=64+meta
  while max(w,h)>600 and levels>1:
   o+=4+faces*struct.unpack_from('<I',b,o)[0];w//=2;h//=2;levels-=1
  px=tex.decode_astc(b[o+4:],w,h,*blocks[fmt-(37840 if fmt>=37840 else 37808)])
  im=Image.frombytes('RGBA',(w,h),px,'raw','BGRA');im.thumbnail((300,300))
  im.convert('RGB').save(f'gles/qa12/lake{j}.png');im.getchannel('A').save(f'gles/qa12/lake{j}a.png')
