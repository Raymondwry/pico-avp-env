package local.pico.horizon;
import android.app.*;import java.nio.*;import java.io.*;
public class ViewXR extends Activity implements Runnable{
 static{System.loadLibrary("openxr_loader");System.loadLibrary("horizon");}
 Crown crown;volatile boolean focusedXR,mixed,stop,paused,restart;volatile float target=1;Thread loop;
 public boolean dispatchGenericMotionEvent(android.view.MotionEvent event){
 if(event.getActionMasked()==android.view.MotionEvent.ACTION_SCROLL){
 float delta=event.getAxisValue(android.view.MotionEvent.AXIS_SCROLL);
 if(delta==0)delta=event.getAxisValue(android.view.MotionEvent.AXIS_VSCROLL);
 if(delta!=0&&mixed){target=Math.max(0,Math.min(1,target+Math.signum(delta)*.04f));android.util.Log.i("Horizon","dial "+target);return true;}}
 return super.dispatchGenericMotionEvent(event);}
 native int render();
 native void setPackRoot(String path);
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
 void saveEye(ByteBuffer pixels,int width,int height){
 if(!capture || scene==null || !scene.matches("[A-Za-z]+"))return;
 File dir=getExternalFilesDir(null);
 if(dir==null)return;
 File file=new File(dir,scene+"-"+width+"x"+height+".bgra");
 try(FileOutputStream stream=new FileOutputStream(file)){
 while(pixels.hasRemaining())stream.getChannel().write(pixels);
 }catch(IOException ex){android.util.Log.e("Horizon","capture failed",ex);return;}
 android.util.Log.i("Horizon","capture "+file);
 }
 boolean capture;
 public void run(){
 try{
 String path=getIntent().getStringExtra("path");
 scene=path.split("/")[1];night=path.endsWith("Night.ktx");
 setPackRoot(Downloads.root(this,scene).getAbsolutePath());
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
 android.media.MediaPlayer ambience;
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
 String scene;boolean night;
}
