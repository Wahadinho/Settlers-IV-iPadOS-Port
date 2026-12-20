# Building Settlers IV for iPadOS from Source

This guide covers setting up the macOS build environment, cloning the repositories via GitHub CLI (`gh`), translating the original game executable into static C code, and packaging `Settlers_IV_iPadOS_v1.0.0.ipa`.

## 1. Prerequisites (macOS)

Install **Xcode** (15.0 or newer with iOS SDK), **Homebrew**, and the required CLI tools:

```bash
xcode-select --install
brew install cmake gh sdl3
```

Optional (for direct entitlement injection without ad-hoc `codesign`):

```bash
brew install ldid
```

## 2. Clone the Repositories via `gh`

Clone this port repository and the upstream static recompiler using GitHub CLI:

```bash
gh repo clone Wahadinho/Settlers-IV-iPadOS-Port
cd Settlers-IV-iPadOS-Port
gh repo clone fthomys/ReSettlered4 upstream
```

## 3. Automated Build (Recommended)

You can build the entire `.ipa` in a single command by passing either your **GOG offline installer (`.exe`)** or an already extracted **The Settlers IV: Gold Edition (v2.50.1516)** folder:

```bash
./build_ios_ipa.sh /path/to/setup_the_settlers_4_gold_2.50.1516.exe
```

When finished, `Settlers_IV_iPadOS_v1.0.0.ipa` is generated in the root of `Settlers-IV-iPadOS-Port`.

## 4. Manual Step-by-Step Build

If you prefer running each stage manually or modifying the iOS source files:

### Step A — Apply iPadOS Patches & Copy iOS Layer

```bash
git -C upstream apply ../patches/ios-port.patch
cp -R ios upstream/ios
mkdir -p upstream/ios/Resources upstream/ios/Assets.xcassets/AppIcon.appiconset
cp -f Launcher/*.{jpg,jpeg} upstream/ios/Resources/
cp -f upstream/third_party/cinzel/Cinzel-Black.ttf upstream/ios/Resources/
```

### Step B — Slice AppIcon Sizes

Generate all required iPhone and iPad icon sizes from `icon.png` before compiling:

```bash
sips -z 120 120 icon.png --out upstream/ios/Assets.xcassets/AppIcon.appiconset/icon-60@2x.png
sips -z 180 180 icon.png --out upstream/ios/Assets.xcassets/AppIcon.appiconset/icon-60@3x.png
sips -z 152 152 icon.png --out upstream/ios/Assets.xcassets/AppIcon.appiconset/icon-76@2x.png
sips -z 167 167 icon.png --out upstream/ios/Assets.xcassets/AppIcon.appiconset/icon-83.5@2x.png
sips -z 1024 1024 icon.png --out upstream/ios/Assets.xcassets/AppIcon.appiconset/icon-1024.png
```

### Step C — Translate x86 Modules to Static C (`gen/`)

Build the host recompiler, unpack the GOG offline installer into `orig/`, and translate all 22 game DLL/EXE modules into static C files:

```bash
cd upstream
make recomp
./build/recomp/recomp orig gen config
make build/version.h build/fonts.c build/icon.c
```

Replace GCC function aliases in `gen/funcs.h` with Darwin Mach-O weak wrappers:

```bash
python3 -c '
p = "gen/funcs.h"
s = open(p).read().replace("void f(void) __attribute__((weak, alias(#f \"_orig\")));",
                           "void f##_orig(void); void __attribute__((weak)) f(void) { f##_orig(); }")
open(p, "w").write(s)
'
```

### Step D — Build SDL3 Static Library for iOS (`arm64`)

```bash
gh repo clone libsdl-org/SDL third_party/SDL3-ios-src -- --depth 1 --branch release-3.4.22
cmake -S third_party/SDL3-ios-src -B third_party/SDL3-ios-build -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 \
  -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF
xcodebuild -project third_party/SDL3-ios-build/SDL3.xcodeproj -scheme SDL3-static \
  -configuration Release -sdk iphoneos CODE_SIGNING_ALLOWED=NO -jobs \$(sysctl -n hw.ncpu)
cp third_party/SDL3-ios-build/Release-iphoneos/libSDL3.a third_party/SDL3-ios-build/libSDL3.a
```

### Step E — Generate Xcode Project, Compile & Package `.ipa`

```bash
cmake -S ios -B build-ios -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0

xcodebuild -project build-ios/ReSettlered4_iOS.xcodeproj -scheme ReSettlered4 \
  -configuration Release -sdk iphoneos \
  CODE_SIGN_IDENTITY="" CODE_SIGNING_REQUIRED=NO CODE_SIGNING_ALLOWED=NO \
  -jobs \$(sysctl -n hw.ncpu)

APP_PATH="build-ios/Release-iphoneos/ReSettlered4.app"
codesign -s - --force --entitlements ios/entitlements.plist "\$APP_PATH"
mkdir -p build-ios/Payload
cp -R "\$APP_PATH" build-ios/Payload/
(cd build-ios && zip -qr ../Settlers_IV_iPadOS_v1.0.0.ipa Payload)
```
