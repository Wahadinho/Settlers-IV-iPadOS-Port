# Roadmap

The milestones in order, as a checklist: `[x]` done, `[ ]` open. The
owner decides the order. Tick a box in the commit that finishes it, and
add what a commit leaves open. Measurements are in
[tests/performance.md](tests/performance.md), the graphics work in
[graphics.md](graphics.md), the launcher and the packages in
[launcher.md](launcher.md).

## Android (experimental)

- [x] [Build separate APKs](android.md) for arm64 and x86_64 locally
- [x] Publish both APKs, signed with one key, through the release and nightly jobs
- [x] Pick a GOG offline installer or game folder and import it into private storage
- [x] [Data folder](android.md#data-folder) in shared storage, chosen at the first start, with the old app data moved there, or kept in the app after a warning
- [ ] Verify the data folder on Android 10 (storage permission) and on an SD card
- [x] Run the recompiler, clang, lld and TinyCC on the device
- [x] Play a free game on x86_64 with tap and drag controls
- [x] Play, pinch zoom, text input and save/load on an arm64 phone
- [x] The [screen keyboard](android.md#controls) opens for a focused game text field, Enter takes the text, and the picture moves up above the keyboard
- [ ] Verify the keyboard and the moved picture on a phone and a tablet
- [x] The graphics panel's sizes fill the screen, the display mode is left out, and a size saved before becomes the row of the nearest height
- [x] The picture stays beside a camera cutout (Android 11 and later)
- [x] Tap, then touch again and drag draws a selection frame (issue 17); a drag on the GUI holds the left button
- [ ] Verify on a phone and a tablet: the sizes, the cutout before and after turning the device, the selection frame, dragging sliders and the minimap
- [ ] Move the picture above the keyboard on Android 10 too (no IME insets there)
- [x] Updates between signed CI builds, signed as in ReSettlered II
- [ ] LAN play on Android

## 1 to 3. Start-up, exceptions, a window: done

- [x] `S4_Main.exe`, the MSVC runtime, the game's own DLLs, Miles and
      Bink translated: 16 modules, no untranslated instructions
- [x] SEH and C++ exceptions through the translated MSVCRT; the GOG
      install's registry keys in memory
- [x] `USER32` windows, DirectDraw 7, a Direct3D 7 device, `GDI32` text;
      the game reaches its main menu (`docs/game-notes.md`, Start-up)

## 4. Playable single player: in progress

Reached when a free game and a campaign mission can be started, saved,
loaded and finished without a stop.

- [x] Mouse and keyboard reach the game's window; right-button scrolling
- [x] Patch infrastructure; free games start and play
- [x] Saving and loading; the first missions of the campaigns, the Add On
      and the Mission CD start
- [x] Newly unlocked Dark Tribe missions can be selected without a restart
- [x] The game language: the copy's `Config/MiscData1.cfg` decides it,
      the launcher's setting switches it (`game_language`)
- [x] No "reinstall the game" message on campaigns, since the user
      folder takes what the game writes
- [x] Exit on the GOG copy, which has no demo page; the cursor is cleaned
      up after the game window closes
- [X] The other menu screens (options, statistics, the end of a game)
- [X] Keyboard in a game: shortcuts, typing a name
- [x] Open thread handles preserve the exit code after slot reuse

## 5. The compiler: current

Releases hold nothing made from the game, so the player's machine
translates and compiles it. TinyCC alone is too slow for the game's
renderer: a frame at 1280x1024 took 50 ms against gcc's 11.8 ms, and a
full `-O1` build of `gen/` costs about 5.5 minutes of CPU time. So the
launcher's translation step has the compiler in the package (gcc on
x86_64 Windows and Linux, clang on macOS and arm64 Windows) compile the
hot functions (`"hot"` in the configs, `gen/hot/`) on three quarters of
the cores, and TinyCC compiles the rest at every start. No compiler runs while the game is
played. Without that compiler or without a hot list everything runs on
TinyCC.

- [x] TinyCC's memory, stack and x87 helpers as macros; x87 registers as
      `double` on every host
- [x] Decode JSON Unicode surrogate pairs in the recompiler's config reader
- [x] Miles' MP3 decoder is not the bottleneck: 4 to 11 % of TinyCC's
      time on the desktop; `MusicEnabled = 0` only mutes the music stream
- [x] The hot list measured with `--profile`; the recompiler takes in the
      functions they jump into
- [x] The hot module built by the gcc beside the program
      (`module_build_hot`), shown in the launcher's translation step;
      gcc starts without console windows on Windows (`host_run_hidden`)
- [x] GCC in the Windows and Linux packages, with its licence notices and
      sources in `licenses/gcc/`; the CI links a small module before
      packing
- [x] `tools/hot-module.sh` links on Windows again
- [x] Log levels as in ReSettlered II (launcher Settings, `-v`)
- [ ] Run the updated Windows and Ubuntu 22.04 CI jobs
- [X] Installer test with `gcc/`: install, the first start builds
      `%APPDATA%\ReSettlered4\gen\hot\hot.dll`, play, uninstall clean
- [X] The laptop again with the current build (Intel, Linux)
- [ ] Software renderer: the mix stays about 15 % behind gcc; cause open
      (a guess: the module reaches `cpu` through a register)
- [x] The hot list from more situations: loading a map, high resolution
      with wheel zoom, software, four minutes of play, the side panel
- [ ] The hot list from campaigns, many settlers, fights and late games
      (`--profile` on the TinyCC build without the module, then
      `tools/hotlist.py --add 0.99 REPORTS...`)
- [ ] Cache TinyCC's compile of the rest (about 5 s at every start)
- [X] Linux with a real graphics driver: package, launcher, `hot.so`.
      WSL's software Vulkan (lavapipe) crashes at about 55 fps on the GPU
      path, with gcc's build as well

## 6. Sound, music and video

- [x] Cooperative guest threads, DirectSound on SDL audio, Miles, MP3
      music, Bink videos with sound
- [ ] The campaign videos
- [ ] The volume sliders react late (a guess: Miles mixes far ahead into
      its 0.78 s buffer)

## 7. Hardware renderer

The game's Direct3D 7 path runs on the graphics card through SDL_GPU
(`runtime/gpu.c`) by default; the software renderer takes over when no
card is usable or `software_render` is on.

- [x] Direct3D 12 and Vulkan in a window, scrolling, the small view's
      zoom, the first Roman mission
- [x] The drag-selection outline drawn on the card, without downloading
      the scene every frame
- [X] Drag-selection frame times on a physical graphics card, in a window
- [X] Metal confirmed as the drawing path on a Mac (the game runs there; the
      frame rate display names graphics card or software)
- [X] More maps and missions on the card
- [ ] Does the game draw settlers between simulation ticks, or does a
      higher frame rate only smooth scrolling?

## 8. A whole game

- [ ] All campaigns, the Mission CD and the Add On played through
- [ ] Long games without a stop; performance on a full map
- [ ] Map editor

## 9. ReSettlered features

- [x] `drag_scroll` and `drag_board` (grabbing the map with the right
      button)
- [x] `skip_intro`: none of the three startup videos (launcher's Patches
      page, off by default)
- [x] `no_render_mix` and `modern_display`, always on and not on the
      Patches page; the owner tests
- [x] ReSettlered IV's line above the copyright on the game's main menu
      (`patches/s4/menu.c`)
- [x] The Patches page in the launcher, on the game's parchment, in pages
      turned with the gems
- [x] The ReSettlered IV menu in the game: a button above Exit leads to
      Settings (show frame rate, VSync on by default against tearing, both
      applied at once; game language for the next start) and Patches; a
      patch read only at start offers Restart now (exit code 75). The
      owner tests it in a window
- [x] [Discord status](../PRIVACY.md#discord) with the main menu, game
      type, map and time played, with a switch in the launcher and the game
- [x] Join Discord on the launcher's main page and in the README; with the
      game's pictures Update gets its own row under it
- [x] The 800x600 menus scaled into the chosen size with SDL's pixel art
      mode, so fullscreen does not switch modes between menu and map
- [x] A build from uncommitted changes translates once after each build,
      not at every start
- [X] The in-game graphics options rebuilt with modern resolutions
      ([graphics.md](graphics.md)): the monitor's modes plus 800x600 to
      1280x1024 as radios paged with arrows; fullscreen, borderless window
      or window; one renderer switch (card or software) with texture
      quality and filtering; Apply for resolution and display mode
  - [x] 1. The size from `settings.ini` (`display_width`,
        `display_height`) as GfxEngine's mode 3 (hook at 0x18c106c7)
  - [x] 2. The display modes in `runtime/video.c` (`display_mode`), the
        monitor's modes from SDL
  - [ ] 2b. The three display modes on a real screen (`--set
        display_mode=0`, `1`, `2`)
  - [x] 3. The panel's layout: dialog 0x24 rewritten when the GUI set
        loads (hook at 0x4c6333), six more controls
  - [x] 4. The panel's logic: labels (`f_00565150`), refresh
        (`f_00564dd0`), clicks (0x565446)
  - [x] 4b. A new size at once in a running game, through the game's own
        `RebuildRenderEnvironment`
  - [x] 4c. The copy of the GUI set freed once GuiEngine has the next
        map's
  - [x] 4c2. Without a chosen size, the monitor's own mode as mode 3
        (`video_desktop_size`) and as the panel's default row
  - [x] 4c3. A monitor size outside the game's five applying at once:
        the small view is cut to the screen, so 1600x900 and 1280x720
        settle instead of rebuilding the engine every frame, with the
        side panel's second tab row
  - [ ] 4d. The size change on a real screen, in each display mode, and
        loading a saved game afterwards. Done: 1600x900 and 1280x720
        apply at once in fullscreen, borderless and window at 1920x1080;
        1024x768 also at once. A saved game afterwards still to look at
  - [x] 5. Above 1024 lines the map goes on under and below the side
        panel (`map_under_panel`), as in the History Edition
  - [x] 5b. The side panel opens only whole boxes at any height and
        interface size (`whole_panel`, issue 14)
  - [x] 5c. Both on a real screen with a mouse
  - [x] 5d. Scrolling no longer drags the small view into the map with
        `map_under_panel`
  - [x] 5e. With `panel_scroll` (off by default) all boxes open below
        1024 lines and everything under the minimap scrolls, by a bar
        beside the column and the wheel, also at 800x600 and 1024x768
        with the small view (issue 14)
  - [ ] 5f. The scrolling panel on Android: touch on the bar at 200 %
  - [x] 6. The panel's texts in every language of the game the runtime
        shows
  - [X] 7. A look at the panel with each people played (Vikings, Mayas,
        Trojans)
- [x] Interface size from 100 to 200 % over a native map (`ui_scale`,
      `patches/s4/uiscale.c`)
  - [ ] On a real screen with a mouse: tooltips, dragging, sliders, the
        small view, chat and message windows in a LAN game, the end
        statistics
  - [x] The enlarged GUI as sharp bilinear (`sharp_scaling`): every pixel
        the same size, blended only along its edges
  - [ ] The GUI's text drawn at the screen's resolution instead of
        enlarged
- [x] A new data folder starts maps at the monitor's own mode
      (`Screenmode` 3); a saved `Screenmode` stays
- [ ] With all twelve rows of the menu column in use (menu state 15) the
      Patches button has no row and stays hidden
- [ ] The render mix itself faster: GfxEngine locks its 3D surface every
      frame (0x18c04924) and the runtime reads it back from the card
- [ ] The launcher's pages without the game's pictures (Back and Next
      buttons) looked at
- [x] Scrolling with the keyboard and the middle button
  - [ ] The arrow keys and the middle button with the game
- [x] Wheel zoom: `WM_MOUSEWHEEL` reaches the game's own zoom, 5 steps a
      notch; `wheel_zoom` lets parts of a notch zoom too, for a pinch on Android
  - [ ] The zoom on the graphics card, in a window and fullscreen; clicks,
        building and the selection frame while zoomed
- [ ] Maybe a language choice inside the game, as a patch
- [ ] Raise the settler cap with an optional patch. A player reports that
      new residences stop producing settlers late in the game.

## 10. Releases and ports

- [x] The program translates the player's copy; the launcher window in
      the look of Siedler IV, with a window that links ReSettlered II
- [x] Windows installer and zip, Linux AppImage and tar.gz for x86-64 and
      aarch64 (`make dist`); CI with the nightly pre-release and releases
      for `v*` tags
- [x] Every CI job stops after 20 minutes (`timeout-minutes`)
- [x] CI matrices with one job per architecture: Linux, macOS, Windows
      (x86_64, arm64, and x86_32 with SDL3 from `sdl3/`, `make objects`,
      the tests and no package) and Android (one APK each); the release
      and the nightly wait for all of them
- [x] Updates from the GitHub releases on the package's channel
      (`runtime/update.c`): the installer on Windows, `$APPIMAGE` or the
      tar.gz's folder replaced on Linux, the release's page otherwise.
      Tested against a stand-in on Windows and Linux
- [x] GOG's offline installer as a source (`runtime/inno.c`), and a copy
      Heroic or Lutris installed (`runtime/elsewhere.c`)
- [x] RecompLauncher Easy Setup, settings and portable release packages
- [x] RecompLauncher takes GOG's offline installer (.exe) as well as the
      installed folder
- [ ] An entry on recomp.fyi (`.recomp.json`, as ReSettlered II has)
- [x] Nix flake: package, `nix run` (launcher, setup, play), devShell,
      Home Manager module ([nix.md](nix.md))
- [ ] The Nix package with a real game: setup, hot module, play; aarch64
- [ ] The installer's wizard pages looked at on screen
- [X] The Linux AppImage and tar.gz with a real graphics driver
- [ ] Linux aarch64 on real hardware (so far run headless under qemu)
- [X] Updates against the real releases, on Windows (installer) and on
      Linux (AppImage and tar.gz)
- [ ] Other builds of GOG's installer (`.bin` parts, compressed chunks,
      another Inno Setup version): each stops with the reason today
- [x] Windows builds with Clang, Visual Studio's or LLVM-MinGW, for
      x86_64 and arm64 ([windows.md](windows.md))
- [x] The x86_64 build on Windows 7 ([windows.md](windows.md#limits))
- [x] The Windows package on Windows 7 and, as a zip, on XP x64: the
      program from WinLibs' GCC with SDL's `SDL3.dll`
      ([windows.md](windows.md#windows-xp-x64))
- [x] The installer on Windows 7 SP1, also without KB2999226
- [ ] The hot module on XP x64 and on Windows 7 without KB2999226: a gcc
      in the package that starts there
- [x] The game on Windows 95, 98, NT 4, 2000, XP, and XP x64
      ([windows.md](windows.md#older-windows))
- [ ] Sound on Windows 95
- [x] A package for Windows on arm64, installer and zip, with clang from
      MSYS2's CLANGARM64 for the hot module and updates, built by the CI
- [ ] The arm64 package on a real arm64 Windows device: setup, hot
      module, play, an update
- [x] The MSYS2 DLLs in the Windows packages with their notices and exact
      sources (`licenses/dlls/`)
- [ ] `licenses/dlls/` looked at in a CI-built arm64 package
- [x] The GPL and LGPL sources the packages name copied to the release
      `sources` by the CI (`tools/mirror-sources.sh`)
- [ ] The first CI run that fills the release `sources`, and a look at
      the `mirror:` links in each package's `sources.txt`
- [x] The game on 32-bit Windows, without the launcher: x86_32, and arm32
      as far as the build ([windows.md](windows.md))
- [ ] macOS
  - [x] Builds on Apple Silicon; the TinyCC build reaches the main menu
        headless, from the packaged app too
  - [x] DMG with `ReSettlered4.app` for arm64 and x86_64, built by the
        CI since v1.0.0, with updates from one DMG to the next
  - [x] The game played on Apple Silicon
  - [ ] The packaged app on a Mac without the Xcode tools
  - [ ] An update from one DMG to the next, for real
  - [x] clang and ld64.lld from Homebrew in the package for the hot
        module (`tools/clang-bundle.sh`), tried with Apple's own tools in
        their place
  - [ ] The bundled clang and lld themselves: the CI's smoke test, then a
        Mac without Apple's tools (Gatekeeper on the tools inside the app)
  - [x] The Intel DMG's clang and lld from the runner image's `llvm@18`
  - [ ] The Intel DMG on an Intel Mac
  - [ ] The Intel DMG once GitHub's Intel runners are gone (2027)

## 11. Multiplayer: in progress

Between ReSettlered IV players on any of its systems; playing against
the original game is not a goal yet. The game's network code is in
[game-notes.md](game-notes.md#network).

- [x] The game's network code and its sync checks found in the binary
- [x] Winsock in the runtime (`win32/ws2_32.c`, [architecture.md](architecture.md#imports)):
      SimpleNet's 20 functions and the Game Channel client's, broadcasts
      on Linux and macOS through a wildcard socket per port; two copies
      on macOS found, joined and started a LAN game
- [ ] Winsock on Windows (compiled with mingw-w64, not run) and on Linux
      (not run)
- [ ] Windows 95 with Microsoft's Winsock 2 update, and NT 4: whether
      `SIO_GET_INTERFACE_LIST` gives the local addresses there (without
      them the game finds no address to bind)
- [ ] The Game Channel client's TCP calls have never run: the Internet
      button opens Blue Byte's web lobby instead
- [ ] The same simulation on every build: `-ffp-contract=off` for gcc
      and clang (FMA on arm64), no x87 excess precision in the x86_32
      builds. `S4_Main.exe` has no transcendental x87 instruction and
      calls MSVCRT's `pow` once, on constants
      ([game-notes.md](game-notes.md#fpu-mode))
- [x] A sync log per tick (`--sync-log`, the game's own sync trace) and
      a tool that names the first tick two logs differ in
      (`tools/synccmp.py`)
- [x] Two copies on one computer for tests (`--lan-test N`)
- [ ] A click chain that adds an AI player to a LAN game, for the desync
      hunt
- [ ] The sync log of a long game: about 100 lines a tick, a few hundred
      MB an hour; maybe a mode with only the tick lines
- [ ] What the second sync trace ring (0x7c5408) records; it stayed empty
      in a two-minute game
- [ ] LAN games over the game's own Winsock code, between Windows, Linux
      and macOS, gcc against TinyCC, an hour and more against the AI
- [ ] Reproduce and fix the reported LAN desync (unverified) against the
      AI in GOG's Gold Edition. After 30 to 60 minutes, a desync error
      appears and each player's game continues separately. A lead: the
      C runtime's `rand`, seeded per computer, sets an animation's
      repeat count ([game-notes.md](game-notes.md#sync-checks)); the
      `rand` call in 0x41380a is not looked at yet
- [ ] `docs/multiplayer.md`: port 3105/UDP, firewalls, playing over a VPN
      that carries broadcasts (ZeroTier, Radmin); Tailscale carries none,
      so it needs joining by IP
- [ ] `README.md`: multiplayer out of "Not there yet" once a LAN game
      between two computers worked
- [ ] Join a game by IP address or host name, as a patch that can be
      switched off. The LAN screen has an IP field of its own (what it
      does is not read yet), and the game's `netgame.ini` for internet
      games (format not read yet) may be another way in
- [ ] Playing against the original game (needs the x87 at 24 bits)
- [ ] A microphone for the voice chat (reports no device today)

## Known gaps

- [ ] Coverage: 52 KiB of `S4_Main.exe`'s code not reached, 82 bytes of
      it named by a pointer in the data; `MapAccess.dll` and
      `SaveGameAccess.dll` about half, 8.4 KiB of functions in each that
      nothing calls ([coverage.md](coverage.md))
- [x] Host paths on Windows: UTF-8 in `compat.c`, Windows-1252 names in
      `vfs.c`
- [ ] `make test` on macOS: the four VFS checks of `tests/paths.c` fail
      (each twice in the run); the CI runs the tests only on Windows
- [ ] Code page 1252 is treated as Latin-1 outside GDI text
- [ ] Typed text (`WM_CHAR`) is 1252 only; Polish, Czech and Hungarian
      need 1250
- [ ] Korean, Chinese, Hebrew, Japanese and Thai need fonts and code
      pages
- [ ] The FPU's precision control is not modelled (the game runs at 24
      bits, `docs/game-notes.md`, FPU mode)
- [ ] A fresh user folder without `Config/GameSettings.cfg` in the game
      folder gets hardware landscape with software objects, the slow mode
- [ ] `Gfx\0.p24` is missing in the GOG copy (the game logs it and goes
      on)

## Open questions

- [ ] Does the GOG `S4_Main.exe` still check for a CD, and where?
- [ ] When does `SoundEngine` call `DirectSoundEnumerateA` (DSOUND #2)?
- [ ] The formats of `gfx.lib`, `game.lib`, the `.gfx` and index files,
      `.snd`, `.map`
- [ ] Do loose files in `Config\`, `GameData\`, `Menu\` and `Script\`
      override the copies in `game.lib`?
- [ ] Readable names in the generated code (demangled exports, RTTI class
      names, a names list per config): the owner to decide
