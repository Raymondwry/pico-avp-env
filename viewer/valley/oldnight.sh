set -eu
adb=../platform-tools/adb
pkg=local.pico.horizon.vkqa
out=vk29/$1;mkdir -p "$out"
if [ "$1" != old ];then "$adb" shell pm enable local.pico.horizon.vkqa; "$adb" install --no-incremental -r vk26/qa/QA.apk;fi
"$adb" shell "input keyevent KEYCODE_WAKEUP; am start -S -W -n $pkg/local.pico.horizon.Home --es test Ibis/Night --ez capture true" >/dev/null
sleep 2
pid=$("$adb" shell pidof "$pkg")
for i in 1 2 3 4 5; do "$adb" shell input keyevent KEYCODE_WAKEUP; sleep 1; done
"$adb" logcat -d --pid="$pid" -s Horizon AndroidRuntime >"$out/log"
grep -E 'capture |eye 0|error| E Horizon|vulkan scene|eye gaze active=1' "$out/log"|tail -7
python3 vk26/stats.py "$out/log"
path=$(awk '/capture .*bgra/{print $NF}' "$out/log"|tail -1)
test -n "$path"
"$adb" exec-out cat "$path" > "$out/eye.bgra"
PYTHONPATH=imgtools python3 vk29/show.py "$out" "$path"
