# Performance (2026-12-07)

Frame rates of the TinyCC build (`make tcc`, the program for players) and
the gcc build (`make`), with the profiler's view of where the time goes:
first on a laptop, then on the development desktop, where the laptop's
MP3 decoder finding was followed up.

## Laptop

### Hardware

| Part | |
|---|---|
| CPU | Intel Core Ultra 5 125U: 2 P-cores (up to 4.3 GHz), 8 E-cores (3.6 GHz), 2 low-power E-cores (2.1 GHz), 14 threads |
| GPU | Intel Graphics (Meteor Lake, integrated), Vulkan through SDL_GPU |
| RAM | 16 GB |

The system was Linux on x86-64, where `fpreg` was then `long double`
(`double` on every host since the desktop measurement below).

### Method

- Code of 2c6eb2f. The first two runs were one pull earlier (a95835c with
  the same fix); the commits in between change the launcher, the game
  language and GDI text, nothing on the measured paths.
- Headless, a fresh `--user-dir` for every run. Where a row names
  settings, `Config/GameSettings.cfg` was written into the user folder
  before the start: the file the game creates, with that value changed.
- A free game on the first map at 800x600. On this machine the main menu
  comes about 28 s after the start (TinyCC), so the chain in
  `docs/development.md` was moved back: `--click MS:300,300` at 3, 5 and
  7 s, then every 3 s up to 28 s, to skip the videos; Single Player at 38000 (630,254), the map at
  43000 (550,420), start at 49000, 56000 and 63000 (700,548). The map runs
  from about 75 s.
- Five `--drag` scrolls from 92 s, `--fps`, `--profile 92000:FILE`,
  `--exit-after 140000`. A sampler read per-thread CPU time, the core and
  the clock every 5 s.

### Results

| Build | Settings | fps in the game | Profile in the game |
|---|---|---|---|
| TinyCC | as the game creates them: `LandscapeHardware = 1`, `ObjectHardware = 0` | 3 to 4 | GfxEngine 71.5 % (0x18c04910 alone 62.7 %), mp3dec.asi 21 %, S4_Main 7 % |
| TinyCC | `ObjectHardware = 1` | 25 to 30 | mp3dec.asi 50 %, GfxEngine 37 %, S4_Main 8.6 %, mss32 3.2 % |
| TinyCC | `ObjectHardware = 1`, `MusicEnabled = 0` | 25 to 30 | mp3dec.asi 50 %, GfxEngine 37 %, S4_Main 8.7 % |
| gcc (`gen/` at `-O1`) | `ObjectHardware = 1` | 370 to 840 | GfxEngine 82 %, S4_Main 13.6 %, mp3dec.asi 2.4 % |

Main menu, TinyCC: 31 fps, mp3dec.asi 51 %, SoundEngine 27 %.

Start of the TinyCC build: translating the copy 4.5 s, compiling `gen/`
2.3 s. `make` for the gcc build (recompiler and `gen/` at `-O1` on all
threads): 84 s.

Screenshots of every run showed the map drawn right. In the gcc run the
view moved much further: `--drag` moves at most one step per pass of the
message loop, so a slow run scrolls less.

### Findings

1. TinyCC's code is the limit, not the hardware. All work runs on one host
   thread at about 100 %, always on a P-core at 4.2 to 4.3 GHz, with no
   thermal throttling. gcc's build is 13 to 30 times faster on the same
   path.
2. With TinyCC, half the time goes to `mp3dec.asi`, Miles' MP3 decoder;
   with gcc it takes 2.4 %. Not reproduced on the desktop (below).
3. `MusicEnabled = 0` does not stop the decoding: the same frame rate, the
   same 50 % in `mp3dec.asi`. The game only mutes the music stream
   (`docs/game-notes.md`, Sound and video path).
4. Hardware landscape with software objects costs most: GfxEngine reads
   the 3D surface back from the card every frame, and its `Lock` loop at
   0x18c04910 takes 62.7 % (`docs/game-notes.md`, The hardware path in
   use). A fresh user folder gets this mode when the game folder has no
   `Config/GameSettings.cfg`: the game then writes
   `LandscapeHardware = 1` and `ObjectHardware = 0`. Seen with a copy whose
   `Config` holds only `MiscData1.cfg`.

### Not measured

- A window: presenting and scaling to the display's resolution.
- The full software renderer (both flags 0).
- Windows on this hardware.

### The mix and `no_render_mix` (2026-12-07)

The same laptop, the gcc build (`make`, with the hot list), headless,
a fresh `--user-dir` per run, `--set skip_intro=1`, a free game on the
first map (Single Player at 10 s, the map picture at 15 s, start at 21,
28 and 35 s), `--fps` up to 80 s, 800x600.

| Settings | fps in the game |
|---|---|
| `no_render_mix` off: the game's default, landscape on the card, objects in software | 5.1 |
| `no_render_mix` on: both on the card | 360 to 384 |

The screenshots at 80 s show the same picture.

### Selection rectangle (2026-12-08)

One headless free game at 800x600 with TinyCC and Vulkan through
lavapipe. A scripted left drag held the same rectangle twice, with
`gpu_selection_outline` off first and on for the reverse drag.

| Selection outline | fps while held |
|---|---|
| Original pixel path | 58 to 65 |
| GPU fills | 107 to 110 |

The map ran at about 112 fps outside the drags. The original path
downloaded the full scene for each outline. With GPU fills the trace
showed no scene downloads during the drag. Both screenshots showed
the same 1,260 white outline pixels. After release the outline was
gone and the units were selected. Windowed performance on a physical
GPU remains to be measured.

### Side panel and interface scaling (2026-12-15)

Headless free games on the laptop, gcc build, Vulkan on the Intel
driver, 1920x1080 at an interface size of 150 %, `--fps`, the last two
readings in the game.

| `map_under_panel` | `sharp_scaling` | fps in the game |
|---|---|---|
| off | off | 197 to 203 |
| on | off | 171 to 180 |
| on | on, every enlarged surface | 152 to 168 |
| on | on, the minimap's picture nearest | 173 to 176 |

The map under the panel draws about 16 % more landscape at 150 % (the
panel's 318 columns over the full height). Sharp bilinear computed the
minimap's picture whole every frame (86,400 pixels a blit); since it
changes whole every frame it now stays nearest. Windowed fps on the
laptop's screen remain to be measured.

## Desktop: the MP3 decoder and TinyCC's helpers

### Setup

| Part | |
|---|---|
| CPU | AMD Ryzen 7 5800X3D: 8 cores, 16 threads |
| Windows | Windows 11 |
| Linux | Ubuntu 26.04 in WSL 2 on the same machine, SDL3 3.4.22 built without X11 and Wayland, the program built from source there with `make tcc` |

- Headless, a fresh `--user-dir` for every run, the game folder's own
  `Config/GameSettings.cfg` (`LandscapeHardware = 1`,
  `ObjectHardware = 1`, `MusicEnabled = 1`). The TinyCC builds compile
  the same `gen/` (`--gen`).
- Main menu: `--profile` from 40 to 60 s. The menu is held at 32 fps, so
  most of its samples are waiting; the decoder's share is real work, about
  the same amount every second.
- Free game: the laptop's chain at 1280x1024, `--profile` from 90 to
  130 s, no scrolling.

### Results

| System | Build | fps in the game | `mp3dec.asi` in the menu | `mp3dec.asi` in the game | TinyCC compiling `gen/` at start |
|---|---|---|---|---|---|
| Windows | TinyCC, helpers as functions | 25 | 7.3 % | 6.2 % | 4.8 s |
| Windows | TinyCC, helpers as macros | 44 | 5.3 % | 4.0 % | 4.9 s |
| Windows | gcc `-O1` | 125 | | 0.5 % | |
| Linux | TinyCC, helpers as functions | 23 | 10.5 % | 11.0 % | 2.9 s |
| Linux | TinyCC, `fpreg` as `double` | 26 | 7.4 % | 7.6 % | 2.9 s |
| Linux | TinyCC, helpers as macros | 30 | 8.7 % | 9.5 % | 4.4 s |
| Linux | TinyCC, macros and `double` | 37 | 6.6 % | 6.1 % | 4.4 s |

In the game the rest goes to GfxEngine (55 to 68 % with TinyCC, 86 %
with gcc), S4_Main (15 to 20 %) and Miles' mixer in `mss32.dll` (10 to
16 %). After the `double` rows the owner chose `double` for `fpreg` on every
host (2026-12-07). Screenshots of the game runs
showed the map drawn right in every build.

### Findings

1. The laptop's 50 % is not reproduced: on this machine the decoder takes
   4 to 11 % of TinyCC's time, on Windows and on Linux. On Linux,
   `long double` makes it about 1.4 times slower than `double`. Whether
   TinyCC's x87 code costs more on the laptop's Intel CPU is open; the
   laptop run is to be repeated with the macros.
2. TinyCC does not inline `static inline` functions, so `RD`, `WD`,
   `PUSH32`, `POP32`, `SHADOW_PUSH` and the x87 loads and stores were
   calls in nearly every translated instruction. As macros under
   `__TINYC__` (`runtime/cpu.h`, `runtime/fpu.h`) the free game runs 75 %
   faster on Windows and 30 % faster on Linux; gcc's code does not
   change.
3. TinyCC folds `MEM` plus a constant address into one 64-bit constant
   and addresses memory with it as a 32-bit displacement (`gen_modrm_impl`
   in `x86_64-gen.c` takes the constant as an `int`), so `RD(0x78031038)`
   as a macro read the wrong place. For TinyCC, `MEM` is a `static const`
   pointer, which it does not fold.
4. With the macros, TinyCC on Linux takes 4.4 s instead of 2.9 s to
   compile `gen/` at start; on Windows it stays at 4.9 s. Why the two
   differ was not checked.

### Not measured

- The laptop with the macros.
- A window.

## The hot list (2026-12-07)

The owner's plan (docs/roadmap.md, milestone 5): gcc compiles the measured
hot functions once, TinyCC the rest. Measured on the desktop under
Windows, headless, with the profiles of the TinyCC build listing every
function.

### Profiles

| Run | Settings | Functions for 90 / 95 / 99 % of the game code's samples |
|---|---|---|
| The logo videos and the intro, 7 to 70 s | | 14 / 23 / 43 |
| A free game with five scrolls, 90 to 150 s | GPU path | 30 / 53 / 126 |

The software renderer (`--set software_render=1`) adds its own. The
lists of that day held the functions for 99 % of each of the three runs,
175 in nine modules (`"hot"` in `config/*.json`); the recompiler added the
64 functions they jump into, 239 in all, in 35 files of 3.8 MB C. The
section below adds to them.

### Results

| Run | TinyCC alone | TinyCC and the hot module | gcc `-O1` throughout |
|---|---|---|---|
| Videos (640x480, 25 frames a second) | 22 to 26 fps | 25 fps | 25 fps |
| Free game with scrolling, GPU path, 1280x1024 | 45 to 51 fps | 117 to 146 fps | 115 to 156 fps |
| The same with the software renderer | 13 to 14 fps | 50 to 60 fps | 59 to 70 fps |

`tools/hot-module.sh` builds the module with MSYS2's gcc on 12 of the 16
threads in 6 to 7 s; TinyCC compiles the rest at start in about 5 s, as
before.

### Findings

1. The time is concentrated: under 250 functions of 28 898 carry the
   game. The first list, without the jump targets, left the software
   renderer at 44 fps: 0x18c2f639 jumps into 0x18c2f695 and 0x18c2fde9,
   which TinyCC still compiled, and the profile counted their time for
   0x18c2f639. The recompiler now takes jump targets in.
2. On the software renderer the mix stays about 15 % behind gcc
   throughout. Every hot function remains in the module (95 % of the
   samples), so the cause is in how the module's code runs; open. A
   guess: the module reaches `cpu` through a pointer held in a register,
   where the program's own code addresses it directly.
3. Linux (Ubuntu 26.04 in WSL 2): the hot module as `hot.so` works with
   the software renderer (200 s). On the GPU path WSL's software Vulkan
   driver (lavapipe) crashes in its own worker thread (a `memcpy` at
   address -1) after about a minute at about 55 fps, with the module and
   with the gcc build alike, never at TinyCC's 37 fps; the laptop's Intel
   driver ran gcc at 370 to 840 fps. Not followed up.

### Not measured

- A long game, campaigns, many settlers: the lists cover the start of
  one map.
- Linux with a real graphics driver; the laptop.


## More hot functions (2026-12-15)

Five headless profiles of the TinyCC build without the module on the
laptop, gcc build otherwise as of this date:

| Profile | Settings | Game code already in the hot list |
|---|---|---|
| Menus and loading a free game, 1 to 46 s | 1920x1080 | 85.7 % |
| Scrolling and wheel zoom, 50 to 100 s | 2560x1440, interface 125 %, map under the panel | 98.7 % |
| The same in software | 1920x1080, `software_render=1` | 99.0 % |
| Four minutes of play without input, 60 to 300 s | 1920x1080 | 98.6 % |
| Clicking through the side panel's tabs | 1920x1080 | 98.6 % (GuiEngine2 0.1 %) |

`tools/hotlist.py --add` took 99 % of the loading profile and 99.5 % of
the other four: 374 functions in 14 modules, 439 with the jump targets,
in 62 files of 6.9 MB C. The hot module builds in 8 s on 10 threads
(5 s before).

| Hot list | Map shown after the start click | fps in the game, 1920x1080, GPU |
|---|---|---|
| 175 functions | 7.8 s, 6.9 s | 155 to 166 |
| 374 functions | 6.1 s, 5.5 s, 5.7 s | 158 to 167 (one run 142 to 156) |

Loading a map is about 1.5 s faster; the frame rate in the game stays
the same, since the old list already held almost all of it.
