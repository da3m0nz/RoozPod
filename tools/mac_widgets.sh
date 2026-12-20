#!/bin/bash
# Puts RoozPod's widgets for the macOS widget gallery (mac/widgets, WidgetKit in Swift) into a
# built RoozPod.app as Contents/PlugIns/RoozPodWidgets.appex, for Apple silicon and Intel, then
# signs the extension (sandboxed, as WidgetKit requires) and the app again, ad hoc.
# usage: tools/mac_widgets.sh path/to/RoozPod.app version
set -euo pipefail
app="$1"; version="$2"
root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
for arch in arm64 x86_64; do
  xcrun swiftc -target "$arch-apple-macos12.0" -parse-as-library -application-extension -O -module-name RoozPodWidgets \
    "$root/mac/widgets/RoozPodWidgets.swift" -framework WidgetKit -framework SwiftUI -o "$work/RoozPodWidgets-$arch"
done
appex="$app/Contents/PlugIns/RoozPodWidgets.appex"
rm -rf "$appex"
mkdir -p "$appex/Contents/MacOS" "$appex/Contents/Resources"
xcrun lipo -create "$work/RoozPodWidgets-arm64" "$work/RoozPodWidgets-x86_64" -output "$appex/Contents/MacOS/RoozPodWidgets"
for f in Vazirmatn-Regular.ttf Vazirmatn-Bold.ttf Doran-Bold.ttf OFL.txt; do cp "$root/assets/$f" "$appex/Contents/Resources/"; done
cat > "$appex/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleExecutable</key><string>RoozPodWidgets</string>
  <key>CFBundleName</key><string>RoozPodWidgets</string>
  <key>CFBundleDisplayName</key><string>روزپاد</string>
  <key>CFBundleIdentifier</key><string>io.github.da3m0nz.RoozPod.Widgets</string>
  <key>CFBundlePackageType</key><string>XPC!</string>
  <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
  <key>CFBundleVersion</key><string>$version</string>
  <key>CFBundleShortVersionString</key><string>$version</string>
  <key>CFBundleSupportedPlatforms</key><array><string>MacOSX</string></array>
  <key>LSMinimumSystemVersion</key><string>12.0</string>
  <key>NSHumanReadableCopyright</key><string>© YoRHa Software</string>
  <key>NSExtension</key><dict><key>NSExtensionPointIdentifier</key><string>com.apple.widgetkit-extension</string></dict>
</dict>
</plist>
PLIST
codesign --force --sign - --entitlements "$root/mac/widgets/RoozPodWidgets.entitlements" "$appex"
codesign --force --sign - "$app"
rm -rf "$work"
