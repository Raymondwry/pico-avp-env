#!/bin/sh
# Usage: sh reference/run.sh <booted simulator UDID> Jaguar Wolf
set -eu
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
cd "$(dirname "$0")"
device=$1
shift
sh build.sh
sh make_app.sh "$@"
xcrun simctl install "$device" Probe.app
dir=$(xcrun simctl get_app_container "$device" local.pico.reference app)
: > installed.log
for key in "$@";do
 xcrun simctl spawn "$device" "$dir/Probe" "$dir/$key.reality" >>installed.log 2>&1
 if [ -f "$dir/$key.reality.bgra" ];then cp "$dir/$key.reality.bgra" .;fi
done
