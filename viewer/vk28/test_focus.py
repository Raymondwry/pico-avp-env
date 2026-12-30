from pathlib import Path
import subprocess
x=Path('xr.c').read_text()
g=Path('gaze.h').read_text()
r=Path('rate26.h').read_text()
c='#include <math.h>\n#include <string.h>\n#include <assert.h>\n#include <stdint.h>\n'
c+=x[x.index('static void quat_view'):x.index('static uint32_t split_exts')]
c+=g[g.index('static void gaze_uv'):]
c+='''int main(void){
float v[16],p[16],m[16],uv[3]={.5f,.5f,0};
projection(p,-M_PI_4,M_PI_4,-M_PI_4,M_PI_4,4000);
for(int side=-1;side<=1;side+=2){
 for(int yaw=-75;yaw<=75;yaw+=15){
  float a=yaw*M_PI/180;
  quat_view(v,0,sinf(a/2),0,cosf(a/2),side*.032,1.55,0);
  mul(m,p,v);
  for(int dx=-4;dx<=4;dx++)for(int dy=-4;dy<=4;dy++){
    float u=dx*.2f,b=dy*.2f;
    float d[3]={u*cosf(a)-sinf(a),b,-u*sinf(a)-cosf(a)};
    gaze_uv(m,d,uv);
    assert(fabsf(uv[0]-(.5f+.5f*u))<1e-5);
    assert(fabsf(uv[1]-(.5f-.5f*b))<1e-5);
    uint32_t w=162,h=150;
    uint8_t tiles[162*150];
    const float *focus=uv;
    for(int tier=0;tier<=4;tier++){
'''
c+=r[r.index('    float f=.19'):r.index('    VkImageLayout read=')].replace('((uint8_t*)eye->tiles.mapped)','tiles')
c+='''assert(tiles[(int)(uv[1]*h)*w+(int)(uv[0]*w)]==0);
      int opposite=(uv[0]<.5f?w-1:0)+(uv[1]<.5f?h-1:0)*w;
      assert(tiles[opposite]==10);
    }
  }
 }
}
return 0;}'''
subprocess.run(['clang','-x','c','-O2','-','-o','vk28/test_focus'],input=c,text=True,check=True)
subprocess.run(['vk28/test_focus'],check=True)
print('PASS 1782 eye-space projections, 8910 focus masks')
