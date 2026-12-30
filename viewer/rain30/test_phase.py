"""Run the production rain attribute packing loop against actual indexed assets."""
import subprocess, tempfile, json, struct
from pathlib import Path
src=Path('vk_rt.c').read_text()
start=src.index('    if (rain) {',src.index('static int pack_mesh'))
end=src.index('    for (uint32_t v = 0;',start)
c='''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int source,offset;} Attr;
typedef struct {int stride,attr_count; Attr attrs[1];} Variant;
typedef struct {char *mesh; struct {void *mapped;} vertex;} Draw;
static int run(Draw *draw,Variant *variant,uint32_t vertices,uint32_t indices,uint8_t* index){
 int rain=1;
'''+src[start:end]+'''
 return 1;
}
int main(int argc,char **argv){
 Variant v={12,1,{{5,0}}};
 for(int k=1;k<argc;k++){
  FILE *f=fopen(argv[k],"rb");
  uint32_t n,m;
  if(!f||fread(&n,4,1,f)!=1||fread(&m,4,1,f)!=1)return 1;
  fseek(f,8+n*32,SEEK_SET);
  uint16_t *idx=malloc(m*2);
  if(fread(idx,2,m,f)!=m)return 2;
  fclose(f);
  float *buf=calloc(n,12);
  Draw d={argv[k],{buf}};
  if(!run(&d,&v,n,m,(uint8_t*)idx))return 3;
  for(int i=0;i<m;i+=3){
    float p=buf[idx[i]*3];
    if(p!=buf[idx[i+1]*3]||p!=buf[idx[i+2]*3]||p<=0||p>=1)return 4;
    fwrite(&p,4,1,stdout);
  }
  free(buf);free(idx);
 }
}
'''
base=Path('assets/scene/Mole')
files=[x['file'] for x in json.load(open(base/'scene.json'))['draws'] if 'textureRainNoise' in x['textures']]
assert len(files)==45
with tempfile.TemporaryDirectory() as tmp:
 exe=Path(tmp)/'test'
 subprocess.run(['clang','-x','c','-','-o',exe],input=c,text=True,check=True)
 raw=subprocess.check_output([exe,*files],cwd=base)
 assert raw==subprocess.check_output([exe,*files],cwd=base)
 phases=[x for x, in struct.iter_unpack('<f',raw)]
 assert len(phases)==5712
 bins=[0]*32
 for x in phases:
  assert struct.unpack('<e',struct.pack('<e',x))[0]==x
  bins[int(x*32)]+=1
 assert min(bins)>140 and max(bins)<215
 print(len(phases),'drops, 32 bins:',min(bins),max(bins),'per bin. Deterministic, FP16 exact, all triangle vertices in sync.')
