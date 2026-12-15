# Android

The [quick start](../README.md#android-experimental) covers installation
and first launch. The app runs in landscape on Android 10 or later.
See the [roadmap](roadmap.md#android-experimental) for open device tests.

## Controls

| In the game | Action |
|---|---|
| Tap | Left click |
| Hold for at least 450 ms and release | Right click |
| Drag with one finger | Scroll the map with the right mouse button |
| Pinch or spread two fingers | Send mouse wheel steps for zoom |
| Touch with a third finger | Show or hide the keyboard |
| Android Back | Escape |

The game starts with a larger interface, limited by the screen size.
The launcher and game share a process. Quitting the game closes the app.
Reopen it to return to the launcher or apply settings that need a restart.

## Import and storage

- **GOG installer…** opens the Android file picker. Select the complete
  offline installer for The Settlers IV Gold 2.50.1516. The app copies
  it to its cache, unpacks it and removes the temporary installer.
- **Game folder…** opens the folder picker. Choose the folder above
  `Exe/`. The app copies the game files and skips saves and logs.
- Both paths use `game.new/` in private storage. The launcher checks
  the new copy during translation before replacing `game/`. It can
  restore `game.previous/` if the swap was interrupted.
- The original files stay untouched. Allow space for both the temporary
  copy and the [data folder](../README.md#where-your-saves-logs-and-settings-are).
  Clearing app data removes your saves too.

## On-device compilation

Each APK carries SDL3, the runtime, the recompiler, TinyCC, clang and
lld for one ABI. No game files are needed to build an APK.

1. `ResettleredActivity` copies headers, patches and configs from the
   APK to `tcc/` when the build stamp changes.
2. Android installs the executables as `librecomp.so`, `libclang.so`
   and `liblld.so` in the native library directory. The launcher starts
   each with `posix_spawn`. The recompiler writes C to `gen/`.
3. Up to four clang workers compile the hot functions. lld links them
   against `libmain.so` and the launcher makes `gen/hot/hot.so`
   read-only. TinyCC compiles the remaining code at game start.

## Build on Linux

Install a C compiler, Make, Git, Python 3, curl, tar, binutils, zstd and
JDK 21. Set `JAVA_HOME` and `ANDROID_HOME` to the JDK and Android SDK
directories. With the SDK command-line tools installed, run from the
repository root.

```sh
"$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager" \
    "platforms;android-37.0" "build-tools;36.0.0" "ndk;30.0.16248370" "cmake;4.1.2"
tools/android.sh
```

- The default builds both debug APKs. Use `tools/android.sh arm64-v8a`
  or `tools/android.sh x86_64` for one device. Use
  `BUILD_TYPE=release tools/android.sh` for both release APKs.
- `make android-assets` prepares the files shared with the desktop
  launcher. The script downloads SDL3 and uses its Gradle wrapper.
  `tools/android-clang.py` caches Termux packages under
  `build/android/clang-cache/` and checks their SHA-256 hashes against
  the package index.
- `tools/check-android.py` checks each APK's ABI, native tools and assets.
  Find the files in `build/android/gradle/app/outputs/apk/<type>/`.

For a test device, substitute its serial from `adb devices` and its ABI.

```sh
adb -s SERIAL install -r build/android/gradle/app/outputs/apk/debug/app-x86_64-debug.apk
adb -s SERIAL logcat -s ReSettlered4
```

## Signing and updates

Android builds are local only. Set `VERSION` and `VERSION_CODE` to
override the default git revision and version code 1.

| ABI | Filename |
|---|---|
| arm64-v8a | `app-arm64-v8a-release.apk` |
| x86_64 | `app-x86_64-release.apk` |

Both use the app ID `io.github.fthomys.resettlered4`. Keep the signing
key across builds so Android can update the app in place.

Set `S4R_KEYSTORE` to the absolute path of a JKS with alias `resettlered`
and `S4R_KEYSTORE_PASSWORD` to the password for both the store and key.
Without a keystore both build types use the Android debug key.
Builds without `VERSION` skip update checks.
