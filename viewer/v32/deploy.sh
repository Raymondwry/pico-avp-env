set -eu
export JAVA_HOME=$PWD/../sdk/amazon-corretto-17.jdk/Contents/Home
export PATH=$JAVA_HOME/bin:$PWD/../sdk/android-15:$PWD/../platform-tools:$PATH
cp v32/base.apk v32/work.apk
zip -qd v32/work.apk 'META-INF/*' || true
zip -q -0 v32/work.apk "$@"
(cd v32/stage && zip -q -0 ../work.apk assets/vk/Starfish/draws.bin assets/patch/Starfish/mesh/*.bin)
zipalign -f -P 16 4 v32/work.apk v32/aligned.apk
apksigner sign --ks local.jks --ks-pass pass:android --out v32/updated.apk v32/aligned.apk
adb install-multiple --no-incremental -r -p local.pico.horizon.vulkan v32/updated.apk
