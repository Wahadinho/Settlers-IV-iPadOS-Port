# Windows builds

Players get the x86_64 program, built by WinLibs' GCC as
[Windows XP x64](#windows-xp-x64) says, and the arm64 one, built by
Clang in MSYS2's CLANGARM64 on arm64 Windows ([Building](#building)).
`make` also takes other compilers, and builds for x86_32 and arm32.
Some of the builds run on [older Windows](#older-windows).

## Compilers

| Target | Compiler | What to install | Build with |
|---|---|---|---|
| x86_64 | MSYS2's GCC | nothing besides MSYS2's packages | `make` |
| x86_64 | [WinLibs](https://github.com/brechtsanders/winlibs_mingw/releases) GCC | the `winlibs-x86_64-posix-seh` archive with MSVCRT | `make MINGW=gcc-x86_64` |
| x86_64 | [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases) | an `x86_64` archive, UCRT or MSVCRT | `make MINGW=llvm-x86_64` |
| x86_64 | Visual Studio's Clang | the component "C++ Clang tools for Windows", the x64 C++ build tools and a Windows SDK | [`make CC=clang`](#visual-studios-clang) |
| arm64 | LLVM-MinGW | on x86_64 Windows an `x86_64` archive, on arm64 Windows the `ucrt-aarch64` one | `make MINGW=llvm-arm64` |
| arm64 | Visual Studio's Clang, on arm64 Windows | as for x86_64, but with the ARM64 C++ build tools | [`make CC=clang`](#visual-studios-clang) |
| x86_32 | [MinGW-Builds](https://github.com/niXman/mingw-builds-binaries/releases) GCC | an `i686` archive with `posix-dwarf-msvcrt` in its name | `make MINGW=gcc-x86_32` |
| x86_32 | LLVM-MinGW | as for x86_64 | `make MINGW=llvm-x86_32` |
| x86_32 | Visual Studio's Clang | as for x86_64 | [`make CC="clang -m32"`](#visual-studios-clang) |
| arm32 | LLVM-MinGW | as for x86_64 | `make MINGW=llvm-arm32` |

### Environment variables

`make MINGW=...` finds its toolchain through an environment variable named
after the *target architecture*:

| `MINGW=` | Variable name | Example value (path to toolchain) |
|---|---|---|
| `gcc-x86_32` | `MINGW_GCC_X86_32_PREFIX` | `C:\Toolchains\mingw32` |
| `gcc-x86_64` | `MINGW_GCC_X86_64_PREFIX` | `C:\Toolchains\mingw64` |
| `llvm-x86_32` | `MINGW_LLVM_X86_32_PREFIX` | `C:\Toolchains\llvm-mingw-20261202-msvcrt-x86_64` |
| `llvm-x86_64` | `MINGW_LLVM_X86_64_PREFIX` | `C:\Toolchains\llvm-mingw-20261202-msvcrt-x86_64` |
| `llvm-arm32` | `MINGW_LLVM_ARM32_PREFIX` | `C:\Toolchains\llvm-mingw-20261202-msvcrt-x86_64` |
| `llvm-arm64` | `MINGW_LLVM_ARM64_PREFIX` | `C:\Toolchains\llvm-mingw-20261202-ucrt-aarch64`, or on x86_64 Windows `C:\Toolchains\llvm-mingw-20261202-msvcrt-x86_64` |

The architecture in the `MINGW=` and environment variable names describes the *target architecture*. The toolchain path architecture describes the host computer's architecture used to run the compiler.

MSYS2 has no SDL3 for 32-bit Windows, so those targets need a variable for
its folder too, also with Visual Studio's Clang:

| Target | Variable name | Example value (path to SDL3) | Where to get it |
|---|---|---|---|
| x86_32 | `SDL3_X86_32_PREFIX` | `C:\Libraries\SDL3-3.4.22\i686-w64-mingw32` | the `SDL3-devel` archive for `mingw` in [SDL's releases](https://github.com/libsdl-org/SDL/releases) |
| arm32 | `SDL3_ARM32_PREFIX` | `C:\Libraries\SDL3-arm32` | [built from its source](#sdl3-for-arm32) |

**IMPORTANT:** These paths **MUST NOT** have spaces in them. Unpack the
toolchains and SDL3 to a path without spaces.

To set environment variables on Windows:

1. Open Start.
2. Type "path".
3. Click on "Edit the system environment variables".
4. Click "Environment Variables..." at the bottom.
5. Under "System variables", click "New...".
6. Set the variable name and value.
7. Repeat steps 5 and 6 for each environment variable.
8. Open a new shell (MSYS2/etc): the ones already open do not see the change.
   Do not start MSYS2 from Git Bash, which may not pass the variables on.

## Building

Each target has its own MSYS2 shell and packages:

| Target | Built on | Shell | Packages |
|---|---|---|---|
| x86_64 | x86_64 or arm64 Windows | UCRT64 | the Windows row of [Setup](development.md#setup) |
| x86_32 | x86_64 or arm64 Windows | UCRT64 | the Windows row of [Setup](development.md#setup) |
| arm32 | x86_64 Windows | UCRT64 | the Windows row of [Setup](development.md#setup) |
| arm64 | x86_64 Windows | UCRT64 | the Windows row of [Setup](development.md#setup), and `mingw-w64-clang-aarch64-sdl3` |
| arm64 | arm64 Windows | CLANGARM64 | `pacman -S --needed make git zip diffutils mingw-w64-clang-aarch64-clang mingw-w64-clang-aarch64-pkgconf mingw-w64-clang-aarch64-sdl3 mingw-w64-clang-aarch64-python` |

`make MINGW=...` builds into a folder of its own, such as
`build/llvm-arm64`. Of these builds only `MINGW=gcc-x86_64` makes packages
(`make dist`, [Windows XP x64](#windows-xp-x64)). The arm64 package comes
from `make dist` in CLANGARM64, with clang for the hot module, as MSYS2
has no GCC for arm64.

### Visual Studio's Clang

Its `bin` folder has to come first in `PATH`, `VC/Tools/Llvm/x64/bin` or
`VC/Tools/Llvm/ARM64/bin` in Visual Studio's folder, and it needs a build
folder of its own:

```
VS="/c/Program Files/Microsoft Visual Studio/18/Community"
PATH="$VS/VC/Tools/Llvm/x64/bin:$PATH" make CC=clang BUILD=build/vs-x86_64
```

The `18` is Visual Studio 2026; for Visual Studio 2022 it is `2022`. For
x86_32 the last line ends in `make CC="clang -m32" BUILD=build/vs-x86_32`.

### SDL3 for arm32

SDL has no arm32 package. Building one takes the packages
`mingw-w64-ucrt-x86_64-cmake` and `mingw-w64-ucrt-x86_64-ninja`, and SDL3's
source unpacked, here in `SDL3-3.4.22`:

```
LLVM=C:/Toolchains/llvm-mingw-20261202-msvcrt-x86_64/bin/armv7-w64-mingw32
cmake -S SDL3-3.4.22 -B sdl3-arm32 -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=ARM \
    -DCMAKE_C_COMPILER=$LLVM-clang.exe -DCMAKE_CXX_COMPILER=$LLVM-clang++.exe \
    -DCMAKE_RC_COMPILER=$LLVM-windres.exe -DCMAKE_INSTALL_PREFIX=C:/Libraries/SDL3-arm32
cmake --build sdl3-arm32 --target install
```

## Limits

| Target | What it lacks |
|---|---|
| x86_32, arm32 | The launcher and packages, as the bundled TinyCC compiles for 64-bit processors only. |
| x86_64 on Windows 7 | Direct3D 12, so without a Vulkan driver the game draws in software. Builds with UCRT, as MSYS2's GCC makes them, need Microsoft's update KB2999226 there; the package for players runs without it, its gcc does not ([Windows XP x64](#windows-xp-x64)). Updates: the launcher fetches them with the `curl` that Windows ships from Windows 10 on. |
| x86_64 on XP x64 | What Windows 7 lacks, and the installer, as Inno Setup needs Windows 7: the package's zip runs, without the hot module. |

## Older Windows

Built on a newer Windows, the game also runs on these. Without a card SDL can
use it draws in software.

| System | Build with | SDL3 |
|---|---|---|
| Windows 95 OSR2.1, 98 SE, NT 4 SP6, 2000 SP4 | `make MINGW=gcc-x86_32` | [built for them](#sdl3-for-windows-95-to-2000) |
| Windows XP | `make MINGW=gcc-x86_32` | SDL's `mingw` archive, as for every x86_32 build |
| Windows XP x64 | [`make MINGW=gcc-x86_64`](#windows-xp-x64), for the launcher `make tcc`; or the zip of the package for players | SDL's `mingw` archive |

The PC needs `resettlered4.exe` and `SDL3.dll` from the build folder. On Windows
95 the game's own `Exe/MSVCRT.DLL` belongs next to them, as the system's is too
old.

### SDL3 for Windows 95 to 2000

These lack functions that SDL's own `SDL3.dll` imports.
`sdl3/SDLOldWindows.cmake` adds replacements for them to SDL 3.4.22 and leaves
out what the game can do without. It takes the packages and the source
[SDL3 for arm32](#sdl3-for-arm32) takes:

```
GCC=C:/Toolchains/mingw32/bin
cmake -S SDL3-3.4.22 -B sdl3-old -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER=$GCC/gcc.exe -DCMAKE_CXX_COMPILER=$GCC/g++.exe \
    -DCMAKE_RC_COMPILER=$GCC/windres.exe -DCMAKE_INSTALL_PREFIX=C:/Libraries/SDL3-old \
    -DCMAKE_PROJECT_SDL3_INCLUDE=C:/Projects/ReSettlered4/sdl3/SDLOldWindows.cmake
cmake --build sdl3-old --target install
```

Then, in ReSettlered IV's folder:

```
SDL3_X86_32_PREFIX=C:/Libraries/SDL3-old make MINGW=gcc-x86_32 BUILD=build/old-windows
```

### Windows XP x64

MSYS2's SDL3 and GCC need a newer Windows, so the compiler is
[WinLibs](https://winlibs.com/)' (MSVCRT) and SDL3 the `x86_64-w64-mingw32`
folder of SDL's archive. The CI makes the x86_64 package this way (`make
dist`), so its zip runs on XP x64 and its installer from Windows 7 on:

```
PKG_CONFIG_PATH=C:/Libraries/SDL3-3.4.22/x86_64-w64-mingw32/lib/pkgconfig make MINGW=gcc-x86_64 dist
```

The package's `gcc/` stays MSYS2's, as its license notices come from MSYS2's
packages. It does not start on XP x64, nor on Windows 7 without Microsoft's
update KB2999226: the launcher then says once that the faster code could not
be built, and TinyCC compiles all of the game code, which is slower.

### Limits of Windows 95 and 98

| System | What it lacks |
|---|---|
| Windows 95, 98 | Names outside the system's code page: the user folder and the game's folder must not have any. |
| Windows 95 | Sound: DirectSound opens without an error and stays silent. |
| Windows 95 | LAN games need Microsoft's Winsock 2 update (`ws2_32.dll`); without it the game says Winsock is not ready. Not tried on a real system. |
| Windows 95 | Memory: once free RAM runs out, the system hands out pages with wrong contents and the game stops. Microsoft describes such a fault ([Q179897](https://jeffpar.github.io/kbarchive/kb/179/Q179897/)). With 480 MB it plays once after each restart. |
