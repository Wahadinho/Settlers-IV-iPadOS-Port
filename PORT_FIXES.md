# iPadOS Port Fixes & Technical Breakdown

This document summarizes every architectural, runtime, graphics, input, and packaging change made to bring **ReSettlered IV** to iPadOS on Apple Silicon (`arm64`).

## 1. Memory & CPU Virtual Address Space (`runtime/cpu.h`, `runtime/mem.c`, `runtime/host_posix.c`)

- **Page-Table Guest Memory (`#ifndef MEMBASE`):** Standard 64-bit desktop builds reserve a contiguous 4 GiB block at a fixed high virtual address (`0x100000000000ULL`). On iPadOS—especially when sideloaded without paid `extended-virtual-addressing` entitlements—requesting a fixed 64 GiB+ base address fails immediately. By enabling `rt_mem_pages[0x10000]` for `__IPHONEOS__`, the runtime lets the iPadOS kernel allocate only the required 64 KiB guest pages via `mmap(NULL, ...)` (`host_reserve_any`).
- **Safe Fault Reporting:** Guarded `MEMBASE` address translation checks inside `runtime/host_posix.c` and disabled custom POSIX `SIGSEGV` handlers on iOS so they do not conflict with Apple's Mach exception handling.
- **Static AOT Compilation (`module_static.c`):** Because iPadOS blocks runtime JIT code execution (`W^X` memory pages), all 22 game modules (`S4_Main.exe` and accompanying DLLs) are statically translated to C (`gen/*.c`) and linked ahead-of-time into the main binary instead of using TinyCC (`module_tcc.c`).

## 2. Mach-O ARM64 Coroutine Switching (`ios/switch_ios.S`, `runtime/host_posix.c`)

- **Apple Assembler Compatibility:** iOS does not provide `<ucontext.h>` (`makecontext` / `swapcontext`). While upstream includes an ELF ARM64 context-switch assembly file for Android, Apple's Mach-O linker requires a leading underscore (`_s4r_switch`), `.private_extern` visibility, `.p2align 2`, and the removal of ELF-only `.type` and `.size` directives.
- **Register Preservation:** `ios/switch_ios.S` saves and restores callee-saved general-purpose registers (`x19`–`x30`) and NEON/floating-point registers (`d8`–`d15`) across cooperative guest threads.

## 3. Darwin Linker & Weak Symbol Aliases (`gen/funcs.h`, `ios/CMakeLists.txt`)

- **Weak Function Wrappers:** Apple's Mach-O object format does not support GCC's `__attribute__((weak, alias(...)))` on functions. Generated headers in `gen/funcs.h` are rewritten into explicit weak wrapper functions (`void __attribute__((weak)) f(void) { f##_orig(); }`), allowing gameplay patches in `patches/s4/*.c` to override original game functions cleanly at link time.
- **iOS System Frameworks:** Linked `libSDL3.a` against `Metal`, `QuartzCore`, `UIKit`, `CoreImage`, `CoreAudio`, `AudioToolbox`, `AVFoundation`, `GameController`, `CoreHaptics`, `CoreMotion`, `UserNotifications`, `CoreVideo`, `CoreMedia`, `CoreBluetooth`, `UniformTypeIdentifiers`, and `Security`.

## 4. Retina 2x Display & Metal Rendering (`runtime/video.c`, `runtime/ui.c`, `runtime/patchlist.h`)

- **High Pixel Density (`SDL_WINDOW_HIGH_PIXEL_DENSITY`):** Enabled Retina framebuffer creation in both `video.c` and `ui.c` so `SDL_GetWindowSizeInPixels()` exposes the full native 2x Retina resolution of any iPad model (e.g., `2360x1640` on iPad A16/10th Gen, `2732x2048` on iPad Pro 12.9"/13") alongside scaled 1x options (`860x600`, `1036x720`, `1180x820`) in the in-game Resolution menu.
- **200% Default GUI Scale:** Enabled `DEFAULT_UI_SCALE 200` on `__IPHONEOS__` so in-game menus, icons, and text remain crisp and readable on high-DPI iPad screens while keeping the game world at native resolution.
- **iPadOS Game Mode:** Configured `LSApplicationCategoryType` (`public.app-category.games`) and `GCSupportsGameMode` in `Info.plist` so iPadOS automatically engages Game Mode for sustained 60 FPS Metal frame pacing.

## 5. RTS Multi-Touch Input Mapping (`android/app/touch.c`)

- **1-Finger Tap:** Triggers a standard Left Click for selecting individual settlers, buildings, or UI buttons.
- **1-Finger Drag (Selection Box):** Dragging beyond the movement threshold (`h / 65`) immediately engages a Left-Button drag to draw a multi-unit selection frame and cancels the long-press timer so it never triggers an accidental Right Click.
- **2-Finger Tap or 1-Finger Hold (`0.45s`):** Triggers a Right Click for unit movement orders or canceling construction.
- **2-Finger Drag & Pinch with Deadzone:** Holding and dragging two fingers pans the camera smoothly across the map. A `h / 22` (~48 px) pinch deadzone prevents accidental zooming caused by natural finger micro-movements while panning.

## 6. Native UIKit Frontend Launcher & Sandboxed Storage (`ios/ios_launcher.m`, `ios/ios_platform.m`)

- **Scene-Aware UIKit Window:** Attaches to the active foreground `UIWindowScene` before SDL3 initializes its rendering loop, presenting a *Settlers IV*-themed interface with Cinzel typography and a CoreImage-filtered (`CIColorControls` + `CIVignette`) background slideshow.
- **Built-in GOG Extractor (`inno_unpack`):** Integrates `UIDocumentPickerViewController` (`asCopy:YES` for universal compatibility with TrollStore, SideStore, AltStore, Feather, and LiveContainer) and runs `inno_unpack()` on a background queue with live MB/percentage progress updates.
- **Files App Integration:** Redirects `opt.game_dir`, `opt.user_dir`, logs (`resettlered4.log`), and savegames directly to the app's `Documents` directory with `UIFileSharingEnabled` and `LSSupportsOpeningDocumentsInPlace` enabled.

## 7. Side Panel, Phone Screens & Sharper Map (`patches/s4/panel.c`, `patches/s4/uiscale.c`, `runtime/gpu.c`, `runtime/win32/ddraw.c`)

- **Switches:** `hide_panel`, `fine_filter` and `smooth_figures` are entries in `runtime/patchlist.h` and can be turned off one by one. All three are on by default on iOS; `hide_panel` is off elsewhere.
- **Side Panel:** The game's GUI engine keeps its layout. Only the blits and the pointer are moved, so the panel can slide out, carry the golden arrow that folds it away and brings it back, and make room for a phone's rounded corner (`ios_panel_inset()` in `ios/ios_platform.m`, 0 on iPads).
- **Filter:** `runtime/tl_fine_msl.h` is a hand-written Metal version of `tl.frag`. It only acts where a texel covers more than a pixel; other backends keep their shader.
- **Small Buttons:** `touch_reach` (`patches/s4/reach.c`, on by default on iOS) moves the pointer the GUI engine gets from up to 18 GUI lines beside a small control onto the nearest one. A touch on any control stays there, and one nearest to a locked button is left alone.
- **Base:** `patches/ios-port.patch` applies to ReSettlered IV v1.2.5 (`fa398d6`), not to v1.2.6.
