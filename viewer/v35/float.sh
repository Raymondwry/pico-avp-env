set -eu
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
cd v35
xcrun -sdk xrsimulator swiftc -module-cache-path "$PWD/cache" -parse-as-library -target arm64-apple-xros2.1-simulator FloatProbe.swift -o FloatProbe
dir=$(xcrun simctl get_app_container booted local.pico.reference app)
for k in Yak Starfish Lobster Beluga; do
 xcrun simctl spawn booted "$PWD/FloatProbe" "$dir/$k.reality" >"$k.float.log" 2>&1 || tail -1 "$k.float.log"
done
