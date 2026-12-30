set -eu
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
cd v35
xcrun -sdk xrsimulator swiftc -module-cache-path "$PWD/cache" -parse-as-library -target arm64-apple-xros2.1-simulator DownProbe.swift -o DownProbe
dir=$(xcrun simctl get_app_container booted local.pico.reference app)
for k in Yak; do
 xcrun simctl spawn booted "$PWD/DownProbe" "$dir/$k.reality" >"$k.down.log" 2>&1 || tail -1 "$k.down.log"
done
