import os
from pathlib import Path
os.chdir(Path(__file__).resolve().parent.parent)
p='ViewXR.java';s=open(p).read().replace('uniform bool nocturnal;', 'uniform bool nocturnal,spaceView,volcano;').replace('if(water<0.&&', '''if((nocturnal||spaceView)&&ray.y>0.){
 vec3 cell=ray*285.;vec3 u=fract(cell)-.5;float hash=fract(sin(dot(floor(cell),vec3(17.2,97.2,41.3)))*17463.);
 float st=step(.988,hash)*max(0.,1.-length(u)*4.);c+=vec3(.56,.65,.8)*st*smoothstep(.0,.25,ray.y);}
 if(volcano&&ray.y<.03){float haze=smoothstep(.03,-.22,ray.y);c=mix(c, nocturnal?vec3(.035,.053,.09):vec3(.72,.61,.57),haze*.78);}
 if(spaceView&&ray.y<-.12){float dist=(-.32-origin.y)/v.y;vec2 p=origin.xz+dist*v.xz;float grain=sin(p.x*5.+sin(p.y*16.))*.045+.03*sin(p.y*27.+sin(p.x*42.));c=vec3(.42,.35,.32)+grain;gl_FragDepth=1.00001-.08/dist;}
 if(water<0.&&'''.replace('\n',' ').replace('smoothstep(.03,-.22,ray.y)','(1.-smoothstep(-.22,.03,ray.y))')).replace('scene.equals("Mole")?-1.793f','(scene.equals("Mole")||scene.equals("Ibis"))?-1.793f').replace(' glUniform1f(glGetUniformLocation(prog,"coast")',' glUniform1i(glGetUniformLocation(prog,"spaceView"),scene.equals("Jellyfish")?1:0);glUniform1i(glGetUniformLocation(prog,"volcano"),scene.equals("Hippo")?1:0);\n glUniform1f(glGetUniformLocation(prog,"coast")')
open(p,'w').write(s)
p='Desert.java';s=open(p).read().replace('uniform bool night,lunar;', 'uniform bool night,lunar,snow,volcanic;').replace('if(coverage<.02)', '''if(snow&&!plant){float amount=1.-smoothstep(3.,21.,length(world.xz));float grain=.025*sin(world.x*71.+sin(world.z*34.))+.025*cos(world.z*49.);vec3 ice=vec3(.35,.44,.62)*(.79+grain+.2*sun)*(night?.16:1.);c=mix(c,ice,amount*.91);}
 if(volcanic){float haze=smoothstep(120.,1100.,length(world.xz));c=mix(c,night?vec3(.008,.012,.024):vec3(.45,.37,.34),haze*.76);}
 if(coverage<.02)'''.replace('\n',' ')).replace('glUniform1i(glGetUniformLocation(program,"lunar")','glUniform1i(glGetUniformLocation(program,"snow"),scene.equals("Yak")?1:0);glUniform1i(glGetUniformLocation(program,"volcanic"),scene.equals("Hippo")?1:0);glUniform1i(glGetUniformLocation(program,"lunar")')
open(p,'w').write(s)
