import os
from pathlib import Path
os.chdir(Path(__file__).resolve().parent.parent)
p=Path('Desert.java');s=p.read_text().replace('try(InputStream in=app.getAssets().open(name)){','''try(android.content.res.AssetFileDescriptor file=app.getAssets().openFd(name);java.io.FileInputStream stream=file.createInputStream()){
 return stream.getChannel().map(java.nio.channels.FileChannel.MapMode.READ_ONLY,file.getStartOffset(),file.getLength()).order(ByteOrder.LITTLE_ENDIAN);
 }catch(IOException compressed){}
 try(InputStream in=app.getAssets().open(name)){''').replace('nx=night?texture(nk,true):tex','nx=night&&nk!=k?texture(nk,true):tex')
s=s.replace('uniform bool night,lunar,snow,volcanic,lake;', 'uniform bool night,lunar,snow,volcanic,lake,cinema;').replace('if(coverage<.02)','if(cinema)c=a.rgb*(night?.24:.74)+vec3(.003,.004,.007);if(coverage<.02)').replace('glUniform1i(glGetUniformLocation(program,"lake")','glUniform1i(glGetUniformLocation(program,"cinema"),scene.equals("Starfish")?1:0);glUniform1i(glGetUniformLocation(program,"lake")')
s=s.replace('px,py+1.55f,pz','px,py+(app.cinema?0f:1.55f),pz')
p.write_text(s)
p=Path('ViewXR.java');s=p.read_text().replace(' String scene;boolean night;', ''' boolean cinema,light;long started=System.nanoTime();android.media.MediaPlayer ambience;
 void audio(){
 if(!light&&!scene.equals("Wolf"))return;
 try(android.content.res.AssetFileDescriptor afd=getAssets().openFd("audio/"+scene+(night?"Night":"")+".m4a")){
 ambience=new android.media.MediaPlayer();ambience.setDataSource(afd.getFileDescriptor(),afd.getStartOffset(),afd.getLength());
 ambience.setLooping(true);ambience.setVolume(.35f,.35f);ambience.prepare();ambience.start();android.util.Log.i("Horizon","ambient "+scene+" "+ambience.getDuration());
 }catch(Exception error){android.util.Log.w("Horizon","ambient",error);}
 }
 String scene;boolean night;''')
s=s.replace('uniform bool nocturnal,spaceView,volcano;','uniform bool nocturnal,spaceView,volcano,cinema,atmosphere;uniform vec3 tint,cycle;')
s=s.replace('vec3 c=texture(env,v).rgb;', '''if(atmosphere){float modulate=mix(cycle.x,cycle.y,.5+.5*sin(time*.36*cycle.z));vec3 hue=clamp((tint-.72)*1.65,0.,1.);float sky=clamp(.5+.5*normalize(v).y,0.,1.);color=vec4(mix(hue,vec3(1.),.12*modulate),opacity*(.13+.07*sky)*modulate);return;}vec3 c=texture(env,v).rgb;''')
s=s.replace('float angle=acos','''if(cinema){c*=.35;vec2 screen=(origin.xy+v.xy*(-13.2-origin.z)/min(v.z,-.0001)-vec2(0.,.6))/vec2(8.075,3.365);if(v.z<0.&&max(abs(screen.x),abs(screen.y))<1.){c=mix(vec3(.028,.049,.09),vec3(.13,.22,.3),.5+.5*screen.y);c+=vec3(.28,.18,.08)*exp(-5.*abs(screen.y+.32+.06*sin(screen.x*4.+time*.15)));gl_FragDepth=1.00001-.08*(-v.z)/(13.2+origin.z);}}float angle=acos''')
s=s.replace(' try(InputStream in=getAssets().open(path)){',''' cinema=scene.equals("Starfish");light=scene.matches("Bat|Finch|Sparrow|Swan|Wren");
 glUniform1i(glGetUniformLocation(prog,"cinema"),cinema?1:0);
 glUniform1i(glGetUniformLocation(prog,"atmosphere"),light?1:0);
 if(light){
 try(java.util.Scanner sc=new java.util.Scanner(getAssets().open("audio/"+scene+".txt")).useLocale(java.util.Locale.US)){
 glUniform3f(glGetUniformLocation(prog,"tint"),sc.nextFloat(),sc.nextFloat(),sc.nextFloat());
 glUniform3f(glGetUniformLocation(prog,"cycle"),sc.nextFloat(),sc.nextFloat(),sc.nextFloat());}
 }else try(InputStream in=getAssets().open(path)){''')
s=s.replace('if(getIntent().getBooleanExtra("terrain",false))','if(!light&&getIntent().getBooleanExtra("terrain",false))')
s=s.replace(' int result=render',' audio();\n int result=render').replace('finally{eglMakeCurrent','finally{if(ambience!=null)ambience.release();eglMakeCurrent')
s=s.replace(' if(desert!=null)desert.sky(w,h);',' if(desert!=null)desert.sky(w,h);else glUniform1f(glGetUniformLocation(prog,"time"),(System.nanoTime()-started)*1e-9f);').replace('px,py+1.55f,pz','px,py+(cinema?0f:1.55f),pz')
p.write_text(s)
p=Path('Home.java');s=p.read_text().replace('Moose|Yak)/(Sky|Night)','Moose|Yak|Starfish|Wolf|Bat|Swan|Wren|Finch|Sparrow)/(Sky|Night|Day)')
s=s.replace('"Jellyfish"};', '"Jellyfish","Wolf","Starfish","Bat","Sparrow","Swan","Finch","Wren"};')
a=s.index(' String[] titles=');b=s.index(' LinearLayout row=',a)
s=s[:a]+''' String[] titles={"Joshua Tree","Bora Bora","Thórsmörk","Mount Hood","Yosemite","Haleakalā","Lake Vrangla","The Moon","Jupiter","White Sands","Cinema","Morning Light","Spring Light","Summer Light","Fall Light","Winter Light"};
 int[][] hues={{0xff517fc1,0xffffefd3},{0xffa566ab,0xffffc8d8},{0xff498f79,0xffffe68f},{0xff924238,0xffffb65d},{0xff243c75,0xffbfe4ff}};
''' +s[b:]
s=s.replace('String day="maps/"+scene+"/Sky.ktx"','boolean light=i>=11;String day="maps/"+scene+(scene.equals("Starfish")?"/Day.ktx":"/Sky.ktx")').replace(' try(InputStream in=getAssets().open("ui/', ' if(light)tile.setBackground(new GradientDrawable(GradientDrawable.Orientation.BL_TR,hues[i-11]));else try(InputStream in=getAssets().open("ui/')
s=s.replace('for(int j=0;j<2;j++){','for(int j=0;j<(light?1:2);j++){').replace('TextView t=label(daytime?', 'TextView t=label(light?"透视光效":daytime?')
p.write_text(s)
