# Coverage

How much of the game is recompiled, module by module. Every PE module
the game ships is translated from x86 to C before the build; Windows,
DirectX and the hardware are not translated but written natively in
`runtime/` (second table).

This is recompilation, not decompilation: the output is C that does
what the machine code does, register by register, not readable source.

Coverage is the share of a module's code that the static analysis
reached and translated. A code section holds more than code, so the
recompiler sorts every byte of it into one of four kinds:

| Kind | What it is |
|---|---|
| reached | instructions the analysis reached; they are translated |
| padding | int3 and nop bytes that align the next function, and the no-op fillers before a switch table |
| data | switch tables and their byte index tables, also those of functions nothing calls |
| not reached | code no path reaches |

Padding and data are no code and count for neither side: coverage is
reached / (reached + not reached). Counted against all bytes,
`S4_Main.exe`'s 94 KiB of padding and 28 KiB of data would show as
missing (90.3 % instead of 96.9 %).

What is not reached is code nothing calls or jumps to. A pointer in the
data names three pieces of it in `S4_Main.exe`, 82 bytes together; the
rest are functions the linker kept although nothing uses them. The
samples are whole functions with VC6's usual starts. `MapAccess.dll`
and `SaveGameAccess.dll` stay near half because each carries the same
8.4 KiB of functions (equal sizes in both) that nothing in it calls.
When the game does reach an untranslated address, it stops with that
address, and the address goes into the module's `config/*.json` as an
extra entry. So far that happened only for MSVCRT's `memcpy`, whose tail
copies go through a table the analysis does not see (four entries).

`gen/analysis.log` has, per module, the line `code bytes:` with the four
kinds, a `gap` line for every stretch of 16 bytes or more that is not
reached, and a `missed` line for every one a pointer in the data names.

The numbers come from the recompiler with Capstone 5.0.9; rerun it when
the analysis or a config changes.

## Translated modules

| Module | What it is | Code | Functions | Instructions | Not reached | Coverage |
|---|---|---|---|---|---|---|
| `S4_Main.exe` | the game: simulation, menus, main loop | 1790 KiB | 16650 | 514698 | 51.9 KiB | 96.9% |
| `GfxEngine.dll` | graphics engine, software renderer and Direct3D path | 188 KiB | 435 | 52494 | 4.5 KiB | 97.6% |
| `GuiEngine2.dll` | menu and panel widgets, GDI text | 30 KiB | 160 | 9199 | 1.5 KiB | 94.8% |
| `EventEngine.dll` | input events | 5 KiB | 118 | 1643 | 0.1 KiB | 97.8% |
| `SoundEngine.dll` | the game's sound layer over Miles | 15 KiB | 317 | 5182 | 0.4 KiB | 97.5% |
| `VideoEngine.dll` | the game's video layer over Bink | 1 KiB | 45 | 338 | 0.1 KiB | 91.5% |
| `EconomyAI.dll` | computer players | 83 KiB | 747 | 24999 | 8.6 KiB | 89.0% |
| `MapAccess.dll` | map file access | 22 KiB | 173 | 3521 | 9.8 KiB | 53.9% |
| `MapGenerator.dll` | random maps | 28 KiB | 93 | 8794 | 0.1 KiB | 99.7% |
| `SaveGameAccess.dll` | saved game files | 19 KiB | 161 | 2863 | 8.8 KiB | 51.2% |
| `RTComp.dll` | graphics decompression | 92 KiB | 276 | 26864 | 11.4 KiB | 87.3% |
| `Utility.dll` | helpers | 79 KiB | 329 | 26907 | 0 | 100% |
| `BB_Support.dll` | Blue Byte support library | 12 KiB | 232 | 3878 | 0.1 KiB | 98.8% |
| `S4_BBGCClient.dll` | Blue Byte Game Channel client (online, long gone) | 31 KiB | 531 | 8529 | 3.1 KiB | 88.8% |
| `mss32.dll` | Miles Sound System 6.1 | 241 KiB | 1224 | 73205 | 3.1 KiB | 98.6% |
| `mp3dec.asi` | Miles MP3 decoder (music) | 64 KiB | 256 | 19436 | 3.2 KiB | 95.0% |
| `mssv12.asi` | Miles voice codec | 104 KiB | 475 | 32065 | 5.8 KiB | 94.4% |
| `mssv29.asi` | Miles voice codec | 107 KiB | 508 | 33169 | 5.6 KiB | 94.7% |
| `binkw32.dll` | Bink video | 205 KiB | 675 | 60431 | 3.5 KiB | 98.3% |
| `MSVCRT.DLL` | Visual C++ 6 C runtime | 190 KiB | 1461 | 68371 | 0.2 KiB | 99.9% |
| `MSVCP60.DLL` | Visual C++ 6 C++ library | 167 KiB | 3454 | 62117 | 0 | 100% |
| `MSVCIRT.DLL` | Visual C++ 6 iostreams | 28 KiB | 578 | 10554 | 0 | 100% |
| **All 22** | | **3501 KiB** | **28898** | **1049257** | **121.8 KiB** | **96.4%** |

The total weighs each module by its code. `MSVCP60.DLL` has 18 bytes
not reached, `Utility.dll` one; both round to 100 %.

## Written natively

These Windows parts are not translated: the game's calls into them land
in C functions of the runtime. Only what the game calls exists; any
other function or COM method stops with its name.

| Windows part | Runtime file | What is there |
|---|---|---|
| `KERNEL32` | `runtime/win32/kernel32.c`, `seh.c` | files, file mappings, heaps, modules, threads, events, mutexes, waits, critical sections, locale, exceptions |
| `USER32` | `runtime/win32/window.c`, `user32.c` | windows, message queue, timers, mouse and keyboard, cursors, resources |
| `GDI32` | `runtime/win32/gdi32.c` | bitmaps, DCs, fonts and text (Liberation Sans for Arial) |
| `ADVAPI32` | `runtime/win32/advapi32.c` | registry (in memory) |
| `SHELL32` | `runtime/win32/shell32.c` | `ShellExecuteA` for opening local HTML and PDF documents |
| `WINMM` | `runtime/win32/winmm.c` | timer; no mixer, no microphone |
| `OLEAUT32`, `VERSION`, `DBGHELP` | `oleaut32.c`, `version.c`, `dbghelp.c` | the few functions called |
| DirectDraw 7 | `runtime/win32/ddraw.c` | surfaces in software (RGB565), flips, blits, color keys, clipper |
| Direct3D 7 | `runtime/win32/d3d.c`, `runtime/gpu.c` | the device GfxEngine's hardware path uses, drawing on the graphics card with SDL_GPU |
| DirectSound | `runtime/win32/dsound.c` | buffers mixed in software on SDL audio |
| `WS2_32`, `WSOCK32` | `runtime/win32/ws2_32.c` | IPv4 sockets (UDP and TCP), `select`, host names, on the host's sockets |

The host side (window, picture, input, sound output, graphics card) is
SDL3: `runtime/video.c`, `runtime/audio.c` and `runtime/gpu.c`. Sockets
come from the system through `runtime/host.h`.
