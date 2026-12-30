set -eu
cd "$(dirname "$0")/.."
export JAVA_HOME=$PWD/../sdk/amazon-corretto-17.jdk/Contents/Home
export PATH=$JAVA_HOME/bin:$PWD/../sdk/android-15:$PATH
export ZIG_GLOBAL_CACHE_DIR=$PWD/cache
zig=$PWD/tool/ziglang/zig
android=$PWD/../sdk/android-35/android.jar
q=vk26/qa
mkdir -p "$q/classes" "$q/lib/arm64-v8a"
sed 's/"getAssets"/"renderAssets"/' rain30/probe.c > "$q/xr.c"
sed 's/public void run(){/public android.content.res.AssetManager renderAssets() throws Exception {return createPackageContext("local.pico.horizon.vulkan",0).getAssets();} public void run(){/' ViewXR.java > "$q/ViewXR.java"
sed 's/<queries>/<queries><package android:name="local.pico.horizon.vulkan"\/>/;s/远景 Horizon/QA26/' AndroidManifest.xml > "$q/AndroidManifest.xml"
sed -e 's@-c xr.c -o xr.o@-c vk26/qa/xr.c -o vk26/qa/xr.o@;s@-o vk_rt.o@-o vk26/qa/vk_rt.o@' compile.sh >"$q/compile.sh"
sed -i "" "s/-c vk_rt.c/-c rain30\/draw.c/" "$q/compile.sh"
. "$q/compile.sh"
cp lib/arm64-v8a/libopenxr_loader.so "$q/lib/arm64-v8a/"
"$zig" ld.lld -shared -z max-page-size=16384 -soname libhorizon.so "$q/xr.o" "$q/vk_rt.o" lib/arm64-v8a/libopenxr_loader.so libc.so liblog.so libm.so libvulkan.so libandroid.so -o "$q/lib/arm64-v8a/libhorizon.so"
javac --release 8 -classpath "$android:classes" -d "$q/classes" "$q/ViewXR.java"
cp classes/local/pico/horizon/{Home,Crown}*.class "$q/classes/local/pico/horizon/"
cd "$q"
d8 --lib "$android" --min-api 29 --output . classes/local/pico/horizon/*.class
aapt2 link --rename-manifest-package local.pico.horizon.vkqa --manifest AndroidManifest.xml -I "$android" -o raw.apk
zip -q -0 raw.apk classes.dex lib/arm64-v8a/*.so
zipalign -f -P 16 4 raw.apk aligned.apk
apksigner sign --ks ../../local.jks --ks-pass pass:android --out QA.apk aligned.apk
