set -eu
sed '/XrQuaternionf q = v\[i\].pose.orientation;/a\
                    if(capture) q=(XrQuaternionf){.11f,0,0,.9939317f};
' xr.c >v34/pose.c
sed 's/-c xr.c/-c v34\/pose.c/' compile.sh >v34/compile.sh
sed 's@\./compile.sh@v34/compile.sh@' v32/native.sh >v34/native.sh
sh v34/native.sh
sh v34/deploy.sh assets/vk/*/night/*.frag.spv lib/arm64-v8a/libhorizon.so
sh verify_device.sh Yak/Night Jaguar/Night
