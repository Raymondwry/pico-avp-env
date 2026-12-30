package local.pico.horizon;
import static android.opengl.GLES30.*;
import java.io.*;import java.nio.*;import java.util.*;
class Desert{
 String folder;boolean night,jaguar;ViewXR app;int program,depth;long start=System.nanoTime();
 static class Part{float range;float[] adr,shadow;int vao,count,texture,mode,lightTex,normalTex;boolean srgb,hasNight,hasLight,lightSrgb,glint;}
 ArrayList<Part> parts=new ArrayList<>();
 int glintTex=-1,glintCube=-1,wolfCloud=-1;
 float maxAniso=1f;
 int reflection;int[] waterIds=new int[3];float frameTime;
 void initWater(String scene)throws IOException{
 float[] a=SurfaceData.water(scene+(night?"Night":"Day"));
 glUseProgram(app.prog);
 glUniform1i(glGetUniformLocation(app.prog,"mappedWater"),a==null?0:1);
 for(int i=0;i<3;i++){
 glUniform1i(glGetUniformLocation(app.prog,"waterMap"+i),new int[]{2,3,5}[i]);
 if(a!=null)waterIds[i]=texture((int)a[i],false,0)[0];}
 if(a!=null)reflection=cubeTexture((int)a[31]);
 if(a!=null)glUniform4fv(glGetUniformLocation(app.prog,"waveParams[0]"),7,a,3);
 }
 int id(){int[] a=new int[1];glGenTextures(1,a,0);return a[0];}
 ByteBuffer load(String name)throws IOException{
 try(android.content.res.AssetFileDescriptor file=app.getAssets().openFd(name);java.io.FileInputStream stream=file.createInputStream()){
 return stream.getChannel().map(java.nio.channels.FileChannel.MapMode.READ_ONLY,file.getStartOffset(),file.getLength()).order(ByteOrder.LITTLE_ENDIAN);
 }catch(IOException compressed){}
 try(InputStream in=app.getAssets().open(name)){
 byte[] b=new byte[in.available()];new DataInputStream(in).readFully(b);ByteBuffer out=ByteBuffer.allocateDirect(b.length).order(ByteOrder.LITTLE_ENDIAN);out.put(b);out.rewind();return out;}}
 int[] texture(int index,boolean dark,int mode)throws IOException{
 ByteBuffer b=load(index<0?"desert/1.ktx":((jaguar&&!dark)?"desert/":folder)+index+".ktx");
 int id=id(),target=index<0?GL_TEXTURE_CUBE_MAP:GL_TEXTURE_2D;
 int fmt=b.getInt(28);
 boolean isSrgb=(fmt>=37840&&fmt<=37853);
 glBindTexture(target,id);glTexParameteri(target,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(target,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 if(index>=0){
 if(maxAniso>1f)glTexParameterf(target,0x84FE,maxAniso);
 if(mode==2){glTexParameteri(target,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(target,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);}
 int pos=64+b.getInt(60),levels=b.getInt(56);
 glTexParameteri(target,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
 glTexParameteri(target,GL_TEXTURE_MAX_LEVEL,levels-1);
 for(int level=0;level<levels;level++){
 int size=b.getInt(pos);pos+=4;b.position(pos);
 if(fmt==GL_RGBA16F){
 glTexImage2D(target,level,fmt,Math.max(1,b.getInt(36)>>level),Math.max(1,b.getInt(40)>>level),0,GL_RGBA,GL_HALF_FLOAT,b);
 }else glCompressedTexImage2D(target,level,fmt,Math.max(1,b.getInt(36)>>level),Math.max(1,b.getInt(40)>>level),0,size,b);pos+=size;}
 return new int[]{id,isSrgb?1:0};}
 int n=b.getInt(88);
 for(int i=0;i<6;i++){b.position(92+n*i);glCompressedTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X+i,0,fmt,b.getInt(36),b.getInt(40),0,n,b);}
 return new int[]{id,isSrgb?1:0};}
 int cubeTexture(int index)throws IOException{
 ByteBuffer b=load(folder+index+".ktx");
 int id=id(),fmt=b.getInt(28),w=b.getInt(36),levels=b.getInt(56),pos=64+b.getInt(60);
 glBindTexture(GL_TEXTURE_CUBE_MAP,id);
 glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
 glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
 glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
 glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);
 glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MAX_LEVEL,levels-1);
 for(int level=0;level<levels;level++){
 int size=b.getInt(pos);pos+=4;
 for(int face=0;face<6;face++){
 b.position(pos);
 glCompressedTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X+face,level,fmt,Math.max(1,w>>level),Math.max(1,w>>level),0,size,b);
 pos+=size+(4-size%4)%4;}}
 return id;}
 Desert(ViewXR v)throws IOException{
 app=v;String scene=v.scene;folder="geo/"+scene+"/";night=v.night;jaguar=scene.equals("Jaguar");
 String exts=glGetString(GL_EXTENSIONS);
 if(exts!=null&&exts.contains("GL_EXT_texture_filter_anisotropic")){float[] ma=new float[1];glGetFloatv(0x84FF,ma,0);maxAniso=Math.min(16f,Math.max(1f,ma[0]));}
 initWater(scene);
 glActiveTexture(GL_TEXTURE1);texture(-1,false,0);glActiveTexture(GL_TEXTURE0);
 glUniform1i(glGetUniformLocation(v.prog,"cloud"),1);
 glUniform1i(glGetUniformLocation(v.prog,"dynamicSky"),jaguar&&!night?1:0);
 program=glCreateProgram();
 glAttachShader(program,v.shader(GL_VERTEX_SHADER,
  "#version 300 es\n"
  +"layout(location=0) in vec3 p;layout(location=1) in vec3 vn;layout(location=2) in vec2 t;"
  +"uniform vec4 q,f;uniform vec3 eye;uniform float time;uniform int mode;uniform bool space;"
  +"out vec2 uv;out vec3 world,norm;"
  +"void main(){"
  +"vec3 a=p;"
  +"if(mode==1||mode==10){float wind=sin(dot(a.xz,vec2(.42,.23))+time*1.65)+.35*sin(a.z*1.8+time*3.1);a.x+=wind*.018*smoothstep(-1.1,1.7,a.y);}"
  +"world=a;"
  +"norm=(mode==2&&space)?normalize(p-vec3(-520.,950.,-3400.)):vn;"
  +"vec3 r=(mode==2&&!space)?a:a-eye;"
  +"r+=2.*cross(q.xyz,cross(q.xyz,r)-q.w*r);"
  +"float w=-r.z;"
  +"float z=(mode==2&&!space)?w*.99998:(mode==2&&space)?min(w*1.000005-.16,w*.9999):w*1.000005-.16;"
  +"gl_Position=vec4((2.*r.xy-(f.yw+f.xz)*w)/(f.yw-f.xz),z,w);"
  +"uv=vec2(t.x,1.-t.y);}"));
 glAttachShader(program,v.shader(GL_FRAGMENT_SHADER,
  "#version 300 es\nprecision highp float;precision highp int;"
  +"in vec2 uv;in vec3 world,norm;"
  +"uniform highp sampler2D tex,cloudShadow,lightTex,normalTex,glintTex;"
  +"uniform highp samplerCube envMap,glintCube;"
  +"uniform vec3 eye,sunDirection;uniform float time,specStrength;uniform int mode;"
  +"uniform vec4 cloudUV;uniform vec3 ambientShadow;uniform bool shadowed;"
  +"uniform bool night,jaguar,cinema,space,wolf,hasGlint,lunar,srgb,hasNight,hasLight,lightSrgb,msaa,envLinear;"
  +"out vec4 color;"
  +"uniform float sceneGain;"
  +"vec3 aces(vec3 x){x*=sceneGain;return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.);}"
  +SourceMaterials.GLSL
  +"vec3 toLin(vec3 c,bool isSrgb){return isSrgb?c:pow(max(c,vec3(0.)),vec3(2.2));}"
  +"vec3 perturb(vec3 N,vec2 puv,vec3 tn){"
  +"vec3 q0=dFdx(world),q1=dFdy(world);vec2 s0=dFdx(puv),s1=dFdy(puv);"
  +"vec3 S=q0*s1.t-q1*s0.t;vec3 T=-q0*s1.s+q1*s0.s;"
  +"if(dot(S,S)<1e-12||dot(T,T)<1e-12)return N;"
  +"return normalize(mat3(normalize(S),normalize(T),N)*tn);}"
  +"void main(){"
  +"gl_FragDepth=(mode==2&&!space)?.999999:clamp(log2(1.+1./gl_FragCoord.w)/15.,0.,1.);"
  +"vec4 a=texture(tex,uv,(mode==7||mode==10||mode==1||mode==6)?-.35:0.);"
  +"vec3 c=exposure>0.?decodeADR(a.rgb):toLin(a.rgb,srgb);"
  +"if(mode==9){"
  +" float h=normalize(world-eye).y;float cover=(1.-smoothstep(.004,.043,h))*smoothstep(-.004,.007,h);"
  +" color=vec4(pow(aces(c*1.12),vec3(.4545)),cover);return;"
  +"}"
  +"if(mode==7||mode==10){"
  +" float width=clamp(fwidth(a.a),.16,.45);if(a.a<.005)discard;if(night&&!hasNight)c*=vec3(.14,.19,.28);"
  +" c=min(c/max(.055,a.a),vec3(1.));"
  +" float coverage=mix(a.a,smoothstep(.46-width,.46+width,a.a),.83);color=vec4(pow(aces(c*1.12),vec3(.4545)),coverage);return;"
  +"}"
  +"if(mode==2){"
  +" if(space){"
  +"  vec3 N=normalize(norm);"
  +"  float ndl=dot(N,sunDirection);"
  +"  float lit=smoothstep(-.18,.24,ndl)*(.12+.98*max(0.,ndl))+.01;"
  +"  vec3 V=normalize(eye-world);"
  +"  float rim=pow(1.-max(0.,dot(N,V)),3.2)*smoothstep(-.05,.35,ndl);"
  +"  c=c*lit+vec3(.18,.14,.10)*rim*.45;"
  +"  color=vec4(pow(aces(c*1.12),vec3(.4545)),1.);return;"
  +" }"
  +" if(a.a<.01)discard;"
  +" float sa=smoothstep(.02,.96,a.a);"
  +" if(a.a<.98)c=min(c/max(a.a,.08),vec3(2.0));"
  +" if(night&&!hasNight)c*=vec3(.14,.19,.28);"
  +" color=vec4(pow(aces(c*1.12),vec3(.4545)),sa);return;"
  +"}"
  +"if(mode==3){"
  +" if(night)discard;"
  +" float alpha=a.a*.42;"
  +" if(alpha<.003)discard;"
  +" color=vec4(pow(aces(c*1.25),vec3(.4545)),alpha);return;"
  +"}"
  +"if(mode==4){"
  +" if(!night)discard;"
  +" if(a.a<.01)discard;"
  +" color=vec4(pow(aces(c*1.15),vec3(.4545)),a.a);return;"
  +"}"
  +"if(shadowed){"
  +" vec2 pos=world.xz*cloudUV.xy+time*cloudUV.zw;"
  +" float sun=texture(cloudShadow,pos).r;"
  +" c*=mix(clamp(ambientShadow,0.,1.),vec3(1.),sun);"
  +"}"
  +"vec3 N=normalize(norm);"
  +"vec3 V=normalize(eye-world);"
  +"if(dot(N,V)<0.)N=-N;"
  +"float ndv=max(0.,dot(N,V));"
  +"vec3 keyDir=space?sunDirection:normalize(vec3(-.58,.48,-.65));"
  +"if(mode==0&&!cinema&&exposure==0.){"
  +" if(space&&hasLight){"
  +"  vec3 tn=texture(normalTex,uv).rgb*2.-1.;tn.z=max(tn.z,.3);"
  +"  N=perturb(N,uv,tn);if(dot(N,V)<0.)N=-N;ndv=max(0.,dot(N,V));"
  +"  float jl=dot(toLin(texture(lightTex,uv).rgb,lightSrgb),vec3(.333));"
  +"  c*= .80+.42*jl;"
  +" }"
  +" float ndl=max(0.,dot(N,keyDir));"
  +" c*=mix(.94,1.08,ndl);"
  +" if(!lunar){"
  +"  float fresnel=pow(1.-ndv,4.2);"
  +"  vec3 R=reflect(-V,N);R.y=max(.03,R.y);"
  +"  vec3 envCol=textureLod(envMap,R,0.).rgb;"
  +"  if(!envLinear)envCol=pow(max(envCol,vec3(0.)),vec3(2.2));"
  +"  c+=envCol*fresnel*specStrength*(night?.18:.24);"
  +" }"
  +" if(wolf){"
  +"  if(hasGlint){"
  +"   float fade=1.-smoothstep(3.,4.,length(eye-world));"
  +"   if(fade>.001){"
  +"    vec2 guv=uv*14.;"
  +"    vec4 g=texture(glintTex,guv);"
  +"    vec3 gN=perturb(N,guv,normalize(g.rgb*2.-1.));"
  +"    vec3 mN=normalize(mix(N,gN,.9));"
  +"    float weight=clamp(g.a*5.,0.,1.);"
  +"    vec3 cube=textureLod(glintCube,reflect(-V,mN),g.a*8.).rgb;"
  +"    float spec=pow(max(0.,dot(mN,normalize(V+keyDir))),96.);"
  +"    c+=(cube*1.2+vec3(1.,.98,.94)*spec)*weight*fade*(night?.18:.55);"
  +"   }"
  +"  }"
  +" }"
  +"}"
  +"if(night&&!hasNight&&!cinema){"
  +" float lum=dot(c,vec3(.24,.66,.10));"
  +" float rim=pow(1.-ndv,3.0)*max(0.,N.y+.3);"
  +" c=mix(vec3(lum),c,.5)*vec3(.14,.22,.38)+vec3(.018,.032,.062)*rim;"
  +"}"
  +"if(cinema){"
  +" float atten=exp(-.0055*dot(world.xz,world.xz));"
  +" c=c*(night?.14:.34)*atten+vec3(.0006,.001,.0018);"
  +"}"
  +"float alpha=1.;"
  +"if(mode==1||mode==6){"
  +" c=min(c/max(.15,a.a),vec3(1.));if(msaa){alpha=clamp((a.a-.42)/max(fwidth(a.a),.12)+.5,0.,1.);if(alpha<.05)discard;}"
  +" else{if(a.a<.46)discard;}"
  +"}"
  +"c=pow(aces(c*1.12),vec3(.4545));"
  +"color=vec4(c,alpha);}"));
 glLinkProgram(program);int[] ids=new int[2];glGetProgramiv(program,GL_LINK_STATUS,ids,0);if(ids[0]==0)throw new IOException(glGetProgramInfoLog(program));
 if(jaguar){wolfCloud=id();glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,wolfCloud);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);glTexImage2D(GL_TEXTURE_2D,0,GL_R8,1024,1024,0,GL_RED,GL_UNSIGNED_BYTE,load("desert/shadow"));glGenerateMipmap(GL_TEXTURE_2D);glActiveTexture(GL_TEXTURE0);}
 glUseProgram(program);
 glUniform1f(glGetUniformLocation(program,"sceneGain"),app.sceneGain);
 glUniform1i(glGetUniformLocation(program,"cloudShadow"),2);
 glUniform1i(glGetUniformLocation(program,"envMap"),4);
 glUniform1i(glGetUniformLocation(program,"lightTex"),5);
 glUniform1i(glGetUniformLocation(program,"normalTex"),6);
 glUniform1i(glGetUniformLocation(program,"envLinear"),v.linearSky?1:0);
 glUniform1i(glGetUniformLocation(program,"night"),night?1:0);
 glUniform1i(glGetUniformLocation(program,"jaguar"),jaguar?1:0);
 glUniform1i(glGetUniformLocation(program,"cinema"),scene.equals("Starfish")?1:0);
 glUniform1i(glGetUniformLocation(program,"space"),scene.equals("Jellyfish")?1:0);
 glUniform3fv(glGetUniformLocation(program,"sunDirection"),1,v.solar,0);
 glUniform1i(glGetUniformLocation(program,"wolf"),scene.equals("Wolf")?1:0);
 glUniform1i(glGetUniformLocation(program,"glintTex"),3);
 glUniform1i(glGetUniformLocation(program,"glintCube"),7);
 glUniform1i(glGetUniformLocation(program,"lunar"),scene.equals("Moose")?1:0);
 float spec=(scene.equals("Ibis")||scene.equals("Yak")||scene.equals("Wolf"))?.45f:scene.equals("Beluga")?.35f:.22f;
 glUniform1f(glGetUniformLocation(program,"specStrength"),spec);
 glUseProgram(app.prog);
 glGenRenderbuffers(1,ids,0);depth=ids[0];glBindRenderbuffer(GL_RENDERBUFFER,depth);
 java.util.Set<String> nightColors=new java.util.HashSet<>();
 if(night)try(Scanner colors=new Scanner(app.getAssets().open("geo/night-colors.txt"))){
 while(colors.hasNext())nightColors.add(colors.next());}
 if(scene.equals("Wolf")){
 // Material_1..13: Texture_4 cloud shadows, Texture_5 glint normal/roughness
 // sampled with a point sampler, Texture_6 glint cubemap. UV tiling x14 and
 // MixVN 0.9 come from the compiled materials; the original 3.75-4m fade is
 // widened to 3-4m so the cutoff stays invisible at our glint intensity.
 glintTex=texture(5,false,0)[0];
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
 wolfCloud=texture(4,false,0)[0];
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_MIRRORED_REPEAT);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_MIRRORED_REPEAT);
 glintCube=cubeTexture(6);}
 Map<Integer,int[]> textureCache=new HashMap<>();
 int adrCount=0,shadowCount=0;
 try(Scanner scanner=new Scanner(app.getAssets().open(folder+"parts.txt"))){
 while(scanner.hasNextInt()){
 int k=scanner.nextInt(),nk=scanner.nextInt(),mode=SurfaceData.mode(scene+"/"+k,scanner.nextInt());
 // Mesh_74 is a local-space moon quad, not a ground decal.
 if(scene.equals("Yak")&&mode==4&&k==44)continue;
 float[] adr=night?SourceMaterials.lookup(scene+"/"+k+"/"+nk):null;
 if(adr!=null)adrCount++;
 boolean hasNight=night&&nk!=k&&(adr!=null||mode==2||nightColors.contains(scene+"/"+nk));
 float[] shadow=night?null:SurfaceData.cloud(scene+"/"+k);
 if(shadow!=null){shadowCount++;if(wolfCloud<0){
 wolfCloud=texture((int)shadow[0],false,0)[0];
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_MIRRORED_REPEAT);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_MIRRORED_REPEAT);}}
 boolean dome=mode==2&&textureCache.containsKey(k);
 boolean edge=mode==7&&textureCache.containsKey(k);
 int[] dt=textureCache.get(k);
 if(dt==null){dt=texture(hasNight?nk:k,hasNight,mode);textureCache.put(k,dt);}
 int[] lt=null,ltN=null;
 int[] lighting=scene.equals("Jellyfish")?SourceMaterials.jupiter(k):null;
 if(lighting!=null){lt=texture(lighting[0],false,mode);ltN=texture(lighting[1],false,mode);}
 ByteBuffer data=load((jaguar?"desert/":folder)+k+(dome?".dome":mode==9?".horizon":edge?".edge":""));
 while(data.hasRemaining()){
 Part p=new Part();p.adr=adr;p.shadow=shadow;p.texture=dt[0];p.srgb=dt[1]!=0;p.hasNight=hasNight;p.mode=mode;
 // L2/L3 materials (k=29) ship with specular disabled and no glint maps.
 p.glint=scene.equals("Wolf")&&mode==0&&k!=29;
 if(lt!=null){p.lightTex=lt[0];p.lightSrgb=lt[1]!=0;p.normalTex=ltN[0];p.hasLight=true;}
 int n=data.getInt();p.count=data.getInt();
 if(mode==7||mode==10){
 double sx=0,sz=0;
 for(int vtx=0;vtx<n;vtx++){int at=data.position()+vtx*12;sx+=data.getFloat(at);sz+=data.getFloat(at+8);}
 p.range=(float)(Math.hypot(sx,sz)/n);
 }glGenVertexArrays(1,ids,0);p.vao=ids[0];glBindVertexArray(p.vao);
 glGenBuffers(2,ids,0);glBindBuffer(GL_ARRAY_BUFFER,ids[0]);glBufferData(GL_ARRAY_BUFFER,n*32,data,GL_STATIC_DRAW);data.position(data.position()+n*32);
 glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,false,12,0);
 glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,false,12,n*12);
 glEnableVertexAttribArray(2);glVertexAttribPointer(2,2,GL_FLOAT,false,8,n*24);
 glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ids[1]);glBufferData(GL_ELEMENT_ARRAY_BUFFER,p.count*2,data,GL_STATIC_DRAW);data.position(data.position()+p.count*2);parts.add(p);
 }}}
 glBindVertexArray(0);
 int[] order={1,2,0,4,5,1,2,3,1,0,3};
 // Draw alpha-blended tree fringes from far to near after the solid trunks.
 parts.sort((a,b)->order[a.mode]==3&&order[b.mode]==3?Float.compare(b.range,a.range):Integer.compare(order[a.mode],order[b.mode]));
 android.util.Log.i("Horizon",scene+" night="+night+" adr="+adrCount+" parts "+parts.size()+" shadows="+shadowCount+" water="+(waterIds[0]!=0)+" aniso="+maxAniso+" err "+glGetError());
 }
 int rw,rh;boolean rMsaa;
 void sky(int w,int h,boolean msaa){
 if(rw!=w||rh!=h||rMsaa!=msaa){
 rw=w;rh=h;rMsaa=msaa;
 glBindRenderbuffer(GL_RENDERBUFFER,depth);
 if(!msaa||!app.msaaDepth(4,w,h))glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,w,h);}
 if(!app.leftEye)frameTime=(System.nanoTime()-start)*1e-9f;
 if(waterIds[0]!=0){
 glActiveTexture(GL_TEXTURE15);glBindTexture(GL_TEXTURE_CUBE_MAP,reflection);
 glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,waterIds[0]);
 glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,waterIds[1]);
 glActiveTexture(GL_TEXTURE5);glBindTexture(GL_TEXTURE_2D,waterIds[2]);}
 glUseProgram(app.prog);glBindVertexArray(0);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depth);glDisable(GL_DEPTH_TEST);glClear(GL_DEPTH_BUFFER_BIT);glUniform1f(glGetUniformLocation(app.prog,"time"),frameTime);}
 void draw(float x,float y,float z,float qw,float l,float r,float d,float u,float px,float py,float pz){
 glEnable(GL_DEPTH_TEST);glColorMask(true,true,true,false);glUseProgram(program);
 if(wolfCloud>=0){glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,wolfCloud);}
 if(glintTex>=0){glActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,glintTex);}
 if(glintCube>=0){glActiveTexture(GL_TEXTURE7);glBindTexture(GL_TEXTURE_CUBE_MAP,glintCube);}
 glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_CUBE_MAP,app.envTex);glActiveTexture(GL_TEXTURE0);
 glUniform4f(glGetUniformLocation(program,"q"),x,y,z,qw);
 glUniform3f(glGetUniformLocation(program,"eye"),px,py+(app.cinema?0f:1.55f),pz);
 glUniform4f(glGetUniformLocation(program,"f"),(float)Math.tan(l),(float)Math.tan(r),(float)Math.tan(d),(float)Math.tan(u));
 glUniform1f(glGetUniformLocation(program,"time"),frameTime);
 glUniform1i(glGetUniformLocation(program,"msaa"),app.msaaOn?1:0);
 int uShadow=glGetUniformLocation(program,"shadowed"),uCloud=glGetUniformLocation(program,"cloudUV"),uAmbient=glGetUniformLocation(program,"ambientShadow");
 int uGain=glGetUniformLocation(program,"gain"),uBias=glGetUniformLocation(program,"bias"),uExposure=glGetUniformLocation(program,"exposure");
 int uMode=glGetUniformLocation(program,"mode"),uSrgb=glGetUniformLocation(program,"srgb"),uHasNight=glGetUniformLocation(program,"hasNight"),uHasLight=glGetUniformLocation(program,"hasLight"),uLightSrgb=glGetUniformLocation(program,"lightSrgb"),uHasGlint=glGetUniformLocation(program,"hasGlint");
 int last=-1,lastMode=-1;boolean isSpace=app.scene.equals("Jellyfish");
 for(Part p:parts){
 if((p.mode==3&&night)||(p.mode==4&&!night))continue;
 if(lastMode!=p.mode){
 lastMode=p.mode;
 glUniform1i(uMode,p.mode);
 if(p.mode==7||p.mode==9||p.mode==10){
 glDisable(GL_CULL_FACE);glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);glDepthMask(false);glEnable(GL_BLEND);
 glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
 }else if(p.mode==2){
 glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);glDepthMask(false);glEnable(GL_BLEND);glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
 if(isSpace)glEnable(GL_CULL_FACE);else glDisable(GL_CULL_FACE);
 }else if(p.mode==3){
 glDisable(GL_CULL_FACE);glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);glDepthMask(false);glEnable(GL_BLEND);glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE,GL_ZERO,GL_ONE);
 }else if(p.mode==4){
 glDisable(GL_CULL_FACE);glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);glDepthMask(false);glEnable(GL_BLEND);glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
 }else if(p.mode==1||p.mode==6){
 glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glDepthMask(true);if(app.msaaOn)glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);else glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
 }else{
 glDisable(GL_CULL_FACE);glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);glDisable(GL_BLEND);glDepthMask(true);
 }}
 if(last!=p.texture){
 last=p.texture;
 glActiveTexture(GL_TEXTURE5);glBindTexture(GL_TEXTURE_2D,p.hasLight?p.lightTex:p.texture);
 glActiveTexture(GL_TEXTURE6);glBindTexture(GL_TEXTURE_2D,p.hasLight?p.normalTex:p.texture);
 glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,last);
 glUniform1i(uShadow,p.shadow!=null?1:0);
 if(p.shadow!=null){glUniform4fv(uCloud,1,p.shadow,1);glUniform3fv(uAmbient,1,p.shadow,5);}
 glUniform1f(uExposure,p.adr==null?0f:p.adr[6]);
 if(p.adr!=null){glUniform3fv(uGain,1,p.adr,0);glUniform3fv(uBias,1,p.adr,3);}
 glUniform1i(uHasNight,p.hasNight?1:0);
 glUniform1i(uHasLight,p.hasLight?1:0);
 glUniform1i(uLightSrgb,p.lightSrgb?1:0);
 glUniform1i(uSrgb,p.srgb?1:0);
 }
 glUniform1i(uHasGlint,p.glint?1:0);
 glBindVertexArray(p.vao);glDrawElements(GL_TRIANGLES,p.count,GL_UNSIGNED_SHORT,0);}
 glDisable(GL_CULL_FACE);glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);glDisable(GL_BLEND);glDepthMask(true);glColorMask(true,true,true,true);
 }
}
