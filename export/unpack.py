import ctypes as c,zipfile,struct,zlib
from pathlib import Path
decode=c.CDLL('/usr/lib/libcompression.dylib').compression_decode_buffer
def read(z,f):
 if f.compress_type!=99:return z.read(f)
 z.fp.seek(f.header_offset+26)
 a,b=struct.unpack('<HH',z.fp.read(4));z.fp.seek(a+b,1)
 src=z.fp.read(f.compress_size)
 dst=c.create_string_buffer(f.file_size+1)
 n=decode(dst,len(dst),src,len(src),None,0x801)
 assert n==f.file_size,(f.filename,n,f.file_size,src[:8])
 data=dst.raw[:n]
 assert zlib.crc32(data)==f.CRC
 return data
if __name__=='__main__':
 for path in Path('environments').glob('*/AssetData/*.reality'):
  with zipfile.ZipFile(path) as z:
   for f in z.infolist():
    data=read(z,f)
    if f.filename in ['assets/Mesh_0.compiledmesh','assets/Texture_0.compiledtexture']:
     print(path.stem,f.filename,data[:24].hex(),data.find(b'KTX '))
