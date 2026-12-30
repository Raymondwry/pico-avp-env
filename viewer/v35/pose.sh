set -eu
sed "/XrQuaternionf q = v\\[i\\].pose.orientation;/a\\
                    if(capture) q=(XrQuaternionf){$1};
" xr.c >v34/pose.c
sh v34/native.sh
sh v35/deploy.sh assets/vk/post.frag.spv lib/arm64-v8a/libhorizon.so
