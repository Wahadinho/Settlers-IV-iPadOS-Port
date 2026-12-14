# Graphics settings and resolutions

How the game is drawn on a modern screen: the render mix, the rebuilt
graphics panel with its sizes and display modes, the interface size and
the strip below the side panel. Addresses and formats are in `docs/game-notes.md` (Graphics
start, Graphics options, Menu pictures); what is open is in
[roadmap.md](roadmap.md), milestone 9.

`no_render_mix` and `modern_display` are always on and have no switch:
without them the game breaks on a modern screen.

## Design

- A fresh data folder never starts in the mix of hardware landscape and
  software objects (5 against about 370 fps on a laptop). The mix is not
  offered.
- The game's own graphics panel (the computer icon in the side panel) is
  rebuilt rather than replaced by a window of ours.
- Sizes: every mode the monitor reports, plus the game's 800x600,
  1024x768 and 1280x1024, three at a time as radios with arrows to page.
  Then the display mode (fullscreen, borderless window, window), then one
  renderer switch (card or software) with texture quality and filtering.
- Size and display mode take effect with Apply, at once, also in a
  running game; the rest at once as in the original.
- Without a chosen size the game's mode 3 is the monitor's own mode
  (1920x1080 on a 1080-line screen) instead of 1280x1024.
- A new data folder starts in mode 3, so the monitor's mode counts from
  the first map; the game alone would start it at 800x600.
- The rest applies at once as in the original.
- Above 1024 lines the side panel's last box, the one with the small view,
  grows to the screen's bottom, and the view with it.
- The in-game GUI can be drawn larger, 100 to 200 %, while the map stays
  at the screen's size. One scale for panel, windows and text, set in
  ReSettlered IV's Settings, not in the game's graphics panel.
- The panel's new words are translated into every language of the game
  the runtime can show.

## How it works

### The mix

The game registers its settings with defaults in static initializers:
`LandscapeHardware` 1 (0x4e7550), `ObjectHardware` 0 (0x4e75b0). A copy
without `Config/GameSettings.cfg` (the laptop's) therefore starts in the
mix, where GfxEngine locks its 3D surface every frame (0x18c04924) and
the runtime reads it back from the card. `f_004ec270` builds the render
flags in EAX and writes them back into the settings afterwards
(0x4ec753). `patches/s4/objects.c` hooks 0x4ec3ec, right after the
objects bit, and sets it whenever the landscape bit is set, unless
GfxEngine refused hardware objects (0x7b8e70). The game then saves
`ObjectHardware = 1` itself, so the options show it.

### The size

The game knows the resolution only as an index, `Screenmode` (0x7b8d88).
GfxEngine turns it into a size in `f_18c10520` with a table: 0 640x480,
1 800x600, 2 1024x768, 3 1280x1024, 4 1600x1200. The menus always run at
800x600 (index 1); a game runs at `Screenmode`. `patches/s4/display.c`
hooks 0x18c106c7, after the table, and turns mode 3 into the size in
`settings.ini`. Apply writes `Screenmode = 3` through the game's own
settings (0x7b8d88, then `f_004bf870`, which writes
`Config/GameSettings.cfg`). Without a chosen size mode 3 becomes the
monitor's own mode (`video_desktop_size`), 1280x1024 only when SDL's
video is not running. A headless run on Linux with the card reports
SDL's stand-in display, 1024x768.

The game's default for `Screenmode` is 1 (`f_004e74f0`). `display.c`
replaces that registration with one that leaves 3; a value saved in
`Config/GameSettings.cfg` still overrides it.

The game changes the resolution in a running game itself: a click on
one of its resolution radios sends event 0x1f to the map handler, which
asks `CheckRenderConfiguration` and then starts GfxEngine again through
`RebuildRenderEnvironment` (0x18c05cd0). That deletes the engine and
makes it again, with `SetDisplayMode` at the new size, the same way a
map start does (`docs/game-notes.md`, Graphics options). When the chosen
size differs from the current one, Apply sends the click on to the mode
3 radio's event (0x5655b8, mode 3 in ESI), past the radio's test that
mode 3 is new: every size the patch offers is mode 3, so that test
would always stop it.

The runtime's `EnumDisplayModes` must report each mode's pixel format:
the game's mode callback (0x18c100a0) wants 16 bits, and without it
`CheckRenderConfiguration` refuses every mode without a message.

The engine keeps its side panel's static surfaces in three layouts, for
800x600, 1024x768 and 1280x1024, and `f_18c08a40` picks one by width
**or** height (0x18c08b17 to 0x18c08b3c), so a wide, short size such as
1600x900 gets the tallest. Its small view (`EnableCameraWindow`, at 818
to 1008) then lies off the screen, that blit fails, and
`IGfxEngine::RenderFrame` (0x18c055c0) sets its retry byte `+0x718` and
rebuilds the engine every frame. `display.c` cuts the view to the screen,
and turns it off when nothing is left, by width 0.

### The display modes

`runtime/video.c`, `show_as_chosen`, called from `video_set_mode` (every
`SetDisplayMode`) and at once from Apply (`video_show_as_chosen`):
`display_mode` 0 is exclusive fullscreen in the closest mode SDL has,
1 borderless over the desktop, 2 a window the size of the mode (scaled
as the window was before). Unset, the window
behaves as before: it keeps the size it opened with.
With a chosen size (`display_width`, `display_height`) that size counts
for every mode, also the menus' 800x600, which are scaled into it:
fullscreen keeps its mode and the window its
size from the menu to the map, and the 800x600 frame is scaled in with
bars at the sides. No size chosen, fullscreen takes the monitor's own
mode (`SDL_GetDesktopDisplayMode`); a window and borderless keep the
game's mode. The panel's default row is that same monitor mode.
Frames are scaled with `SDL_SCALEMODE_PIXELART` (SDL
3.4; nearest before): whole pixels with blended edges, so a fraction such
as 1.8 doubles no rows. The menu pictures are 800x600, so a larger menu
would not be sharper, only smaller at 1:1.
`video_display_modes` gives the panel its sizes: the game's three and
the monitor's own from 800x600 on, smallest first. Headless, the
stand-in display adds none, so only the game's three are there.

### The panel

The panel is dialog 0x24 of the people's GUI set
(`Menu\GUISetRomans.DAT` and the Vikings', Mayas', Trojans', in
`game.lib`). The format and every control are in `docs/game-notes.md`,
Graphics options. `modern_display` has four parts:

- The layout, at 0x4c6333, where the loaded set goes to `f_004c6f10` in
  EDX: a copy of the set in guest memory with the controls of dialog
  0x24 moved and six added (two arrows, the window radio and its label,
  Apply and its label), the dialogs after it shifted. The new ids are
  the first six the set does not use, found at load, so another people's
  set cannot collide. The repurposed radios lose the game's tooltips.
- The labels, `f_00565150` replaced: the game's labels first, then the
  rows ("1920 x 1080") and the texts whose meaning changed, from a table
  by the game's language (0x7b8d48): English, German, French, Spanish,
  Italian, Polish, Swedish, Danish, Norwegian, Hungarian, Czech, Finnish
  and Russian, each in its font's code page (1250 for Polish, Hungarian
  and Czech, 1251 for Russian), English for any other.
- The refresh, `f_00564dd0` replaced: the game's states first, then
  enabling, the rows' selection, the display mode and the renderer.
  0xa30ca0 is set meanwhile, so the clicks the selection causes wait.
- The clicks, hooked at 0x565446 with the control id in EDX: rows,
  arrows and display modes stay in the patch until Apply; the renderer
  radios go on as the game's landscape switch (0x565737 software,
  0x5657ba hardware) and the objects follow (objects.c); texture
  quality and filtering are the game's own. Apply saves the choice and,
  for a new size, goes on as the mode 3 radio (0x5655b8).

What each repurposed control was:

| Control | Original | Now |
|---|---|---|
| 0x48d to 0x48f, labels 0x481 to 0x483 | modes 1 to 3 | three rows of sizes |
| 0x489 | "Landscape Engine" | "Display" |
| 0x494, 0x495, labels 0x48b, 0x48a | landscape software, hardware | fullscreen, borderless |
| 0x486 | "Object Engine" | "Graphics" |
| 0x492, 0x493, labels 0x488, 0x487 | objects software, hardware | software, graphics card |
| new | | arrows (pictures 0x20e, 0x210), window radio, Apply (thumb up 0xaa) |

### The interface size

`ui_scale` (percent) makes GuiEngine and the game's GUI lay out a screen
smaller by that factor, and GfxEngine enlarges what they draw.
`patches/s4/uiscale.c`:

| What | How |
|---|---|
| The game's GUI (boxes, message window) | its screen rectangle (event 0x272 to `f_0055f860`) divided by the scale |
| GuiEngine's tooltips | `GetOutputWidth` and `GetOutputHeight` divided, for GuiEngine's own calls |
| GUI surfaces | clipped to the smaller screen (`f_18c08920`), their destination rectangles enlarged; surfaces that start off it are skipped (`f_18c08560`) |
| Minimap picture, small view, left border of the map | their rectangles and the width enlarged |
| Pointer | divided for GuiEngine's events (0x18804b60) and for the map handler's minimap test (`f_004c6690`); the map gets it as it is |

The scale in force is the setting, capped so that the smaller screen is at
least 800x600, the game's smallest layout: 180 % at 1920x1080, 128 % at
1024x768, 100 % in the menus. 200 % needs 1600x1200.

### The strip below the side panel

The side panel is a column of dialogs that ends at line 1024, and the
landscape starts right of it, so above 1024 lines a strip stayed black.
`display.c` lets the column's last box, the one with the small view
(dialog 2 at 0,768 210x256 in the Romans' set), grow to the screen's
bottom. GuiEngine draws a picture only at its size or smaller
(`docs/game-notes.md`, GUI sets, dialogs and GUI surfaces), so the box
keeps its dialog and picture and the patch puts the lines together:

- A filler dialog continues the box below line 1024, as wide as the
  column, with a plain background and a dialog type (and so a GUI
  surface number) no dialog of the set has, 9 in the Romans' set. It
  opens right after the game opens the box (`OpenDialog` 0x188039f0
  replaced), as high as the screen needs; its callback is 0x41cf20, a
  game function that only returns true.
- When GuiEngine drew the box whole (`f_18803c70` with its type,
  replaced), the patch saves its lines. From the view's last line on, the
  box's surface and then the filler's get the frame's sides: the lines
  from a starting line to the view's end, repeated, the starting line
  chosen where the line above it looks most like the view's last line
  outside the view, so the seam hardly shows (as ReSettlered II widens
  its frame). The frame's bottom (16 lines) goes to the screen's bottom.
- The small view (`EnableCameraWindow` 0x18c07d10, replaced) gets the
  same number of lines more, with GfxEngine's limit of 256 lines raised
  for that call. After a size change the box is drawn whole again and
  the patch asks for the view again with the game's values.
- Apply sets the filler's height for the new size before GfxEngine is
  made again; GuiEngine then makes the surfaces again from the dialogs.
  Writing into a surface never goes past the lines GfxEngine's rectangle
  for it has (0x18c40a68), which can still be the fixed size for a moment.
- In a game GfxEngine has the filler's surface already at a fixed size
  (210x256 for number 9) and `CreateGuiSurface` only moves it. For the
  filler's number in the patch's set, `CreateGuiSurface` (replaced) frees
  that surface and makes it at the filler's size, with GfxEngine's "GUI
  only" byte set meanwhile the way `f_18c08a40` does it.

GuiEngine keeps a pointer to the set and copies nothing, so the patch
frees its copy of the last map once GuiEngine has the next one (at the
next `OpenDialog`). `guest_free` in `runtime/mem.c` is new for it.

### Settings

| Where | Key | Meaning |
|---|---|---|
| `settings.ini` | `display_width`, `display_height` | the size for mode 3; unset, mode 3 is the monitor's own mode (1024x768 headless) |
| `settings.ini` | `display_mode` | 0 fullscreen, 1 borderless, 2 window; unset, the window as before |
| `settings.ini` | `ui_scale` | the in-game GUI in percent; unset, 100 |
| `Config/GameSettings.cfg` | `Screenmode` | 3 in a new folder and after Apply |

## Testing

- Open the panel headless: the free game chain with
  `--set skip_intro=1`, then the options icon and the computer:
  `--click 10000:630,254 --click 15000:550,420 --click 21000:700,548
  --click 28000:700,548 --click 35000:700,548 --click 48000:22,20
  --click 51000:25,228`. The panel's dialog sits at 0,250, so a control
  at x,y in the dialog is clicked at x + 8, 250 + y + 8 (radios are 17
  by 17). The TinyCC build compiles first and needs later clicks; this
  chain worked: `--click 15000:630,254 --click 20000:550,420 --click
  26000:700,548 --click 33000:700,548 --click 40000:700,548 --click
  60000:22,20 --click 63000:25,228`.
- Apply leaves `display_*` in `settings.ini` of the user folder and
  `Screenmode = 3` in its `Config/GameSettings.cfg`. A size from
  `--set display_width=... --set display_height=...` with
  `Screenmode = 3` in a prepared `GameSettings.cfg` shows in a game.
- A fresh user folder starts a map in mode 3 (1024x768 headless), so a
  size change at once needs another row: after the chain, `--click
  54000:38,292 --click 56000:45,572` chooses 800x600 and applies it;
  `--exit-after 66000 --screenshot` must then write 800x600, and `-v`
  shows `SetDisplayMode(800, 600, 16)` after the click. The TinyCC chain
  takes `--click 66000:38,292 --click 68000:45,572`.
- Native default on a 1920x1080 screen: no `display_*` in
  `settings.ini`, `-v` shows `Set window setup: ... width:1920
  height:1080`, `SetDisplayMode(1920, 1080, 16)`, and the panel has
  1920x1080 selected. In a game at 1280x1024, Apply on 1600x900 or
  1280x720 writes both keys and logs one `SetDisplayMode` for the new
  size; the log has four `display mode` lines (two menus, the map, the
  new size), not hundreds. 1024x768 also applies at once.
- The strip: `--set display_width=1920 --set display_height=1080` (or
  2560x1440, 3840x2160) after the free game chain and `--exit-after
  50000 --screenshot`; look at the bottom left. Two maps in one run: end
  the game (`--click 48000:22,60 --click 51000:180,228 --click
  54000:55,437`, the statistics' gem `--click 60000:612,548`), then the
  free game chain again from 64000.
- Texts in another language: `--set game_language=N` (2 French, 3
  Spanish, 5 Polish, 11 Hungarian, 13 Czech), or inside the game in
  ReSettlered IV's Settings (the next start applies it).
- Paging needs more than three sizes; headless has only three. For the
  test a throwaway line in `video_display_modes` added four invented
  modes.
- Another people's set: a throwaway hook at 0x4c6292 that sets EAX
  (1 Vikings, 2 Mayas, 4 Trojans, anything else Romans) loads that set
  in a Roman game. The Viking and Maya backgrounds come out garbled then,
  the original panel's too, since that game has not loaded their
  pictures; the controls are right.
- The interface size: the free game in a fresh user folder with `--set
  ui_scale=150 --set display_width=1920 --set display_height=1080`; a control's click
  point is 1.5 times its place at 100 %. The tutorial (`--click
  10000:630,150 --click 16000:617,117`, then the gem twice) shows the
  message window.
- The GUI set itself can be dumped the same way, from a throwaway hook at
  0x4c6333 writing `EDX` and the size from 0x4c630b. Never commit a dump.
- The patches of the TinyCC build reach the runtime only through
  `exports[]` in `runtime/module_tcc.c`; a function missing there stops
  the start with "unresolved reference".
- The menu pictures of `0.gfx` can be looked at with a small program
  linked with `runtime/s4pics.c` (`pictures_open`, `picture_load`) and a
  stand-in for `find_file`. The in-game GUI's pictures are not in
  `0.gfx` (probably set 22, whose index files differ); candidates were
  tried by putting them into the panel and taking a screenshot.

## Pitfalls

- A replaced function (`MOD_REPLACE`) that calls the guest after
  `MOD_ORIGINAL` must give back `cpu.last_ret`: the caller checks its
  return address there, and a guest call leaves `RT_RETURN` in it, which
  stops with "return to untranslated address". `display.c` keeps it with
  EAX, ECX and EDX (`keep`, `restore`).
- A hook in the middle of a function must leave EAX, ECX and EDX as it
  found them when it calls the guest.
- `IGuiEngine` methods are stdcall with `this` first; the imports are in
  `patches/s4/gog/addr.h`.
- The in-game GUI has no wooden text button; its buttons are icons with
  tooltips, so Apply is the thumb up of the yes and no questions with a
  label beside it.
- `CheckRenderConfiguration` and GfxEngine's setup log most failures
  through `f_18c0fc80`, an empty function: a refusal leaves no line in
  the log. Throwaway hooks on its steps (`docs/game-notes.md`, Graphics
  options) found the missing pixel format.
- GuiEngine draws a dialog at the size in the set whatever size its GUI
  surface has. A dialog larger than its surface overwrites the surface
  object behind it, and the stop comes later, as a call to address 0 from
  0x18c0496e.
- `BeginWriteToSurface` gives the pitch in bytes, not pixels.
