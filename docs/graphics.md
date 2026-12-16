# Graphics settings and resolutions

How the game is drawn on a modern screen: the render mix, the rebuilt
graphics panel with its sizes and display modes, the interface size and
the side panel at any height. Addresses and formats are in `docs/game-notes.md` (Graphics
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
- On Android every size fills the screen: its own and smaller ones of
  its shape down to 600 lines, where a smaller one shows the map larger
  and draws fewer pixels. The display mode is left out, and the picture
  stays beside a camera cutout ([On Android](#on-android)).
- Size and display mode take effect with Apply, at once, also in a
  running game; the rest at once as in the original.
- Without a chosen size the game's mode 3 is the monitor's own mode
  (1920x1080 on a 1080-line screen) instead of 1280x1024.
- A new data folder starts in mode 3, so the monitor's mode counts from
  the first map; the game alone would start it at 800x600.
- The rest applies at once as in the original.
- The side panel opens only the boxes that fit whole, at any height and
  interface size, as the original does at 800x600 and 1024x768
  (`whole_panel`). The rest of the GUI keeps the chosen size.
- With `panel_scroll` (off by default) it opens all boxes instead and
  everything below the minimap scrolls, by a bar beside the column and
  the wheel over it. Off, the game behaves exactly as without it.
- The map goes on under the side panel and below its last box, as in the
  History Edition (`map_under_panel`). Off, the strip below line 1024
  stays black as in the original.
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
`Config/GameSettings.cfg`). The size comes from `video_game_size` in
`runtime/video.c`: without a chosen size mode 3 becomes the monitor's
own mode (`video_desktop_size`), 1280x1024 only when SDL's video is not
running. A headless run on Linux with the card reports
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
behaves as before: it keeps the size it opened with. On Android it does
nothing.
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

### On Android

Android has one screen mode and no window, and SDL lists no modes, so
`runtime/video.c` makes the sizes and `display.c` leaves the display
mode out (`video_has_window_modes`).

| What | How |
|---|---|
| Room | the window's pixels without a camera cutout's strips, which the activity reports from its insets on Android 11 and later; on Android 10 the system keeps the window beside the cutout |
| Rows | the room's own size and the heights 600, 720, 900, 1080, 1200, 1440, 1600 and 2160 below it, as wide as the room's shape gives, rounded down to a multiple of 4; a room under 600 lines gets the 600-line row, scaled down |
| No size chosen | the room's own size (`video_desktop_size`) |
| A saved size | the row of the nearest height (`video_game_size`), so a 4:3 size chosen before, or one saved on another screen, fills this one |
| Panel | the display mode's title, radios and labels hidden (`SetControlVisibility`) and parked in the free lines below Apply, since a hidden control is drawn as the background over its place; Graphics and Apply move up 87 lines; Apply writes no `display_mode` |
| Cutout | where plain letterboxing would put the frame under the cutout, its strip is added to SDL's logical size and the frame drawn beside it; touch, the mouse and the keyboard's lift take it off again; checked every frame, so a turned phone moves the frame to the other side |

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

GuiEngine keeps a pointer to the set and copies nothing, so the patch
frees its copy of the last map once GuiEngine has the next one (at the
next `OpenDialog`, with `guest_free` from `runtime/mem.c`).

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
| Minimap picture, small view, left border of the map | their rectangles and the width enlarged; the border is 0 with `map_under_panel` |
| Pointer | divided for GuiEngine's events (0x18804b60) and for the map handler's minimap test (`f_004c6690`); the map gets it as it is |

The scale in force is the setting, capped so that the smaller screen is at
least 800x600, the game's smallest layout: 180 % at 1920x1080, 128 % at
1024x768, 100 % in the menus. 200 % needs 1600x1200.

GfxEngine enlarges each GUI surface with one stretched `Blt` (the panel's
boxes, the minimap's picture, windows). With `sharp_scaling` on,
`runtime/win32/ddraw.c` draws such a `Blt` as sharp bilinear: every
source pixel becomes a block of the same size (1.5 by 1.5 at 150 %), and
only a screen pixel over the edge between two blocks mixes them by the
share it covers. Nearest would make some rows and columns one pixel and
others two. The colour key counts as transparent; its share becomes
alpha on the card and a hard edge at half cover in software. The result
is kept per surface and computed again only where the surface changed;
on the card only that part is uploaded. A surface found changed whole on
three blits in a row (the minimap's picture, drawn anew every frame)
stays nearest until it holds still, since computing it whole for every
frame cost about 7 % of the frame rate.

### The side panel at any height

The side panel is a column of dialogs at the left edge, in the Romans'
set: the minimap with the icons and tab rows down to line 250, the menu
box to 600, the statistics box (dialog 1 at 0,600 210x168) to 768 and the
box with the small view (dialog 2 at 0,768 210x256) to 1024. The game
opens the last two by the height its GUI sees, above 600 and above 768
lines (`f_00561430`, `docs/game-notes.md`), so any height between 600,
768 and 1024 cut the lowest box off: 1600x900, 1280x720, and 1920x1080 at
125, 150 or 175 %.

- `whole_panel` (`patches/s4/panel.c`, a hook at 0x561570 after the first
  test) gives both tests the height of the last box that fits whole: 600
  below 768 lines, 768 below 1024. The message window keeps the real
  height, which the game saved before (`[esp+0x70]`). The game never
  turns the small view off and GfxEngine draws it while its width is
  above 0, so the patch sets that width to 0 whenever the box with the
  view stays closed; the box's callback (0x55f340) asks for the view
  again when it opens.
- `map_under_panel` (`patches/s4/uiscale.c`) sets GfxEngine's left GUI
  border to 0 instead of the panel's width (212, enlarged by the
  interface size). The border only clips the landscape: the map is drawn
  at the same place either way, and a click picks the same point. The
  panel's surfaces are blitted over the map as before, and below the
  column the map shows.
- GfxEngine keeps the landscape between frames in its scene surface and,
  while the map scrolls, moves it and draws only the strips that came
  free (`f_18c230f0`). The small view is drawn into that same surface,
  at its place under the last box, after the main view went to the back
  buffer. With the border at 0 that rectangle is part of the map, so the
  next scroll dragged the small view into it, where nothing drew over
  it again (with the border at 212 the strip from 212 on always did).
  The patch keeps the rectangle aside when GfxEngine sets the small
  view's viewport (`f_18c0e910`, replaced) and puts it back after the
  frame (`ddraw_keep_rect`, `ddraw_put_back_rect` in
  `runtime/win32/ddraw.c`). Redrawing the whole landscape every frame
  instead would cost about 40 % of the frame rate.

| Height the GUI sees | Boxes open | Examples |
|---|---|---|
| 1024 and more | all, the column ends at 1024 | 1920x1080 at 100 % |
| 768 to 1023 | down to the statistics, the column ends at 768 | 1600x900, 1920x1080 at 125 % |
| 600 to 767 | down to the menu box, the column ends at 600 | 1280x720, 1920x1080 at 150 to 180 % |

### The scrolling side panel

`panel_scroll` (`patches/s4/panel.c`, called from `uiscale.c`) opens all
boxes below 1024 lines and moves everything under the minimap's dialog
(line 210) up by an offset of 0 to 1024 minus the height. GuiEngine
keeps its layout; only GfxEngine's blits and the pointer change. Whether
the panel scrolls is taken where the boxes open, so switching it in a
game waits for the next map or size.

| What | How |
|---|---|
| Boxes | the hook at 0x561570 gives both tests 1024 lines |
| GUI surfaces | `f_18c08a40` makes the column's surfaces and surface 13 in every class at the largest one's size: below 1024x768 the statistics and the small view's box had none, and without 13 GfxEngine does not draw the small view |
| Drawing | around `f_18c08560` the column's surfaces (types 2 to 6 and 8) get their top, destination and source rectangles moved up and cut to lines 210 to the screen's end, put back after the frame |
| Small view | its rectangle moved up and cut to the screen for each frame; `display.c` no longer cuts it when it is enabled |
| Pointer | over a column dialog, y plus the offset for GuiEngine; the wheel there scrolls, except over a list or slider; GuiEngine's own move after `OpenDialog` passes as it is |
| Tooltip | GuiEngine puts surface 10 by the pointer it saw: `GetOutputHeight` gives it the offset more and the tooltip is moved back up |
| Bar | 20 lines wide beside the column, from line 210 to the screen's end or the message window; arrows scroll 20 lines, a notch 40, the track a page, the thumb drags; held, they repeat on GuiEngine's 100 ms event. Its events reach neither GuiEngine nor the map |
| Bar's picture | drawn in code into a buffer (stone, gold rim, dark groove, buttons with a gold pyramid, an engraved gold capsule as the thumb), made again only when it changes and blitted before the GUI (`ddraw_overlay`), so dialogs reaching over it stay on top |

With `map_under_panel` off the map starts right of the bar.

### Settings

| Where | Key | Meaning |
|---|---|---|
| `settings.ini` | `display_width`, `display_height` | the size for mode 3; unset, mode 3 is the monitor's own mode (1024x768 headless); on Android the row of the nearest height |
| `settings.ini` | `display_mode` | 0 fullscreen, 1 borderless, 2 window; unset, the window as before; not written on Android |
| `settings.ini` | `ui_scale` | the in-game GUI in percent, default 200 on Android and 100 elsewhere |
| `settings.ini` | `sharp_scaling` | 1 (unset): enlarged GUI as sharp bilinear; 0: nearest |
| `settings.ini` | `whole_panel` | 1 (unset): only whole boxes; 0: as in the original |
| `settings.ini` | `panel_scroll` | 0 (unset): `whole_panel` decides; 1: all boxes, scrolling below the minimap |
| `settings.ini` | `map_under_panel` | 1 (unset): the map under the panel; 0: as in the original |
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
- The side panel: `--set display_width=... --set display_height=...`
  (1280x720, 1600x900, 1920x1080, 2560x1440, 3840x2160) and `--set
  ui_scale=...` after the free game chain and `--exit-after 50000
  --screenshot`; the column ends with a whole box and the map goes on
  below it, with no small view over the map. A size change at once:
  1920x1080, then the panel's 1024x768 row (`--click 48000:22,20 --click
  51000:25,228 --click 54000:38,311 --click 56000:45,572`, `--exit-after
  70000`) closes the box with the small view. `--click 42000:1387,850` at
  2560x1440 selects the large tower with either value of
  `map_under_panel`. Two maps in one run: end
  the game (`--click 48000:22,60 --click 51000:180,228 --click
  54000:55,437`, the statistics' gem `--click 60000:612,548`), then the
  free game chain again from 64000.
- The scrolling panel: `--set panel_scroll=1` with 800x600, 1024x768,
  1280x720 and 1920x1080 at 125 to 180 %; `--wheel 42000:150,700:-30`
  over the column scrolls to its end, where the small view's box shows
  its own picture (with `--set map_under_panel=0` a box without the view
  shows the stale frame instead). A click on the bar's lower arrow
  (`--click 41000:325,1020` at 1920x1080, 150 %) scrolls 20 lines; a
  building clicked after scrolling gets its frame, and its tooltip sits
  by the pointer. Off, 800x600 and 1920x1080 at 150 % look as before.
  The thumb's drag needs the left button, which `--drag` does not send.
- Texts in another language: `--set game_language=N` (2 French, 3
  Spanish, 5 Polish, 11 Hungarian, 13 Czech), or inside the game in
  ReSettlered IV's Settings (the next start applies it).
- The Android panel on the desktop: a throwaway `return false` in
  `video_has_window_modes` and the panel chain above; Display is gone,
  Graphics follows Resolution and nothing shows below Apply. The rows
  and the cutout need a device.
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
