set -eu
export ZIG_GLOBAL_CACHE_DIR=$PWD/cache
. v34/compile.sh
"$zig" ld.lld -shared -z max-page-size=16384 -soname libhorizon.so xr.o vk_rt.o lib/arm64-v8a/libopenxr_loader.so libc.so liblog.so libm.so libvulkan.so libandroid.so -o lib/arm64-v8a/libhorizon.so
