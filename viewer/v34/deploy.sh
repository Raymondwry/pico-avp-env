set -eu
export JAVA_HOME=$PWD/../sdk/amazon-corretto-17.jdk/Contents/Home
export PATH=$JAVA_HOME/bin:$PWD/../sdk/android-15:$PWD/../platform-tools:$PATH
cp v33/updated.apk v34/work.apk
zip -qd v34/work.apk 'META-INF/*' || true
zip -q -0 v34/work.apk "$@"
zipalign -f -P 16 4 v34/work.apk v34/aligned.apk
apksigner sign --ks local.jks --ks-pass pass:android --out v34/updated.apk v34/aligned.apk
adb install-multiple --no-incremental -r -p local.pico.horizon.vulkan v34/updated.apk
