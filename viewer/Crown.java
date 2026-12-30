package local.pico.horizon;
import android.database.ContentObserver;
import android.os.*;
import android.provider.Settings;
import android.util.Log;
class Crown extends ContentObserver {
 static final String KEY="worldspace_immersive";
 final ViewXR view; float last=-1;
 Crown(ViewXR v){super(new Handler(Looper.getMainLooper()));view=v;}
 final android.content.BroadcastReceiver dial=new android.content.BroadcastReceiver(){
  public void onReceive(android.content.Context c,android.content.Intent i){
   if(!view.mixed||view.stop||!view.focusedXR)return;
   int step=Math.max(-12,Math.min(12,i.getIntExtra("step",0)));
   view.target=Math.max(0f,Math.min(1f,view.target+step*.009f));
   Log.i("Horizon","USB dial "+view.target);
  }
 };
 void start(){
  view.registerReceiver(dial,new android.content.IntentFilter("local.pico.horizon.DIAL"),"android.permission.DUMP",null,android.content.Context.RECEIVER_EXPORTED);
  try{
   view.getContentResolver().registerContentObserver(Settings.System.getUriFor(KEY),false,this);
   last=read();Log.i("Horizon","system crown base "+last);
  }catch(RuntimeException e){Log.w("Horizon","crown unavailable",e);}
 }
 float read(){return Settings.System.getFloat(view.getContentResolver(),KEY,-1);}
 @Override public void onChange(boolean self){
  try{float n=read();if(n>=0&&n<=1&&n!=last){last=n;view.target=n;Log.i("Horizon","system crown "+n);}}
  catch(RuntimeException ignored){}
 }
 void close(){view.unregisterReceiver(dial);view.getContentResolver().unregisterContentObserver(this);}
}
