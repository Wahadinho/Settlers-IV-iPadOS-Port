#!/usr/bin/env bash
set -euo pipefail

GAME_INPUT="${1:-}"
if [ -z "$GAME_INPUT" ]; then
    echo "Usage: ./build_ios_ipa.sh /path/to/setup_the_settlers_4_gold.exe_or_game_folder"
    exit 1
fi

PORT_DIR="$(cd "$(dirname "$0")" && pwd)"
UPSTREAM_DIR="$PORT_DIR/upstream"
UPSTREAM_COMMIT="$(git -C "$PORT_DIR" rev-parse HEAD 2>/dev/null || echo 'main')"

echo "==> [1/6] Cloning upstream fthomys/ReSettlered4 and applying iPadOS patch..."
if [ ! -d "$UPSTREAM_DIR/.git" ]; then
    git clone https://github.com "$UPSTREAM_DIR"
fi
git -C "$UPSTREAM_DIR" reset --hard HEAD
git -C "$UPSTREAM_DIR" clean -fd
git -C "$UPSTREAM_DIR" apply "$PORT_DIR/patches/ios-port.patch"

rm -rf "$UPSTREAM_DIR/ios"
cp -R "$PORT_DIR/ios" "$UPSTREAM_DIR/ios"
mkdir -p "$UPSTREAM_DIR/ios/Resources" "$UPSTREAM_DIR/ios/Assets.xcassets/AppIcon.appiconset"
cp -f "$PORT_DIR/Launcher"/*.{jpg,jpeg} "$UPSTREAM_DIR/ios/Resources/" 2>/dev/null || true
cp -f "$UPSTREAM_DIR/third_party/cinzel/Cinzel-Black.ttf" "$UPSTREAM_DIR/ios/Resources/"

echo "==> [2/6] Slicing AppIcon sizes from icon.png..."
sips -z 120 120 "$PORT_DIR/icon.png" --out "$UPSTREAM_DIR/ios/Assets.xcassets/AppIcon.appiconset/icon-60@2x.png" >/dev/null
sips -z 180 180 "$PORT_DIR/icon.png" --out "$UPSTREAM_DIR/ios/Assets.xcassets/AppIcon.appiconset/icon-60@3x.png" >/dev/null
sips -z 152 152 "$PORT_DIR/icon.png" --out "$UPSTREAM_DIR/ios/Assets.xcassets/AppIcon.appiconset/icon-76@2x.png" >/dev/null
sips -z 167 167 "$PORT_DIR/icon.png" --out "$UPSTREAM_DIR/ios/Assets.xcassets/AppIcon.appiconset/icon-83.5@2x.png" >/dev/null
sips -z 1024 1024 "$PORT_DIR/icon.png" --out "$UPSTREAM_DIR/ios/Assets.xcassets/AppIcon.appiconset/icon-1024.png" >/dev/null

echo "==> [3/6] Building host recompiler & translating game modules..."
cd "$UPSTREAM_DIR"
make recomp
rm -rf orig gen
if [ -f "$GAME_INPUT" ]; then
    cc -O2 -Iruntime -Icommon -Ithird_party/stb runtime/inno.c common/compat.c \
       build/third_party/lzma/LzmaDec.o build/third_party/tinf/*.o \
       $(pkg-config --cflags --libs sdl3) -x c -o build/unpack_gog - << 'CEOF'
#include <stdio.h>
#include "inno.h"
int main(int argc, char **argv) {
    char err[512] = {0};
    if (!inno_unpack(argv[1], argv[2], NULL, err, sizeof(err))) {
        fprintf(stderr, "Unpack error: %s\n", err);
        return 1;
    }
    return 0;
}
CEOF
    ./build/unpack_gog "$GAME_INPUT" ./orig
else
    ln -s "$GAME_INPUT" ./orig
fi

./build/recomp/recomp orig gen config
make build/version.h build/fonts.c build/icon.c

python3 - << 'PEOF'
with open("gen/funcs.h", "r") as f:
    s = f.read()
s = s.replace('void f(void) __attribute__((weak, alias(#f "_orig")));',
              'void f##_orig(void); void __attribute__((weak)) f(void) { f##_orig(); }')
with open("gen/funcs.h", "w") as f:
    f.write(s)
PEOF

echo "==> [4/6] Preparing SDL3 for iOS arm64..."
if [ ! -f "third_party/SDL3-ios-build/libSDL3.a" ]; then
    if [ ! -d "third_party/SDL3-ios-src" ]; then
        git clone --depth 1 --branch release-3.4.22 https://github.com third_party/SDL3-ios-src
    fi
    cmake -S third_party/SDL3-ios-src -B third_party/SDL3-ios-build -G Xcode \
      -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 \
      -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF
    xcodebuild -project third_party/SDL3-ios-build/SDL3.xcodeproj -scheme SDL3-static \
      -configuration Release -sdk iphoneos CODE_SIGNING_ALLOWED=NO -jobs $(sysctl -n hw.ncpu)
    cp third_party/SDL3-ios-build/Release-iphoneos/libSDL3.a third_party/SDL3-ios-build/libSDL3.a
fi

echo "==> [5/6] Building iPadOS arm64 binary..."
cmake -S ios -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0
xcodebuild -project build-ios/ReSettlered4_iOS.xcodeproj -scheme ReSettlered4 -configuration Release -sdk iphoneos \
  CODE_SIGN_IDENTITY="" CODE_SIGNING_REQUIRED=NO CODE_SIGNING_ALLOWED=NO -jobs $(sysctl -n hw.ncpu)

echo "==> [6/6] Packaging Settlers_IV_iPadOS_v1.0.0.ipa..."
APP_PATH="build-ios/Release-iphoneos/ReSettlered4.app"
if command -v ldid >/dev/null 2>&1; then
    ldid -Sios/entitlements.plist "$APP_PATH/ReSettlered4"
else
    codesign -s - --force --entitlements ios/entitlements.plist "$APP_PATH"
fi
rm -rf build-ios/Payload "$PORT_DIR/Settlers_IV_iPadOS_v1.0.0.ipa"
mkdir -p build-ios/Payload
cp -R "$APP_PATH" build-ios/Payload/
(cd build-ios && zip -qr "$PORT_DIR/Settlers_IV_iPadOS_v1.0.0.ipa" Payload)
echo "Done: $PORT_DIR/Settlers_IV_iPadOS_v1.0.0.ipa"
