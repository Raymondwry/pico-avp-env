import os
from pathlib import Path
os.chdir(Path(__file__).resolve().parent.parent)
p='Desert.java';s=open(p).read().replace('int vao,count,texture;', 'int vao,count,texture,nightTex;').replace('texture(int index)', 'texture(int index,boolean dark)').replace('jaguar&&!night','jaguar&&!dark',1).replace('texture(-1)','texture(-1,false)').replace('int tex=texture(night?nk:k);','int tex=texture(k,false),nx=night?texture(nk,true):tex;').replace('p.texture=tex;', 'p.texture=tex;p.nightTex=nx;').replace('uniform highp sampler2D tex,cloudShadow;', 'uniform highp sampler2D tex,cloudShadow,darkTex;').replace('if(night)c=a.rgb*vec3(.69,.79,1.0);','''if(night){vec3 alt=texture(darkTex,uv).rgb;float lum=dot(a.rgb,vec3(.23,.68,.09));float detail=dot(alt,vec3(.28,.56,.16));c=(mix(vec3(lum),a.rgb,.38)*.31+vec3(min(detail,.35))*.075)*vec3(.48,.67,1.12);}''').replace('glUniform1i(glGetUniformLocation(program,"cloudShadow"),2);','glUniform1i(glGetUniformLocation(program,"cloudShadow"),2);glUniform1i(glGetUniformLocation(program,"darkTex"),3);').replace('last=p.texture;if','last=p.texture;glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,p.nightTex);glActiveTexture(GL_TEXTURE0);if')
open(p,'w').write(s)
p='ViewXR.java';s=open(p).read().replace('uniform float time,opacity;', 'uniform float time,opacity,water,coast;uniform vec3 origin;uniform bool nocturnal;')
s=s.replace('color=vec4(c,opacity);','''vec3 ray=normalize(v);gl_FragDepth=1.;
 if(nocturnal){float y=dot(c,vec3(.25,.65,.1));c=mix(c,vec3(y),.3)+vec3(.024,.045,.088)*exp(-2.2*abs(ray.y));}
 if(water<0.&&v.y<-.001){
 float dist=(water-origin.y)/v.y;
 if(dist>.1&&dist<1400.){
 vec2 p=origin.xz+dist*v.xz;float t=time;float fade=1./(1.+.028*dist);
 vec2 slope=vec2(sin(p.x*3.1+p.y*1.4+t*.9)+.55*cos(p.y*6.7+t*1.9),cos(p.y*4.2-p.x*1.2+t*1.2)+.43*sin(p.x*9.-p.y*6.+t*2.));
 vec3 normal=normalize(vec3(slope.x*.031*fade,1.,slope.y*.041*fade));
 vec3 r=reflect(ray,normal);r.y=max(.03,r.y);
 vec3 refl=textureLod(env,r,0.).rgb;
 if(linearSky)refl=pow(max(refl,vec3(0.)),vec3(.4545));
 vec3 deep=mix(vec3(.046,.115,.14),vec3(.02,.34,.39),coast);
 float fresnel=.19+.74*pow(1.-abs(ray.y),3.);
 vec3 wave=mix(deep*(nocturnal?.27:1.),refl,fresnel);
 wave+=vec3(.9,.78,.54)*pow(max(0.,dot(r,normalize(vec3(-.62,.25,-.73)))),260.)*(nocturnal?.05:.56);
 c=wave;gl_FragDepth=clamp(1.00001-.08/dist,0.,1.);}}
 color=vec4(c,opacity);'''.replace('\n',' '))
s=s.replace(' try(InputStream in=getAssets()', ''' glUniform1i(glGetUniformLocation(prog,"nocturnal"),night?1:0);
 glUniform1f(glGetUniformLocation(prog,"water"),scene.equals("Beluga")?-1.4f:scene.equals("Mole")?-1.793f:scene.equals("Lobster")?-1.522f:0f);
 glUniform1f(glGetUniformLocation(prog,"coast"),scene.equals("Beluga")?1:0);
 try(InputStream in=getAssets()''')
s=s.replace(' glViewport(0,0,w,h);',' glUniform3f(glGetUniformLocation(prog,"origin"),px,py+1.55f,pz);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_ALWAYS);glViewport(0,0,w,h);').replace('glDrawArrays(GL_TRIANGLES,0,3);','glDrawArrays(GL_TRIANGLES,0,3);glDepthFunc(GL_LESS);')
open(p,'w').write(s)
