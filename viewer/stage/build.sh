#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
export JAVA_HOME=$PWD/../sdk/amazon-corretto-17.jdk/Contents/Home
export PATH=$JAVA_HOME/bin:$PWD/../sdk/android-15:$PATH
export ANDROID_HOME=${ANDROID_HOME:-$PWD/../sdk}
gradle=${GRADLE:-$PWD/../sdk/gradle-8.11.1/bin/gradle}
zig=$PWD/tool/ziglang/zig
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
mkdir -p "$out/lib/arm64-v8a" "$out/assets"
[ "$#" -eq 0 ] || { echo "usage: sh stage/build.sh" >&2; exit 2; }
mkdir -p dist
target=dist/Horizon.apk
glslangValidator -V stage/resolve.frag -o "$out/assets/resolve.spv"
spirv-val "$out/assets/resolve.spv"
"$zig" cc -target aarch64-linux-musl -fPIC -O2 -fno-builtin -include time.h -Iinc/vulkan -I. -I"$JAVA_HOME/include" -I"$JAVA_HOME/include/darwin" -c stage/renderer.c -o "$out/stage.o"
"$zig" ld.lld -shared -z max-page-size=16384 -soname libhorizon_stage.so "$out/stage.o" libandroid.so libvulkan.so libc.so liblog.so libm.so -o "$out/lib/arm64-v8a/libhorizon_stage.so"
# Merge PICO Spatial UI's resources, manifest providers and Compose runtime
# before streaming the large scene packs into the unsigned APK.
"$gradle" -p stage --project-cache-dir "$PWD/cache/stage/gradle" assembleRelease
cp cache/stage/build/outputs/apk/release/*-unsigned.apk "$out/raw.apk"
(cd "$out" && zip -q -0 raw.apk lib/arm64-v8a/libhorizon_stage.so assets/resolve.spv)
python3 stage/optimize_materials.py Horizon.apk "$out/optimized"
python3 - "$out/raw.apk" "$out/optimized" <<'PY'
import zipfile,sys,shutil
from pathlib import Path
# Android expects classic ZIP. Its offsets are unsigned, unlike Python's
# conservative 2 GiB default. Reserve headroom for alignment and signing.
zipfile.ZIP64_LIMIT=0xff000000
def copy(src,dst,item):
 override=Path(sys.argv[2])/item.filename
 with (override.open("rb") if override.is_file() else src.open(item)) as reader,dst.open(item.filename,'w') as writer:
  shutil.copyfileobj(reader,writer,1024*1024)
with zipfile.ZipFile(sys.argv[1],'a',allowZip64=False) as dst,zipfile.ZipFile('Horizon.apk') as src:
 keys=[line.split()[0] for line in src.read('assets/catalog.txt').decode().splitlines() if line.strip()]
 if len(keys)!=9 or len(set(keys)|{'Wolf','Yak'})!=11:raise ValueError('Expected 11 environments')
 for item in src.infolist():
  if item.filename.startswith(('assets/maps/', 'assets/scene/')) and item.filename.split('/')[2] in keys:
   continue
  if item.filename.startswith('assets/'):copy(src,dst,item)
 for mode in ('day','night'):
  for shader in sorted((Path(sys.argv[2])/'assets/vk'/mode).glob('*.frag.spv')):
   dst.write(shader,shader.relative_to(sys.argv[2]),compress_type=zipfile.ZIP_STORED)
 for key in keys+['Wolf','Yak']:
  dst.getinfo(f'assets/ui/{key}.jpg')
  dst.getinfo(f'assets/vk/{key}/draws.bin')
  marker=Path(sys.argv[2])/f'assets/vk/{key}/static'
  if marker.is_file():dst.write(marker,marker.relative_to(sys.argv[2]))
  if key in ('Wolf','Yak'):
   dst.getinfo(f'assets/scene/{key}/scene.json')
   dst.getinfo(f'assets/maps/{key}/'+'Sky.ktx')
   dst.getinfo(f'assets/maps/{key}/Night.ktx')
PY
zipalign -P 16 4 "$out/raw.apk" "$out/aligned.apk"
apksigner sign --ks local.jks --ks-pass env:HORIZON_KS_PASS --out "$out/test.apk" "$out/aligned.apk"
apksigner verify "$out/test.apk"
zipalign -c -P 16 4 "$out/test.apk"
mv "$out/test.apk" "$target"
echo "$PWD/$target"
