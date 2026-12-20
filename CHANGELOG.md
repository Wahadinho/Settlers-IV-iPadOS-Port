# Changelog

What changed for players in each release, built from the commits between
the release tags. The packages are on the
[releases page](https://github.com/fthomys/ReSettlered4/releases).

## v1.2.5 (2026-12-16)

- On Android every resolution in the game's graphics panel fills the
  screen: your device's own and smaller ones of the same shape, which
  show the map larger. Before, the panel had only 800x600, 1024x768 and
  1280x1024 there, so **Apply** left bars at the sides and no way back.
  A resolution you chose earlier changes to a fitting one by itself.
- Fullscreen, borderless and window are gone from that panel on Android,
  where they did nothing.
- From Android 11 on, the picture stays beside the camera cutout, with a
  black strip there, so the cutout no longer covers the side panel.
- On Android you can select an army with a frame: tap, then touch again
  right away and drag
  ([#17](https://github.com/fthomys/ReSettlered4/issues/17)).
- On Android, dragging on the side panel, in the game's windows and in
  its menus now works like the left mouse button, for sliders, the
  minimap and the side panel's scroll bar. On the map, dragging still
  scrolls.

## v1.2.4 (2026-12-16)

- The launcher's main page has a **Join Discord** button under GitHub. It
  opens the project's [Discord server](https://discord.gg/8hA4rgVzBG).
- When there is an update, **Update** is a button of its own in the main
  menu, in the row under Join Discord, with the new version below it.

## v1.2.3 (2026-12-16)

- The game starts again. v1.2.2 translated it and then stopped on every
  system with "TinyCC could not link the game code"
  ([#18](https://github.com/fthomys/ReSettlered4/issues/18)).

## v1.2.2 (2026-12-16)

- **Scrolling side panel** on the Patches page: when the side panel is
  taller than the screen, all its boxes stay open and everything below
  the minimap scrolls, with a bar beside the panel or the mouse wheel
  over it ([#14](https://github.com/fthomys/ReSettlered4/issues/14)).
  It is off by default; switched off, the game behaves exactly as
  before.
- On Android, tapping a text field (a save's name, your player name, the
  chat) opens the keyboard. From Android 11 on, the picture moves up so
  the field stays above the keyboard. Enter takes the text and closes
  the keyboard, so Enter after a save's name saves the game. Back closes
  an open keyboard; a third finger still shows or hides it anywhere.

## v1.2.1 (2026-12-15)

- The mouse wheel zooms as in the original game again: five of the game's
  own small steps a notch, around its own zoom point. The six fixed zoom
  levels are gone.
- On Android a pinch zooms without steps, following your fingers.
  **Fine wheel zoom** on the Patches page takes the place of **Zoom in
  steps**; switched off, a pinch zooms a notch at a time.
- The line at the bottom of the game's main menu and the launcher shows
  the version and the date and time it was built, in UTC.
- `resettlered4.log` names your system, the game folder, every patch with
  its state, the graphics card, the sound device and the screen, and
  every line says how many seconds after the start it was written.
  Started from a terminal, the launcher also shows the game's lines.

## v1.2.0 (2026-12-15)

- **Android** (experimental), from Android 10 on: an APK for 64-bit ARM
  phones and tablets and one for x86_64 devices. The app takes GOG's
  offline installer or a copy of the game folder, translates and compiles
  the game on the device and plays it in landscape. Tap to click, hold
  and release for a right click, drag to scroll, pinch to zoom; a third
  finger shows the keyboard and Back is Escape. The interface starts
  larger, as far as the screen allows. So far it has run on the x86_64
  emulator; arm64 phones are untested. See [docs/android.md](docs/android.md).
- On the first start the app asks for a data folder for your saves,
  settings and log, `Documents/ReSettlered4` unless you choose another,
  so a file manager or a computer over USB can open it. Android asks
  once for access to all files for that. **Keep in the app…** keeps
  everything inside the app instead, out of reach of file managers.
  **Tools**, **Change data folder…** moves your data later.
- The launcher finds new versions on Android too and opens the APK's
  download in your browser. Every APK carries the same key, so a new
  version installs over the old one.
- The launcher's German texts and the Windows installer address you with
  "du".

## v1.1.3 (2026-12-15)

- The side panel shows only the boxes that fit on the screen whole, at
  any resolution and interface size, so nothing is cut off at the bottom
  any more ([#14](https://github.com/fthomys/ReSettlered4/issues/14)).
  At 1080p and 150 % it ends below the build menu, at 100 % the whole
  column is there.
- The map goes on under the side panel and below its last box, as in the
  History Edition. The small map in the last box no longer stretches
  down to the bottom of the screen.
- With an interface size above 100 %, every pixel of the interface grows
  by the same amount instead of some rows and columns doubling.
- In the graphics panel, "Low" next to texture quality is no longer cut
  off.
- Maps load about 1.5 s faster with the compiler the launcher sets up.
- **Whole side panel**, **Map below the side panel** and **Even
  interface size** are on the Patches page; switched off, the game
  behaves as before.

## v1.1.2 (2026-12-14)

- **Interface size** from 100 to 200 %: the side panel, windows, tooltips
  and tutorial text grow while the map keeps your resolution. Set it in
  the launcher's **Settings** or in the game's **ReSettlered IV** menu.
  The resolution caps it: 1080 lines take up to 180 %, 200 % needs
  1600x1200.
- A new data folder starts maps at your monitor's resolution instead of
  800x600. If you have played before and never chose a size, choose one
  once in the game's graphics panel and press Apply. The same goes for a
  game folder that already holds the original game's `GameSettings.cfg`.
- At wide, low sizes such as 1280x720 the side panel is complete again:
  its second row of tabs and the box below the build menu were black.

## v1.1.1 (2026-12-14)

- The x86_64 Windows package runs on Windows 7 SP1, and its zip also on
  Windows XP x64 (the installer needs Windows 7). Before Windows 10 the
  launcher finds no updates. On XP x64, and on Windows 7 without update
  KB2999226, the game runs slower, as the optimizing step cannot run there
  ([#15](https://github.com/fthomys/ReSettlered4/pull/15), see
  [docs/windows.md](docs/windows.md)).
- Multiplayer is **experimental**: LAN games under **Multiplayer**, then
  **LAN**, between computers that all run ReSettlered IV. So far two
  copies on one Mac found each other and started a game. Windows, Linux
  and games between two computers are untested.
  [PRIVACY.md](PRIVACY.md#lan-games) says what the game sends.

## v1.1.0 (2026-12-12)

- The mouse wheel zooms the map. Each notch jumps one of six levels
  from 50 to 200 %, and the spot under the pointer stays where it is.
  The **Zoom in steps** switch on the Patches page turns this off: the
  wheel then zooms as the original game does, in small steps around a
  fixed point of the view.

## v1.0.8 (2026-12-12)

- Backspace deletes characters in the save-game name field.
- Fullscreen defaults to the monitor's resolution. Custom resolutions
  such as 1600x900 now apply during a running game. You can also choose
  the game language in the in-game settings for the next start.
- Use the arrow keys to scroll or hold the middle mouse button and drag.
- The launcher and runtime handle UTF-8 paths, including game and data
  folders with accented names. The launcher locks the data folder while
  it is in use and checks writes during setup and updates.
- RecompLauncher accepts the GOG offline installer in Easy Setup.
- Windows releases add an ARM64 installer and a 32-bit x86 build.
  The source can also be built for 32-bit ARM and older Windows versions
  from Windows 95 to XP. See [docs/windows.md](docs/windows.md).

## v1.0.7 (2026-12-11)

- A Dark Tribe mission unlocked by a win can be chosen in the mission
  list right away; before, it could stay locked until the game was
  restarted. `dark_tribe_unlock_fix=0` in `settings.ini` keeps the
  original menu.
- `settings.ini` is written in full or not at all, so a full disk or a
  crash while saving no longer empties it
  ([#3](https://github.com/fthomys/ReSettlered4/pull/3)). The same pull
  request deletes a failed copy into the user folder instead of keeping
  it half-written, gives a finished game thread's memory back and lets a
  crash on Linux and macOS print its address even when the stack ran out.
- The macOS package for Intel Macs bundles clang and lld from LLVM 18,
  since Homebrew no longer offers the current ones prebuilt for Intel.
- Building from source on Windows also works with Clang, for x86_64 and
  arm64 ([#5](https://github.com/fthomys/ReSettlered4/pull/5)), see
  [docs/windows.md](docs/windows.md). The packages are still built with
  GCC.
- A release's page shows its section of this changelog.

## v1.0.6 (2026-12-09)

- Releases show their version before the revision, in the launcher and on
  the game's main menu: `v1.0.6 (2601b5e)`.
- With Nix, `nix run github:fthomys/ReSettlered4` builds and starts the
  game ([#2](https://github.com/fthomys/ReSettlered4/pull/2)). A Home
  Manager module comes with it, see [docs/nix.md](docs/nix.md). Nix builds
  show the revision alone.
- `LEGAL.md` says what must never be shared and whom rights holders write
  to. It covers the main repository; forks are their owners' matter.

## v1.0.5 (2026-12-09)

- The launcher speaks Italian
  ([#1](https://github.com/fthomys/ReSettlered4/pull/1)). Choose it with
  the language button at the top right.
- The launcher starts in the first of your system's preferred languages
  it speaks, not only when that language comes first in the list.
- A GitHub button on the launcher's main page opens the project's page.

## v1.0.4 (2026-12-09)

- The game no longer stops with "message queue full" when the mouse
  moves a lot while the game is busy, as mice with a high polling rate
  do on a 4K screen.

## v1.0.3 (2026-12-09)

- RecompLauncher sets up the game from your GOG installation folder or
  offline installer and starts it directly. It keeps the files it needs
  to rebuild after updates.
- Change graphics settings and back up saves in RecompLauncher. It
  handles updates for the copies it manages.
- macOS packages include a portable zip for Apple Silicon and Intel Macs.

## v1.0.2 (2026-12-09)

- Discord Rich Presence shows the main menu or the game type, map and
  time played. Disable it in Settings in the launcher or in the game.
- The game has been tested on Apple Silicon. The README lists the DMGs
  for Apple Silicon and Intel Macs.

## v1.0.1 (2026-12-08)

- Linux packages for ARM machines: an AppImage and a tar.gz named
  `linux-aarch64`; the updater takes the file of its own architecture.
- The launcher links to the other ReSettlered projects, for now
  ReSettlered II.
- The release notes say how to install on macOS and where the data folder
  is.

## v1.0.0 (2026-12-08)

The first release: the launcher for Windows, Linux and macOS translates
your own copy of Die Siedler IV Gold from GOG (`S4_Main.exe` 2.50.1516).

- The game drawn by the graphics card through SDL_GPU, with the software
  renderer as the fallback; objects stay on the card whenever the
  landscape is.
- The game's graphics panel rebuilt: every size of the monitor,
  fullscreen, borderless or a window, changed at once in a running game;
  above 1024 lines the side panel's small map grows to the bottom.
- The game's language of your choice from your copy's languages.
- Patches: grab the map with the right button, right-button dragging with
  border scrolling on, skip the intro.
- A ReSettlered IV button above Exit in the game's main menu, with the
  patches, the frame rate display and VSync.
- The launcher takes the game folder or GOG's offline installer, which it
  unpacks itself, and offers a copy Heroic or Lutris installed.
- A bundled compiler builds the parts of the game that run most (GCC on
  Windows and Linux, clang on macOS), with the time left shown.
- Packages: a Windows installer and zip, Linux AppImage and tar.gz, macOS
  DMGs for Apple Silicon and Intel, with updates from GitHub.
