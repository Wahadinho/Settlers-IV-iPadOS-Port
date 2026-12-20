# Troubleshooting Guide

Common issues and solutions when sideloading, installing game assets, or compiling **Settlers IV** for iPadOS.

## 1. Sideloading & Installation Issues

- **App fails to install ("Invalid Bundle Identifier"):**
  Ensure `CFBundleIdentifier` in `ios/Info.plist` is set strictly to `https://vrkutak.com.siv` without any `http://` or `https://` prefix or URL schemes.
- **Black screen on launch:**
  Make sure you are running iPadOS 15.0 or newer and launching the app in full screen (landscape). If using **LiveContainer** or **SideStore**, ensure `UILaunchScreen` is present in `Info.plist` (included by default in v1.0.0).
- **"Cannot reserve the 4 GiB guest address space" error:**
  This occurs if the page-table memory patch (`#if __SIZEOF_POINTER__ == 4 || defined(__IPHONEOS__)` in `runtime/cpu.h`) was not applied. Re-apply `patches/ios-port.patch` and rebuild so the runtime uses dynamic `mmap` page tables instead of a fixed `MEMBASE`.

## 2. Game Files & GOG Installer Extraction

- **Status badge stays orange ("NO GAME FILES — SELECT GOG .EXE"):**
  The runtime verifies the exact SHA-256 hash of `Exe/S4_Main.exe` from **The Settlers IV: Gold Edition (GOG v2.50.1516)**. Make sure the extracted folders (`Exe/`, `Gfx/`, `Snd/`, `Map/`, `Config/`, `Video/`, `game.lib`, `gfx.lib`) sit directly inside `On My iPad/Settlers IV/` and not nested inside an extra subfolder.
- **File picker hangs or shows empty "Recents" in certain sideloaders:**
  Tap **Browse** at the bottom of the iOS file picker and navigate manually to **On My iPad** or **iCloud Drive** to select `setup_the_settlers_4_gold_2.50.1516.exe`. Ensure you have at least 1.5 GB of free storage on your iPad (`asCopy:YES` temporarily stages the 723 MB installer before extracting and deleting the temporary copy).
- **Where to find runtime logs:**
  All logs (`resettlered4.log`), configuration (`settings.ini`), and savegames are stored directly in `On My iPad/Settlers IV/` and can be viewed in the iPadOS **Files** app.

## 3. Display, Performance & Controls

- **2x Retina resolution missing from the in-game Resolution menu:**
  Confirm that `SDL_WINDOW_HIGH_PIXEL_DENSITY` is enabled in `runtime/ui.c` and `SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN` is set to `true` in `runtime/video.c`. After changing resolution in-game, tap **Apply**.
- **Game Mode does not activate automatically:**
  Check that `LSApplicationCategoryType` (`public.app-category.games`) and `GCSupportsGameMode` (`true`) are preserved in `Info.plist` by your sideloading tool.
- **Accidental zooming while panning the camera:**
  Keep both fingers steady at a consistent distance while dragging. Zoom only engages once finger spread changes beyond the 48-pixel deadzone.

## 4. Build & Compilation Issues (macOS)

- **`aliases are not supported on darwin` during `xcodebuild`:**
  Apple's Mach-O linker rejects GCC function aliases. Re-run the `gen/funcs.h` wrapper replacement step in `BUILD.md` (Step C) or run `./build_ios_ipa.sh` which handles it automatically.
- **Undefined Objective-C `__weak` error in `ios_launcher.m`:**
  Ensure `-fobjc-arc` is set on `ios/ios_launcher.m` and `ios/ios_platform.m` in `ios/CMakeLists.txt`.
