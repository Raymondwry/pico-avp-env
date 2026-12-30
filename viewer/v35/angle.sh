set -eu
sed '/XrVector3f p = v\[i\].pose.position;/a\
                    if(capture){q=(XrQuaternionf){-.55f,-.31f,-.24f,.7374f}; p=(XrVector3f){0,0,0};}
 /projection(proj, v\[i\]/a\
                    if(capture){proj[0]=1.1119207f;proj[5]=-1.48256097f;proj[8]=proj[9]=0;}
' xr.c >v34/pose.c
sh v34/native.sh
sh v35/deploy.sh assets/vk/post.frag.spv lib/arm64-v8a/libhorizon.so
sh verify_device.sh Yak/Night Yak/Sky > /tmp/angle35.log 2>&1
