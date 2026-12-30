#!/bin/sh
set -eu
cd "$(dirname "$0")"
export JAVA_HOME=$PWD/../sdk/amazon-corretto-17.jdk/Contents/Home
export PATH=$JAVA_HOME/bin:$PWD/../sdk/android-15:$PATH
android=$PWD/../sdk/android-35/android.jar
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
unzip -q Horizon-0.17.apk 'assets/*' 'lib/*' -d "$tmp"
# Reuse the GLES shader setup from the detail probe with the live XR lifecycle.
python3 - "$tmp" <<'PY'
from pathlib import Path
import sys
live = Path('ViewXR.java').read_text()
probe = Path('detail/ViewXR.java').read_text()
header = live[:live.index(' boolean capture;')].replace('render();','render(long display,long config,long context);')
setup = probe[probe.index(' EGLDisplay d='):probe.index(' int w=1280,h=640;')]
setup = setup.replace('source.', 'getAssets().')
cleanup = live[live.index(' }catch(Throwable t)'):live.index(' final float[] solar')]
cleanup = cleanup.replace(' focusedXR=false;', ''' eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
 eglTerminate(d);
 focusedXR=false;''')
draw = live[live.index(' final float[] solar'):]
draw = draw.replace(' if(first){', ''' if(first && getIntent().getBooleanExtra("capture",false)){
 ByteBuffer raw=ByteBuffer.allocateDirect(w*h*4);
 glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,raw);
 try(FileOutputStream out=new FileOutputStream(new File(getExternalFilesDir(null),scene+"-"+w+"x"+h+".rgba"))){
 while(raw.hasRemaining())out.getChannel().write(raw);
 android.util.Log.i("Horizon","capture "+scene);
 }catch(IOException ex){android.util.Log.e("Horizon","capture failed",ex);}
 }
 if(first){''')
Path(sys.argv[1],'ViewXR.java').write_text(header + ' public void run(){first=true;leftEye=true;\n' + setup +
 ' if(!stop)render(d.getNativeHandle(),cfg[0].getNativeHandle(),ctx.getNativeHandle());\n' + cleanup + draw)
PY
mkdir "$tmp/classes"
javac --release 8 -classpath "$android" -d "$tmp/classes" "$tmp/ViewXR.java" Home.java Crown.java Desert.java SourceMaterials.java SurfaceData.java
d8 --lib "$android" --min-api 29 --output "$tmp" "$tmp"/classes/local/pico/horizon/*.class
aapt2 link -0 ktx -0 m4a --manifest AndroidManifest.xml -I "$android" -A "$tmp/assets" -o "$tmp/raw.apk"
(cd "$tmp" && zip -q -0 raw.apk classes.dex lib/arm64-v8a/*.so)
zipalign -P 16 4 "$tmp/raw.apk" "$tmp/aligned.apk"
output=${1:-Horizon-GLES.apk}
apksigner sign --ks local.jks --ks-pass pass:android --out "$tmp/signed.apk" "$tmp/aligned.apk"
apksigner verify "$tmp/signed.apk"
mv "$tmp/signed.apk" "$output"
if [ -f "$tmp/signed.apk.idsig" ]; then mv "$tmp/signed.apk.idsig" "$output.idsig"; fi
