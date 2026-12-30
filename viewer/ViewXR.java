package local.pico.horizon;
import android.app.*;import android.opengl.*;import static android.opengl.EGL14.*;import static android.opengl.GLES30.*;import java.nio.*;import java.io.*;
public class ViewXR extends Activity implements Runnable{
 static{System.loadLibrary("openxr_loader");System.loadLibrary("horizon");}
 Crown crown;volatile boolean focusedXR,mixed,stop,paused,restart;volatile float target=1;float immersion=1;Thread loop;
 boolean hasMsaa,msaaOn,linearSky;int envTex;
 public boolean dispatchGenericMotionEvent(android.view.MotionEvent event){
 if(event.getActionMasked()==android.view.MotionEvent.ACTION_SCROLL){
 float delta=event.getAxisValue(android.view.MotionEvent.AXIS_SCROLL);
 if(delta==0)delta=event.getAxisValue(android.view.MotionEvent.AXIS_VSCROLL);
 if(delta!=0&&mixed){target=Math.max(0,Math.min(1,target+Math.signum(delta)*.04f));android.util.Log.i("Horizon","dial "+target);return true;}}
 return super.dispatchGenericMotionEvent(event);}
 int fb,prog;
 native int render();
 native boolean msaaColor(int tex,int samples);
 native boolean msaaDepth(int samples,int w,int h);
 public void onCreate(android.os.Bundle b){super.onCreate(b);crown=new Crown(this);crown.start();target=getIntent().getIntExtra("level",100)*.01f;getWindow().addFlags(128);if(android.os.Build.VERSION.SDK_INT>=33)getOnBackInvokedDispatcher().registerOnBackInvokedCallback(android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT,this::returnHome);current=new java.lang.ref.WeakReference<>(this);prepareButton();startLoop();}
 void returnHome(){
 if(isFinishing())return;
 haltLoop();startActivity(new android.content.Intent(this,Home.class));finish();}
 synchronized void startLoop(){
 if(loop!=null){if(stop)restart=true;return;}
 stop=false;restart=false;loop=new Thread(this);loop.start();}
 synchronized void haltLoop(){stop=true;restart=false;}
 static java.lang.ref.WeakReference<ViewXR> current=new java.lang.ref.WeakReference<>(null);
 byte[] wristImage;
 void prepareButton(){
 android.graphics.Bitmap image=android.graphics.Bitmap.createBitmap(480,120,android.graphics.Bitmap.Config.ARGB_8888);
 android.graphics.Canvas canvas=new android.graphics.Canvas(image);
 android.graphics.Paint paint=new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
 paint.setColor(0xffffdfac);canvas.drawRoundRect(4,4,236,116,56,56,paint);
 canvas.drawRoundRect(244,4,476,116,56,56,paint);
 paint.setTextAlign(android.graphics.Paint.Align.CENTER);paint.setTextSize(58);paint.setColor(0xff14222f);
 canvas.drawText("环境",120,80,paint);
 canvas.drawText("应用",360,80,paint);
 byte[] pixels=new byte[image.getByteCount()];image.copyPixelsToBuffer(ByteBuffer.wrap(pixels));image.recycle();wristImage=pixels;}
 void openWristWindow(boolean apps){
 runOnUiThread(()->{
 if(stop||isFinishing()||isDestroyed()||!focusedXR)return;
 android.content.Intent home=new android.content.Intent(this,Home.class);
 home.addFlags(android.content.Intent.FLAG_ACTIVITY_NEW_TASK|android.content.Intent.FLAG_ACTIVITY_MULTIPLE_TASK);
 home.putExtra("inScene",true).putExtra("apps",apps);
 startActivity(home);
 });}
 public void onNewIntent(android.content.Intent intent){
 super.onNewIntent(intent);
 android.content.Intent previous=getIntent();
 setIntent(intent);target=intent.getIntExtra("level",100)*.01f;
 if(java.util.Objects.equals(previous.getStringExtra("path"),intent.getStringExtra("path"))
    && previous.getBooleanExtra("capture",false)==intent.getBooleanExtra("capture",false))return;
 haltLoop();if(!paused&&!isFinishing())startLoop();}
 // A singleTask intent can pause and resume a still-visible XR activity.
 public void onPause(){paused=true;super.onPause();}
 public void onStop(){haltLoop();super.onStop();}
 public void onResume(){super.onResume();if(paused){paused=false;if(!isFinishing())startLoop();}}
 public void onDestroy(){if(current.get()==this)current.clear();haltLoop();crown.close();super.onDestroy();}
 public boolean onKeyUp(int keyCode,android.view.KeyEvent event){if(keyCode==android.view.KeyEvent.KEYCODE_BACK){returnHome();return true;}return super.onKeyUp(keyCode,event);}
 int shader(int type,String src){int id=glCreateShader(type);glShaderSource(id,src);glCompileShader(id);int[] ok=new int[1];glGetShaderiv(id,GL_COMPILE_STATUS,ok,0);if(ok[0]==0)throw new RuntimeException(glGetShaderInfoLog(id));return id;}
 boolean capture;
 void saveEye(ByteBuffer pixels,int width,int height){
 File file=new File(getExternalFilesDir(null),scene+"-"+width+"x"+height+".bgra");
 try(FileOutputStream out=new FileOutputStream(file)){
 while(pixels.hasRemaining())out.getChannel().write(pixels);
 android.util.Log.i("Horizon","capture "+file);
 }catch(IOException ex){android.util.Log.e("Horizon","capture failed",ex);}
 }
 public void run(){
 try{
 String path=getIntent().getStringExtra("path");
 scene=path.split("/")[1];night=path.endsWith("Night.ktx");
 capture=getIntent().getBooleanExtra("capture",false);
 audio();
 android.util.Log.i("Horizon","vulkan "+path);
 int result=render();
 android.util.Log.i("Horizon","exit "+result);
 }catch(Throwable t){android.util.Log.e("Horizon","XR error",t);}finally{
 if(ambience!=null){ambience.release();ambience=null;}
 focusedXR=false;
 synchronized(this){loop=null;if(restart&&!paused&&!isFinishing())startLoop();}}
 }
 final float[] solar=new float[4];
 // GLSL ES 3.00 requires constant sampler array indices.
 static String moonCalls(){
 StringBuilder calls=new StringBuilder();
 for(int i=0;i<7;i++)calls.append("satellite(c,ray,pixel,moon["+i+"],localFrame["+i+"],moonMap["+i+"]);");
 return calls.toString();
 }
 void loadBodies()throws IOException{
 int[] maps={1,2,8,9,10,11,12,13},ids=new int[maps.length];
 glGenTextures(ids.length,ids,0);
 try(java.util.Scanner sc=new java.util.Scanner(getAssets().open("geo/Jellyfish/moons.txt")).useLocale(java.util.Locale.US)){
 for(int i=0;i<maps.length;i++){
 int unit=7+i,target=i==0?GL_TEXTURE_2D:GL_TEXTURE_CUBE_MAP;
 if(i>0){
 String slot="["+(i-1)+"]";
 float[] row=new float[13];for(int j=0;j<row.length;j++)row[j]=sc.nextFloat();
 glUniform4fv(glGetUniformLocation(prog,"moon"+slot),1,row,0);
 glUniformMatrix3fv(glGetUniformLocation(prog,"localFrame"+slot),1,false,row,4);
 glUniform1i(glGetUniformLocation(prog,"moonMap"+slot),unit);
 }
 glActiveTexture(GL_TEXTURE0+unit);glBindTexture(target,ids[i]);
 glTexParameteri(target,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
 glTexParameteri(target,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
 glTexParameteri(target,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
 try(DataInputStream stream=new DataInputStream(getAssets().open("geo/Jellyfish/"+maps[i]+".ktx"))){
 byte[] header=new byte[64];stream.readFully(header);
 ByteBuffer b=ByteBuffer.wrap(header).order(ByteOrder.LITTLE_ENDIAN);
 int levels=b.getInt(56);stream.skipBytes(b.getInt(60));
 glTexParameteri(target,GL_TEXTURE_MAX_LEVEL,levels-1);
 for(int l=0;l<levels;l++){
 int size=Integer.reverseBytes(stream.readInt()),w=Math.max(1,b.getInt(36)>>l);
 byte[] face=new byte[size];ByteBuffer buffer=ByteBuffer.allocateDirect(size);
 for(int f=0;f<b.getInt(52);f++){
 stream.readFully(face);buffer.clear();buffer.put(face);buffer.flip();
 glCompressedTexImage2D(i==0?target:GL_TEXTURE_CUBE_MAP_POSITIVE_X+f,l,b.getInt(28),w,w,0,size,buffer);
 }
 }
 }
 }
 }
 glActiveTexture(GL_TEXTURE0);
 }
 boolean cinema;long started=System.nanoTime();android.media.MediaPlayer ambience;
 void audio(){
 String file="audio/"+scene+(night?"Night":"")+".m4a";
 try{
 String[] tracks=getAssets().list("audio");
 if(tracks==null)return;
 java.util.List<String> names=java.util.Arrays.asList(tracks);
 if(!names.contains(scene+(night?"Night":"")+".m4a")){
 if(!names.contains(scene+".m4a"))return;
 file="audio/"+scene+".m4a";}
 }catch(IOException e){android.util.Log.w("Horizon","audio list",e);return;}
 try(android.content.res.AssetFileDescriptor afd=getAssets().openFd(file)){
 ambience=new android.media.MediaPlayer();ambience.setDataSource(afd.getFileDescriptor(),afd.getStartOffset(),afd.getLength());
 ambience.setLooping(true);ambience.setVolume(.35f,.35f);ambience.prepare();ambience.start();android.util.Log.i("Horizon","ambient "+scene+" "+ambience.getDuration());
 }catch(Exception error){android.util.Log.w("Horizon","ambient",error);}
 }
 float sceneGain;String scene;boolean night;Desert desert;boolean first=true,leftEye=true;
 void draw(int id,int w,int h,float x,float y,float z,float qw,float l,float r,float down,float up,float px,float py,float pz){
 glBindFramebuffer(GL_FRAMEBUFFER,fb);
 msaaOn=hasMsaa&&msaaColor(id,4);
 if(!msaaOn)glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,id,0);
 if(leftEye){float goal=mixed?target:1;immersion+=.21f*(goal-immersion);if(Math.abs(goal-immersion)<.001f)immersion=goal;}leftEye=!leftEye;
 if(desert!=null)desert.sky(w,h,msaaOn);else glUniform1f(glGetUniformLocation(prog,"time"),(System.nanoTime()-started)*1e-9f);
 glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_CUBE_MAP,envTex);
 glUniform1f(glGetUniformLocation(prog,"opacity"),immersion);
 glUniform3f(glGetUniformLocation(prog,"origin"),px,py+(cinema?0f:1.55f),pz);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_ALWAYS);glViewport(0,0,w,h);glUniform4f(glGetUniformLocation(prog,"q"),x,y,z,qw);
 glUniform4f(glGetUniformLocation(prog,"f"),(float)Math.tan(l),(float)Math.tan(r),(float)Math.tan(down),(float)Math.tan(up));glDrawArrays(GL_TRIANGLES,0,3);glDepthFunc(GL_LESS);if(desert!=null)desert.draw(x,y,z,qw,l,r,down,up,px,py,pz);glFlush();
 if(first){android.util.Log.i("Horizon","frame GL="+glGetError()+" framebuffer="+glCheckFramebufferStatus(GL_FRAMEBUFFER)+" msaa="+msaaOn);first=false;}
 }
}
