import os
from pathlib import Path
os.chdir(Path(__file__).resolve().parent.parent)
p='Desert.java';s=open(p).read().replace('37,40,43}', '37,40,43,5}').replace('p.plant=k>=40','p.plant=k>=40||k==5')
s=s.replace('out float shadow;', 'out vec3 world;').replace('shadow=.89+.11*sin(dot(a.xz,vec2(.068,.045))+time*.19+.55*sin(a.z*.13+time*.1));','world=a;')
a=s.index('precision highp float;in vec2 uv;');b=s.index('"));',a)
s=s[:a]+'''precision highp float;in vec2 uv;in vec3 world;uniform highp sampler2D tex,cloudShadow;uniform float opacity,time;uniform bool plant;out vec4 color;void main(){
vec4 a=texture(tex,uv,plant?-.2:-.42);
float edge=clamp(fwidth(a.a)*.65,.12,.38);
float coverage=plant?smoothstep(.38-edge,.38+edge,a.a):1.;
vec3 normal=normalize(cross(dFdx(world),dFdy(world)));
vec2 pos=world.xz*.003+vec2(.004,-.0017)*time;
float light=texture(cloudShadow,pos).r;
float sun=smoothstep(.61,.98,light);
float direct=plant?.58:max(0.,dot(normal,normalize(vec3(-.72,.46,.5))));
vec3 tint=mix(vec3(.68,.77,.93),vec3(1.14,1.055,.96),sun);
vec3 c=a.rgb*tint*(.94+.34*direct*sun);
float haze=.14*smoothstep(45.,800.,length(world));
c=mix(c,vec3(.42,.54,.65),haze);
if(coverage<.02)discard;
color=vec4(pow(max(c,vec3(0.)),vec3(.4545)),plant?coverage:opacity);}'''.replace('\n',' ')+s[b:]
s=s.replace(' glGenRenderbuffers',''' glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,id());glTexImage2D(GL_TEXTURE_2D,0,GL_R8,1024,1024,0,GL_RED,GL_UNSIGNED_BYTE,load("shadow"));glGenerateMipmap(GL_TEXTURE_2D);glActiveTexture(GL_TEXTURE0);
 glUseProgram(program);glUniform1i(glGetUniformLocation(program,"cloudShadow"),2);glUseProgram(app.prog);
 glGenRenderbuffers''')
s=s.replace('int last=-1;', 'int last=-1;glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);').replace('last=p.texture;glBindTexture','last=p.texture;if(p.plant)glEnable(GL_BLEND);glBindTexture').replace('GL_UNSIGNED_SHORT,0);}', 'GL_UNSIGNED_SHORT,0);}glDisable(GL_BLEND);')
open(p,'w').write(s)
p='Crown.java';s=open(p).read().replace(' void start(){',''' final android.content.BroadcastReceiver dial=new android.content.BroadcastReceiver(){
  public void onReceive(android.content.Context c,android.content.Intent i){
   if(!view.mixed||view.stop||!view.focusedXR)return;
   int step=Math.max(-12,Math.min(12,i.getIntExtra("step",0)));
   view.target=Math.max(0f,Math.min(1f,view.target+step*.025f));
   Log.i("Horizon","USB dial "+view.target);
  }
 };
 void start(){
  view.registerReceiver(dial,new android.content.IntentFilter("local.pico.horizon.DIAL"),"android.permission.DUMP",null,android.content.Context.RECEIVER_EXPORTED);''').replace('void close(){','void close(){view.unregisterReceiver(dial);')
open(p,'w').write(s)
p='ViewXR.java';s=open(p).read().replace('volatile boolean mixed,stop','volatile boolean focusedXR,mixed,stop');open(p,'w').write(s)
p='xr.c';s=open(p).read().replace('if(state==XR_SESSION_STATE_READY)', '(*e)->SetBooleanField(e,obj,(*e)->GetFieldID(e,cls,"focusedXR","Z"),state==XR_SESSION_STATE_FOCUSED);if(state==XR_SESSION_STATE_READY)');open(p,'w').write(s)
