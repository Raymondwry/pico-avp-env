package local.pico.horizon;
import android.content.pm.PackageManager;
import android.content.pm.ResolveInfo;
import java.util.ArrayList;
import java.util.List;
import android.app.*;import android.content.*;import android.content.pm.ActivityInfo;import android.widget.*;import android.view.*;import android.graphics.*;import android.graphics.drawable.*;import java.io.*;
public class Home extends Activity{
 static final String[] names={"Jaguar","Beluga","Ibis","Mole","Yak","Hippo","Lobster","Moose","Jellyfish","Wolf","Starfish"};
 static final String[] chinese={"约书亚树国家公园","波拉波拉岛","索尔斯莫克山谷","胡德山","优胜美地","哈雷阿卡拉火山","弗朗格拉湖","月球","木星","白沙国家公园","电影院"};
 int level=100;
 SeekBar slider;
 Panel panel;
 void openImmersion(){
 startActivityForResult(new Intent(this,ImmersionStage.class),49);}
 @Override protected void onActivityResult(int code,int result,Intent data){
 super.onActivityResult(code,result,data);
 if(code!=49||result!=RESULT_OK||data==null||slider==null)return;
 int selected=data.getIntExtra("level",-1);
 if(selected<0||selected>100)return;
 slider.setProgress(selected);
 android.util.Log.i("Horizon","Panel applied "+slider.getProgress());}
 public void onNewIntent(Intent intent){
 super.onNewIntent(intent);setIntent(intent);
 if(panel!=null&&intent.getBooleanExtra("inScene",false))panel.showApps.accept(intent.getBooleanExtra("apps",false));}
 public boolean dispatchGenericMotionEvent(MotionEvent e){
 if(slider!=null&&slider.isShown()&&e.getActionMasked()==MotionEvent.ACTION_SCROLL&&e.getAxisValue(MotionEvent.AXIS_SCROLL)!=0){slider.incrementProgressBy(e.getAxisValue(MotionEvent.AXIS_SCROLL)>0?4:-4);return true;}
 return super.dispatchGenericMotionEvent(e);}
 void enterEnvironment(Intent intent){
 if(isFinishing())return;
 startActivity(intent);
 finish();}
 public void onCreate(android.os.Bundle b){super.onCreate(b);
 setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE);
 android.content.SharedPreferences prefs=getSharedPreferences("display",0);level=prefs.getInt("level",100);
 String test=getIntent().getStringExtra("test");
 if(test!=null&&test.matches("((Beluga|Hippo|Ibis|Jaguar|Lobster|Mole|Moose|Yak|Wolf)/(Sky|Night)|Jellyfish/Sky|Starfish/(Day|Night))")){
 enterEnvironment(new Intent(this,ViewXR.class).putExtra("path","maps/"+test+".ktx").putExtra("terrain",true).putExtra("capture",getIntent().getBooleanExtra("capture",false)).putExtra("level",getIntent().getIntExtra("amount",level)));return;}
 ViewXR scene=getIntent().getBooleanExtra("inScene",false)?ViewXR.current.get():null;
 if(scene!=null)level=Math.round(scene.target*100);
 panel=new Panel(this,level,path->{
 if(scene!=null&&!scene.isFinishing()&&!scene.isDestroyed()&&path.equals(scene.getIntent().getStringExtra("path"))){finish();return;}
 Intent intent=new Intent(this,ViewXR.class).putExtra("path",path).putExtra("terrain",true).putExtra("level",slider.getProgress());
 intent.addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP|Intent.FLAG_ACTIVITY_SINGLE_TOP|Intent.FLAG_ACTIVITY_REORDER_TO_FRONT);enterEnvironment(intent);});
 slider=panel.slider;
 if(scene!=null)panel.onLevel=value->scene.target=value*.01f;
 setContentView(panel.root);
 if(getIntent().getBooleanExtra("testCrown",false)&&b==null)openImmersion();
 if(getIntent().getBooleanExtra("apps",false))panel.showApps.accept(true);}
 static final class Panel extends ContextWrapper {
 final java.util.function.Consumer<String> select;
 final LinearLayout root;
 final SeekBar slider;
 java.util.function.IntConsumer onLevel;
 final java.util.function.Consumer<Boolean> showApps;
 int level;
 int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
 GradientDrawable shape(int color,int radius){GradientDrawable g=new GradientDrawable();g.setColor(color);g.setCornerRadius(dp(radius));return g;}
 GradientDrawable outline(int fill,int stroke,int radius){GradientDrawable g=shape(fill,radius);g.setStroke(dp(2),stroke);return g;}
 StateListDrawable states(Drawable normal,Drawable active){StateListDrawable s=new StateListDrawable();s.addState(new int[]{android.R.attr.state_pressed},active);s.addState(new int[]{android.R.attr.state_hovered},active);s.addState(new int[]{android.R.attr.state_focused},active);s.addState(new int[]{},normal);return s;}
 TextView label(String s,int size,int color){TextView t=new TextView(this);t.setText(s);t.setTextSize(size);t.setTextColor(color);t.setGravity(16);return t;}
 LinearLayout stack(boolean row){LinearLayout l=new LinearLayout(this);l.setOrientation(row?0:1);l.setGravity(16);l.setClipChildren(false);l.setClipToPadding(false);return l;}
 TextView tab(String text){
 TextView t=label(text,16,0xffe1eaff);t.setGravity(Gravity.CENTER);t.setFocusable(true);
 t.setTypeface(Typeface.create("sans-serif-medium",0));
 StateListDrawable bg=new StateListDrawable();
 bg.addState(new int[]{android.R.attr.state_hovered},shape(0xffc4c7ca,20));
 bg.addState(new int[]{android.R.attr.state_focused},shape(0xffc4c7ca,20));
 bg.addState(new int[]{android.R.attr.state_selected},shape(0xffffdfac,20));
 bg.addState(new int[]{},shape(Color.TRANSPARENT,20));
 t.setBackground(bg);
 t.setTextColor(new android.content.res.ColorStateList(new int[][]{{android.R.attr.state_hovered},{android.R.attr.state_focused},{android.R.attr.state_selected},{}},new int[]{0xff241d14,0xff241d14,0xff241d14,0xffd8e3ec}));
 raise(t,outline(0x33ffe4b5,0xffffe4b5,20));
 return t;}
 void raise(View v,Drawable hoverOverlay){
 v.setFocusable(true);v.setClickable(true);v.setClipToOutline(true);v.setDefaultFocusHighlightEnabled(false);
 final boolean[] active={false};
 View.OnHoverListener hover=(a,e)->{
 int act=e.getActionMasked();
 if(act==MotionEvent.ACTION_HOVER_ENTER||act==MotionEvent.ACTION_HOVER_MOVE){if(!active[0]){active[0]=true;a.setHovered(true);hoverFx(a,true,hoverOverlay);}}
 else if(act==MotionEvent.ACTION_HOVER_EXIT){active[0]=false;a.setHovered(false);hoverFx(a,false,hoverOverlay);}
 return true;};
 v.setOnHoverListener(hover);
 v.setOnFocusChangeListener((a,focused)->{active[0]=focused;hoverFx(a,focused,hoverOverlay);});}
 void link(View v,String path,boolean terrain,Drawable hoverOverlay){
 raise(v,hoverOverlay);
 v.setOnClickListener(a->select.accept(path));}
 static final class ModeButton extends Button {
 Drawable normal;
 public ModeButton(Context context){
 super(context);
 setDefaultFocusHighlightEnabled(false);
 setElevation(0);
 setTranslationZ(0);
 setOutlineAmbientShadowColor(Color.TRANSPARENT);
 setOutlineSpotShadowColor(Color.TRANSPARENT);
 setStateListAnimator(null);}
 @Override public boolean dispatchHoverEvent(MotionEvent event){
 if(getContext().getSystemService(android.view.accessibility.AccessibilityManager.class).isTouchExplorationEnabled())
 return super.dispatchHoverEvent(event);
 if(!isEnabled())return false;
 if(event.getActionMasked()==MotionEvent.ACTION_HOVER_EXIT){
 if(normal!=null){setBackground(normal);normal=null;}
 }else if(normal==null && getBackground()!=null){
 normal=getBackground();
 GradientDrawable active=new GradientDrawable();
 active.setColor("白天".contentEquals(getText())?0xffc4c7ca:0xff526475);
 active.setCornerRadius(11*getResources().getDisplayMetrics().density);
 setBackground(active);}
 return true;}
 }
 static final class GazeClip extends ViewOutlineProvider {
 final float radius;
 GazeClip(float radius){this.radius=radius;}
 @Override public void getOutline(View view,Outline outline){
 outline.setRoundRect(0,0,view.getWidth(),view.getHeight(),radius);}
 }
 void hoverFx(View a,boolean on,Drawable hoverOverlay){
 if(a instanceof ModeButton){a.invalidate();return;}
 Drawable background=a.getBackground();
 if(!(a.getOutlineProvider() instanceof GazeClip)){
 Drawable current=background==null?null:background.getCurrent();
 float radius=current instanceof GradientDrawable?((GradientDrawable)current).getCornerRadius():0;
 if(radius<=0 && hoverOverlay instanceof GradientDrawable)radius=((GradientDrawable)hoverOverlay).getCornerRadius();
 if(radius>0)a.setOutlineProvider(new GazeClip(radius));
 a.setClipToOutline(true);}
 boolean tab=a instanceof TextView && !(a instanceof Button) && !(a.getParent() instanceof GridView);
 if(tab){
 float scale=on?1.1f:1f;
 a.animate().scaleX(scale).scaleY(scale).setDuration(120).start();
 return;}
 // Tint existing pixels only. No foreground, raised shadow or enlarged card bounds.
 ColorFilter tint=on?new PorterDuffColorFilter(0x66b8bcc0,PorterDuff.Mode.SRC_ATOP):null;
 if(a instanceof FrameLayout && ((FrameLayout)a).getChildAt(0) instanceof ImageView){
 ImageView image=(ImageView)((FrameLayout)a).getChildAt(0);
 image.setColorFilter(tint);
 }else if(background!=null)background.mutate().setColorFilter(tint);}
 void launchApp(ResolveInfo app){
 ActivityInfo info=app.activityInfo;
 try{
 Intent intent=Intent.makeMainActivity(new ComponentName(info.packageName,info.name));
 startActivity(intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
 }catch(ActivityNotFoundException|SecurityException error){
 Toast.makeText(this,"无法打开该应用",Toast.LENGTH_SHORT).show();
 android.util.Log.w("Horizon","Cannot launch "+info.packageName,error);}}
 void loadApps(GridView grid,TextView message){
 if(grid.getAdapter()!=null||grid.getTag()!=null)return;
 grid.setTag(true);
 message.setText("正在读取应用…");
 PackageManager pm=getPackageManager();
 new Thread(()->{
 List<ResolveInfo> apps=new ArrayList<>();
 try{
 Intent query=new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER);
 for(ResolveInfo item:pm.queryIntentActivities(query,0)){
 ActivityInfo info=item.activityInfo;
 if(info.exported&&info.enabled&&!getPackageName().equals(info.packageName)
    &&(info.permission==null||checkSelfPermission(info.permission)==PackageManager.PERMISSION_GRANTED))apps.add(item);}
 apps.sort(new ResolveInfo.DisplayNameComparator(pm));
 }catch(RuntimeException error){
 android.util.Log.w("Horizon","App list unavailable",error);
 grid.post(()->{grid.setTag(null);message.setText("无法读取应用列表");});return;}
 grid.post(()->{
 grid.setTag(null);
 if(!grid.isAttachedToWindow())return;
 if(apps.isEmpty()){message.setText("没有可打开的应用");return;}
 grid.setAdapter(new BaseAdapter(){
 public int getCount(){return apps.size();}
 public ResolveInfo getItem(int i){return apps.get(i);}
 public long getItemId(int i){return i;}
 public View getView(int i,View recycled,ViewGroup parent){
 TextView tile=(TextView)recycled;
 if(tile==null){
 tile=label("",15,Color.WHITE);tile.setGravity(Gravity.CENTER);tile.setSingleLine();
 tile.setEllipsize(android.text.TextUtils.TruncateAt.END);
 tile.setTypeface(Typeface.create("sans-serif-medium",0));
 tile.setPadding(dp(8),dp(16),dp(8),dp(16));tile.setCompoundDrawablePadding(dp(10));
 tile.setBackground(states(outline(0xff1c2c39,0x16ffffff,18),outline(0xff314655,0xffffdfac,18)));
 raise(tile,outline(0x22ffe4b5,0xffffe4b5,18));}
 ResolveInfo app=getItem(i);
 tile.setOnClickListener(view->launchApp(app));
 tile.setText(app.loadLabel(pm));
 Drawable icon=app.loadIcon(pm);
 if(icon!=null)icon.setBounds(0,0,dp(56),dp(56));
 tile.setCompoundDrawables(null,icon,null,null);
 return tile;}});
 grid.setOnItemClickListener((parent,view,index,id)->launchApp(apps.get(index)));
 });},"HorizonApps").start();}
 Panel(Context context,int initial,java.util.function.Consumer<String> action){
 super(context);level=initial;select=action;
 SharedPreferences prefs=getSharedPreferences("display",0);
 int width=getResources().getConfiguration().screenWidthDp;
 int height=getResources().getConfiguration().screenHeightDp;
 int landscape=Math.max(width,height);
 int cols=4;
 int gap=landscape<900?4:6;
 LinearLayout col=stack(false);col.setPadding(dp(gap*2),dp(6),dp(gap*2),dp(8));
 col.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,new int[]{0xff192c3a,0xff0c151e}));
 LinearLayout header=stack(true);header.setPadding(dp(gap),0,dp(gap),dp(8));
 TextView title=label("远景   HORIZON",20,0xffffe4b5);title.setLetterSpacing(.08f);title.setSingleLine();
 title.setTypeface(Typeface.create("sans-serif-medium",0));header.addView(title,dp(186),-2);
 LinearLayout tabs=stack(true);tabs.setBackground(shape(0xff0d1923,24));tabs.setPadding(dp(4),dp(4),dp(4),dp(4));
 TextView environments=tab("环境"),applications=tab("应用");environments.setSelected(true);
 tabs.addView(environments,dp(86),dp(40));tabs.addView(applications,dp(86),dp(40));header.addView(tabs);
 header.addView(new Space(this),new LinearLayout.LayoutParams(0,1,1));
 TextView percent=label("沉浸度  "+level+"% ›",14,0xffc8d8e2);header.addView(percent,dp(114),-2);
 percent.setOnClickListener(v->((Home)context).openImmersion());
 percent.setContentDescription("打开系统旋钮调节");
 slider=new SeekBar(this);slider.setMax(100);slider.setProgress(level);
 android.content.res.ColorStateList gold=android.content.res.ColorStateList.valueOf(0xffffd8a1);
 slider.setThumbTintList(gold);slider.setProgressTintList(gold);slider.setContentDescription("沉浸范围");
 slider.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
 public void onStartTrackingTouch(SeekBar bar){} public void onStopTrackingTouch(SeekBar bar){}
 public void onProgressChanged(SeekBar bar,int value,boolean user){level=value;if(onLevel!=null)onLevel.accept(value);percent.setText("沉浸度  "+value+"% ›");prefs.edit().putInt("level",value).apply();}});
 header.addView(slider,dp(Math.min(280,landscape/4)),dp(42));col.addView(header,-1,-2);
 String[] titles={"Joshua Tree","Bora Bora","Thórsmörk","Mount Hood","Yosemite","Haleakalā","Lake Vrangla","The Moon","Jupiter","White Sands","Cinema"};
 LinearLayout row=null;
 for(int i=0;i<names.length;i++){
 if(i%cols==0){row=stack(true);col.addView(row,new LinearLayout.LayoutParams(-1,0,1));}
 String scene=names[i];String day="maps/"+scene+(scene.equals("Starfish")?"/Day.ktx":"/Sky.ktx"),night="maps/"+scene+"/Night.ktx";
 LinearLayout card=stack(false);card.setBackground(shape(0xff20303c,16));
 LinearLayout.LayoutParams box=new LinearLayout.LayoutParams(0,-1,1);box.setMargins(dp(gap),dp(gap),dp(gap),dp(gap));row.addView(card,box);
 FrameLayout preview=new FrameLayout(this);preview.setBackground(shape(0xff20303c,16));preview.setClipToOutline(true);preview.setContentDescription(titles[i]+" "+chinese[i]+" 白天");
 ImageView tile=new ImageView(this);tile.setScaleType(ImageView.ScaleType.CENTER_CROP);tile.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
 try(InputStream in=getAssets().open("ui/"+scene+".jpg")){tile.setImageBitmap(BitmapFactory.decodeStream(in));}catch(IOException error){android.util.Log.w("Horizon","thumbnail",error);}
 preview.addView(tile,-1,-1);
 LinearLayout caption=stack(false);caption.setGravity(Gravity.BOTTOM);
 caption.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,new int[]{0x0008121c,0x4408121c,0xee08121c}));
 preview.addView(caption,-1,-1);
 TextView name=label(titles[i],16,-1);name.setSingleLine();name.setAutoSizeTextTypeUniformWithConfiguration(11,16,1,2);
 name.setTypeface(Typeface.create("sans-serif-medium",0));name.setPadding(dp(8),dp(3),dp(8),0);name.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);caption.addView(name,-1,dp(24));
 TextView subtitle=label(chinese[i],13,0xffdeedf7);
 subtitle.setPadding(dp(8),0,dp(8),dp(3));subtitle.setSingleLine();subtitle.setAutoSizeTextTypeUniformWithConfiguration(10,13,1,2);
 subtitle.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
 caption.addView(subtitle,-1,dp(22));
 card.addView(preview,new LinearLayout.LayoutParams(-1,0,1));link(preview,day,true,outline(0x22ffe4b5,0xffffe4b5,16));
 LinearLayout buttons=stack(true);buttons.setPadding(dp(4),dp(5),dp(4),dp(5));
 ScenePack pack=Downloads.find(this,scene);
 boolean hasNight=false;
 try{hasNight=java.util.Arrays.asList(getAssets().list("maps/"+scene)).contains("Night.ktx");}
 catch(IOException e){android.util.Log.w("Horizon","Scene variants: "+scene,e);}
 if(pack!=null)hasNight=pack.night;
 for(int j=0;j<(hasNight?2:1);j++){
 boolean daytime=j==0;
 Button t=new ModeButton(this);t.setText(daytime?"白天":"夜间");t.setTextSize(14);t.setTextColor(daytime?0xff241d14:0xffe1eaff);
 t.setAllCaps(false);t.setStateListAnimator(null);t.setPadding(0,0,0,0);t.setMinHeight(0);t.setMinWidth(0);
 t.setGravity(Gravity.CENTER);t.setSingleLine();t.setContentDescription(titles[i]+" "+chinese[i]+" "+(daytime?"白天":"夜间"));
 t.setBackground(states(shape(daytime?0xffffdfac:0xff314655,11),outline(daytime?0xfffff0d4:0xff4c6b82,0xffffe4b5,11)));
 t.setClipToOutline(true);
 LinearLayout.LayoutParams btn=new LinearLayout.LayoutParams(0,dp(40),1);btn.setMargins(dp(4),0,dp(4),0);buttons.addView(t,btn);
 link(t,daytime?day:night,true,null);
 }
 card.addView(buttons,-1,-2);
 if(pack!=null&&!Downloads.ready(this,scene)){
     TextView badge=label("↓",24,Color.WHITE);
     badge.setGravity(Gravity.CENTER);
     badge.setBackground(shape(0xe5122638,20));
     FrameLayout.LayoutParams corner=new FrameLayout.LayoutParams(dp(36),dp(36),Gravity.TOP|Gravity.END);
     corner.setMargins(0,dp(7),dp(7),0);preview.addView(badge,corner);
     Button download=new Button(this);
     download.setTextColor(0xffe1eaff);download.setTextSize(14);download.setPadding(0,0,0,0);
     download.setBackground(states(shape(0xff314655,11),outline(0xff4c6b82,0xffffe4b5,11)));
     download.setStateListAnimator(null);download.setSingleLine();
     LinearLayout.LayoutParams measure=new LinearLayout.LayoutParams(-1,dp(40));
     measure.setMargins(dp(8),dp(5),dp(8),dp(5));card.addView(download,measure);
     raise(download,null);
     Downloads.bind(this,pack,preview,tile,buttons,download,badge);
 }
 }
 for(int i=names.length;i%cols!=0;i++){
 LinearLayout.LayoutParams pad=new LinearLayout.LayoutParams(0,-1,1);
 pad.setMargins(dp(gap),dp(gap),dp(gap),dp(gap));row.addView(new Space(this),pad);
 }
 FrameLayout browser=new FrameLayout(this);browser.setClipChildren(false);browser.setClipToPadding(false);
 GridView grid=new GridView(this);grid.setNumColumns(6);
 grid.setSelector(new ColorDrawable(Color.TRANSPARENT));grid.setDrawSelectorOnTop(false);
 grid.setClipChildren(false);grid.setClipToPadding(false);
 grid.setOnHoverListener((view,event)->{
 int index=event.getActionMasked()==MotionEvent.ACTION_HOVER_EXIT?-1:grid.pointToPosition((int)event.getX(),(int)event.getY());
 for(int i=0;i<grid.getChildCount();i++){
 View child=grid.getChildAt(i);boolean on=index==grid.getFirstVisiblePosition()+i;
 child.setHovered(on);hoverFx(child,on,outline(0x22ffe4b5,0xffffe4b5,18));}
 return false;});
 grid.setHorizontalSpacing(dp(12));grid.setVerticalSpacing(dp(12));grid.setPadding(dp(6),dp(6),dp(6),dp(6));
 TextView message=label("正在读取应用…",16,0xffc8d8e2);message.setGravity(Gravity.CENTER);
 browser.addView(grid);browser.addView(message);grid.setEmptyView(message);
 browser.setVisibility(View.GONE);col.addView(browser,new LinearLayout.LayoutParams(-1,0,1));
 showApps=show->{
 for(int i=1;i<col.getChildCount()-1;i++)col.getChildAt(i).setVisibility(show?View.GONE:View.VISIBLE);
 slider.setVisibility(show?View.GONE:View.VISIBLE);percent.setVisibility(show?View.GONE:View.VISIBLE);
 browser.setVisibility(show?View.VISIBLE:View.GONE);
 environments.setSelected(!show);applications.setSelected(show);
 if(show)loadApps(grid,message);};
 environments.setOnClickListener(v->showApps.accept(false));
 applications.setOnClickListener(v->showApps.accept(true));
 root=col;}
 }
}
