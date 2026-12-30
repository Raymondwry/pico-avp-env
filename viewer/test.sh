set -eu
for scene in Jaguar Moose Beluga Hippo Yak Mole Lobster Ibis Jellyfish Wolf Starfish; do
 for mode in Night Sky; do
 if [ "$scene/$mode" = Jellyfish/Night ];then continue;fi
 if [ "$scene" = Starfish ];then mode=$([ "$mode" = Night ]&&echo Night||echo Day);fi
 echo "$scene/$mode"
 adb shell "input keyevent KEYCODE_WAKEUP; am start -S -n local.pico.horizon/.Home --es test $scene/$mode >/dev/null; sleep 2; p=\$(pidof local.pico.horizon); if [ -n \"\$p\" ]; then logcat -d --pid=\$p -s Horizon | grep -E 'parts|frame GL|error|Exception|exit|result|state 5' | tail -6; fi"
 done
done
