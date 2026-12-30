set -eu
cd "$(dirname "$0")/.."
adb=../platform-tools/adb
pkg=local.pico.horizon.vulkan
out=vk26/$1;shift
mkdir -p "$out"
"$adb" shell dumpsys package "$pkg" |grep versionCode
for key do
 name=${key%/*}
 "$adb" shell "am start -S -W -n $pkg/local.pico.horizon.Home --es test $key; input keyevent KEYCODE_WAKEUP" >/dev/null
 sleep 2
 pid=$("$adb" shell pidof "$pkg")
 for tick in 1 2 3 4 5 6 7; do "$adb" shell input keyevent KEYCODE_WAKEUP; sleep 1; done
 "$adb" logcat -d --pid="$pid" -s Horizon AndroidRuntime > "$out/$name.log"
 grep -E 'stereo batch|vulkan scene|first stereo|FATAL| E Horizon' "$out/$name.log" |tail -5
done
python3 vk26/stats.py "$out/"*.log
