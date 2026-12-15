# Credits

*Die Siedler IV* was made by Blue Byte and is published by Ubisoft.
ReSettlered IV contains none of it: every player brings their own copy.

## Code in this repository

| Directory | What | License |
|---|---|---|
| `third_party/SDL3` | SDL 3.4.22 public headers, used when pkg-config has no sdl3 | zlib |
| `third_party/capstone` | Capstone 5.0.9, the x86 part: the recompiler's disassembler | BSD 3-clause; the X86 tables from LLVM under `LICENSE_LLVM.TXT` |
| `third_party/tinycc` | TinyCC 0.9.28rc (libtcc), compiles the game code in the launcher build | LGPL 2.1 or later; parts MIT (`RELICENSING`) |
| `third_party/stb` | stb_truetype 1.28, renders the fonts | public domain (or MIT) |
| `third_party/lzma` | the LZMA SDK's decoder (7-Zip 26.06), for the GOG installer's headers | public domain |
| `third_party/tinf` | tinf 1.2.1, inflates the GOG installer's parts | zlib |
| `third_party/liberation-fonts` | Liberation Sans, metric-compatible with Arial, for the game's text and the launcher | SIL Open Font License 1.1 |
| `third_party/cinzel` | Cinzel Black, the title of the launcher window (Google Fonts, commit 45071f0) | SIL Open Font License 1.1 |
| `third_party/unifrakturcook` | UnifrakturCook, the R of the logo in `tools/logo.py`; the program does not contain it | SIL Open Font License 1.1 |

## In the packages

- SDL3 (zlib): on Linux, macOS and Android built from its source release, on
  x86_64 Windows the `SDL3.dll` of SDL's release
  (`SDL3-devel-3.4.22-mingw.zip`), on arm64 Windows MSYS2's with the
  DLLs it loads, such as libiconv (LGPL 2.1 or later). Those MSYS2 DLLs
  have their notices and exact sources in the package's `licenses/dlls/`.
- On Windows the program contains parts of the MinGW-w64 runtime and, on
  x86_64 where [WinLibs](https://winlibs.com/)' GCC builds it, its
  winpthreads library (MIT and others): `licenses/MinGW-w64-runtime.txt`
  and `licenses/winpthreads-MIT.txt`. The arm64 program comes from
  MSYS2's clang.
- On Windows and Linux, GCC and binutils for the optimized module: from
  MSYS2 UCRT64 on x86_64 Windows, from Ubuntu 22.04 on Linux. The
  package's `licenses/gcc/sources.txt` lists the exact sources, with a
  copy of each in the repository's release `sources`.
- On arm64 Windows, clang, ld.lld and llvm-dlltool from MSYS2 CLANGARM64
  with the DLLs they load (LLVM, libc++, libxml2, libiconv, zlib, zstd,
  libffi); `licenses/clang/sources.txt` lists the exact sources.
- On macOS, Homebrew's clang and ld64.lld with their libraries
  (`tools/clang-bundle.sh`), on Intel those of `llvm@18`.
- Each Android APK bundles Termux builds of clang, lld, LLVM, libc++,
  libxml2, libiconv, zlib, zstd and libffi. See `assets/licenses/` in
  the APK for notices and `clang/sources-<abi>.txt` for package versions
  and sources.

## Our own

- The logo and icons in `assets/`: ReSettlered II's gold R with a Roman
  IV, drawn by `tools/logo.py`.

## Ideas

- [ReSettlered II](https://github.com/fthomys/ReSettlered2), the sister
  project, whose recompiler, launcher and packages this one follows.
  The local Discord transport in `runtime/discord.c` and the Android
  build and compiler packaging scripts come from it.
