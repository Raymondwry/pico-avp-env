set -eu
cd "$(dirname "$0")"
mkdir -p Probe.app
cp Probe Probe.app/Probe
cat > Probe.app/Info.plist <<'PL'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>local.pico.reference</string>
<key>CFBundleName</key><string>Probe</string>
<key>CFBundleExecutable</key><string>Probe</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>1</string>
<key>CFBundleShortVersionString</key><string>1</string>
<key>CFBundleSupportedPlatforms</key><array><string>XRSimulator</string></array>
<key>UIDeviceFamily</key><array><integer>7</integer></array>
<key>MinimumOSVersion</key><string>2.1</string>
</dict></plist>
PL
for k in "$@";do
 f=$(find ../../export/environments ../../export/additional -name "$k.reality" -print -quit)
 cp -c "$f" Probe.app/
done
codesign -s - --force Probe.app
