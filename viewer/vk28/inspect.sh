set -eu
cd "$(dirname "$0")/.."
adb=../platform-tools/adb
pkg=local.pico.horizon.vulkan
"$adb" shell dumpsys package "$pkg"|grep versionCode
pid=$("$adb" shell pidof "$pkg")
"$adb" logcat -d --pid="$pid" -s Horizon AndroidRuntime >vk28/device.log
grep -E 'eye gaze binding|stereo batch|first stereo|capture /|eye 0 |eye 1 |vulkan scene|FATAL| E Horizon' vk28/device.log|tail -14
echo "Valid gaze activations"
grep -c 'eye gaze active=1' vk28/device.log || true
python3 vk26/stats.py vk28/device.log
