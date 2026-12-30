set -eu
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
cd v35
xcrun -sdk xrsimulator swiftc -module-cache-path "$PWD/cache" -parse-as-library -target arm64-apple-xros2.1-simulator Probe.swift -o Probe
dir=$(xcrun simctl get_app_container booted local.pico.reference app)
for k in Yak Wolf Beluga Jaguar Moose Lobster Mole Hippo Starfish Ibis Jellyfish; do
 xcrun simctl spawn booted "$PWD/Probe" "$dir/$k.reality" >"$k.log" 2>&1 || tail -1 "$k.log"
done
