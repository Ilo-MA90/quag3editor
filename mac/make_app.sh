#!/bin/bash
# Builds "Quagmire 3.app" (with SDL2 inside it) and "Quagmire 3.dmg" in dist/. Runs on a Mac after `make`.
set -euo pipefail
cd "$(dirname "$0")/.."
APP="dist/Quagmire 3.app"
rm -rf dist
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources" "$APP/Contents/Frameworks"
cp quagmire3 "$APP/Contents/MacOS/Quagmire3"
cp mac/Info.plist "$APP/Contents/"
V=$(sed -n 's/.*kBuild = "v\([0-9.]*\)".*/\1/p' src/app.cpp)   # (the version the game shows, kBuild in src/app.cpp)
[ -n "$V" ] && plutil -replace CFBundleShortVersionString -string "$V" "$APP/Contents/Info.plist"

# icon
mkdir -p dist/icon.iconset
for s in 16 32 128 256 512; do
  sips -z $s $s mac/icon.png --out "dist/icon.iconset/icon_${s}x${s}.png" >/dev/null
  sips -z $((s * 2)) $((s * 2)) mac/icon.png --out "dist/icon.iconset/icon_${s}x${s}@2x.png" >/dev/null
done
iconutil -c icns dist/icon.iconset -o "$APP/Contents/Resources/Quagmire3.icns"

# SDL2 is normally built into the program (static). If it was linked as a separate library, put that inside the app.
SDL=$(otool -L quagmire3 | awk '/libSDL2/ {print $1; exit}')
if [ -n "$SDL" ]; then
  NAME=$(basename "$SDL")
  cp "$SDL" "$APP/Contents/Frameworks/$NAME"
  chmod u+w "$APP/Contents/Frameworks/$NAME"
  install_name_tool -id "@executable_path/../Frameworks/$NAME" "$APP/Contents/Frameworks/$NAME"
  install_name_tool -change "$SDL" "@executable_path/../Frameworks/$NAME" "$APP/Contents/MacOS/Quagmire3"
  codesign --force --sign - "$APP/Contents/Frameworks/$NAME"
else
  echo "SDL2 is built into the program"
fi
if otool -L "$APP/Contents/MacOS/Quagmire3" | grep -q /opt/homebrew; then echo "The program needs Homebrew libraries:"; otool -L "$APP/Contents/MacOS/Quagmire3"; exit 1; fi
otool -l "$APP/Contents/MacOS/Quagmire3" | grep -A4 LC_BUILD_VERSION | grep minos || true   # shows the oldest macOS it runs on

# sign for this Mac only (no Apple developer account): needed for Apple Silicon to run it
codesign --force --sign - "$APP"
codesign --verify --verbose "$APP"


# disk image with a shortcut to Applications
mkdir -p dist/dmg && cp -R "$APP" dist/dmg/ && ln -s /Applications dist/dmg/Applications
for i in 1 2 3; do   # hdiutil is sometimes busy on GitHub's Macs: try again
  hdiutil create -volname "Quagmire 3" -srcfolder dist/dmg -ov -format UDZO "dist/Quagmire 3.dmg" && break
  echo "hdiutil failed (try $i of 3) - waiting 10 s"; sleep 10
done
test -f "dist/Quagmire 3.dmg"
ls -la dist
