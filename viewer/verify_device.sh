#!/bin/sh
# Cold-start each Home entry. Capture only Horizon logs for the new process.
set -eu
cd "$(dirname "$0")"
adb=../platform-tools/adb
shots=$(mktemp -d)
echo "Screenshots: $shots"
package=local.pico.horizon
if [ "${1:-}" = --vulkan ]; then package=local.pico.horizon.vulkan; shift; fi
"$adb" shell dumpsys package "$package" | grep versionCode
if [ "$#" = 0 ]; then
 set -- Starfish/Day Starfish/Night Jellyfish/Sky
 for s in Beluga Hippo Jaguar Lobster Mole Moose Wolf Yak Ibis; do set -- "$@" "$s/Sky" "$s/Night"; done
fi
failed=0
for path do
 case "$path" in *[!A-Za-z/]*|*/*/*|/*) exit 2;; esac
 "$adb" shell "am start -S -W -n $package/local.pico.horizon.Home --es test $path --ez capture true; input keyevent KEYCODE_WAKEUP" >/dev/null
 sleep 2
 pid=$("$adb" shell pidof "$package" || true)
 echo "TEST $path $pid"
 if [ -z "$pid" ]; then echo FAILED;failed=1;continue;fi
 for t in 1 2 3 4 5 6 7 8 9 10 11 12; do
  logs=$("$adb" logcat -d --pid="$pid" -s Horizon AndroidRuntime)
  if echo "$logs" |grep -qE 'XR error|FATAL EXCEPTION| E Horizon';then break;fi
  if echo "$logs" |grep -q 'first stereo frame' && echo "$logs" |grep -q 'capture ';then break;fi
  if [ "$t" = 5 ]; then "$adb" shell input keyevent KEYCODE_WAKEUP; fi
  sleep 1
 done
 echo "$logs" |grep -E 'vulkan scene|vulkan graphs|first stereo frame|XR error|FATAL EXCEPTION| E Horizon' || true
 if echo "$logs" | awk -v path="$path" '
 / E Horizon|FATAL EXCEPTION|XR error/ {bad=1}
 /loaded maps\// {gles=index($0,"loaded maps/" path ".ktx"); gl=0; active=0}
 gles && /frame GL=0 framebuffer=36053/ {gl=1}
 gles && gl && /first stereo frame submitted/ {ok=1}
 /vulkan maps\// {active=index($0,"vulkan maps/" path ".ktx"); graphs=scene=ready=gles=0}
 active && /vulkan graphs/ {split($(NF-2),g,"/"); graphs=(g[1]==g[2])}
 active && /vulkan scene/ {
   split($(NF-4),d,"/"); split($(NF-2),t,"/")
   scene=(d[1]==d[2] && t[1]==t[2] && d[1]+g[1]>0)
 }
 active && /vulkan swapchain ready/ {ready=1}
 active && graphs && scene && ready && /first stereo frame submitted/ {ok=1}
 END {exit (!ok || bad)}' && echo "$logs" | python3 check_eye.py "$adb" "$path" "$shots";then echo PASS;else echo FAILED;failed=1;fi
done
exit "$failed"
