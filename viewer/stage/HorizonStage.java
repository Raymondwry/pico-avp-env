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
 // Six equal base faces in columns 0..2. The last column contains
 // two alternating, transparent gaze planes in the very same video frame.
 private static final int FACE=1728, TILE=2*FACE, PATCH=1680;
 private static final float PATCH_RADIUS=12f;
 private static final int WIDTH=2*TILE;
 // Keep compositor filtering inside each face, including at stereo and atlas seams.
 private static final int GUARD=6;
 private static final float EYE_HEIGHT=1.55f;
 // Only the physical video carrier changes. face_matrix compensates for
 // each eye's offset, leaving authored world coordinates and IPD intact.
 private static final float RADIUS=18f;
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
   int span=FACE;
   int left=(face%3)*FACE;
   int tileY=(face/3)*FACE;
   float guard=GUARD+.5f;
   float[] projected={guard,span*.25f,span*.5f,span*.75f,span-guard};
   float[] atlas={guard*.75f,span*.1875f,span*.5f,span*.8125f,span-guard*.75f};
   int base=vertices.size(),length=5;
   for(int y=0;y<length;y++)for(int x=0;x<length;x++){
     float px=(projected[x]-guard)/(span-2*guard);
     float py=(projected[y]-guard)/(span-2*guard);
     float[] p=new float[3],local={2*px-1,1-2*py,1};
     for(int a=0;a<3;a++)p[Math.abs(f[a])-1]=Math.signum(f[a])*local[a]*radius;
     vertices.add(new Vector3(p[0],p[1],p[2]));
     float u=(left+atlas[x])/WIDTH,v=(tileY+atlas[y])/TILE;
     coords.add(new Vector2(u,invert?1-v:v));
    }
    for(int y=0;y<length-1;y++)for(int x=0;x<length-1;x++){
     int corner=base+y*length+x;
     for(int i:new int[]{0,length,1,1,length,length+1})indices.add(corner+i);
    }
  }
  invertV=invert;
  return MeshResource.createWithMeshModel(new MeshModel(vertices,indices,null,null,coords),
   new BoundingBox(new Vector3(0,0,0),new Vector3(radius,radius,radius)),"HorizonCube");
 }
 private boolean invertV;
 private final Entity[] planes=new Entity[2];
 private void addPlane(SpatialView view,int slot,VideoMaterial material) throws Exception {
  float r=PATCH_RADIUS*1344f/(4032-2*GUARD-1);
  ArrayList<Vector3> vertices=new ArrayList<>();
  ArrayList<Vector2> uv=new ArrayList<>();
  ArrayList<Integer> indices=new ArrayList<>();
  // Include the entire feather and let the shader control coverage.
  for(int i=0;i<4;i++){
   float x=i==0||i==3?-1:1, y=i<2?-1:1;
   vertices.add(new Vector3(x*r,y*r,-PATCH_RADIUS));
   float u=(3*FACE+24+(1+x)*PATCH*.5f)/WIDTH;
   float v=(slot*FACE+24+(1-y)*PATCH*.5f)/TILE;
   uv.add(new Vector2(u,invertV?1-v:v));
  }
  indices.add(0);indices.add(1);indices.add(2);
  indices.add(0);indices.add(2);indices.add(3);
  MeshResource mesh=MeshResource.createWithMeshModel(new MeshModel(vertices,indices,null,null,uv),
   new BoundingBox(new Vector3(0,0,-PATCH_RADIUS),new Vector3(r,r,.1f)),"Gaze"+slot);
  Entity plane=planes[slot]=new Entity();
  plane.getComponents().set(VideoComponent.class,new VideoComponent(mesh,material));
  view.addEntity(plane);
 }
 // Only reposition a transparent slot. Publish its pixels after both
 // transforms have been accepted on the Stage thread.
 private boolean placePlane(int slot,float x,float y,float z,float qx,float qy,float qz,float qw){
  Thread source=Thread.currentThread();
  java.util.concurrent.CountDownLatch done=new java.util.concurrent.CountDownLatch(1);
  boolean[] ok={false};
  runOnUiThread(()->{
   try{
    if(closed||switching||source!=worker)return;
    TransformComponent t=planes[slot].getComponents().get(TransformComponent.class);
    TransformComponent.class.getMethod("setPosition",Vector3.class).invoke(t,new Vector3(x,EYE_HEIGHT+y,z));
    TransformComponent.class.getMethod("setQuaternion",Quat.class).invoke(t,new Quat(qx,qy,qz,qw));
    ok[0]=true;
   }catch(Exception ex){Log.e("HorizonStage","gaze transform",ex);}
   finally{done.countDown();}
  });
  try{return done.await(120,java.util.concurrent.TimeUnit.MILLISECONDS)&&ok[0];}
  catch(InterruptedException ex){Thread.currentThread().interrupt();return false;}
 }
 static {System.loadLibrary("horizon_stage");}
 private native int render(Surface surface,android.content.res.AssetManager assets,int face,int guard,float ipd,String scene,boolean night,String root);
 private StagePanel panel;
 private WristButtons wrists;
 private SpatialContainerStateObservable stageState;
 private volatile boolean stageFocused=true;
 private final SpatialContainerStateObserver focusObserver=(owner,event)->{
  if(event==SpatialContainerStateEvent.ON_UNFOCUSED)stageFocused=false;
  if(event==SpatialContainerStateEvent.ON_FOCUSED){
   stageFocused=true;
   startTracking();
  }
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
 private volatile boolean detailCapture,rearCapture,diagnose,capturing;
 private boolean sweep;
 private long sweepStart;
 private volatile float probePitch=Float.NaN,probeYaw=Float.NaN;
 private float probeDrop,probeLean,probeOriginY;
 private android.media.MediaPlayer audio;

 private static float distance2(Vector3 a,Vector3 b){
  float dx=a.getX()-b.getX(),dy=a.getY()-b.getY(),dz=a.getZ()-b.getZ();
  return dx*dx+dy*dy+dz*dz;
 }
 // A system window can own focus while the Stage is still visible. Keep
 // presenting the last stereo atlas until motion or the next animation tick.
 // Poll before acquiring an image, so neither the GPU nor the UI thread waits.
 private final float[] lastView=new float[camera.length];
 private long lastFrameAt;
 private boolean lastFocused,poseAvailable;
 private volatile long launchUntil;
 void setLaunching(boolean launching){
  // Reserve startup headroom only while the Stage is a stationary backdrop.
  launchUntil=launching?android.os.SystemClock.elapsedRealtime()+450:0;
 }
 private float viewDelta2(int axis){
  float sum=0;
  for(int i=axis;i<axis+3;i++){
   float d=camera[i]-lastView[i];
   sum+=d*d;
  }
  return sum;
 }
 private void paceContent(int periodMs){
  boolean focused=stageFocused;
  boolean still=periodMs==0;
  if((focused&&!still)||focused!=lastFocused||recenter||capturing||lastFrameAt==0)return;
  System.arraycopy(camera,0,lastView,0,camera.length);
  float translation=focused?.00000025f:.000009f;
  float rotation=focused?.000003f:.00008f;
  boolean parked=false;
  // A static atlas has no animation deadline. Never hold an acquired
  // swapchain image while waiting for the next pose or focus event.
  while(running&&!closed&&!switching&&!recenter&&!capturing&&stageFocused==focused){
   long now=android.os.SystemClock.elapsedRealtime();
   long remaining=still?Long.MAX_VALUE:lastFrameAt+(now<launchUntil?100:periodMs)-now;
   if(remaining<=0)break;
   // Compare against the presented pose, not the previous poll: small
   // steps accumulate. Also wake when the scene origin finishes settling.
   if(pose()==null||!poseAvailable||recenter||viewDelta2(0)>translation||viewDelta2(9)>translation||
      viewDelta2(3)>rotation||viewDelta2(6)>rotation||viewDelta2(13)>(focused?.00002f:.0003f))break;
   if(still&&!parked&&now-lastFrameAt>=250){
    parked=true;
    Log.i("HorizonStage","static hold focused="+focused);
   }
   android.os.SystemClock.sleep(Math.min(remaining,6));
  }
  if(parked)Log.i("HorizonStage","static wake after ms="+(android.os.SystemClock.elapsedRealtime()-lastFrameAt));
 }
 // Keep the uploaded scene through a brief display-off/on transition. No
 // frames are acquired or rendered while the Activity is stopped.
 // Native uses 0 to stop, 1 for normal rendering and 2 to measure the
 // background budget. Motion can interrupt the wait in either direction.
 private int awaitActive(int periodMs){
  paceContent(periodMs);
  synchronized(lifecycle){
   long deadline=android.os.SystemClock.elapsedRealtime()+6000;
   while(!running&&!closed&&!switching){
    long remaining=deadline-android.os.SystemClock.elapsedRealtime();
    if(remaining<=0)return 0;
    try{lifecycle.wait(remaining);}
    catch(InterruptedException e){Thread.currentThread().interrupt();return 0;}
   }
   lastFrameAt=android.os.SystemClock.elapsedRealtime();
   if(!running||closed||switching)return 0;
   lastFocused=stageFocused;
   return lastFocused||capturing?1:2;
  }
 }
 // Called at most once every two seconds from the render thread.
 private int thermalLevel(){
  try{
   android.os.PowerManager pm=getSystemService(android.os.PowerManager.class);
   return pm==null?0:pm.getCurrentThermalStatus();
  }catch(RuntimeException unavailable){return 0;}
 }
 private float[] pose(){
  if(!running||switching)return null;
  camera[13]=camera[14]=camera[15]=0;
  if(rearCapture||Float.isFinite(probePitch)||Float.isFinite(probeYaw))return sampleGaze();
  HMDTrackingData sample=tracking.getLatestData();
  poseAvailable=sample!=null;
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
  return sampleGaze();
 }
 // Read orientation again after the base pass. A head-only update changes
 // the detail ray, never the eye origins or the matrices of this stereo pair.
 private final float[] lateRay=new float[6];
 private float[] lateDirection(){
  long oldStamp=lastEyeStamp;
  float[] c=sampleGaze();
  System.arraycopy(c,13,lateRay,0,3);
  System.arraycopy(c,6,lateRay,3,3);
  if(rearCapture||detailCapture||Float.isFinite(probePitch)||Float.isFinite(probeYaw))return lateRay;
  HMDTrackingData data=tracking.getLatestData();
  if(data==null)return lateRay;
  Quat q=data.getHmdPose().getRotation();
  float x=q.getX(),y=q.getY(),z=q.getZ(),w=q.getW();
  float a=-2*(x*z+w*y),b=2*(w*x-y*z),d=2*(x*x+y*y)-1;
  float dot=a*c[6]+b*c[7]+d*c[8];
  if(dot>.65f){
   // A repeated tracking sample is not a fresh world-space gaze after a turn.
   if(lastEyeStamp==oldStamp && dot<.9994f)lateRay[0]=lateRay[1]=lateRay[2]=0;
   lateRay[3]=a;lateRay[4]=b;lateRay[5]=d;
  }
  return lateRay;
 }
 private float eyeHeadX,eyeHeadY,eyeHeadZ;
 private float[] sampleGaze(){
  float pitch=probePitch,yaw=probeYaw;
  if(Float.isFinite(pitch)||Float.isFinite(yaw)){
   // Diagnostic stereo capture only. Replay a fixed seam view without
   // depending on where the headset is resting on the desk.
   if(!Float.isFinite(pitch))pitch=0;
   if(!Float.isFinite(yaw))yaw=0;
   if(sweep){
    long t=android.os.SystemClock.elapsedRealtime();
    if(sweepStart==0)sweepStart=t;
    float seconds=(t-sweepStart)*.001f;
    yaw+=seconds*.78539816f;
    pitch+=.35f*(float)Math.sin(seconds*1.57f);
   }
   float cy=(float)Math.cos(yaw),sy=(float)Math.sin(yaw);
   float cp=(float)Math.cos(pitch),sp=(float)Math.sin(pitch);
   camera[0]=camera[9]=sy*probeLean;
   camera[2]=-cy*probeLean;camera[11]=camera[2]-.256f;
   camera[1]=eyeHeight-probeDrop;camera[10]=probeOriginY-probeDrop;
   camera[3]=cy;camera[4]=0;camera[5]=sy;
   camera[6]=sy*cp;camera[7]=sp;camera[8]=-cy*cp;
   camera[13]=camera[6];camera[14]=camera[7];camera[15]=camera[8];
   return camera;
  }
  if(rearCapture){
   camera[0]=camera[2]=0;camera[1]=eyeHeight;
   camera[3]=-1;camera[4]=camera[5]=camera[6]=camera[7]=0;camera[8]=1;
   camera[9]=camera[10]=0;camera[11]=-.256f;
   camera[13]=camera[14]=0;camera[15]=1;
   return camera;
  }
  if(detailCapture){
   camera[13]=0;camera[14]=0;camera[15]=-1;
   return camera;
  }
  camera[13]=camera[14]=camera[15]=0;
  long now=android.os.SystemClock.elapsedRealtime();
  EyeTrackingData gaze=eyeActive?eyes.getLatestData():null;
  if(gaze!=null){
   if(gaze.getTimestamp()!=lastEyeStamp){
    lastEyeStamp=gaze.getTimestamp();eyeUpdated=now;
    eyeHeadX=camera[6];eyeHeadY=camera[7];eyeHeadZ=camera[8];
   }
   if(now-eyeUpdated<55 && eyeHeadX*camera[6]+eyeHeadY*camera[7]+eyeHeadZ*camera[8]>.9994f){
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
   if(getIntent().getBooleanExtra("settled",false)){
    getWindow().getDecorView().postDelayed(()->{
     if(running&&!switching&&worker==source)captureFrame(path);
    },2400);
   }else captureFrame(path);
  });
 }
 private void captureFrame(String path){
   boolean floor=getIntent().getBooleanExtra("floor",false);
   boolean atlas=Float.isFinite(probePitch)||Float.isFinite(probeYaw);
   String file=(atlas?"atlas-":floor?"floor-":detailCapture?"detail-":"")+path.substring(5,path.length()-4).replace('/','-')+".png";
   // Capture both eyes from one presented atlas, before the system overlays.
   // Native texels for comparing distant detail, without PixelCopy resizing.
   int w=1280,h=2560;
   android.graphics.Rect crop=new android.graphics.Rect(3*FACE,0,WIDTH,TILE*2);
   if(detailCapture){
    w=h=PATCH;
    crop=new android.graphics.Rect(3*FACE+24,24,3*FACE+24+PATCH,24+PATCH);
   }else if(floor){
    w=h=FACE;
    crop=new android.graphics.Rect(0,FACE,FACE,TILE);
   }
   if(atlas){
    w=h=TILE;
    crop=new android.graphics.Rect(0,0,WIDTH,TILE*2);
   }
   android.graphics.Bitmap image=android.graphics.Bitmap.createBitmap(w,h,android.graphics.Bitmap.Config.ARGB_8888);
   android.view.PixelCopy.request(surface,crop,image,status->{
    if(status!=0){Log.w("HorizonStage","capture="+status);return;}
    // The atlas contains straight RGBA. PNG encoding must not divide the
    // feather by alpha a second time, which creates a false bright border.
    if(atlas)image.setPremultiplied(false);
    new Thread(()->{
     try(java.io.FileOutputStream stream=new java.io.FileOutputStream(new java.io.File(getExternalFilesDir(null),file))){
      image.compress(android.graphics.Bitmap.CompressFormat.PNG,100,stream);
      Log.i("HorizonStage","capture ready "+file);
     }catch(java.io.IOException e){Log.e("HorizonStage","capture",e);}
    }).start();
   },new android.os.Handler(getMainLooper()));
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
    stageFocused=stageState.getCurrentState().isFocused();
    MeshResource mesh=panorama();
    VideoMaterial material=VideoMaterial.create(BlendingMode.OPAQUE);
    material.setDimensionMode(VideoDimensionMode.TOP_AND_DOWN);
    material.setCullingMode(MaterialCullingMode.NONE);
    texture=new SurfaceRenderTexture(WIDTH,TILE*2,2,0L);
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
    VideoMaterial detail=VideoMaterial.create(BlendingMode.TRANSPARENT);
    detail.setDimensionMode(VideoDimensionMode.TOP_AND_DOWN);
    detail.setCullingMode(MaterialCullingMode.NONE);
    detail.setDepthTest(true);
    detail.setDepthWrite(false);
    detail.bindSurfaceRenderTexture(texture);
    addPlane(view,0,detail);
    addPlane(view,1,detail);
    Log.i("HorizonStage","independent gaze planes ready");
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
  if(!intent.getBooleanExtra("capture",false)){
   capturing=rearCapture=detailCapture=diagnose=false;probePitch=probeYaw=Float.NaN;
  }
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
 private boolean diagnose(){return diagnose;}
 private int renderProbe(){
  if(!getIntent().getBooleanExtra("capture",false))return 0;
  return (getIntent().getBooleanExtra("gpuProfile",false)?1:0)
      | (getIntent().getBooleanExtra("reuseStatic",false)?2:0);
 }
 private void saveLayer(java.nio.ByteBuffer data,int w,int h,int depth,String name){
  byte[] bytes=new byte[data.remaining()];
  data.get(bytes);
  java.io.File dir=getExternalFilesDir(null);
  try(java.io.FileOutputStream raw=new java.io.FileOutputStream(new java.io.File(dir,name+".bin"))){
   raw.write(bytes);
  }catch(java.io.IOException e){Log.e("HorizonStage","saveLayer",e);return;}
  android.graphics.Bitmap image=android.graphics.Bitmap.createBitmap(w,h,android.graphics.Bitmap.Config.ARGB_8888);
  int[] pixels=new int[w*h];
  if(depth!=0){
   java.nio.FloatBuffer z=java.nio.ByteBuffer.wrap(bytes).order(java.nio.ByteOrder.nativeOrder()).asFloatBuffer();
   for(int i=0;i<pixels.length;i++){
    float v=z.get();
    int g=v>=1f?0:Math.max(0,Math.min(255,(int)((1f-v)*255f)));
    pixels[i]=0xff000000|(g*0x010101);
   }
  }else for(int i=0;i<pixels.length;i++){
   int p=i*4;
   pixels[i]=0xff000000|((bytes[p]&255)<<16)|((bytes[p+1]&255)<<8)|(bytes[p+2]&255);
  }
  image.setPixels(pixels,0,w,0,0,w,h);
  try(java.io.FileOutputStream png=new java.io.FileOutputStream(new java.io.File(dir,name+".png"))){
   image.compress(android.graphics.Bitmap.CompressFormat.PNG,100,png);
   Log.i("HorizonStage","layer ready "+name+".png");
  }catch(java.io.IOException e){Log.e("HorizonStage","saveLayer",e);}
 }
 private void startRenderer(){
  if(!running||closed||worker!=null||surface==null||selected==null)return;
  detailCapture=getIntent().getBooleanExtra("capture",false)&&getIntent().getBooleanExtra("detail",false);
  rearCapture=detailCapture&&getIntent().getBooleanExtra("rear",false);
  float pitch=getIntent().getFloatExtra("probePitch",Float.NaN);
  float yaw=getIntent().getFloatExtra("probeYaw",Float.NaN);
  boolean capture=getIntent().getBooleanExtra("capture",false);
  capturing=capture;
  lastFrameAt=0;
  launchUntil=0;
  sweep=capture&&getIntent().getBooleanExtra("sweep",false);
  sweepStart=0;
  diagnose=capture&&getIntent().getBooleanExtra("diagnose",false);
  probePitch=capture&&Math.abs(pitch)<=90?(float)Math.toRadians(pitch):Float.NaN;
  probeYaw=capture&&Math.abs(yaw)<=180?(float)Math.toRadians(yaw):Float.NaN;
  probeDrop=getIntent().getFloatExtra("probeDrop",0);
  probeLean=getIntent().getFloatExtra("probeLean",0);
  probeOriginY=getIntent().getFloatExtra("probeOriginY",0);
  if(diagnose&&!Float.isFinite(probePitch)&&!Float.isFinite(probeYaw))probePitch=(float)Math.toRadians(-40);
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
 // Spatial focus can arrive before onStart after a headset sleep cycle.
 // Reconcile on the UI thread even if no further focus event is delivered.
 private final android.os.Handler trackingHandler=new android.os.Handler(android.os.Looper.getMainLooper());
 private final Runnable reconcileTracking=new Runnable(){
  public void run(){
   if(!running||closed)return;
   startTracking();
   trackingHandler.postDelayed(this,1000);
  }
 };
 static boolean needsStart(com.pico.spatial.tracking.DataProvider<?> provider){
  switch(provider.getState()){
   case STARTED: case PENDING:return false;
   default:return true;
  }
 }
 @Override public void onStart(){
  super.onStart();
  synchronized(lifecycle){recenter=true;running=true;lifecycle.notifyAll();}
  trackingHandler.removeCallbacks(reconcileTracking);
  reconcileTracking.run();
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
  if(!headActive||needsStart(tracking)){
   Log.i("HorizonStage","tracking="+tracking.start());headActive=true;recenter=true;
  }
  if((!eyeActive||needsStart(eyes))&&checkSelfPermission(EYE_PERMISSION)==0){
   Log.i("HorizonStage","eye tracking="+eyes.start());eyeActive=true;
  }
  if(wrists!=null&&checkSelfPermission(HAND_PERMISSION)==0)wrists.start();
 }
 @Override public void onStop(){
  trackingHandler.removeCallbacks(reconcileTracking);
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
  for(Entity plane:planes)if(plane!=null)plane.destroy(true);
  if(sphere!=null)sphere.destroy(true);
  if(texture!=null)texture.close();
 }
}
