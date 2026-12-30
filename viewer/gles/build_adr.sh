set -eu
cd "$(dirname "$0")/.."
. ./compile.sh
export PATH=$JAVA_HOME/bin:$PWD/../sdk/android-15:$PATH
android=$PWD/../sdk/android-35/android.jar
mkdir -p classes
python3 materials.py
python3 pack.py >/dev/null
javac --release 8 -classpath "$android" -d classes *.java
d8 --lib "$android" --min-api 29 --output . classes/local/pico/horizon/*.class
export ZIG_GLOBAL_CACHE_DIR=$PWD/cache
zig=$PWD/tool/ziglang/zig
for lib in c log EGL; do
 echo 'void placeholder(void){}' | clang --target=aarch64-linux-android29 -x c -c - -o stub.o
 "$zig" ld.lld -shared -soname lib$lib.so stub.o -o lib$lib.so
done
"$zig" ld.lld -shared -z max-page-size=16384 -soname libhorizon.so xr.o lib/arm64-v8a/libopenxr_loader.so libc.so liblog.so libEGL.so -o lib/arm64-v8a/libhorizon.so
aapt2 link -0 ktx -0 m4a --manifest AndroidManifest.xml -I "$android" -A assets -o raw.apk
zip -qd raw.apk 'assets/*/Bat.*' 'assets/*/Sparrow.*' 'assets/*/Swan.*' 'assets/*/Finch.*' 'assets/*/Wren.*' || test "$?" = 12
zip -q -0 raw.apk classes.dex lib/arm64-v8a/*.so
zipalign -f -P 16 4 raw.apk aligned.apk
if [ ! -e local.jks ]; then keytool -genkeypair -keystore local.jks -alias local -keyalg RSA -validity 5000 -dname CN=Horizon -storepass android -keypass android; fi
apksigner sign --ks local.jks --ks-pass pass:android --out Horizon-0.11.apk aligned.apk
apksigner verify Horizon-0.11.apk
