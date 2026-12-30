set -eu
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
cd "$(dirname "$0")"
xcrun -sdk xrsimulator swiftc -module-cache-path "$PWD/cache" -parse-as-library -target arm64-apple-xros2.1-simulator Probe.swift -o Probe
