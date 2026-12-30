set -eu
adb=../platform-tools/adb
pkg=local.pico.horizon.vkqa
"$adb" install --no-incremental -r vk26/qa/QA.apk
"$adb" shell "input keyevent KEYCODE_WAKEUP; am start -S -W -n $pkg/local.pico.horizon.Home --es test Mole/Night --ez capture true" >/dev/null
sleep 1
pid=$("$adb" shell pidof "$pkg")
for tick in $(seq 1 35);do
 "$adb" shell input keyevent KEYCODE_WAKEUP
 sleep 1
 "$adb" logcat -d --pid="$pid" -s Horizon AndroidRuntime >rain30/$1.log
 if grep -q 'rainTest 83 ' rain30/$1.log;then break;fi
done
tail -5 rain30/$1.log
