package local.pico.horizon;

import android.content.Context;
import android.graphics.*;
import android.widget.*;
import android.view.*;
import java.io.*;
import java.util.*;
import java.util.concurrent.*;

final class Downloads {
    private static final Map<String,ScenePack> catalog=new HashMap<>();
    private static final ConcurrentMap<String,String> status=new ConcurrentHashMap<>();
    private static final ExecutorService queue=Executors.newSingleThreadExecutor();
    static synchronized ScenePack find(Context c,String key){
        if(catalog.isEmpty()){
            try(BufferedReader r=new BufferedReader(new InputStreamReader(c.getAssets().open("catalog.txt")))){
                for(String line;(line=r.readLine())!=null;){
                    ScenePack p=new ScenePack(line);catalog.put(p.key,p);
                }
            }catch(IOException e){throw new IllegalStateException(e);}
        }
        return catalog.get(key);
    }
    static void restoreLegacy(Context c){
        File dir=c.getExternalFilesDir(null);
        if(dir==null)return;
        File backup=new File(dir,"stage650.backup");
        if(!backup.isFile())return;
        find(c,"");
        for(String key:catalog.keySet())if(!ready(c,key))status.put(key,"正在迁移");
        queue.execute(()->{
            try{
                Legacy.restore(new File(c.getFilesDir(),"environments"),backup,catalog.values());
                if(!backup.delete())android.util.Log.w("Horizon","Backup retained");
                android.util.Log.i("Horizon","Stage 650 migration complete");
            }catch(Exception e){
                android.util.Log.e("Horizon","Backup retained for next launch",e);
            }finally{
                for(String key:catalog.keySet())status.remove(key,"正在迁移");
            }
        });
    }
    static File root(Context c,String key){
        File fresh=new File(c.getFilesDir(),"environments/"+key);
        return fresh.isDirectory()?fresh:new File(c.getFilesDir(),"pack");
    }
    static boolean ready(Context c,String key){
        if(new File(root(c,key),"scene/"+key+"/scene.json").isFile())return true;
        try(InputStream f=c.getAssets().open("scene/"+key+"/scene.json")){return true;}
        catch(IOException e){return false;}
    }
    static String progress(String key){return status.get(key);}
    static void start(Context c,ScenePack pack){
        String key=pack.key;
        String old=status.get(key);
        if(old!=null&&!old.startsWith("重试"))return;
        status.put(key,"等待下载");
        File dir=new File(c.getFilesDir(),"environments");
        queue.execute(()->{
            try{
                pack.install(dir,s->status.put(key,s));
                status.remove(key);
            }catch(Exception e){
                android.util.Log.w("Horizon","Download "+key,e);
                String reason="HTTP 404".equals(e.getMessage())?"资源未发布":
                    "空间不足".equals(e.getMessage())?"空间不足":"检查网络";
                status.put(key,"重试 · "+reason);
            }
        });
    }
    static void bind(Context c,ScenePack pack,FrameLayout preview,ImageView tile,LinearLayout modes,Button download,TextView badge){
        String key=pack.key;
        ColorMatrix gray=new ColorMatrix();gray.setSaturation(0);
        // Keep the grayscale independent of gaze tinting.
        Paint paint=new Paint();paint.setColorFilter(new ColorMatrixColorFilter(gray));
        tile.setLayerType(View.LAYER_TYPE_HARDWARE,paint);tile.setAlpha(.62f);
        modes.setVisibility(View.GONE);
        CharSequence description=preview.getContentDescription();
        class Update implements Runnable {
            public void run(){
                String s=status.get(key);
                if(ready(c,key)){
                    tile.setLayerType(View.LAYER_TYPE_NONE,null);tile.setAlpha(1);
                    modes.setVisibility(View.VISIBLE);badge.setVisibility(View.GONE);
                    download.setVisibility(View.GONE);preview.setContentDescription(description);
                    return;
                }
                boolean busy=s!=null&&!s.startsWith("重试");
                String text=s==null?"下载  ·  "+Math.round(pack.total/1048576.0)+" MB":s;
                download.setText(text);download.setEnabled(!busy);
                preview.setContentDescription(description+" "+text);
                if(busy)preview.postDelayed(this,350);
            }
        }
        Update refresh=new Update();
        View.OnClickListener start=v->{
            if(ready(c,key)){refresh.run();return;}
            Downloads.start(c,pack);
            refresh.run();
        };
        download.setOnClickListener(start);
        badge.setClickable(false);
        preview.setOnClickListener(v->{
            if(ready(c,key)){modes.getChildAt(0).performClick();return;}
            start.onClick(v);
        });
        refresh.run();
    }
}
