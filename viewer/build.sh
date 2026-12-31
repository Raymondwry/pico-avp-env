set -eu
cd "$(dirname "$0")"
case "${1:-stage}" in
 stage) if [ "$#" -gt 1 ]; then echo "usage: sh build.sh" >&2; exit 2; fi; exec sh stage/build.sh ;;
 vulkan) ;;
 *) echo "usage: sh build.sh [stage|vulkan]" >&2; exit 2 ;;
esac
. ./compile.sh
export PATH=$JAVA_HOME/bin:$PWD/../sdk/android-15:$PATH
android=$PWD/../sdk/android-35/android.jar
mkdir -p classes
python3 materials.py
python3 pack.py >/dev/null
python3 graph_compile.py
(cd reference && python3 specialize.py)
python3 vk_pack.py
glslangValidator -V post.vert -o assets/vk/post.vert.spv
glslangValidator -V post.frag -o assets/vk/post.frag.spv
glslangValidator -V -DTILE_HDR post.frag -o assets/vk/post_tile.frag.spv
glslangValidator -V static_layer.frag -o assets/vk/static_layer.frag.spv
javac --release 8 -classpath "$android" -d classes *.java
d8 --lib "$android" --min-api 29 --output . classes/local/pico/horizon/*.class
export ZIG_GLOBAL_CACHE_DIR=$PWD/cache
zig=$PWD/tool/ziglang/zig
for lib in c log m vulkan android; do
 echo 'void placeholder(void){}' | clang --target=aarch64-linux-android29 -x c -c - -o stub.o
 "$zig" ld.lld -shared -soname lib$lib.so stub.o -o lib$lib.so
done
"$zig" ld.lld -shared -z max-page-size=16384 -soname libhorizon.so xr.o vk_rt.o lib/arm64-v8a/libopenxr_loader.so libc.so liblog.so libm.so libvulkan.so libandroid.so -o lib/arm64-v8a/libhorizon.so
rm -rf apk_assets
mkdir -p apk_assets
for name in audio maps scene ui vk; do ln -s "../assets/$name" "apk_assets/$name"; done
manifest_dir=$(mktemp -d)
trap 'rm -rf "$manifest_dir"' EXIT
sed 's/android:label="远景 Horizon"/android:label="远景 Vulkan"/' AndroidManifest.xml > "$manifest_dir/AndroidManifest.xml"
aapt2 link --rename-manifest-package local.pico.horizon.vulkan -0 ktx -0 m4a --manifest "$manifest_dir/AndroidManifest.xml" -I "$android" -A apk_assets -o raw.apk
zip -qd raw.apk 'assets/*/Bat.*' 'assets/*/Sparrow.*' 'assets/*/Swan.*' 'assets/*/Finch.*' 'assets/*/Wren.*' || test "$?" = 12
zip -q -0 raw.apk classes.dex lib/arm64-v8a/*.so
zipalign -f -P 16 4 raw.apk aligned.apk
if [ ! -e local.jks ]; then keytool -genkeypair -keystore local.jks -alias local -keyalg RSA -validity 5000 -dname CN=Horizon -storepass android -keypass android; fi
apksigner sign --ks local.jks --ks-pass pass:android --out Horizon-Vulkan.apk aligned.apk
apksigner verify Horizon-Vulkan.apk
