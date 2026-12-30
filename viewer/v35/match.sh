set -eu
sed '/XrVector3f p = v\[i\].pose.position;/a\
                    if(capture){q=(XrQuaternionf){0,0,0,1}; p=(XrVector3f){0,0,0};}
 /projection(proj, v\[i\]/a\
                    if(capture){proj[0]=1.1119207f;proj[5]=-1.48256097f;proj[8]=proj[9]=0;}
' xr.c >v34/pose.c
sh v34/native.sh
sh v35/deploy.sh assets/vk/post.frag.spv lib/arm64-v8a/libhorizon.so
sh verify_device.sh Beluga/Sky Wolf/Sky Jaguar/Sky Hippo/Sky Mole/Sky Moose/Sky Lobster/Sky Yak/Sky Starfish/Day Ibis/Sky Jellyfish/Sky > /tmp/match35.log 2>&1
