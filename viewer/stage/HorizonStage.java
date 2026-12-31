package local.pico.horizon;

import androidx.activity.ComponentActivity;
import android.util.Log;
import android.view.Surface;
import android.view.ViewGroup;
import com.pico.spatial.core.container.*;
import com.pico.spatial.core.ecs.Entity;
import com.pico.spatial.core.ecs.TransformComponent;
import com.pico.spatial.core.ecs.VideoComponent;
import com.pico.spatial.core.ecs.resource.*;
import com.pico.spatial.core.ecs.video.VideoDimensionMode;
import com.pico.spatial.core.math.Vector3;
import com.pico.spatial.core.math.Vector2;
import com.pico.spatial.core.ecs.BoundingBox;
import java.util.ArrayList;
import com.pico.spatial.core.math.Quat;
import com.pico.spatial.tracking.hmd.*;
import com.pico.spatial.tracking.eye.*;

public final class HorizonStage extends ComponentActivity {
 private static final int TILE=3840;
 private static final int WIDTH=TILE+TILE/2+TILE/3;
 // Keep compositor filtering inside each face, including at stereo and atlas seams.
 private static final int GUARD=6;
 private static final float EYE_HEIGHT=1.55f;
 private static final float RADIUS=60f;
 // Signed XYZ axes: right, up and forward. Each column spans one eye's height.
 private static final int[][] FACES={{3,2,1},{-3,2,-1},
   {1,3,2},{1,-3,-2},{1,2,-3},{-1,2,3}};
 private MeshResource panorama() throws Exception {
  MeshResource reference=MeshResource.createSphere(new SphereOption(1f).setTopology(PrimitiveSphereTopology.LATLON));
  float[] xyz=reference.getPositions(),uv=reference.getUv0();
  int top=0;
  for(int i=1;i<xyz.length/3;i++)if(xyz[3*i+1]>xyz[3*top+1])top=i;
  boolean invert=uv[2*top+1]>.5f;
  Log.i("HorizonStage","north V="+uv[2*top+1]);
  reference.close();
  ArrayList<Vector3> vertices=new ArrayList<>();
  ArrayList<Vector2> coords=new ArrayList<>();
  ArrayList<Integer> indices=new ArrayList<>();
  float radius=RADIUS;
  for(int face=0;face<FACES.length;face++){
   int[] f=FACES[face];
   int span=face==4?TILE:face<2?TILE/2:TILE/3;
   int left=face==4?0:face<2?TILE:TILE+TILE/2;
   int tileY=face==4?0:(face<2?face:face==5?2:face-2)*span;
   int base=vertices.size();
   for(int i=0;i<4;i++){
    int x=i%2,y=i/2;
    float[] p=new float[3],local={2*x-1,1-2*y,1};
    for(int a=0;a<3;a++)p[Math.abs(f[a])-1]=Math.signum(f[a])*local[a]*radius;
    vertices.add(new Vector3(p[0],p[1],p[2]));
    int visible=span-2*GUARD-1;
    float u=(left+GUARD+.5f+x*visible)/WIDTH;
    float v=(tileY+GUARD+.5f+y*visible)/TILE;
    coords.add(new Vector2(u,invert?1-v:v));
   }
   for(int i:new int[]{0,2,1,1,2,3})indices.add(base+i);
  }
  return MeshResource.createWithMeshModel(new MeshModel(vertices,indices,null,null,coords),
   new BoundingBox(new Vector3(0,0,0),new Vector3(radius,radius,radius)),"HorizonCube");
 }
 static {System.loadLibrary("horizon_stage");}
 private native int render(Surface surface,android.content.res.AssetManager assets,int face,int guard,float ipd,String scene,boolean night,String root);
 private StagePanel panel;
 private WristButtons wrists;
 private SpatialContainerStateObservable stageState;
 private final SpatialContainerStateObserver focusObserver=(owner,event)->{
  if(event==SpatialContainerStateEvent.ON_FOCUSED)startTracking();
 };
 private String selected;
 private volatile boolean switching;
 private float eyeHeight=EYE_HEIGHT;
 private int immersion=-1;
 private final SpatialImmersionListener dial=(id,value)->runOnUiThread(()->{
  if(this.closed)return;
  immersion=value;
  if(panel!=null)panel.level(value);
 });
 private final HMDTrackingProvider tracking=new HMDTrackingProvider();
 private static final String EYE_PERMISSION="com.picovr.permission.EYE_TRACKING";
 private static final String HAND_PERMISSION="com.picovr.permission.HAND_TRACKING";
 private final EyeTrackingProvider eyes=new EyeTrackingProvider();
 private volatile boolean eyeActive;
 private boolean requestedTracking,headActive;
 private long lastEyeStamp,eyeUpdated;
 private final float[] camera={0,EYE_HEIGHT,0,1,0,0,0,0,-1,0,0,0,RADIUS,0,0,0};
 private volatile boolean recenter=true;
 private Vector3 previous,candidate;
 private long stableSince;
 private Vector3 center;
 private Vector3 origin;
 private Entity sphere;
 private SurfaceRenderTexture texture;
 private Surface surface;
 private Thread worker;
 private final Object lifecycle=new Object();
 private volatile boolean running;
 private volatile boolean closed;
 private boolean captured;
 private android.media.MediaPlayer audio;

 private static float distance2(Vector3 a,Vector3 b){
  float dx=a.getX()-b.getX(),dy=a.getY()-b.getY(),dz=a.getZ()-b.getZ();
  return dx*dx+dy*dy+dz*dz;
 }
 // Keep the uploaded scene through a brief display-off/on transition. No
 // frames are acquired or rendered while the Activity is stopped.
 private boolean awaitActive(){
  synchronized(lifecycle){
   long deadline=android.os.SystemClock.elapsedRealtime()+6000;
   while(!running&&!closed&&!switching){
    long remaining=deadline-android.os.SystemClock.elapsedRealtime();
    if(remaining<=0)return false;
    try{lifecycle.wait(remaining);}
    catch(InterruptedException e){Thread.currentThread().interrupt();return false;}
   }
   return running&&!closed&&!switching;
  }
 }
 private float[] pose(){
  if(!running||switching)return null;
  camera[13]=camera[14]=camera[15]=0;
  HMDTrackingData sample=tracking.getLatestData();
  if(sample==null)return camera;
  HMDPose pose=sample.getHmdPose();
  Vector3 p=pose.getPosition();
  long now=android.os.SystemClock.elapsedRealtime();
  // Stage may report a temporary floor origin during wake or relocalization.
  if(recenter||previous==null||distance2(p,previous)>.0625f){
   recenter=false;
   origin=null;candidate=null;
  }
  previous=new Vector3(p.getX(),p.getY(),p.getZ());
  if(origin==null){
   if(candidate==null||distance2(p,candidate)>.0016f){candidate=previous;stableSince=now;}
   if(now-stableSince>=650){
    origin=previous;
    Log.i("HorizonStage","stable origin, scene height="+eyeHeight);
   }
  }
  Vector3 base=origin==null?p:origin;
  camera[0]=p.getX()-base.getX();
  camera[1]=eyeHeight+(p.getY()-base.getY());
  camera[2]=p.getZ()-base.getZ();
  Quat q=pose.getRotation();
  float x=q.getX(),y=q.getY(),z=q.getZ(),w=q.getW();
  camera[3]=1-2*(y*y+z*z);
  camera[4]=2*(x*y+w*z);
  camera[5]=2*(x*z-w*y);
  camera[6]=-2*(x*z+w*y);
  camera[7]=2*(w*x-y*z);
  camera[8]=2*(x*x+y*y)-1;
  camera[9]=p.getX()-center.getX();
  camera[10]=p.getY()-center.getY();
  camera[11]=p.getZ()-center.getZ();
  EyeTrackingData gaze=eyeActive?eyes.getLatestData():null;
  if(gaze!=null){
   if(gaze.getTimestamp()!=lastEyeStamp){lastEyeStamp=gaze.getTimestamp();eyeUpdated=now;}
   if(now-eyeUpdated<55){
    Quat g=gaze.getEyePose().getRotation();
    float a=g.getX(),b=g.getY(),c=g.getZ(),d=g.getW();
    float gx=-2*(a*c+d*b),gy=2*(d*a-b*c),gz=2*(a*a+b*b)-1;
    if(gx*camera[6]+gy*camera[7]+gz*camera[8]>.65f){
     camera[13]=gx;camera[14]=gy;camera[15]=gz;
    }
   }
  }
  return camera;
 }
 private void firstFrame(){
  Thread source=Thread.currentThread();
  runOnUiThread(()->{
   if(!running||switching||worker!=source)return;
   String path=selected;
   Log.i("HorizonStage","ready "+path);
   getSharedPreferences("display",0).edit().putString("scene",path).apply();
   startAudio(path);
   captured=true;
   if(!getIntent().getBooleanExtra("capture",false)){requestTracking();return;}
   String file=path.substring(5,path.length()-4).replace('/','-')+".png";
   // Capture both eyes from one presented atlas, before the system overlays.
   android.graphics.Bitmap image=android.graphics.Bitmap.createBitmap(1280,2560,android.graphics.Bitmap.Config.ARGB_8888);
   android.view.PixelCopy.request(surface,new android.graphics.Rect(0,0,TILE,TILE*2),image,status->{
    if(status!=0){Log.w("HorizonStage","capture="+status);return;}
    new Thread(()->{
     try(java.io.FileOutputStream stream=new java.io.FileOutputStream(new java.io.File(getExternalFilesDir(null),file))){
      image.compress(android.graphics.Bitmap.CompressFormat.PNG,100,stream);
      Log.i("HorizonStage","capture ready "+file);
     }catch(java.io.IOException e){Log.e("HorizonStage","capture",e);}
    }).start();
   },new android.os.Handler(getMainLooper()));
  });
 }
 @Override public void onCreate(android.os.Bundle saved){
  super.onCreate(saved);
  getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(0));
  SpatialContainerManager.INSTANCE.registerStageImmersionListener(dial);
  SpatialView view=new SpatialView(this);
  setContentView(view);
  for(ViewGroup g=view;g!=null;g=g.getParent() instanceof ViewGroup?(ViewGroup)g.getParent():null){
   g.setClipChildren(false);g.setClipToPadding(false);g.setClipToOutline(false);g.setClipBounds(null);
  }
  view.postDelayed(()->{
   if(closed||isFinishing())return;
   try{
    Stage stage=ContextExtKt.requireStage(this);
    stageState=stage.getStateObservable();
    stageState.addObserver(focusObserver);
    MeshResource mesh=panorama();
    VideoMaterial material=VideoMaterial.create(BlendingMode.OPAQUE);
    material.setDimensionMode(VideoDimensionMode.TOP_AND_DOWN);
    material.setCullingMode(MaterialCullingMode.NONE);
    texture=new SurfaceRenderTexture(WIDTH,TILE*2,3,0L);
    texture.toGlobal();
    material.bindSurfaceRenderTexture(texture);
    surface=texture.acquireSurface();
    if(surface==null||!surface.isValid())throw new IllegalStateException("No Stage surface");
    sphere=new Entity();
    sphere.getComponents().set(VideoComponent.class,new VideoComponent(mesh,material));
    TransformComponent transform=sphere.getComponents().get(TransformComponent.class);
    TransformComponent.class.getMethod("setPosition",Vector3.class).invoke(transform,new Vector3(0,EYE_HEIGHT,0));
    view.addEntity(sphere);
    center=sphere.getGlobalPosition$spatialsdk_core_core();
    Log.i("HorizonStage","stage="+stage.getProperties().getStyle()+" mode="+material.getDimensionMode()+" center="+center+" triangles="+mesh.getTriangleCount());
    panel=new StagePanel(this,this::select);
    if(immersion>=0)panel.level(immersion);
    try{
     wrists=new WristButtons(this,view,tracking,eyes,panel::toggle);
     startTracking();
    }catch(Exception failure){Log.w("HorizonStage","wrist controls",failure);}
    String fallback=Downloads.ready(this,"Beluga")?"maps/Beluga/Sky.ktx":"maps/Wolf/Sky.ktx";
    String path=getIntent().getStringExtra("path");
    if(path==null)path=getSharedPreferences("display",0).getString("scene",fallback);
    select(valid(path)?path:fallback);
    if(!getIntent().hasExtra("path")){
     requestTracking();
     panel.show(getIntent().getBooleanExtra("apps",false));
    }
   }catch(Exception ex){Log.e("HorizonStage","setup",ex);}
  },800);
 }
 private boolean valid(String path){
  if(path==null)return false;
  for(String key:Home.names){
   String prefix="maps/"+key+"/";
   if(!path.equals(prefix+("Starfish".equals(key)?"Day":"Sky")+".ktx")&&
      !(!"Jellyfish".equals(key)&&path.equals(prefix+"Night.ktx")))continue;
   return Downloads.ready(this,key);
  }
  return false;
 }
 private void select(String path){
  if(closed||!valid(path))return;
  panel.hide();
  if(path.equals(selected)&&worker!=null)return;
  selected=path;
  releaseAudio();
  synchronized(lifecycle){
   switching=worker!=null;
   lifecycle.notifyAll();
  }
  startRenderer();
 }
 private void releaseAudio(){
  if(audio!=null){audio.release();audio=null;}
 }
 private void startAudio(String path){
  releaseAudio();
  String key=path.split("/")[1];
  try{
   String[] tracks=getAssets().list("audio");
   if(tracks==null)return;
   java.util.List<String> available=java.util.Arrays.asList(tracks);
   String file=key+(path.endsWith("/Night.ktx")?"Night":"")+".m4a";
   if(!available.contains(file))file=key+".m4a";
   if(!available.contains(file))return;
   try(android.content.res.AssetFileDescriptor fd=getAssets().openFd("audio/"+file)){
    audio=new android.media.MediaPlayer();
    audio.setDataSource(fd.getFileDescriptor(),fd.getStartOffset(),fd.getLength());
    audio.setLooping(true);audio.setVolume(.35f,.35f);audio.prepare();audio.start();
   }
  }catch(java.io.IOException|RuntimeException error){Log.w("HorizonStage","audio",error);releaseAudio();}
 }
 @Override protected void onNewIntent(android.content.Intent intent){
  super.onNewIntent(intent);setIntent(intent);
  if(panel==null)return;
  String path=intent.getStringExtra("path");
  if(valid(path))select(path);else panel.show(intent.getBooleanExtra("apps",false));
  if(captured&&!intent.getBooleanExtra("capture",false))requestTracking();
 }
 @Override public void onBackPressed(){
  if(panel==null)super.onBackPressed();
  else if(panel.isShowing())panel.hide();
  else panel.show(false);
 }
 private void startRenderer(){
  if(!running||closed||worker!=null||surface==null||selected==null)return;
  String path=selected,key=path.split("/")[1];
  boolean night=path.endsWith("/Night.ktx");
  String root=Downloads.root(this,key).getAbsolutePath();
  eyeHeight="Starfish".equals(key)?0:EYE_HEIGHT;
  camera[1]=eyeHeight;recenter=true;captured=false;switching=false;
  float ipd=getIntent().getFloatExtra("ipd",.064f);
  worker=new Thread(()->{
   int result=render(surface,getAssets(),TILE,GUARD,ipd>=.05f&&ipd<=.08f?ipd:.064f,key,night,root);
   Log.i("HorizonStage",path+" exit="+result);
   runOnUiThread(()->{
    worker=null;
    if(closed){dispose();return;}
    if(switching||result==0){startRenderer();return;}
    releaseAudio();
    panel.show(false);
    android.widget.Toast.makeText(this,"环境加载失败，请重新选择",android.widget.Toast.LENGTH_SHORT).show();
   });
  },"HorizonRenderer");
  worker.start();
 }
 @Override public void onStart(){
  super.onStart();
  synchronized(lifecycle){recenter=true;running=true;lifecycle.notifyAll();}
  if(captured&&worker!=null&&audio!=null&&!audio.isPlaying())audio.start();
  startRenderer();
 }
 @Override public void onWindowFocusChanged(boolean focused){
  super.onWindowFocusChanged(focused);
  if(focused)startTracking();
 }
 private void requestTracking(){
  if(requestedTracking||closed||!running)return;
  requestedTracking=true;
  ArrayList<String> missing=new ArrayList<>();
  if(checkSelfPermission(EYE_PERMISSION)!=0)missing.add(EYE_PERMISSION);
  if(wrists!=null&&checkSelfPermission(HAND_PERMISSION)!=0)missing.add(HAND_PERMISSION);
  if(!missing.isEmpty())requestPermissions(missing.toArray(new String[0]),57);
 }
 @Override public void onRequestPermissionsResult(int code,String[] permissions,int[] results){
  super.onRequestPermissionsResult(code,permissions,results);
  if(code==57)startTracking();
 }
 boolean controlsFocused(){
  // When a wrist attachment holds Android focus neither Activity is focused,
  // even though PICO has returned spatial input to this Stage.
  return running&&!closed&&(hasWindowFocus()||
    (stageState!=null&&stageState.getCurrentState().isFocused())||
    (panel!=null&&panel.hasFocus()));
 }
 void startTracking(){
  if(!controlsFocused())return;
  if(!headActive){
   Log.i("HorizonStage","tracking="+tracking.start());headActive=true;recenter=true;
  }
  if(!eyeActive&&checkSelfPermission(EYE_PERMISSION)==0){
   Log.i("HorizonStage","eye tracking="+eyes.start());eyeActive=true;
  }
  if(wrists!=null&&checkSelfPermission(HAND_PERMISSION)==0)wrists.start();
 }
 @Override public void onStop(){
  running=false;if(audio!=null&&audio.isPlaying())audio.pause();
  if(wrists!=null)wrists.stop();
  if(eyeActive){eyeActive=false;eyes.stop();}
  if(headActive){headActive=false;tracking.stop();}
  super.onStop();
 }
 @Override public void onDestroy(){
  synchronized(lifecycle){closed=true;running=false;lifecycle.notifyAll();}
  SpatialContainerManager.INSTANCE.unregisterStageImmersionListener(dial);
  if(stageState!=null)stageState.removeObserver(focusObserver);
  releaseAudio();
  if(wrists!=null)wrists.close();
  if(panel!=null)panel.close();
  if(worker==null)dispose();
  super.onDestroy();
 }
 private void dispose(){
  if(sphere!=null)sphere.destroy(true);
  if(texture!=null)texture.close();
 }
}
