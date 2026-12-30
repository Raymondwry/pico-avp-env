import os
from pathlib import Path
os.chdir(Path(__file__).resolve().parent.parent)
p=Path('ViewXR.java')
s=p.read_text().replace('color=vec4(c,opacity);','float angle=acos(clamp(-ray.z,-1.,1.));float radius=mix(-.065,3.207,opacity);float mask=1.-smoothstep(radius-.06,radius+.06,angle);color=vec4(c,mask);')
s=s.replace('immersion+=((mixed?target:1)-immersion)*.12f;', 'if(leftEye){float goal=mixed?target:1;immersion+=.21f*(goal-immersion);if(Math.abs(goal-immersion)<.001f)immersion=goal;}leftEye=!leftEye;').replace('boolean first=true;','boolean first=true,leftEye=true;')
p.write_text(s)
p=Path('Desert.java');s=p.read_text().replace('plant?coverage:opacity','plant?coverage:1.').replace('glEnable(GL_DEPTH_TEST);glUseProgram(program);','glEnable(GL_DEPTH_TEST);glDepthMask(true);glColorMask(true,true,true,false);glDisable(GL_BLEND);glUseProgram(program);').replace('if(p.plant)glEnable(GL_BLEND);','if(p.plant)glEnable(GL_BLEND);else glDisable(GL_BLEND);').replace(');}glDisable(GL_BLEND);',');}glDisable(GL_BLEND);glColorMask(true,true,true,true);')
p.write_text(s)
p=Path('Crown.java');p.write_text(p.read_text().replace('step*.025f','step*.009f'))
p=Path('gles/qa/gen.py');s=p.read_text().replace('pass<2','pass<5').replace(' draw(a[0],w,h,0,pass,0,1-pass,',''' if(pass==4){mixed=true;target=immersion=.5f;}
 draw(a[0],w,h,0,pass==1?1:pass==2?.70710678f:pass==3?-.70710678f:0,0,pass==1?0:pass==2||pass==3?.70710678f:1,''')
p.write_text(s)
