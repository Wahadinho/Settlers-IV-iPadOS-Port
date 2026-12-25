# Changelog

All notable changes to the **Settlers IV — iPadOS Port** are documented in this file.

## Unreleased

### Added
- **Fold-away side panel (`hide_panel`):** A golden arrow at the panel's right edge folds it away and brings it back. After 10 seconds without a touch the panel slides out by itself. A double tap on a building brings it back too. The minimap stays visible as a square at the top left.
- **Crisper map (`fine_filter`, Metal only):** Enlarged landscape, buildings and settlers go through a Catmull-Rom filter in place of bilinear.
- **Smoother figures (`smooth_figures`, Metal only):** Enlarged settlers and buildings get smooth edges (xBR) in place of steps.
- **Rounded corners on iPhones:** The top of the side panel moves clear of the screen's corner and the camera; the room beside it is filled with the panel's own stone.
- **120 Hz on iPhones (`ios/Info.plist`):** `CADisableMinimumFrameDurationOnPhone`.
- **Touch Controls card (`ios/ios_launcher.m`):** Lists the double tap on a building and the golden arrow.
- **Small buttons for fingers (`touch_reach`):** A touch just beside a small button of the menus or the side panel presses it, such as the arrows of the map settings. Locked buttons stay locked, and the minimap keeps its touches.

### Changed
- **Touch on the interface (`android/app/touch.c`):** A finger resting on a button still presses it, and it may wander further before the touch counts as a drag.

## — 2026-12-20

### Added
- **Native iPadOS ARM64 Port:** Static ahead-of-time recompilation build pipeline (`build_ios_ipa.sh`) targeting `arm64-apple-ios15.0` with Metal (`SDL_GPU`) rendering and zero runtime JIT requirements.
- **Custom UIKit Frontend Launcher (`ios/ios_launcher.m`):**
  - *Settlers IV*-inspired gold-and-wood interface using `Cinzel-Black` typography and a CoreImage-filtered background slideshow.
  - Automatic detection of existing game data (`Exe/S4_Main.exe`) inside the app's `Documents` directory.
  - Built-in GOG offline installer extraction (`inno_unpack`) with real-time megabyte and percentage progress tracking.
  - Responsive layout scaling across all iPad screen sizes with a modular Touch Controls reference card.
- **Mach-O ARM64 Coroutine Switch (`ios/switch_ios.S`):** Custom Darwin assembly context-switching (`_s4r_switch`) preserving callee-saved GPR and NEON registers without `<ucontext.h>`.
- **iPadOS Game Mode & File Sharing (`ios/Info.plist`):** Configured `GCSupportsGameMode`, `LSApplicationCategoryType` (`public.app-category.games`), `UIFileSharingEnabled`, and `LSSupportsOpeningDocumentsInPlace` under bundle identifier `https://vrkutak.com.siv`.

### Changed
- **Page-Table Memory Allocation (`runtime/cpu.h`):** Enabled `rt_mem_pages` dynamic `mmap` allocation on `__IPHONEOS__` so the game runs reliably across all sideloading methods without requiring fixed 4 GiB high-memory reservations.
- **Universal Retina 2x Resolution (`runtime/video.c`, `runtime/ui.c`):** Enabled `SDL_WINDOW_HIGH_PIXEL_DENSITY` so both 1x scaled modes and native 2x Retina resolutions appear in the in-game Resolution selector on every iPad model.
- **Tuned RTS Multi-Touch Controls (`android/app/touch.c`):**
  - Remapped **1-Finger Drag** to draw the unit Selection Box while protecting against accidental long-press Right Clicks.
  - Remapped **2-Finger Drag** to smooth Camera Pan with a 48 px pinch deadzone to prevent unintended zooming.
  - Added **2-Finger Tap** as an instant Right Click alternative alongside **1-Finger Hold (0.45s)**.
