<p align="center">
  <img src="icon.png" alt="Settlers IV iPadOS Icon" width="136" />
</p>

<h1 align="center">The Settlers IV: Gold Edition — iPadOS Port</h1>

<p align="center">
  <strong>Native ARM64 Static Recompilation Port for iPad</strong><br/>
  Powered by Metal (<code>SDL_GPU</code>) • Custom UIKit Frontend Launcher • Multi-Touch RTS Controls
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Platform-iPadOS%2015.0%2B-007AFF?style=for-the-badge&logo=apple&logoColor=white" alt="Platform" />
  <img src="https://img.shields.io/badge/Arch-ARM64%20Native-111111?style=for-the-badge" alt="Arch" />
  <img src="https://img.shields.io/badge/Graphics-SDL__GPU%20%E2%86%92%20Metal-FF3B30?style=for-the-badge" alt="Graphics" />
  <img src="https://img.shields.io/badge/Release-v1.0.0-34C759?style=for-the-badge" alt="Release" />
  <a href="https://www.ko-fi.com/wahadinho"><img src="https://img.shields.io/badge/Support%20on-Ko--fi-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white" alt="Support on Ko-fi" /></a>
</p>

---

## Overview

This repository contains the iPadOS platform layer, custom UIKit frontend launcher, multi-touch RTS input mapping, and build automation scripts required to compile the native ARM64 static recompilation of **The Settlers IV: Gold Edition** for Apple Silicon iPads (`Settlers_IV_iPadOS_v1.0.0.ipa`). Rather than emulating an x86 CPU or requiring runtime JIT, the game executes ahead-of-time translated native C code paired with SDL3's Metal (`SDL_GPU`) backend.

> **Asset-Free Release Policy:** This repository and the distributed `.ipa` package contain **zero copyrighted game assets**. You must supply your own legally owned copy of *The Settlers IV: Gold Edition* (GOG offline installer or installed game directory).

---

## Key Features

* **Native ARM64 Static Execution & iPadOS Game Mode:** Ahead-of-time C translation without runtime JIT — fully compatible with all iPadOS sideloading methods, with `GCSupportsGameMode` enabled for consistent 60 FPS performance.
* **Metal Rendering & Dynamic Retina 2x Support:** Hardware-accelerated Metal rendering via SDL3 (`SDL_GPU`), supporting both 1x scaled modes and native 2x Retina display resolutions across all iPad models with 200% GUI scale.
* **Custom UIKit Frontend Launcher:** Gold-and-wood aesthetic featuring Cinzel typography, a CoreImage-filtered background slideshow, automatic detection of existing game data in `Documents`, and built-in GOG offline installer extraction (`inno_unpack`).
* **Tailored Multi-Touch RTS Controls:** Designed specifically for iPad touchscreens with intuitive unit selection, right-click gestures, smooth camera panning with a zoom deadzone, and pinch-to-zoom.
* **Files App Integration:** Full access to the app's `Documents` directory (`UIFileSharingEnabled`) for managing game files, saves, and logs directly from the iPadOS Files app.

---

## RTS Multi-Touch Controls

| Gesture | Action |
| :--- | :--- |
| **1-Finger Tap** | Left Click (select unit, building, or menu item) |
| **1-Finger Drag** | Selection Box (drag frame to select multiple units) |
| **2-Finger Tap** / **1-Finger Hold (0.45s)** | Right Click (move units or cancel command) |
| **2-Finger Drag** | Smooth Camera Pan (with zoom deadzone) |
| **Pinch** | Camera Zoom |

---

## Technical Highlights

* **iPadOS Runtime & Memory Adaptation:** Custom page-table memory adaptation and Mach-O ARM64 coroutine switching engineered for Apple Silicon iPadOS environments.
* **SDL3 / Metal Pipeline:** Native UIKit, Metal (`SDL_GPU`), and CoreAudio integration with dynamic Retina scaling and 200% HUD scaling.
* **Zero-PC Setup via `inno_unpack`:** Extract assets directly on your iPad from the official GOG offline `.exe` installer right inside the launcher.

---

## Installation (Sideloading)

1. Download **`Settlers_IV_iPadOS_v1.0.0.ipa`** from the Releases page (or build it yourself below).
2. Sideload the `.ipa` onto your iPad using **TrollStore**, **SideStore**, **AltStore**, **Feather**, or **LiveContainer**.
   * **Bundle Identifier:** `www.vrkutak.com.siv`
   * **Minimum OS:** iPadOS 15.0+

### Adding Your Game Files

Launch **Settlers IV** once and choose either method:

* **Option A — Built-in GOG Extractor (Recommended):**
  1. Tap **SELECT GOG .EXE** in the launcher and pick your *The Settlers IV: Gold Edition* GOG offline installer.
  2. Tap **INSTALL** and wait for extraction to finish.
  3. Tap **PLAY**.

* **Option B — Manual Transfer via Files App:**
  1. Open the iPadOS **Files** app → **On My iPad** → **Settlers IV**.
  2. Copy your extracted game files and folders directly into the directory:
```text
Settlers IV/
├── Config/
├── Exe/
├── Gfx/
├── Map/
├── Snd/
├── Video/
├── game.lib
└── gfx.lib
```
  3. Relaunch **Settlers IV** and tap **PLAY**.

---

## Building from Source

Run the automated build script on macOS with Xcode installed:

```bash
./build_ios_ipa.sh /path/to/setup_the_settlers_4_gold.exe
```

---

## Credits & Upstream Projects

This port would not be possible without the upstream static recompilation engine and open-source libraries:

* **ReSettlered4 (`fthomys`):** Huge thanks to **fthomys** and contributors for the upstream static recompilation engine, built-in GOG extractor, SDL3/Metal renderer, and gameplay patches.
* **SDL3 (`libsdl-org`):** For cross-platform iOS UIKit, Metal (`SDL_GPU`), and CoreAudio integration.

---

## AI Assistance Disclaimer

Porting, iOS runtime integration, page-table memory adaptation, Mach-O ARM64 coroutine switching, UIKit launcher design, multi-touch RTS gesture tuning, and build automation scripts for this release were developed with AI assistance alongside manual testing, profiling, and debugging on real iPadOS hardware.

---

## License

The iPadOS port layer, UIKit launcher, patches, and build scripts in this repository are licensed under the **GNU General Public License v3.0 (GPL-3.0)**, matching the upstream `ReSettlered4` license. See the `LICENSE` file for full terms.

---

## Support the Project

If you enjoy this iPadOS port and want to support future retro ports and updates:

[![Support me on Ko-fi](https://img.shields.io/badge/Buy%20me%20a%20coffee-Ko--fi-FF5E5B?style=for-the-badge&logo=ko-fi&logoColor=white)](https://www.ko-fi.com/wahadinho)
