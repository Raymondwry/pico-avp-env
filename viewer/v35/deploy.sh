set -eu
export JAVA_HOME=$PWD/../sdk/amazon-corretto-17.jdk/Contents/Home
export PATH=$JAVA_HOME/bin:$PWD/../sdk/android-15:$PWD/../platform-tools:$PATH
cp v34/updated.apk v35/work.apk
zip -qd v35/work.apk 'META-INF/*' || true
zip -q -0 v35/work.apk "$@"
(cd v35/bindings && zip -q -0 ../work.apk assets/vk/*/draws.bin)
zipalign -f -P 16 4 v35/work.apk v35/aligned.apk
apksigner sign --ks local.jks --ks-pass pass:android --out v35/updated.apk v35/aligned.apk
adb install-multiple --no-incremental -r -p local.pico.horizon.vulkan v35/updated.apk
