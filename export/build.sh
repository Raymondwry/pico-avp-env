set -eu
app=Payload/Scenery.app
for lib in UIKit Foundation libSystem objc; do
 path=/System/Library/Frameworks/$lib.framework/$lib
 case $lib in
 UIKit) symbols='_UIApplicationMain, _OBJC_CLASS_$_UILabel, _OBJC_CLASS_$_UIViewController, _OBJC_CLASS_$_UIWindow';;
 Foundation) symbols='_NSSetUncaughtExceptionHandler, _NSLog, _OBJC_CLASS_$_NSThread, _OBJC_CLASS_$_NSFileManager, _OBJC_CLASS_$_NSObject, _OBJC_METACLASS_$_NSObject, ___CFConstantStringClassReference';;
 libSystem) path=/usr/lib/libSystem.B.dylib; symbols='_open, _read, _lseek, ___error, _getpid, _opendir, _readdir, _closedir, _lstat, _snprintf, _signal, ___snprintf_chk, ___vsnprintf_chk, _bzero, _memset, _write, _vsnprintf, _close, _connect, _dprintf, _socket, _strcasestr, ___stack_chk_fail, ___stack_chk_guard, dyld_stub_binder';;
 objc) path=/usr/lib/libobjc.A.dylib; symbols='__objc_empty_cache, _objc_alloc, _objc_autoreleasePoolPop, _objc_autoreleasePoolPush, _objc_getProperty, _objc_msgSend, _objc_opt_new, _objc_release, _objc_retainAutoreleasedReturnValue, _objc_setProperty_atomic, _objc_storeStrong, _objc_retain, _objc_retainAutoreleaseReturnValue';;
 esac
 cat > lib$lib.tbd <<END
--- !tapi-tbd
tbd-version: 4
targets: [ arm64-xros ]
install-name: '$path'
exports:
  - targets: [ arm64-xros ]
    symbols: [ $symbols ]
...
END
done
clang -target arm64-apple-xros2.0 -nostdlib -fobjc-arc -L. scenery.m -lUIKit -lFoundation -llibSystem -lobjc -o $app/Scenery
codesign -fs - "$app"
codesign --verify "$app"
zip -qr EnvExport.ipa Payload
