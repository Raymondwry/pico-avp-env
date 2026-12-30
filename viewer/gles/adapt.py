import os
from pathlib import Path
os.chdir(Path(__file__).resolve().parent.parent)
p='Desert.java';s=open(p).read().replace('ViewXR app;', 'String folder;boolean night,jaguar;ViewXR app;').replace('open("desert/"+name)','open(name)').replace('ByteBuffer b=load(index+".ktx");','ByteBuffer b=load(index<0?"desert/1.ktx":((jaguar&&!night)?"desert/":folder)+index+".ktx");').replace('index==1','index<0').replace('index!=1','index>=0').replace('int pos=88','int pos=64+b.getInt(60)').replace('app=v;glActiveTexture(GL_TEXTURE1);texture(1);','''app=v;String scene=v.scene;folder="geo/"+scene+"/";night=v.night;jaguar=scene.equals("Jaguar");glActiveTexture(GL_TEXTURE1);texture(-1);''').replace('glUniform1i(glGetUniformLocation(v.prog,"dynamicSky"),1);','glUniform1i(glGetUniformLocation(v.prog,"dynamicSky"),jaguar&&!night?1:0);').replace('load("shadow")','load("desert/shadow")')
s=s.replace('uniform float opacity,time;', 'uniform float opacity,time;uniform bool night,lunar;').replace('if(coverage<.02)', 'if(lunar)c=a.rgb;if(night)c=a.rgb*vec3(.69,.79,1.0);if(coverage<.02)').replace('glUniform1i(glGetUniformLocation(program,"cloudShadow"),2);','glUniform1i(glGetUniformLocation(program,"cloudShadow"),2);glUniform1i(glGetUniformLocation(program,"night"),night?1:0);glUniform1i(glGetUniformLocation(program,"lunar"),scene.equals("Moose")?1:0);')
a=s.index(' for(int k:new');b=s.index(' int n=data.getInt()',a)
s=s[:a]+''' try(Scanner scanner=new Scanner(app.getAssets().open(folder+"parts.txt"))){
 while(scanner.hasNextInt()){
 int k=scanner.nextInt(),nk=scanner.nextInt();boolean plant=scanner.nextInt()!=0;
 int tex=texture(night?nk:k);ByteBuffer data=load((jaguar?"desert/":folder)+k);
 while(data.hasRemaining()){
 Part p=new Part();p.texture=tex;p.plant=plant;
''' +s[b:];s=s.replace(' }}\n glBindVertexArray',' }}}\n glBindVertexArray').replace('"desert parts "', 'scene+" night="+night+" parts "')
open(p,'w').write(s)
p='ViewXR.java';s=open(p).read().replace(' Desert desert;', ' String scene;boolean night;Desert desert;').replace(' String path=getIntent().getStringExtra("path");',''' String path=getIntent().getStringExtra("path");scene=path.split("/")[1];night=path.endsWith("Night.ktx");
 glUniform1i(glGetUniformLocation(prog,"linearSky"),path.endsWith("Sky.ktx")?1:0);''').replace('uniform bool dynamicSky;','uniform bool dynamicSky,linearSky;').replace('c=pow(max(c,vec3(0.)),vec3(.4545));}', '}if(linearSky)c=pow(max(c,vec3(0.)),vec3(.4545));')
open(p,'w').write(s)
p='Home.java';s=open(p).read().replace('label("全景预览"', 'label("三维环境"').replace('for(String file:new String[]{scene.equals("Jellyfish")?"Sample":"Day","Sky"}){TextView t=pill(file.equals("Sky")?"天幕":"全景");link(t,"maps/"+scene+"/"+file+".ktx",false);','''for(String file:scene.equals("Jellyfish")?new String[]{"Sky"}:new String[]{"Sky","Night"}){TextView t=pill(scene.equals("Jellyfish")?"进入":file.equals("Sky")?"日间":"夜间");link(t,"maps/"+scene+"/"+file+".ktx",true);''').replace('if("preview".equals(getIntent().getStringExtra("mode")))startActivity(new Intent(this,ViewXR.class).putExtra("path","maps/Jaguar/Sky.ktx")','''String test=getIntent().getStringExtra("test");
 if(test!=null&&test.matches("(Beluga|Hippo|Ibis|Jaguar|Jellyfish|Lobster|Mole|Moose|Yak)/(Sky|Night)")&&!test.equals("Jellyfish/Night"))startActivity(new Intent(this,ViewXR.class).putExtra("path","maps/"+test+".ktx")''')
open(p,'w').write(s)
