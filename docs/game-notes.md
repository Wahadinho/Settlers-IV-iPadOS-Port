# Game notes: Die Siedler IV Gold (GOG)

Everything known about the game's files, executables and data. Every
address here was read from the binary; nothing is guessed. Addresses are
the GOG version's (`S4_Main.exe` 2.50.1516) unless a line says otherwise.

A finding goes in once, in the section it belongs to, and is corrected
there when it turns out wrong. Not here: what our patches do (the code and
`docs/graphics.md`), test runs, dates and history (git). Measurements go
into `docs/tests/`.

## The copy we have

GOG "The Settlers 4 Gold", English, installed with GOG Galaxy.

| Field | Value |
|---|---|
| GOG game id | 1207659254 |
| GOG build id | 52396510188605666 |
| Main program | `Exe/S4_Main.exe`, working directory `Exe/` (from `goggame-1207659254.info`) |
| Editor | `Editor/S4Editor.exe`, working directory `Editor/` |
| Language | English (registry `Language` = 0, `Config/MiscData1.cfg` `Language = 0`); `game.lib` holds the texts of 14 languages |

The GOG installer writes these values under `HKLM\Software\BlueByte\Settlers4`
(`goggame-1207659254.script`); the game reads them through `ADVAPI32`
(`RegOpenKeyExA`, `RegQueryValueExA`, string `SOFTWARE\BlueByte\Settlers4\`):

| Key | Value | Data |
|---|---|---|
| `Settlers4` | `Language` | dword 0 |
| `Settlers4` | `Version` | dword 1516 |
| `Settlers4` | `Program` | `exe\s4_main.exe` |
| `Settlers4` | `Path` | install folder |
| `Settlers4\Extra1` | `CDVersion` | dword 901 (Mission CD) |
| `Settlers4\Extra2` | `CDVersion` | dword 1090 (Trojans add-on) |
| `Settlers4\S4Editor` | `Language`, `Version` (1644), `EditorPath`, `Help`, `DataPath`, `UserMapDir`, `SourceMapDir` | |

The runtime answers these reads from a registry in memory
(`runtime/win32/advapi32.c`), seeded with the values above and `Path` =
`C:\Settlers4`. Keys it does not know, such as the CPU key of the CPU
check, are reported as missing. The install also
registers a compatibility shim database (`goggame.sdb`) and enables the
Windows DirectPlay feature (`directplay.cmd`); neither matters to us.

## GOG offline installer

The launcher unpacks GOG's offline installer itself (`runtime/inno.c`,
docs/launcher.md). Everything it relies on, read from
`setup_the_settlers_4_gold_2.50.1516_v2_(30536).exe` and
checked against innoextract's sources:

| Field | Value |
|---|---|
| Size | 662,508,360 bytes, one file, no `.bin` beside it |
| sha256 | `6059bd300b47ad62e84d3c777d505a3325fad9f8836bebc252d63ca736450642` |
| CRC32 | `a520753d` |
| Setup data | `Inno Setup Setup Data (5.6.2) (u)`, the Unicode build: strings in UTF-16LE |
| Offset table | resource RT_RCDATA 11111 at file offset 0x2e36c, 44 bytes: magic `rDlPtS` `cd e6 d7 7b 0b 2a`, revision 1, total size, loader offset, size and CRC, then the setup headers (661,874,133) and the data (192,512), and a CRC-32 over the first 40 bytes |
| Header blocks | two, each a CRC-32 over the next 5 bytes, a size and a compressed flag, then pieces of 4096 bytes, each after its own CRC-32; the pieces together are LZMA1 with its 5 property bytes in front. 1,070,343 and 57,276 bytes unpacked |
| Entries | 7 languages, 826 messages, 1 permission, 2 types, 1 component, no tasks, 2 directories, 802 files, 774 data entries |
| Compression | LZMA2 (method 4) for compressed chunks, but no game file uses one |
| Encryption | none |

The first block, in this order (a string is a 32-bit length and that
many bytes; a version range is 20 bytes, begin and end, each a Windows
and an NT version of build u16, minor and major byte and a service pack
of two bytes):

- The header: 30 strings, 4 more (licence, info before, info after and
  compiled script), 16 counts (languages, messages, permissions, types,
  components, tasks, directories, files, data entries, icons, ini,
  registry, delete, uninstall delete, run and uninstall run entries),
  then 93 bytes: a version range, two colours (8), image alpha (1),
  the password's SHA-1 and salt (28), extra disk space and slices per
  disk (12), uninstall log mode, the dir-exists warning, privileges,
  language dialog and detection, compression (1 each), architectures
  (2), dir and group page (2), uninstall size (8) and 45 option flags in
  6 bytes (bit 36: encrypted).
- Each language: 10 strings, its id, four font sizes, right to left
  (21 bytes). Message: 2 strings, a language (4). Permission: 1
  string. Type: 4 strings, version range, flags, setup type, size (30).
  Component: 5 strings, extra space, level, used, version range, flags,
  size (42). Task (none here; after innoextract): 6 strings, level,
  used, version range, flags (26). Directory: 7 strings, attributes, version range,
  permission, flags (27).
- Each file: source, destination, font, assembly, components, tasks,
  languages, check, after install and before install (10 strings), a
  version range, the data entry (4), attributes (4), external size (8),
  permission (2), 32 flags (4) and the file type (1).

The second block holds the data entries, 74 bytes each: first and last
slice, the chunk's offset from the data's start, the offset in the
chunk (8), size (8), chunk size (8), SHA-1, file time (8), file
version (8) and flags (2: 0x10 call instruction filter, 0x40 encrypted,
0x80 compressed). A chunk starts with `zlb` 0x1a.

GOG's own scheme: 798 of the 802 file entries go to `{tmp}`, named
after an MD5 (the others are `{app}\goggame-1207659254.ico`,
`{app}\webcache.zip`, GOG's uninstaller in `{commonappdata}` and one
external entry without a destination). The
script calls in an entry's check, after-install and before-install
strings name the real files:

- `before_install('<the file's MD5>', '<path in the game folder>', <parts>)`
  on a file's first entry;
- `after_install('<the part's MD5>', <stored size>, <size>)` on every
  part, in order. A part is 10,485,760 bytes but the last, a zlib stream
  (header and Adler-32) the installer stores as it is;
- `check_if_install('en-US#pl-PL#', '32#64#', '')`, the languages: 428
  files for both, 85 for `en-US` only, none for `pl-PL` alone;
- the same calls with `_dependency` for 158 redistributables
  (`__redist\DirectX`, `__redist\ISI`), which ReSettlered IV leaves out.

That gives 513 game files, 758,339,725 bytes. All of them match their
MD5s, `Exe/S4_Main.exe` has the sha256 of its config, the other 21
modules match theirs, and the recompiler translates the unpacked copy
as it does the installed one (96.4 % of the code).

## Executables and DLLs

All are 32-bit x86 PE files (machine 0x14c). Our own Blue Byte modules
were built with Visual C++ 6.0 (linker 6.0), Release, from
`D:\Src\SourceSafe\Settlers4Project\...` (PDB paths in the debug
directories; the PDBs are not shipped). None is packed: section names are
the standard ones and `.text` entropy is 6.1 to 6.6. No SafeDisc or other
copy protection signature was found (`stxt`, `SECDRV`, `SafeDisc` absent).

`S4_Main.exe` still contains the strings `Please insert a Settlers IV
CD-ROM in any CD drive.` and imports `GetDriveTypeA`; whether the GOG
build still runs a CD check, and how it passes, is not known yet. Find
out from the code before answering it in the runtime.

### Game modules (Blue Byte, in scope for translation)

sha256 per file, timestamp from the PE header (UTC).

| File | Size | Base | Entry | Built | sha256 |
|---|---|---|---|---|---|
| `Exe/S4_Main.exe` | 2633811 | 0x00400000 | 0x005b063a | 2003-10-14 | `4b1670e105a2e75da73f6248d8ac88264543c5480b3fa19066a3d61d95ce29b1` |
| `Exe/GfxEngine.dll` | 299091 | 0x18c00000 | 0x18c3003a | 2001-11-20 | `4a78e4659e9c1f216be4ad0b5afab5263d0036b7cbb5a5bf92409283092591ab` |
| `Exe/GuiEngine2.dll` | 53333 | 0x18800000 | 0x1880877d | 2001-11-20 | `cf2c8da1b52546fe0abc1757c356f5945976ee42e58d3d03a480d09be7e41ae0` |
| `Exe/EventEngine.dll` | 24664 | 0x18400000 | 0x18402185 | 2001-11-20 | `1f61e593f371eec9ac789c60113a63d392bfdd103cb183ae8b0f71a7cccdd9fb` |
| `Exe/SoundEngine.dll` | 36949 | 0x19000000 | 0x190049b5 | 2001-12-11 | `2eb00e4b0f0dd3ca27873ebd1be6aee2616037dab32e6c901ce12aec4e5ab389` |
| `Exe/VideoEngine.dll` | 20568 | 0x19400000 | 0x1940133a | 2001-11-20 | `3593786936c2377a34b409647ef3155d529f41c7367ead16317f4e670f6a16fc` |
| `Exe/EconomyAI.dll` | 106580 | 0x19800000 | 0x19814ad8 | 2001-11-20 | `4ac3c8b3f791c70647c8baddb2c8b4494d41bdc81e71020609682390400efdbd` |
| `Exe/MapAccess.dll` | 45139 | 0x19c00000 | 0x19c0649f | 2001-11-20 | `4915cf1fc90e33173520c725dedcd472fde77af63a10f91868d8b7c3eda4e29f` |
| `Exe/MapGenerator.dll` | 45139 | 0x1a800000 | 0x1a807e07 | 2001-11-20 | `f843d491c14fabba9eff93a59901a6b626e640284deacdd5ca067ebf7625e8c8` |
| `Exe/SaveGameAccess.dll` | 41053 | 0x1ac00000 | 0x1ac04e39 | 2001-11-20 | `f9a60665e54070e26643afb0056bc587d055dbb17bd0a4fc95fe70a0e1ca5fed` |
| `Exe/S4_BBGCClient.dll` | 57422 | 0x1a400000 | 0x1a407f7b | 2001-05-30 | `a7f90256f0a43eb5f9a16cf154e7dc2b3fefe8788b5a4f8feddd987243af7e8c` |
| `Exe/BB_Support.dll` | 36951 | 0x18000000 | 0x18003efb | 2002-01-22 | `2c178acc130934b073098c8cec96d58240da56575e45bc3f188cbd16da2a6fde` |
| `Exe/RTComp.dll` | 122958 | 0x10000000 | 0x10017ca5 | 2001-02-15 | `1d6fe69fcb9a7cf562c09778b81d097c038e9f625235b87dfd35c2fd05aa022a` |
| `Exe/Utility.dll` | 102400 | 0x10000000 | 0x10014b41 | 2001-01-23 | `5a5878b2fdc79d65500ed31c6404d88521a1aaf4055befb0c3e7aa61a77a9508` |

`S4_Main.exe` has no relocations (fixed at 0x400000). Every DLL has a
`.reloc` section. Most DLLs have distinct preferred bases, but `RTComp.dll`
and `Utility.dll` (and the editor's `LngSat*.dll`) all want 0x10000000,
so at least one of them must be relocated, just as Windows does.

`S4_Main.exe` imports `GfxEngine`, `GuiEngine2`, `EventEngine`,
`SoundEngine`, `VideoEngine`, `EconomyAI`, `MapAccess`, `MapGenerator`,
`S4_BBGCClient` and `BB_Support` statically. `RTComp.dll` (exports
`GetLibInstance`, `GetLibVersion`) and `Utility.DLL` (BMP and JPEG
load/save) appear only as strings and are loaded with `LoadLibraryA`. The
strings `WS2_32.DLL` and `WSOCK32.DLL` suggest the network code loads
Winsock dynamically too.

### Third-party middleware (shipped as binaries)

| File | Product | Version | Base | sha256 |
|---|---|---|---|---|
| `Exe/mss32.dll` | Miles Sound System | 6.1c | 0x21100000 | `2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd` |
| `Exe/mp3dec.asi` | Miles MP3 decoder provider | 6.1c | 0x26f00000 | `0a6db88a5fad28168c1dac700473c5709b17802c33e36b2668c3300c1e580fad` |
| `Exe/mssv12.asi` | Miles voice codec provider | 6.1c | 0x26600000 | `1f27fed68d5985d7cb923508a9764c32a2ea6747069588afb166197e8bbfb508` |
| `Exe/mssv29.asi` | Miles voice codec provider | 6.1c | 0x26400000 | `ccaa347d91388314d2d480c019f1746d2718319b55642c4b43b434dca5c57153` |
| `Exe/binkw32.dll` | Bink video | 1.2d | 0x30000000 | `b80c9c91cf3d354d38a89d136793a141c9cbd19e2a6118c8a3863af674e7cd8f` |

`mss32.dll` creates its own threads and drives `waveOut`, `midiOut` and
DirectSound; the `.asi` files are Miles RIB providers loaded by
`mss32.dll` at run time. `binkw32.dll` has 30 code sections named for its
blitters (`BINK32`, `BINKYUY2`, ...) and plays sound through Miles
(`BinkOpenMiles`).

### Microsoft runtime DLLs (shipped next to the game)

| File | Version | sha256 |
|---|---|---|
| `Exe/MSVCRT.DLL` | 6.00.8797.0 | `887eb5ce93edb7192ca3e9220f07f9ca0f94db02af5862ebcbdfcb852db99fd1` |
| `Exe/MSVCP60.DLL` | 6.00.8168.0 | `2b6b93c2d66969eb00258e2b5ad6172decebada096e3b1b077a3380c80e4a072` |
| `Exe/MSVCIRT.DLL` | 6.00.8168.0 | `647f7534aaaedffa93534e4cb9b24bfcf91524828ff0364d88973be58139e255` |
| `Exe/DbgHelp.dll` | 5.00.2195.2104 | `cd3f9b8385b4b0e094eae21ef1c899a741af855f4b7239d4caa9b9c213ae6015` |

On real Windows `MSVCRT.DLL` is a KnownDLL, so the system copy is used
instead of this one. `DbgHelp.dll` is loaded by `BB_Support` only for
crash dumps (`BBSupportLoadDbgHelpDll`).

### Not ours

| File | What it is |
|---|---|
| `Exe/ddraw.dll` (2018, MSVC 14, sha256 `0acac8ca...0131`) | A DirectDraw/Direct3D 1-7 wrapper added by GOG (RTTI names `m_IDirect3D7`, `m_IDirectDrawSurface7`, the dxwrapper project's naming). It replaces the system `ddraw.dll`. We implement DirectDraw ourselves and ignore it. |
| `Editor/ddraw.dll`, `Editor/dxwrapper.dll`, `Editor/dxwrapper.ini` | DxWrapper stub and DLL by Sadrate (1.0.188.1 / 1.0.3897.21) for the editor. |
| `S4.exe` (2000-10-24, 40960 bytes) | Old autorun/launcher: `CreateProcessA`, a window with a bitmap. Not needed. |
| `bbinst.dll` | Blue Byte InstallShield extension. Not needed. |
| `unins000.*`, `goggame*`, `webcache.zip`, `*.ico` | GOG installer and Galaxy files. |

### Editor (later, optional)

`Editor/S4Editor.exe` (2.0.1644, sha256 `cd482971...4c74783`, base
0x400000, no relocations) with its own copies of `GfxEngine.dll`
(identical to the game's), `MapGenerator.dll` (identical), `BB_Support.dll`
(older build) and the language resource DLLs `LngSat00.dll` and
`LngSat01.dll`. It uses common controls, property sheets and file
dialogs, so it needs a much larger slice of `USER32` than the game.

## S4_Main.exe in detail

Version resource: FileVersion `2, 50, 1516, 0`, ProductName `The Settlers
IV`, company Blue Byte Software. Rich header: VC++ 6.0 SP5-era tools
(build 8966 objects, 8447 linker). An 83-byte overlay after the last
section is the CodeView `NB10` record.

| Section | VA | Virtual size | Raw size | Notes |
|---|---|---|---|---|
| `.text` | 0x00401000 | 0x1bf737 | 0x1c0000 | 1.75 MiB of code |
| `.rdata` | 0x005c1000 | 0x063560 | 0x064000 | IAT at 0x5c1000, vtables, RTTI, strings |
| `.data` | 0x00625000 | 0x40f564 | 0x05d000 | 64 MiB virtual: about 63 MiB is zero-filled BSS |
| `.rsrc` | 0x00a35000 | 0x000e20 | 0x001000 | version, icon, a dialog |

The image spans 0x400000 to 0xa36000.

### Start-up

The entry point 0x5b063a is the standard VC6 `WinMainCRTStartup`: it
installs an SEH frame through `fs:[0]`, calls `__set_app_type`,
`__getmainargs`, the `_initterm` lists (C initialisers 0x626504..0x626508,
C++ constructors 0x625000..0x626500), skips the program name in
`_acmdln`, calls `GetStartupInfoA` and `GetModuleHandleA(NULL)`, and then
`WinMain` at **0x582800**. Its return value goes to `exit`.

So the runtime must provide a thread information block reachable through
`fs` from the very first instruction, and MSVCRT's start-up exports.

Before that, the DLLs initialise in import order: `MSVCRT.DLL`'s
`_CRTDLL_INIT` (0x78003428) creates its heap, a TLS slot, the standard
handles and the code page tables, reads the command line and the
environment, asks `GetProcAddress(kernel32, "IsProcessorFeaturePresent")`
and installs its unhandled exception filter; `MSVCP60.DLL`'s entry
(0x780c1000) needs MSVCRT ready and calls `DisableThreadLibraryCalls`.
The first C++ constructor of `S4_Main.exe` (0x401000) builds the
`std::ios_base::Init` object of `MSVCP60`.

What `WinMain` (0x582800) does first, as far as the runtime has run it:

1. `OpenMutexA` and then `CreateMutexA` (calls returning to 0x58283b and
   0x58286c): the single-instance check.
2. `timeGetTime`, `GetModuleFileNameA`, then the file version of its own
   executable (`GetFileVersionInfoSizeA`, `GetFileVersionInfoA`,
   `VerQueryValueA` of `"\"`; the calls are at 0x583723, 0x583744 and
   0x583761).
3. `GetFileAttributesA("Gfx")` relative to the current directory
   (0x5836f6). Started from `Exe\`, the folder is missing, so the game
   changes to the parent with `SetCurrentDirectoryA` (0x582977) and checks
   `Gfx`, `Config` and `Save` again.
4. Through `MSVCRT`'s `fopen` it opens `Version.txt` in the install folder
   (the call returning to 0x588f9c). GOG's copy has no such file, so the
   open fails and the game throws a `CBBFileException` (`BB_Support.dll`,
   constructed by the call returning to 0x588fb3). A handler in `WinMain`
   catches it and the start continues.
5. `BB_Support` starts its trace log: it searches `Log\Trace???.txt` and
   creates the next free number (`Log\Trace001.txt`, ...). Everything it
   logs also goes to `OutputDebugStringA` (the runtime prints those lines
   as `debug:`). It loads `DbgHelp.dll` and writes the list of loaded
   modules into the trace.
6. `GetComputerNameA` (0x582c06), then the registry value `SerialNumber`
   under `HKLM\SOFTWARE\BlueByte\Settlers4` (0x5834ea; GOG writes none and
   the game goes on without it), then `GetCommandLineA` (0x58328d).
7. The CPU check, `f_004e2a70` called at 0x582c3c (details below). If it
   finds no MMX, `WinMain` shows "The Settlers IV needs a CPU with MMX
   instruction set!" (string 0x665f04, English and German) and quits.
8. Winsock: `LoadLibraryA` of the Winsock DLL (0x57e5df) and
   `GetProcAddress` of 20 functions (`WSAStartup`, `socket`, `sendto`,
   `recvfrom`, `gethostbyname`, ...); see [Network](#network).
9. `f_00583060` clears the read-only attribute of every file matching
   `Gfx\1.*` and `Gfx\35.*` (`FindFirstFileA`, then
   `SetFileAttributesA(name, FILE_ATTRIBUTE_NORMAL)` at 0x58314b), a
   leftover of CD installs.
10. The language, `f_005825a0` (details below), then the texts: the game
    tries `Txt\S4_Texts.dat<n>` as a loose file (missing in this copy) and
    reads them from `game.lib` ("3836 strings in file version 21").
11. Right after opening `game.lib` it tries to open, one by one, about 150
    loose files: `Config\*.cfg` (`AINames.cfg`, `Balancing.cfg`, ...),
    `GameData\*.xml` (`buildingInfo.xml`, `jobInfo.xml`, ...),
    `Menu\GUISet*.DAT` and `Script\*.txt`. None exists in this copy. The
    names look like the contents of `game.lib`, so a loose file probably
    overrides the archive's copy (not verified).
12. The settings: `Config\GameSettings.cfg`, `Config\Video.cfg` and
    `.\\Config\MiscData1.cfg` are read; `GameSettings.cfg` is then written
    back (`CREATE_ALWAYS`, twice), which lands in the user folder.
13. The window (details below), then `GfxEngine` (0x4eafe5 and further
    down `f_004ec100`) creates its engine object and DirectDraw.
14. `SoundEngine` starts Miles (0x4eb022, details below).
15. The data: `GfxManager` maps the `Gfx\*.gfx` sets and `Snd\0.snd`
    (details below), then `RTComp.dll` is loaded (0x4eca7c).
16. The main loop: `WinMain` calls `f_004eab90` once per frame (0x582dfa)
    until it returns false; that function also builds each new screen
    (details below).

Missing optional files are reported by exceptions that the game catches,
for example `Gfx\0.dil` and `Gfx\0.jil`.

#### CPU check

`f_004e2a70` calls `f_004e2f80`, which reads `~MHz` (also tried as `~Mhz`
and `~mhz`) from `HKLM\HARDWARE\DESCRIPTION\System\CentralProcessor\0`,
measures the clock with `rdtsc` against `QueryPerformanceCounter` three
times at raised thread priority (`f_004e3290`), calls `GetSystemInfo` and
`GlobalMemoryStatus`, and stores the MMX flag in the byte **0x7b8afc**:
bit 23 of the `cpuid` leaf 1 `EDX` that `f_004e3520` returns. `WinMain`
tests that byte at 0x582c48.

`f_004e3520` runs `cpuid` only if `f_004e36f0` says the CPU has it:
that function flips the ID bit (bit 21) of `EFLAGS` with
`pushfd`/`popfd` and checks that the change sticks. A neighbour,
`f_004e3720`, does the same with 16-bit `pushf`. So the CPU model must
keep the ID and AC bits of `EFLAGS`, or the game sees no `cpuid` and no
MMX.

#### FPU mode

After `LoadLibraryA` and similar calls the game sets its x87 mode again
with `_controlfp(0xa031f, 0x30f031f)`: 24-bit precision, rounding toward
zero, all exceptions masked (0x4e0990 after loading `Utility.DLL`,
0x4eca8b after `RTComp.dll`, 0x57e5f4 and 0x57e618 after Winsock,
0x4ec1d4, 0x58287b). The runtime applies
the rounding mode where values become integers (`FROUND`,
`runtime/fpu.h`); other arithmetic runs in double precision and rounds
to nearest.

`S4_Main.exe` has no transcendental x87 instruction (`fsin`, `fpatan`,
`f2xm1`, `fyl2x`, ...) and only five `fsqrt`. It calls MSVCRT's
`_CIpow` once, at 0x57dd0d, on the constants 1 (the dword at 0x66480c)
and 2.0 (0x6042f0).

#### Language

The language is a number, the index of the text file
`Txt\S4_Texts.dat<n>` (a loose file first, then `game.lib`, folder
`Txt`). The game picks it twice:

1. `f_005825a0` asks `GetLocaleInfoA(LOCALE_SYSTEM_DEFAULT,
   LOCALE_SABBREVLANGNAME)` (0x582791) and compares the first two letters
   with a table of 26 codes built on its stack (strings 0x665cd4 to
   0x665d34): `EN` 0, `DE` and `GE` 1, `FR` 2, `SP` and `ES` 3, `IT` 4,
   `PL` and `PO` 5, `KO` 6, `CH` and `ZH` 7, `SV` and `SW` 8, `DA` 9,
   `NO` 10, `HU` 11, `HE` 12, `CS`, `CZ` and `CE` 13, `FI` 14, `RU` 16,
   `TH` 17, `JP` and `JA` 18; no match gives 0. `WinMain` hands it to
   the text loader `f_004f5650` (0x582ca3), whose object (constructor
   0x4f4ed0, "Init strings for language %i...") goes to 0xa32a3c.
2. Later `f_004eadf0` calls `f_004ec0d0` (0x4eae2b), which reads
   `Language` from section `MISCDATA1` of `Config\MiscData1.cfg`
   (default 0, through the configuration object at 0xa32a34) and loads
   the texts again with it, replacing 0xa32a3c. So the copy's
   `MiscData1.cfg` decides, not the locale and not the registry value
   `Language`. The GOG copy ships `Language = 0`; with `Language = 1` in
   the user folder's copy the whole game is German, its logo included.
   The file must keep its CRLF lines: a copy with LF only was read as 0
   (the parser was not looked into).

The same value is a configuration variable at 0x7b8d40 (registered at
0x4e7c10) and chooses the text of the error report window at 0x4c74c2
(0 English, otherwise German). GuiEngine2's start (0x188075d0) takes it
as its seventh argument and picks the charset of its Arial from it
(jump table 0x188077fc, indexed by language minus 5): 238
(`EASTEUROPE_CHARSET`) for 5, 11 and 13, 129 (`HANGUL_CHARSET`) for 6,
136 (`CHINESEBIG5_CHARSET`) for 7, 177 (`HEBREW_CHARSET`, and the flag at
0x18811bd4) for 12, 204 (`RUSSIAN_CHARSET`) for 16, 128
(`SHIFTJIS_CHARSET`) for 18, 0 (`ANSI_CHARSET`) for the rest. For 6, 7,
12 and 18 it scales the font height with `GetDeviceCaps(LOGPIXELSY)` and
`MulDiv` (0x188076e5).

The main menu shows picture 130 of `Gfx\0.gfx` (the logo "Die Siedler
IV") in language 1 and picture 131 ("The Settlers IV") in 0, 2, 3, 4, 5,
8, 9, 10, 11 and 13, compared on the game's own main menu in each (the
code that picks it was not located).

`game.lib` of the GOG copy holds `s4_texts.dat` 0, 1, 2, 3, 4, 5, 6, 8,
9, 10, 11, 12, 13 and 18. Each of 0 to 5, 8 to 11 and 13 shows its main
menu in the runtime (5, 11 and 13 with code page 1250 since the runtime
honours the font's charset); 6, 12 and 18 stop at `MulDiv`, and their
scripts would also need fonts and code pages the runtime does not have.
The `game_language` patch (`patches/s4/language.c`) writes the user
folder's copy of `MiscData1.cfg`; the launcher's Settings choose it.
Finnish (14) and Russian (16) are offered when a copy has their texts,
untested (the GOG copy has neither).

#### Window

`f_00581c00` registers the class `"S4"` (string 0x604828) with
`RegisterClassExA`: icon 0x72 of the executable, the standard arrow
cursor, and as window procedure the function `EventEngine` returns from
`IEventEngine::GetEventFunction`. `WinMain` then calls `CreateWindowExA`
(0x582d89) with style `WS_POPUP`, size `gfxwidth` x `gfxheight`.

These settings come from the section `COMMANDLINE` of the game's
configuration (read by `f_004e8490`):

| Address | Key | Use |
|---|---|---|
| 0x7b8d98 | `gfxfullscreen` | default 1 (set at 0x4ec2ab) |
| 0x7b8dc8 | `gfxwidth` | window width |
| 0x7b8cb0 | `gfxheight` | window height |

In fullscreen mode (`gfxfullscreen` != 0) the window stays hidden
(`ShowWindow(hwnd, SW_HIDE)` at 0x582da9) and the game calls
`EnableWindow(NULL, FALSE)` (0x582db3, a call Windows rejects); otherwise
it calls `ShowWindow(hwnd, SW_SHOWNORMAL)`. The game never shows or
activates the hidden window itself: input reaches it only because
DirectDraw's exclusive fullscreen mode (`SetCooperativeLevel(hwnd,
0x11)`, then `SetDisplayMode`) makes the window cover the screen and
shows it, and mouse messages go to the visible window under the pointer.
`EventEngine`'s window procedure asks `GetKeyState` for each mouse
message (0x18401199).

Scrolling with the right button held, in the map's input handler (a
large function around 0x4c7c70 to 0x4ca47d, cases by event):

1. The button press stores the press point from the event's `lParam`
   in `[ebx+0x98]`, `[ebx+0x9c]` (0x4c8648) after `SetCapture` (0x4c8620).
2. Mouse moves while the button is held first pass the test at
   0x4c8287: dragging may scroll only when `BorderScroll` (value at
   0x7b8e38) is off, or the game is not fullscreen (`Fullscreen`, value at
   0x7b8d98); else the move is ignored. Allowed, it goes on at 0x4c829b.
3. Once the pointer is more than 4 pixels from the press point in x or y
   (0x4c82b8, 0x4c82cc), scrolling starts: `IGfxEngine::FixCursor`,
   the pointer to the middle of the screen (half of `GetOutputWidth` and
   `GetOutputHeight`, `ClientToScreen`, `SetCursorPos` at 0x4c836d).
4. From then on each move scrolls by how far the pointer is from the
   middle: 0x4c8378 puts the distance in EDI and `[ebp+8]` (the pointer
   is in ECX, ESI, client pixels), 0x4c83b2 adds it to the camera
   position `[ebx+0x34]`, `[ebx+0x38]` (screen pixels at the normal
   zoom) and `f_004ca8c0` clamps it to the map and hands it to
   `IGfxEngine::SetScrollOffsets` (import 0x5c1144); from 0x4c83cc the pointer
   goes back to the middle (`SetCursorPos` at 0x4c840f). So `SetCursorPos`
   must move the real pointer.
5. Released while scrolling (0x4c8740): scroll mode off,
   `IGfxEngine::FixCursor(0)`, and the pointer back to the press point
   (`ClientToScreen`, `SetCursorPos` at 0x4c8780). Released before the 4
   pixels, the press counts as a right click.

The runtime's window counts as fullscreen to the game (`Fullscreen = 1`),
so with border scrolling switched on in the options, dragging did
nothing; the `drag_scroll` patch sends step 2 on to 0x4c829b (a hook).
The `drag_board` patch keeps steps 1, 2 and the scroll mode but skips
the freezing and the jumps of the pointer (from 0x4c82dc, 0x4c83cc and
0x4c8762 to the handler's exit 0x4ca47d) and sets the distance in step 4
from the pointer's last position, so the map follows the pointer.

Zoom of the main view, in the same handler (`this` in EBX or ECX):

| What | Where |
|---|---|
| Triangle size, 16.16 pixels; 0x180000 (24) when a game starts | `[this+0x3c]` |
| Camera, pixels at the current zoom | `[this+0x34]`, `[this+0x38]` |
| Zoom in, thiscall (steps), ret 4: size + steps * 20000, at most 0x480000 (72) | `f_004ca6c0` |
| Zoom out, the same: size - steps * 20000, at least 0xe0000 (14) | `f_004ca7c0` |
| Clamp the camera to the map, then `SetTriangleSize` (import 0x5c1140) and `SetScrollOffsets` | `f_004ca8c0` |

- Both zoom functions scale the camera by new size / old size, call
  `f_004ca8c0` and send message 0x25d with (size - 14 px) * 2.63e-5 (0
  to 100 over the game's range), which 0x4bc32b passes to the scripts as
  callback 0xf (`ZOOM_FACTOR_CHANGED`).
- `EventEngine`'s window procedure turns `WM_MOUSEWHEEL` (0x20a) into
  event 0xe (0x18401180), which keeps the message's `wParam` at +8 of the
  event (ESI in the handler): the delta in the high word, `MK_SHIFT` in
  bit 2. The map handler's case for it (0x4c865f) ignores it while the
  byte `[this+0x1e]` is set, else calls zoom in (away from the player) or
  out with delta / 120 * 5 steps, the division first, so a delta under a
  notch zooms by 0; the calls return to 0x4c869f (in, Shift held),
  0x4c86bd (in) and 0x4c86e7 (out).
- Lists scroll a line per `WM_MOUSEWHEEL`, whatever its delta: in the
  free game's map list, two messages of three notches each moved it two
  lines, thirty of a fifth of a notch nearly to its end.
- Both buttons held zoom by dragging. Pressing the second button while
  the first is down (0x4c7d58 from the left button's case, 0x4c860e
  from the right's) calls `FixCursor(1, 1)` (import 0x5c1148), keeps the
  press point, puts the middle of the screen (half of `GetOutputWidth`
  and `GetOutputHeight`) in `[this+0xa0]`, `[this+0xa4]`, moves the
  pointer there and sets the byte `[this+0xab]`. Each mouse move (event
  0xb, 0x4c80a7) then takes the pointer's height above or below that
  middle (`GetCursorPos`), zooms out (lower) or in (higher) by a quarter
  of it in steps (0x4c80e0, 0x4c810d) and puts the pointer back
  (`SetCursorPos`). Releasing either button (0x4c7e70, 0x4c8705) clears
  the byte and calls `FixCursor(0, 0)`.
- `[0xa32a04]` holds this map handler while a map runs (the zoom's ECX
  and the pointer there are equal in a free game) and 0 in the menus.
- Event 0x1b (0x4c7c0e) sets the size from the event's value.
- `f_004ca8c0` sets the scroll offsets to the camera minus a third of
  `GetOutputWidth` and half of `GetOutputHeight`. A screen point x, y
  lies at camera + (x - border - width / 3, y - height / 2), with
  GfxEngine's left GUI border (`SetWidthOfLeftGuiBorder`, value at
  0x18c39028; 212 with the side panel). Measured at 2560x1440, a zoom
  that moves the camera by that keeps the spot under the pointer with the
  border at 212 and at 0, and the map is drawn at the same place with
  both.
- `GetCurrentZoomFactor` (0x18c07710) returns the size / 24 pixels
  (0x18c39060); `SetTriangleSize` (0x18c05160) takes 2 to 190 pixels.
- At 12 pixels (50 %) the view draws correctly at 1920x1080, landscape
  and objects, in software.

Mouse and key events go through a state machine (`f_0059bab0`, this in
ECX, the event code and a pointer to its parameter on the stack):
`f_0059b9f0` looks up the transition for the current state (`[this+8]`)
and the event; without one, or with one whose handler is entry 0, the
handler table's entry 0 runs, `f_004aac60` (set up at 0x4aa683), which
logs "Handle internal error in InputProcessor" (text at 0x650db4) and
reports the event as not handled. Event codes seen: 0x192, 0x1ac, 0x1cc
(twice right after a map starts, without a transition: the two messages
every map start logs), 0x1dd, 0x1e0 (a right click the current state does
not take), 0x1e2. The transitions are set up from 0x4a9a58 on (calls of
`f_0059ba60`, four constants each, one of them the event code).

#### Graphics start

`GfxEngine` logs the requested render configuration (hardware landscape
and objects, filtering, fullscreen, "GUI only mode: 1", 800x600), finds
`ddraw.dll` with `GetModuleHandleA` (0x18c01050) and asks
`GetProcAddress` for `DirectDrawCreateEx` (0x18c01082), called at
0x18c010b7.

`S4_Main` (`f_004ec270`) starts GfxEngine with
`IGfxEngine::InitEngine` (export 0x18c05220, import at 0x5c11d4, called
at 0x4ec492) or, when it runs again for a mode change,
`IGfxEngine::RebuildRenderEnvironment` (export 0x18c05cd0, import at
0x5c118c, called at 0x4ec44e). Both are stdcall members and take the
render configuration `SGfxRenderConfiguration` by value: S4_Main copies
the 40 bytes at 0x7b9398 onto the stack right after `this`, so the flags
dword **0x7b939c** is the second stack argument:

| Bit | Setting | Config object, value |
|---|---|---|
| 0 | `LandscapeHardware` | 0x7b8d20, 0x7b8d28 |
| 1 | `ObjectHardware` | 0x7b8db0, 0x7b8db8 |
| 2 | from 0x7b8b80 | |
| 3 | from 0x7b8e68 | |
| 4 | `PureSoftwareMode` | 0x7b8e00, 0x7b8e08 |
| 5 | `ForceBlit` | 0x7b8d60, 0x7b8d68 |

The defaults, which count when `Config/GameSettings.cfg` has no value
(a fresh user folder and a copy without that file), come from static
initializers that register each setting with 0x4498c0: section
`GAMESETTINGS` (0x651b98), the key, the default, the config object in
ECX. `f_004e7550` registers `LandscapeHardware` (key 0x655094) with 1
(`push 1` at 0x4e7550), `f_004e75b0` registers `ObjectHardware` (key
0x6550a8) with 0 (`push 0` at 0x4e75b0, bytes `6a 00`), `f_004e74f0`
`Screenmode` (value 0x7b8d88) with 1, 800x600. The constructor only
stores the default; `f_004e8490` reads the file later. So the game
itself starts a fresh install in the slow mix of hardware landscape and
software objects.

`f_004ec270` builds the flags in EAX from the settings: landscape at
0x4ec3cc, objects at 0x4ec3dc (bit 1 set from 0x4ec3e6, merged at
0x4ec3ec). When `InitEngine` or `RebuildRenderEnvironment` fails, it
falls back to pure software (0x4ec593: bits 0, 1 and 3 cleared, bit 2
set), never to the mix. Afterwards it writes the flags back into the
settings (`ObjectHardware` at 0x4ec753, `LandscapeHardware` at
0x4ec76f), so whatever GfxEngine started with is what the options show
and `GameSettings.cfg` keeps. `no_render_mix` (always on) hooks 0x4ec3ec
and sets bit 1 when bit 0 is set, unless 0x7b8e70 says GfxEngine
refused hardware objects.

The options panel applies its state in `f_004c6ce0`: `LandscapeHardware`
from the panel's dword +0xf8 (0x4c6d02); with the landscape on hardware
`ObjectHardware` from +0x100 (0x4c6d28), with it in software
`ObjectHardware` = 0 (0x4c6d55) and 0x7b8b80 = 1. The panel itself
(`f_004c66f0`) clears `ObjectHardware` when the landscape is in
software or 0x7b8e70 is set (0x4c67aa to 0x4c67ba).

`InitEngine` always runs the hardware check `f_18c01000`,
also in software mode, and fails as a whole if it fails; there is no
fallback. When `InitEngine` reports error 0x1b the game sets 0x7b8e70
("HARDWARE OBJECTS IS DISABLED!"); another error sets 0x7b8e6c and
0x7b8e70 ("HARDWARE IS COMPLETELY DISABLED!"). The check, with its
error strings at 0x18c38070-0x18c383c0:

1. `IDirectDraw7::GetCaps` (0x18c01523) into the driver `DDCAPS`
   (`dwSize` 0x17c), emulation caps NULL. `dwVidMemTotal` plus the bytes
   of the display mode must reach 0x7a1200, else error 0xd ("Not enough
   video memory"). `dwCaps` needs `DDCAPS_BLT` (0x40) and
   `DDCAPS_BLTCOLORFILL` (0x4000000), else error 0xe, and
   `DDCAPS_COLORKEY` (0x400000), else error 0xf.
2. A method at +0x44 of GfxEngine's own blitter object at `[esi+0x40]`.
3. `IDirect3D7::CreateDevice` (0x18c01608) with
   `IID_IDirect3DHALDevice` (GfxEngine's copy at 0x18c353a8) on a 32x32
   3D surface; failure is error 0x10.
4. `IDirect3DDevice7::GetCaps`: `dwDevCaps` needs 0x200 and 0x400,
   `dwDeviceRenderBitDepth` needs `DDBD_16` (0x400), minimum texture size
   at most 0x80, maximum texture width at least 0x100 (0x200 or more
   sets a flag), else error 0x12. `dwMaxTextureRepeat` goes to
   0x18c3908c. The triangle `dwDestBlendCaps` needs bit 4, else error
   0x13. A PCI device id 0x3d07 (Permedia2) only logs a warning.
5. `IDirect3DDevice7::EnumTextureFormats` with the callback
   `f_18c01f20`: it skips formats with flags 0xe0000, a FourCC or a bit
   count other than 16, and records 555 and 565 without alpha (one of
   them is required, else error 0x15) and 4444 and 1555 with alpha (4444
   missing only logs a warning). Device ids 0x8a22, 0x8a13 and 0x9102
   (Savage) are error 0x1a.

Afterwards `S4_Main` enumerates display modes; the callback
`f_18c100a0` notes which of 640x480, 800x600, 1024x768, 1280x1024 and
1600x1200 exist at 16 bits (bytes +0x6f6..+0x6fa of the engine object
at 0x18c664f4). Mouse pointer masks come from bitmap resources: a 32x32
bitmap per pointer through `LoadBitmapA`, a memory DC and `GetPixel`
(`f_18c10340`).

#### Sound start

`SoundEngine` (0x190010c8) starts Miles. Miles reads `win.ini` [`MSS`]
`MSSDebug` (default `None`), looks for `*.mix` and `*.asi` in the `Exe`
folder and loads each plugin with `LoadLibraryA` (0x2112599a): the GOG
copy has `mp3dec.asi`, `mssv12.asi` and `mssv29.asi`. The plugins export
nothing; each registers its interface with `RIB_register_interface`, as
a table of function pointers built in code (for example 0x26f01c10 at
0x26f0173c). Miles then finds the game window (`GetTopWindow`,
`GetWindowThreadProcessId`, `GetWindowLongA(GWL_HINSTANCE)`, 0x21101ced)
and calls `DirectSoundCreate` through `GetProcAddress` (0x2111114c). If
that fails the game goes on without sound, and skips the videos too.

With a device, Miles asks `IDirectSound::GetCaps` (0x211111f3), sets the
cooperative level (0x21111249), creates the primary buffer (0x211112e8)
and plays it, then creates one streaming secondary buffer (0x21111d4d:
22050 Hz, 16 bit, stereo, 69120 bytes, flags 0x180e0, that is volume,
pan, frequency, global focus and `GETCURRENTPOSITION2`). After that it
starts:

- a thread timer, `SetTimer(NULL, 0, 50, 0x211129c0)` at 0x21113ab8;
  its WM_TIMER reaches the proc through the main thread's message loop;
- its mixer thread at 0x211015b0 (`CreateThread` at 0x211019d7), which
  names itself with the debugger exception 0x406d1388 (`RaiseException`
  at 0x2110104d, filter at 0x21101055 continues execution) and then
  polls `GetCurrentPosition` and refills the buffer with `Lock`/`Unlock`;
- a second thread at 0x2111c5d0 when the first stream (music) opens.

Miles' hand-written mixer calls through a table in its code section as
`call cs:[eax*4+0x2113cdea]` (0x2113d189). `mp3dec.asi` has 3DNow!
versions of its transforms (for example 0x26f09efc, starting with
`femms`) next to the x87 ones; the cpuid the runtime reports has no
extended leaves, so they never run. The FPU exception helpers linked
into the codecs use `fwait` and `xlat` a few instructions after
`fstsw` (`mssv29.asi` 0x26418d63).

`SoundEngine` asks `mixerGetNumDevs` (0x1900409f) and drives the Windows
mixer's wave volume only when there is one; the runtime reports none.
Miles opens the microphone with `waveInOpen` (0x2112e308) for the voice
chat; the runtime reports no recording device.

Bink (`binkw32.dll`) plays each video with two threads at 0x30014800,
created suspended and resumed. Its sound goes through Miles.

#### Loading the data

`GfxManager` ("Enabling GfxFile n") opens each set with `CreateFileA`,
`CreateFileMappingA` (read-only) and `MapViewOfFile` of the whole file
(`f_0058a360`, calls at 0x58a524 and 0x58a58b), and closes the file
handle at once. Missing optional files (`Gfx\0.p24`, the 4444 palette;
`Gfx\0.pa6`, `Gfx\0.pil`) are logged and skipped. `RTComp.dll` is
loaded with `LoadLibraryA` (0x4eca7c) and asked for `GetLibVersion` and
`GetLibInstance`.

#### Screens

`f_004eab90`, the per-frame function, takes the next screen from a
queue at 0x7b93cc and builds it with the factory stored there
(0x4eace2). The first screen is `CStateSlideshow` (vtable 0x5da3b0): it
creates a GUI surface and tries `LoadImageA(NULL, "upsell<n>.bmp",
IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE)` (or `downsell<n>.bmp`, chosen by
0x7b8a08) for n = 0 to 9 (counter 0x7b8a0c, call at 0x4e1ee6). The GOG
copy has none of these files, so the screen ends at once and the main
menu follows (`StateMainMenu.cpp`).

The startup path in `f_004eadf0` queues the slideshow at 0x4eb2bb.
When the value at 0x7b8e28 is 1, the block at 0x4eb2d4 then queues
three `CStateVideo` states (factory 0x4dde70). Their IDs are 7 at
0x4eb2f2, 1 at 0x4eb309 and 0 at 0x4eb34a. The factory's video
state loads the filename from the table at 0x6534dc (0x4ddffb).
Those IDs are `UbiSoft_Logo.bik`, `BB_Logo.bik` and `S4.bik`;
`Intro.bik` is ID 2 and is outside this startup sequence. The
original branch that skips the full block (0x4eb2ce, `jne` rel32,
compares the value with EBP, which is 1 here) goes to 0x4eb381, which
starts queuing the main menu (factory 0x4d4a40). The `skip_intro` hook
at 0x4eb2d4, the block's first instruction, takes that same path, so
none of the three videos is queued; registers and stack are those of
the original branch.

#### Starting a free game

Main menu "Single Player" (the button at 630,254 of the 800x600 menu),
then the map picture opens "Map Settings": `_findfirst` over `Map\`
(MSVCRT, needs `FileTimeToLocalFileTime`), and `MapAccess.dll` reads
each map's header and returns names as BSTRs (`SysAllocString`). The
right gem (700,548) goes on to "Game Settings" (players and peoples;
the game copies the map with `CopyFileA` at 0x4d0acf), then to the
briefing, then the map loads. The bottom left gem goes back.

The game saves `Config/GameSettings.cfg` whenever a setting changes,
several times during the graphics start too, so a setting changed only
for a moment ends up in the file.

`f_004ec270` builds the render flags and starts GfxEngine again for the
game, at `gfxwidth` x `gfxheight` (1280x1024 here). With software
landscape and objects GfxEngine logs "Software init ok", reads all
texture pages and sets up its luminance tables.

Map objects get numbers from `f_00475f50`: the first free slot of the
table at 0x738a4c (pointers, up to 0xffff entries, ids from 1), searched
from the hint at 0x62c978; `f_00475fe0` enters an object. A settler is
made by `f_00455420` (this = 0x72c450, the settler pool): it fails with
"No more settler allowed!" (0x62bc88) when its counter (word at
0x72c468) reaches 0x7fff, and returns 0 then.

#### Saving, loading, campaigns

In a game the second icon at the top left of the side panel (22,60 at
1280x1024) opens the file panel: a list of saves, a name field (about
90,521; the field itself is 22,512 145x20) and the save button with a
disk (40,573). Enter in the name field saves as the button does. A save is written to
`Save\<name>.exe`, about 1.2 MB: the game's saves are executables. The
writer logs one line per part ("SETTLERS", "GROUPS", "TRADERS", "LOGO",
"FOG", ...) and "All done.". The first icon (22,22) opens the options
(graphics, sound, game settings, messages).

"Load Game" in the main menu sorts saves by kind (campaigns, free maps,
LAN maps); a save lists with its date and local time, and loading it
logs "Saved Game: Yes" and the starting tick.

In `CStateGame`'s start path, after the map and its GUI are ready, the
`MapName` log (0x4c4c4a) gets the string pointer at offset 0x14 in the
object pointed to by 0x7b65c0. The game then logs its type, mode,
whether it loaded a save, the starting tick and the number of players.

| What | Where |
|---|---|
| Map path | EAX at 0x4c4c42, before the `MapName` log |
| Game type | EAX at 0x4c4c6c, from the string copy made by 0x4c50f0 |
| Game mode | EAX at 0x4c4ca7, from the string copy made by 0x4c4fb0. The first free map logs `Conflict Mode` |
| Player count | Dword at 0x7d207c, read at 0x4c4d1a for the `Playercount` log |
| Local player's people | Dword at 0x7d19b4 + 0x30 times the local player index (dword at 0x7d2080). The GUI-set choice at 0x4c628c uses 1 for Vikings, 2 for Mayans, 4 for Trojans and the Romans' set otherwise |

Campaigns: Single Player has the three peoples (Romans, Vikings,
Mayans, three campaigns each, later ones locked) and the Dark Tribe (12
missions); the main menu's "Add On" and "Mission CD" have campaigns of
their own (Trojans, Romans, ...). Campaign maps are
`Map\Campaign\<kind><n>.map` (`mcd2_roman%01i.map` and similar). Before
a campaign mission the game copies the graphics set of the campaign's
people over the active one with `CopyFileA` (`Gfx\35.gfx`, `.gil`,
`.p24`..`.p46`, `.pi2`, `.pi4` to `Gfx\1.*`); if that fails it says "It
was not possible to start the game. You may have to reinstall THE
SETTLERS IV." Since the copies go to the user folder, the message does
not come. The
briefing music `Snd\Campaign\roman01.mp3` and similar.

The Dark Tribe campaign uses index 4. `0x4e9470` reads its completed
mission count. `0x4e9640` takes the campaign index and completed count
as cdecl arguments and writes `Config/MiscData2.cfg`. On a local campaign
win, the call at `0x4c5d37` passes the zero-based mission index plus one.

The Dark Tribe screen's constructor (`0x4c2e50`) reads the count into
`0x7b4504`. The dialog initialiser at `0x534fb0` reads it at `0x535160`
and disables the locked controls with `IGuiEngine::EnableControl`
(IAT entry `0x5c1298`). The twelve mission controls are `0x821` through
`0x82c` in dialog 9. On reopening, GuiEngine retains each control's
enabled state. The original initialiser leaves unlocked controls as they
were, so a control disabled on an earlier visit can stay disabled.

The game has an installation check: `CInstallationInfo` (vtable
0x5dbca0, object at 0x7b89ec; method 3 at 0x4e1920 logs "Checking
installation..." and "Installation check: %s!") runs the Lua script
`Script\Internal\CheckInstallation.txt` with functions such as
`LuaCheckFiles`, and compares a checksum of `Gfx\34.gil` with
0x4dbfc203 (0x4e19c2). Where it is called from is not known yet; it did
not run when starting campaign missions.

#### Menu text

`GuiEngine2` creates its fonts at start from a table of 19 entries of
0x54 bytes whose face names run from 0x18809962 to 0x18809f9e. Every
entry is `Arial`; weights are 100 to 800. A byte before each name selects
`ANTIALIASED_QUALITY` (4); all 19 have it set. The height is scaled with
`MulDiv(height, 4 * GetDeviceCaps(LOGPIXELSY), 0x176)` (0x188076fc). Text
is drawn with `DrawTextA` into the DCs of GUI surfaces
(`IDirectDrawSurface7::GetDC` through `IGfxEngine::GetGuiSurfaceDC`).

#### Graphics options

The in-game options (the small screen icon at the top left, then the
monitor) switch the resolution, the landscape and object engines between
software and hardware and the texture quality, all during a game (the
resolution change below). Each click goes through the map's
input handler: it stores the option in its object (`[ebx+0xe8]`,
`0xf0`, `0xf8`, `0x100`, `0x108`, from 0x4c8937 on), calls 0x4c6ce0, and
sends event 0x11 with `IEventEngine::SendAMessage` (built from 0x4c8947,
sent at 0x4c8a6a).

The game's central event handler is 0x4e9f30 (the event is its second
argument): it switches on the event's code at `[event+4]`, codes 0 to
0x76, through a byte table at 0x4ea988 and a jump table at 0x4ea954.
Codes with a case of their own: 0x0, 0x2, 0x3, 0x4, 0xb, 0xd, 0x11,
0x14, 0x16, 0x19, 0x6c, 0x76; the rest go to 0x4ea51c. Event 3 (case
0x4ea758) takes the client rectangle of the window at `[event+0x18]`
and calls `IGfxEngine::RebuildRenderEnvironment` (0x4ea865), which
leaves with a message box and `exit(0)` if it fails. Event 0x11 (case
0x4ea8cc) calls 0x4ecc90 with -1, then `ClientToScreen` (0x4ea8e6) on
the window at `[event+0x18]` with a point it zeroed first,
`GetWindowRect` or, when the value at 0x7b8d98 (Fullscreen) is 0,
`GetClientRect`, and `IGuiEngine::Resize` (0x4ea93c).

A `CEvn_Event` is 0x18 bytes: vtable, code (+4), two parameters (+8,
+0xc), a value the event engine fills in (+0x10, from
`[[0x184041e0]+0x18]`) and a byte (+0x14). EventEngine's constructor
is 0x18401943; its dispatch (0x1840142c) hands the same pointer to each
handler. So the window handle at `+0x18` exists only in a larger event:
the event 0x11 the map handler sends is a plain one on its stack, and the
handler reads the sender's local after it (`[ebp-0xe8]` of the map
handler's frame, a value left by other code). On Windows the calls fail
on that handle and the game goes on; the runtime does the same for
`GetClientRect`, `GetWindowRect`, `ClientToScreen` and `ScreenToClient`
(log line, `ERROR_INVALID_WINDOW_HANDLE`), and stops on unknown handles
everywhere else.

The resolution is an index, `Screenmode` in `GameSettings.cfg` (value
0x7b8d88; the panel's `+0xe8`, set at 0x4c6ceb), copied into the render
configuration (`+8`, 0x7b93a0). GfxEngine turns it into a size in
`f_18c10520`: a jump table at 0x18c1066e (table 0x18c1070c) gives 0
640x480, 1 800x600, 2 1024x768, 3 1280x1024, 4 1600x1200, stored at
`+0x10`/`+0x14` of its copy (0x18c106c7); an index above 4 logs the
message at 0x18c39d3c and takes 800x600. The menus always run at
800x600; the index counts in a game. `GameSettings.cfg` also has
`Fullscreen`, `WindowWidth` and `WindowHeight` (1024x768 in a fresh
file), but `f_004ec270` sets `Fullscreen` (0x7b8d98) to 1 at every
graphics start (0x4ec2ab), so the game's window mode is never used.

**The panel itself** is dialog 0x24 (36) of the people's GUI set,
`Menu\GUISetRomans.DAT` (also `GUISetVikings.DAT`, `GUISetMayas.DAT`,
`GUISetTrojans.DAT`, all in `game.lib`). The set is chosen by the
player's people at 0x4c6293 to 0x4c62d0, read into a buffer at
0x7b875c (size from 0x58a2b0 at 0x4c6300, read at 0x4c6313) and handed
to `f_004c6f10` at 0x4c6334. The format, read from the Romans' set
(61 856 bytes, 78 dialogs):

- head: four dwords, version 1, the dialog count, 0, the file size;
  then one dword offset per dialog;
- a dialog: seven words, type, x, y, width, height, background picture,
  control count; then 36 bytes per control (and two bytes after the
  last);
- a control: word flags, x, y, width, height (in the dialog), picture
  (+10), control id (+12), a second picture (+16), two tooltip text ids
  (+22, +24), byte type (+26: 0x00 and 0x02 buttons, 0x01 check box,
  0x03 and 0x04 text, 0x06 line or picture, 0x07 and 0x10 slider parts,
  0x13 list rows), font (+28), flags (+29), a word at +30 (the radio
  group for type 0x02, 0x3a to 0x3e here), the dialog's index (+33).

Dialog 0x24 at x 0, y 250, 210x350, picture 985, 28 controls:

| Controls | What | At (in the dialog) |
|---|---|---|
| 0x480 | title "Resolution" (text 0x7cc) | 25,10 |
| 0x48d, 0x48e, 0x48f with labels 0x481 to 0x483 | radios for mode 1, 2, 3 (group 0x3a) | 30,34 / 54 / 74 |
| 0x498 | line | 15,98 |
| 0x489 | title "Landscape Engine" | 25,106 |
| 0x494, 0x495 with labels 0x48b, 0x48a | radios software, hardware (group 0x3d) | 30,130 / 150 |
| 0x499, 0x49a | "Texture Quality" and a tree line picture | 60,171 / 36,168 |
| 0x490, 0x491 with labels 0x485, 0x484 | radios low, high (group 0x3b) | 60,194 / 214 |
| 0x497 | line | 15,237 |
| 0x486 | title "Object Engine" | 25,245 |
| 0x492, 0x493 with labels 0x488, 0x487 | radios software, hardware (group 0x3c) | 30,269 / 289 |
| 0x496 with label 0x48c, 0x49b | check box "Filtering" (pictures 0xd8, 0xd9), tree line | 60,311 |

The radios use pictures 0x144 and 0x143. The code behind it:

- `f_00565150` sets the labels: text ids from the text table at
  `[0xa32a3c]` (method +4, 0x7cc "Resolution", 0x36f, 0x36d, 0x36e for
  the three modes) through `IGuiEngine::SetText` (import 0x5c127c).
- `f_00564dd0` refreshes the panel from the map handler's object at
  `[0xa32a04]`: `EnableControl` (0x5c1298) from the flag bytes +0xf4,
  +0xf5, +0xfc, +0xfd, +0x104, +0x105, +0x10c, +0x10d; the radios of
  modes at or above `+0xec` are disabled; `ResetRadioGroup` (0x5c1290)
  and `SelectControl` (0x5c12b8) from `+0xe8` (2 selects 0x48e, 3
  0x48f, anything else 0x48d), +0xf8, +0x108, +0xf0, +0x100. The byte
  0xa30ca0 is set while it runs, so the clicks it causes are ignored.
- `f_00565330` is the dialog's callback: a click on 0x48d to 0x496 goes
  through the table at 0x565ab8 (control - 0x48d) and sends event 0x1f
  to the map handler (`[0xa32a10]`) with an option at +8 and a value at
  +0xc: 4 with 1, 2, 3 for the modes, 0 with 0 or 1 for the texture
  quality, 1 for the landscape, 2 for the objects, 3 for filtering.
- The map handler `f_004c75f0` takes the option at 0x4c8926 through the
  table at 0x4ca550 into +0xf0, +0xf8, +0x100, +0x108 or,
  when 0x4ecbc0 accepts the mode, +0xe8; then `f_004c6ce0` and event
  0x11, which starts GfxEngine again.

About the panel and its GUI set:

- The set's picture numbers are not those of `Gfx\0.gfx` (picture 0x144
  there is 200x125); the in-game GUI takes its pictures from elsewhere,
  probably set 22 (GuiEngine2's `Init` gets 0x16), whose index files
  differ from set 0's. Seen in the panel: 0x20e/0x20f and 0x210/0x211
  are the lilac gem arrows of the lists (dialog 0x21), 0xaa/0xab a thumb
  up and 0xac/0xad a thumb down (the yes and no questions, dialogs 0x22
  and 0x2b); 0x106, 0x132, 0x134, 0x20 and 0x12c are icons (a ship,
  settlers, trees, soldiers). The in-game GUI has no wooden text button.
- `f_004bf870` (no arguments) writes the section `GAMESETTINGS` to
  `Config\GameSettings.cfg`; the game calls it after each setting it
  changes.
- `f_004ec270(rebuild, track_screen)`: `rebuild` 0 calls `InitEngine`,
  anything else `RebuildRenderEnvironment`; with `track_screen` set the
  mode (0x7b93a0) becomes 1 in the menus (no map handler at 0xa32a04)
  and `Screenmode` in a game. `InitEngine` runs once, at program start
  (`f_004ec130` calls `f_004ec270(0, 1)` at 0x4ec223). Every later
  change, a map start included, is `f_004ecc90(mode or -1)`, which calls
  `f_004ec270(1, 1)` at 0x4eccea.
- `RebuildRenderEnvironment` (0x18c05cd0) takes the size from
  `f_18c10520` (log "Set window setup"), copies the configuration to
  0x18c38fc8 and calls `f_18c0f5f0`, which deletes the engine object at
  0x18c664f4, makes a new one (0x76c bytes, constructor 0x18c0ee50) and
  sets DirectDraw up again: `f_18c0d140` (or `f_18c0c5c0` with the
  DirectDraw 3 interface) calls `SetCooperativeLevel` and, fullscreen,
  `SetDisplayMode` with the new size (0x18c0d5d1), then new surfaces and
  the renderers.
- A resolution radio (cases 0x56545c, 0x5654f7, 0x565596 for modes 1 to
  3) does nothing when `+0xe8` already holds its mode; otherwise it sends
  event 0x1f with option 4 and the mode (from 0x5655b8 for mode 3, mode
  in ESI). The map handler (0x4c89bf) asks `f_004ecbc0`, that is
  `IGfxEngine::CheckRenderConfiguration`; accepted, the mode goes into
  `+0xe8`, then `f_004c6ce0` and event 0x11 (built at 0x4c8947), whose
  case calls `f_004ecc90(-1)`. Refused, it calls `f_004c66f0` and sends
  event 0x26b. So the game changes the resolution in a running game
  itself.
- `CheckRenderConfiguration` (0x18c0fe60) refuses a mode index outside 0
  to 4, an engine the configuration's hardware or software flags do not
  allow, a failing `IDirectDraw7::GetCaps` or blitter call, less than
  50000 bytes of video memory left for the mode (0x18c0ffee), and,
  fullscreen, a mode the display-mode callback did not mark. It
  enumerates the modes again each time: `EnumDisplayModes` with the
  callback `f_18c100a0`, which marks 640x480 to 1600x1200 in the bytes
  +0x6f6 to +0x6fa of the engine object only when the description's
  `dwRGBBitCount` (+0x54) is 16. Most refusals log through `f_18c0fc80`,
  which is an empty function in this build, so they are silent.
- Display modes reported without a pixel format make the callback mark
  none: every resolution click is refused, and the panel shows the other
  resolutions greyed out during a game. With the 16-bit format the original panel switches a running
  game from 1280x1024 to 1024x768 (tested headless).

A probe (a throwaway hook at 0x18c106c7 that turned 1280x1024 into
1920x1080): the runtime's `SetDisplayMode` took
1920x1080, GfxEngine drew a free game over the whole width with the side
panel on the left, at 131 to 147 fps on the laptop against 154 to 169 at
1280x1024. Only below the side panel's last box (about y 1010 to 1080)
the picture stays black: the game's GUI is laid out for at most 1024
lines (`map_under_panel` draws the map there, below).

#### The main menu's lines

The menus' GUI set is `Menu\GUISetStartscreens.dat`, read into the
buffer at 0x7b875c where it is still empty (0x4bdde9, 0x4c0a19, 0x4c2179,
0x4c3ba9); its dialog 0 is the main menu. `IGuiEngine::Init`
(0x188075d0, stdcall this, IGfxEngine *, CGfxManager *, set, int,
callback, language) is where every set reaches GuiEngine (stored at
0x188077c5). `f_0053f1d0` builds the main menu: the buttons' texts
(0x9e3 to 0x9f7), the version "V2.50.1516" into control 0x9eb (wsprintfA
with 0x661554, 0x53ff5e) and the copyright line into control 0x9f3
(0x540257): "©" and a space, then text 0x466 ("1993-2001 Blue Byte
Software. All rights reserved." in English, "2002 Ubi Soft Entertainment.
Alle Rechte vorbehalten." in German). Both controls are text controls of
dialog 0 at the bottom of the 800x600 menu.

The column of buttons: twelve
controls of type 13, 161 by 30 at x 550, top to bottom 0x9e7 (y 135),
0x9f4, 0x9e3, 0x9e4, 0x9e6, 0x9e8, 0x9e9, 0x9ea, 0x9e5, 0x9f5, 0x9f6, 0x9f7
(y 520), 35 lines apart, each with its picture and the pressed one
(194 to 209, 0x9f4 and 0x9f5 319/320). `f_0053f1d0` writes the menu state
to 0xa161a8 (0 to 15, which extras the copy has; the GOG copy is 3) and
sets each row from tables of 12 bytes a state, 0xc0 bytes a row from
0xa158b0 in the order above: the label's text number at -4 and a byte
"shown" (`IGuiEngine::SetControlVisibility`, import 0x5c124c). Exit is
always on the last row shown; in state 3 rows 0 to 9 show (Tutorial, Add
On, Mission CD, Single Player, Multiplayer, Manual, Tips, Load Game,
Credits, Exit), in state 15 all twelve. Other controls of dialog 0: the
logo 0x9ec, decorations 0x9ed to 0x9f2.

The main menu dialog's callback is 0x540420 (cdecl kind, control |
flags << 16, tooltip): kind 0 builds the menu (`f_0053f1d0`), 3 is a
click (jump table at 0x540a18; it first calls `f_005723d0(2)`, the
click sound: n 0 to 5 from the table at 0x661980 through the sound
object at 0xa32a20), 4 the tooltip. `OpenDialog` calls the callback
with kind 0 and draws the dialog afterwards, but a button's picture is
drawn only in that whole pass and when hovered: a hidden control is
drawn as the background, in control order, over anything at its place.
`patches/s4/menu.c` moves Exit one row down, so it swaps Exit with the
hidden button there; moved onto a hidden one, Exit showed its label
without its wood until hovered.

On Exit, the shutdown routine builds a path from the game directory
and `DEMO.HTM` (0x653420) and calls ShowHtml at 0x4dcc37. ShowHtml
(0x4ed430) passes the `open` verb, no parameters and no working
directory to `ShellExecuteA` at 0x4ed531. The tested GOG copy lacks
that file. ShowHtml checks the shell result against 32 and shutdown
continues when the shell reports a missing file.

Closing the window can destroy the HWND before GfxEngine cleans up
its DirectDraw state. In that case the attempt to restore the class
cursor with `SetClassLongA(GCL_HCURSOR)` at 0x18c0f0c4 has a stale
handle. GfxEngine ignores the return value and continues to `SetCursor`.

#### GUI sets, dialogs and GUI surfaces

About the side panel and its last box:

- The side panel is a column of dialogs as wide as the panel (210) at
  the left edge, in the Romans' set: 0 (0,0 281x210, minimap and icons),
  the tab rows 3 to 8 (0,210 210x40, picture 996: brown texture with
  the gold edge on the right, its last row darker), the middle boxes
  (0,250 210x350 or 0,210 210x390), 1 (0,600 210x168) and 2 (0,768
  210x256). The column ends at line 1024; the landscape starts right of
  it (also where the map is far from its edge, tried by scrolling), so
  below it nothing is drawn. That start is GfxEngine's left GUI border
  (0x18c39028), which only clips: with it at 0 the map is drawn at the
  same place, also under and below the column, and a click on the map
  picks the same point (2560x1440, compared with 212).
- GuiEngine keeps a pointer to the set it gets (0x18811b08) and copies
  nothing. The game reads the in-game set into a new buffer at every map
  start (0x4c62e8, stored at 0x7b875c at 0x4c62f4) and never frees the
  one before.
- A dialog's head is 16 bytes: the seven words above, then a word of
  flags at +0xe (where the first control's record begins if controls are
  counted from +14 as in `patches/s4/display.c`). Bit 1: a plain fill
  (0x188023d0) instead of the background picture; bit 0: the picture's
  palette is copied first.
- The background picture is drawn only when the dialog is no larger than
  the picture (0x18803d9c to 0x18803db7), then cut to the dialog's size.
  A larger dialog logs and ends the whole drawing pass (0x1880408b), so
  the dialogs after it are not drawn either.
- Under each control GuiEngine restores the dialog's background at the
  control's place (0x188041fd, `f_18802150`, with the dialog's width as
  the picture's), or fills it plainly when flag bit 1 is set. A picture
  control is drawn only at its picture's exact size and inside the
  surface (0x1880451c, 0x18804573); otherwise a log line and nothing.
  The panels' background pictures did not draw as picture controls.
- `IGuiEngine::OpenDialog` (0x188039f0, stdcall this, index, callback):
  one open dialog per type, table at 0x18811ac4 (index + 1 per type, 17
  entries, written at 0x18803b85); the type is also the number of its
  GUI surface. While a map starts the table still holds the menus'
  indices when 0x18811b08 already points to the in-game set. It calls
  `CreateGuiSurface` with the dialog's rectangle, the callback with
  (0, 0, 0), and draws the dialog whole with `f_18803c70(type)` (cdecl;
  -1 draws only what changed, as `RenderGui` 0x18807850 does every frame).
  Callbacks are cdecl (dialog, control, event) and return a bool;
  0x41cf20 is one of many game functions that only return true.
- In a free game the side panel's dialog 2 is opened from 0x56178a with
  the index in a register. `f_004c0600`, `f_004cce40` and `f_004d9940`
  open dialog 2 with other callbacks and did not run in a free game.
- GfxEngine has GUI surfaces 0 to 13 (0x18c08106). When it is set up for
  a game, `f_18c08a40` makes them at fixed sizes from the table at
  0x18c33470 (0x1c bytes each: width and height for up to 800x600, up to
  1024x768 and larger, then the lowest resolution class that needs it),
  for example 9 and 13 at 210x256 and 10 at 250x20. The class is picked
  by width **or** height (0x18c08b17 to 0x18c08b3c): above 800x600 the
  second, above 1024x768 the largest. Number 4 (the box at 0,600, 210x168)
  needs the second class, number 5 (the box at 0,768, 210x256) the
  largest, both the same size in every class; 9 and 13 are 2x2 below the
  largest. Only number 1 changes its size (591, 815, 1071 by 98).
  The surfaces' wrappers are at the engine's +0x110 + 4 per number.
  `RenderFrame` draws the small view only while surface 13 exists
  (`[engine+0x144]` at 0x18c0587b); no dialog of the Romans' set has type
  9 or 13.
  `CreateGuiSurface` (0x18c080b0) and `DestroyGuiSurface` (0x18c08270)
  make and free surfaces only while 0x18c38fca (GfxEngine's "GUI only
  mode") is set; in a game they move a surface (`SetGuiSurfacePosition`)
  and hide it. `f_18c08a40` sets 0x18c38fca for its own calls.
- After GfxEngine was made again (a size change), GuiEngine's event
  procedure asks `IsGfxEngineRebuilded` (0x18804b83) and calls
  `f_18807470`, which calls `CreateGuiSurface` for every open dialog with
  its rectangle and draws each whole (0x18807588).
- `IGfxEngine::BeginWriteToSurface` (0x18c082f0, this, surface, pitch *)
  locks a GUI surface and gives its pixels and the pitch in bytes;
  `EndWriteToSurface` (0x18c083f0) unlocks it. Each GUI surface's
  rectangle is at 0x18c40a68 + 20 per number (left, top, right, bottom,
  then a dword whose low byte makes the blit colour keyed);
  `SetGuiSurfacePosition` (0x18c08470) moves it and keeps its size.
  `f_18c08920` (cdecl, number) clips it to the screen into the
  destination at 0x18c40b88 + 16 per number and the source at
  0x18c40d60 + 16. `f_18c08560` blits every surface whose byte at
  0x18c40d50 + number is set and whose left and top lie on the screen to
  the back buffer, which the engine's +0x3c wraps (1920x1080 at that
  size, measured).
- The small view in the side panel's last box (the magnifiers' map) is
  `IGfxEngine::EnableCameraWindow` (0x18c07d10, stdcall this, on, x, y,
  width, height), which the game calls with 16, 818, 174, 190 (0x55f6a7);
  in the Romans' box (0,768 210x256) that is lines 50 to 240, with 16
  lines of frame below. It keeps x and y plus the window's origin
  (`f_18c08be0`, `f_18c08bf0`: 0x18c40c18, 0x18c40c1c) at
  0x18c39040 and 0x18c39044, width and height at 0x18c39048 and
  0x18c3904c (DLL globals, which a new engine keeps), and refuses a width
  of 210 (0x18c333e4) or a height of 256 (0x18c333e8) and more; nothing
  else reads those two limits. `RenderFrame` draws the view through a
  viewport of that rectangle (`f_18c0e910` at 0x18c058ce) into the scene
  surface (the engine's +0x38) and blits it to the back buffer (+0x3c),
  for as long as the width is above 0, whatever `on` says; a
  view off the screen fails the frame; `RenderFrame` skips the view at a
  width of 0 or less (0x18c05889). Taller views were drawn correctly on the graphics card and
  in software, up to 2160 lines.
- GuiEngine keeps its control records at the dialog's +0x10, 0x24 bytes
  each: words x, y, width, height (in the dialog), the id at +0xa, the
  type byte at +0x18, the dialog's index in the set at +0x1f.
  `MoveDialog` (0x188036b0) writes the new x and y into the set's dialog
  head.
- Text fields are the types 5 and 0x14. The one with the input focus is
  at 0x18811b14 (0 for none): a click on one sets it (0x18805a7d), as
  does `SelectControl` (0x188034d0); a click elsewhere clears it
  (0x188059d9), and so does `CloseDialog` for a field of its dialog
  (0x18807921). With no field focused, typed characters are dropped
  (0x18804bf1). In a field Backspace (8) deletes; Enter (0xd) calls the
  dialog's callback with event 3, Escape (0x1b) with event 4, and both
  clear the focus unless the field's byte at +0x1b has bit 0x40.
- `IGuiEngine::RenderGui` (0x18807850, stdcall this) runs every frame
  in the menus and in a game.
- GuiEngine's event procedure is 0x18804b60 (stdcall, ret 4; the event:
  code, wParam, lParam). For the codes 5, 7 to 10, 14 and 21 lParam is
  the pointer, x in the low word and y in the high one; 21 is sent every
  100 ms by `f_004eab90`. EventEngine's window procedure (0x1840100a)
  makes the codes from messages: `WM_MOUSEMOVE` 5, `WM_LBUTTONDOWN` 7 and
  up 8, `WM_RBUTTONDOWN` 9 and up 10, `WM_MOUSEWHEEL` 14 (the delta in
  wParam's high word), `WM_KEYDOWN` 0xb, `WM_KEYUP` 0x14, `WM_CHAR` 0xd.
  It hands each to GuiEngine first (0x184014a8); the game's handlers get
  the event only when that returns 0 in AL. GuiEngine returns 1 for the
  wheel on any of its dialogs, also where nothing scrolls. After
  drawing a dialog it opened, GuiEngine sends itself a move (0x18803c36)
  with the last pointer it got (0x18811b00, 0x18811b04). Its tooltip is
  GUI surface 10, put by the pointer and kept on the screen with
  `GetOutputHeight`.
- The in-game set's dialogs by type (the Romans'): 0 the minimap and
  icons (0,0 281x210), 1 the message windows (at 206 or 209, 33 to 1071
  wide), 2 the menu boxes (0,250 210x350, 0,210 210x390, and some
  0,249 399x351), 3 boxes beside them (198,250, 88 to 160 by 345), 4 the
  statistics, 5 the small view's box, 6 the tab rows (0,210 210x40), 7
  the description box (296x98), 8 a 30x30 button at 210,763, 11 and 12
  at the top (256,20 256x50, 696,20 70x20). Controls of type 0x07 and
  0x10 are slider parts, 0x13 list rows.
- The in-game GUI's handler `f_0055f860` (object, event) takes the screen
  from event 0x272, a rectangle at the event's +8 (senders
  `f_004c6f10`, `f_004ecc90`, `f_004e9f30`). It opens the side panel's
  boxes by the height and puts the message window at x 209 on the bottom
  edge.
- `f_00561430` (this in ESI) reads the height from `[esi+0x14]` into ECX
  and keeps it at `[esp+0x70]` for the message window (0x56156c). Up to
  600 lines (`cmp ecx,0x258` at 0x561566) it closes dialog 1, the
  statistics at 0,600 (index in `[esi+0x30]`), and dialog 2, the small
  view's box at 0,768 (`[esi+0x34]`), with `CloseDialog` (import
  0x5c12b4); -1 marks a closed one. Above 600 it opens dialog 1 (callback
  0x55f170); above 768 (`cmp ecx,0x300` at 0x56161f) also dialog 2
  (0x561784, callback 0x55f340), else it closes dialog 2. A height
  between 600, 768 and 1024 therefore opens a box that ends below the
  screen.
- Dialog 2's callback 0x55f340 turns the small view on at 0x55f6a7; a
  magnifier click does it again at 0x55f31f. Nothing turns it off.
- The map's handler turns a screen point into the minimap's with
  `f_004c6690` (point, out): minus (15,8), sheared.
- The game's text table (`[0xa32a3c]`, thiscall method +4 with the text
  number) has "Graphics" only as the credits' heading for the artists
  (0x96, 0x2c7) and nothing for fullscreen, window or apply. The tooltip
  of the graphics icon is another table's ("Obraz" in Polish).

The statistics screen (fourth tab under the minimap) draws its grid and
graphs with `GDI32!LineDDA` (0x56b583, a callback at 0x56c140 per point).

### Imports

| DLL | Count | What for |
|---|---|---|
| `KERNEL32` | 50 | files (`CreateFileA`, `ReadFile`, `FindFirstFileA`, `MapViewOfFile`), `LoadLibraryA`/`GetProcAddress`, timers (`QueryPerformanceCounter`, `GetTickCount`), `CreateMutexA`/`OpenMutexA` (single instance), `CreateProcessA`, `Sleep`, thread priority |
| `USER32` | 38 | one window (`RegisterClassExA`, `CreateWindowExA`), dialogs (`DialogBoxParamA`), cursor and capture, clipboard, `MessageBoxA` |
| `GDI32` | 8 | `BitBlt`, compatible DCs and bitmaps, `GetDIBits` |
| `ADVAPI32` | 5 | registry, `GetUserNameA` |
| `WINMM` | 3 | `timeBeginPeriod`, `timeEndPeriod`, `timeGetTime` |
| `SHELL32` | 1 | `ShellExecuteA` |
| `OLEAUT32` | 2 | `SysStringLen`, `SysFreeString` |
| `VERSION` | 3 | reads version resources |
| `MSVCRT` | 114 | C runtime, C++ EH (`__CxxFrameHandler`, `_CxxThrowException`), RTTI (`__RTDynamicCast`), `_setjmp3`/`longjmp` |
| `MSVCP60` | 142 | `std::basic_string`, iostreams, `strstreambuf`, locale |
| game DLLs | 211 | see above; `GfxEngine` alone 79 |

`S4_Main.exe` imports neither `CreateThread` nor DirectX. Rendering goes
through `GfxEngine.dll`, sound through `SoundEngine.dll`, video through
`VideoEngine.dll`. The window messages are pumped by `EventEngine.dll`
(`PeekMessageA`, `GetMessageA`, `DispatchMessageA`, `DefWindowProcA`).

### C++

383 RTTI type descriptors (`.?AV...@@`) in `S4_Main.exe`, for example
`CWorldManager`, `CMapFile@S4`, `CPersistence`, `CSettlerMgr`-related
classes, `CTree`, `CAnimal`, `CPile`. Class names come for free with
every vtable that has a complete object locator, which helps naming
functions. C++ exceptions are used (`CBBException`, `CBBFileException`,
`CS4InvalidMapException`, `CPersistence::SerialError`), thrown through
MSVCRT's `_CxxThrowException` and unwound by SEH. The translation has to
support SEH frames on `fs:[0]` and `RaiseException`-style unwinding.

Source file names left in assertion strings show the code layout:
`S4_MAIN\Main\States\StateMainMenu.cpp`, `StateGameII.cpp`,
`MapObjects\Settler\SettlerMgr.cpp`, `Pathing\TilesAndLinks.cpp`,
`Net\GameHost.cpp`, `Script\Script.cpp`, `LoadSave\CSaveFile.cpp`,
`BaseLib\Source\ConfigManager\ConfigFile.cpp`, `BaseLib\Source\Xml\reader.cpp`.

## Graphics path

`GfxEngine.dll` imports only `DirectDrawCreate` from `DDRAW.dll` but
creates its interface with `DirectDrawCreateEx` through `GetProcAddress`
(`IDirectDraw7`); Direct3D 7 is reached through `QueryInterface` (export
`QueryD3DInterface`, message `The Settlers IV needs at least
DirectX7.0`). It has a hardware renderer
(textured landscape and objects, needs 4444 textures and alpha blending)
and a software renderer that writes 16-bit pixels into DirectDraw surfaces
(`Set_555_GfxMode`, `Set_565_GfxMode` in `VideoEngine`,
`ConvertRgbToHicol` in `GfxEngine`).

The settings choose between them: `Config/GameSettings.cfg` has
`LandscapeHardware` and `ObjectHardware`, `Config/Video.cfg` has
`[ADVGAMESETTINGS] PureSoftwareMode`, `ForceBlit`, `ShowVideos`. With
`PureSoftwareMode = 1` the game should need only DirectDraw surfaces and
blits, which makes it the natural first target. The Direct3D 7 device
must still pass the capability check (Graphics start).

### The hardware path in use

Measured in a free game on "Aeneas" at 1280x1024 with `software_render`
off, by logging every Direct3D call while drawing nothing:

- Hardware init asks `IDirectDraw7::GetAvailableVidMem` (0x18c0e663) and
  logs "Available vid mem for cache"; textures are 16-bit surfaces
  (`DDSCAPS_TEXTURE`, among them 4444) that it fills in system memory and
  copies into its texture cache with `IDirect3DDevice7::Load`
  (0x18c03dca).
- Every draw is `DrawPrimitive` with `D3DPT_TRIANGLELIST` and FVF 0x1c4
  (`D3DFVF_XYZRHW | DIFFUSE | SPECULAR | TEX1`, the 32-byte
  `D3DTLVERTEX`: transformed, nothing for Direct3D to light or clip),
  always with a texture on stage 0, no flags. Most calls draw 6 vertices
  (two triangles, one sprite); the main callers are 0x18c041c5,
  0x18c27be1, 0x18c2d690, 0x18c279c1 and 0x18c2e062.
- Render states: `ZENABLE` and `ZWRITEENABLE` 0, `CULLMODE` none,
  `ALPHABLENDENABLE` 1 with `SRCALPHA` / `INVSRCALPHA`, `SHADEMODE`
  flat then Gouraud, `SPECULARENABLE` both 0 and 1, state 142 0. Stage 0:
  `ADDRESS` wrap, `MAGFILTER` and `MINFILTER` linear (set every frame);
  colour and alpha operations stay at Direct3D's defaults (texture times
  diffuse, texture alpha).
- Viewports: the whole screen and the small view (16,818, 174x190), both
  set by `f_18c0e910` (thiscall: x, y, width, height; the small view's
  from 0x18c058ce).
- One frame, measured at 2560x1440 while scrolling: the scene surface
  moved onto itself by the scroll (`Blt` 0x18c04632), the landscape into
  the scene surface (about 200 draws), the scene surface to the back
  buffer, the objects into the back buffer (about 500 draws), the small
  view's landscape into the scene surface through its viewport, that
  rectangle to the back buffer, the panel surfaces to the back buffer,
  `Flip` (0x18c045fd). The back buffer is never locked, so it can live
  on the graphics card. The scene surface keeps the landscape between
  frames; the small view leaves its picture in it.
- The engine object is at `[0x18c664f4]`; its +0x38 wraps the scene
  surface and +0x3c the back buffer. A wrapper's +4 is the DirectDraw
  surface, and its method +0x14 (0x18c04600) is the `Blt` wrapper.
- The device does not draw into the back buffer itself: GfxEngine
  renders into a 3D surface of its own and copies that to the back
  buffer with the `Blt` at 0x18c04632. While the map scrolls, the same
  `Blt` also copies that surface onto itself, moved by the scroll.
- The magnifier buttons under the resource panel zoom only the small
  view below them (`SetCameraTriangleSize`). The main view zooms with
  the wheel (Window: zoom of the main view).
- With the landscape in hardware and the objects in software (the game
  sets this itself when the landscape is switched back to hardware in
  the options), the objects are drawn into that same 3D surface after
  Direct3D: `Lock` with `DDLOCK_WAIT` at 0x18c04924 (0x18c04910 repeats
  it while the result is `DDERR_WASSTILLDRAWING` 0x8876021c or
  `DDERR_SURFACEBUSY` 0x887601ae), called from 0x18c11db7 during `RenderFrame`. Every frame
  then takes the surface back from the card: about 30 fps at 1280x1024
  instead of about 100 with both engines in hardware.

`GuiEngine2.dll` draws text with GDI (`CreateFontA`, `DrawTextA`,
`GetTextExtentPoint32A`) into GDI DCs taken from DirectDraw surfaces
(`GetGuiSurfaceDC`/`ReleaseGuiSurfaceDC` in `GfxEngine`). So GDI text
rendering into a surface is needed early, for the menus.

### Selection rectangle

The map input handler passes its drag bounds at 0x7b65d0 and a white
16-bit color to `IGfxEngine::DrawRectangle` at 0x4c81ec. That export
(0x18c06dc0) stores the RECT pointer at 0x18c3905c and the color at
0x18c39068. A null pointer clears the rectangle.

The renderer in 0x18c11bb0 draws the outline at the end of the scene.
At 0x18c15915 it has already checked that there is a rectangle, the
render pass draws it, and hardware rendering is active. EAX holds the
RECT pointer and ECX the renderer object. The surface wrapper is at
ECX+0x3c. Its vtable slot +0x1c calls 0x18c04910, which takes the
DirectDraw surface from wrapper+4 and calls `Lock` at 0x18c04924.
The Vulkan trace during a drag confirms this call through 0x18c15927
and a download of the whole 800x600 surface every frame. The pixel
loops sort the two corners, clip them to the surface and include both
endpoints. The hardware branch unlocks at 0x18c15a81 and continues at
0x18c15a8c, where the normal end-of-scene work starts.

## Menu pictures

The launcher window draws its pages from these files of the player's copy
(`runtime/s4pics.c`).

**The archives.** `gfx.lib` and `game.lib` in the game's root hold files
the game opens when they are missing from their folder (it tries
`Gfx\0.gil` first, then the archive). S4_Main reads the directory at
0x59cf60: `SetFilePointer` to the end minus 4 gives the directory's
offset (the file's last word); there a head of six words: a size, the
version 0x1000 (checked at 0x59d14a, else error 7), the size and count of
the folder name block, the size and count of the file name block; then
the folder names, the file names (NUL-terminated) and 24 bytes per file:
offset, stored size, size, folder (16 bits), 16 bits, flags (bit 0:
packed, bit 1: a pass of 0x59e910 first) and a checksum over the stored
bytes (0x59ea20). A file is read at 0x59db70; packed ones go through
0x59dd00 to an adaptive Huffman and LZ decoder (class from 0x5a0c10,
decoding at 0x5a0ce0, 64 KiB window, symbols below 0x100 literal, 0x110
rebuilding the tables). `gfx.lib` (272 files, folder `Gfx`) holds the
`.gil`, `.pil`, `.pa5`, `.pa6` and other index files, none packed;
`game.lib` holds `Config`, `GameData`, `Menu` (the GUI sets,
`GUISetStartscreens.DAT` and others), `Script` and `Txt`, all packed.

**Pictures.** `Gfx\<n>.gfx` with `<n>.gil` (where each picture starts)
and `<n>.pil` (the offset of its palette in `<n>.pa6`, RGB565, or `.pa5`
for 555). The four files start with the same 20-byte head (first word
0x8003); the tables are 32-bit words from byte 0x14. A picture has a
12-byte head: width and height (16 bits each), and at byte 8 its type:
- 0x20, raw: width times height palette indexes. GuiEngine2 draws these
  with 0x18802150 (args: source, source pitch, source x and y, width,
  height, target, target pitch, target x and y, palette), called from
  0x18803e7e in 0x18803c70, which tests the type at 0x18803dbd. The menu
  backgrounds are raw.
- 1, packed: `00 n` is n transparent pixels, `01 n` n shadow pixels,
  `01 00` the end (the rest of the picture transparent), any other byte a
  palette index. The decoder was not located; the rule is checked on all
  306 packed pictures of `0.gfx` (each ends exactly at the next one), and
  the logo, gems, leaves, vine, mushrooms and buttons decoded by it match
  the game's own main menu pixel for pixel (opaque pixels).
The colour 0xf81f (magenta) marks where the game draws other pictures
over a background; the panel of the pages (42) uses white (0xffff) for
the same.

Found by trapping the first write into the menu's GUI surface (its pages
made read-only after `Lock`): GuiEngine2 wrote it from `Gfx\0.gfx` +
0x33ac7b with a palette in `gfx.lib` (`0.pa6` + 0x1014), which is picture
44 of `0.gil`.

**The menus in `0.gfx`** (picture numbers; positions on the 800x600
screen, measured on the game's own menus):
- 53: the rock frame with a magenta window; 44: the main menu's panel
  with the figures (magenta where decorations go); 42: the empty panel
  of the other screens with its title plate; 36 to 56: the other screen
  backgrounds, 49 plain rock.
- Decorations: 190 gem at 10,19; 185 gem at 769,18; 187 leaves at 607,0;
  191 vine at 729,212; 189 grass at 0,470; 188 mushrooms at 0,524. On
  the other screens also 184 gems at 554,4 (and at 213,4 a gem not found
  exactly; the launcher puts 184 there too), 192 daisy at 735,486, 193 at
  711,579.
- 131: the game's logo, at 553,43 on the main menu.
- 65 and 67 (43 by 65): the lilac gems of the bar at the bottom right of
  the other screens, back at 512,516 and on at 679,516 (found in the map
  settings screen); 66 and 68 are not on that screen, so probably the
  pressed ones. 71 and 72 (80 by 35) are oval buttons, red and green.
- Main menu buttons: 161 by 30 at x 550, y 135 + 35 i; each button its
  own picture with its pressed one after it, drawn a pixel up and left
  (194/195 at the first row, 196/197 at the third, 198, 200, 202, 204,
  206, 208 below). The labels are GDI text over them. The launcher's main
  page takes 194, 196, 198, 200 and 202 for its first five buttons, 204
  for GitHub, 206 for Join Discord and 208 for Quit.
- Wooden bars of the other screens: 151 to 166 (271 by 30) and 167 to
  182 (251 by 30), in pairs as the buttons.
- A parchment scroll: 214 (646 by 97) the top roll, rock below its row
  60; 216 (586 by 458) a sheet with an iron hanger down to row 102; 215
  (634 by 74) the bottom rod. 254 to 256 (618 by 442) are mission
  pictures.

## Sound and video path

`SoundEngine.dll` uses 47 `AIL_*` functions of `mss32.dll`, the `WINMM`
mixer API (volume) and one `DSOUND.dll` import by ordinal (#2). Music is
MP3 (`Snd/*.mp3`, decoded by `mp3dec.asi`); effects are in `Snd/0.snd`
(RIFF WAVE in IMA ADPCM, format tag 0x11, which Miles decodes itself).

`MusicEnabled = 0` only mutes the music: the setting object at 0x7b8cc0
(registered at 0x4e7cd0, value at 0x7b8cc8) is read at 0x4d4ade, which
passes `MusicVolume` (0x7b8e48) or 0 to 0x4f37d0; that scales it to 0..127
and calls `ISoundEngine::ChangeStreamVolume(int)` (import 0x5c1860) on
the engine object in 0xa32a14. The music stream keeps playing, so
`mp3dec.asi` keeps decoding.
`VideoEngine.dll` uses 9 Bink functions and renders frames into a 16-bit
buffer (`RenderToSurface`). Videos: `Video\BB_Logo.bik`, `Intro.bik`,
`S4.bik`, `Cut1..3.bik`, `Extro.bik` and others.

## Network

The LAN game (`Net\GameHost.cpp`) talks through `SimpleNet.cpp` (class
`CSimpleNet`, interface `ISimpleNet`): UDP only, on the game thread,
polled with `select` and a zero timeout. Every computer runs the whole
simulation; the network carries the players' commands and two sync
checks.

### Winsock

`f_0057e5d0` loads `WS2_32.DLL`, or `wsock32.DLL` if that fails (handle
in 0xa32598; neither: "Error loading WS2_32.DLL or WSOCK32.DLL!"), and
keeps 20 function pointers:

| Function | Pointer | Function | Pointer |
|---|---|---|---|
| `WSAStartup` | 0xa3246c | `htons` | 0xa31c18 |
| `WSACleanup` | 0xa32450 | `ntohl` | 0xa32584 |
| `WSAGetLastError` | 0xa31c20 | `inet_addr` | 0xa32588 |
| `WSAIoctl` | 0xa3243c (never called) | `inet_ntoa` | 0xa31c1c |
| `socket` | 0xa32594 | `gethostname` | 0xa32474 |
| `bind` | 0xa31c10 | `gethostbyname` | 0xa31c14 |
| `setsockopt` | 0xa32444 | `getsockname` | 0xa32448 |
| `getsockopt` | 0xa3258c | `select` | 0xa3244c |
| `shutdown` | 0xa32478 | `sendto` | 0xa32590 |
| `closesocket` | 0xa32470 | `recvfrom` | 0xa32468 |

`f_0057f3e0` calls `WSAStartup(0x101)` (Winsock 1.1).

### Sockets

| What | Where | How |
|---|---|---|
| Local addresses | `f_0057f520` | `gethostbyname(gethostname())`, at most 32; `127.0.0.1` is skipped. A list at `this+8`, each entry with the address at +8 and its dotted text at +0xc |
| Receivers | `f_0057f760` | one UDP socket per local address, bound to that address and port 3105 (`htons(0xc21)`), no options. None bound: "No Receiver socket could be bound! Aborting!" |
| Sender | `f_0057f760` | one UDP socket (`this+0x164`) with `SO_BROADCAST` and `SO_REUSEADDR`, not bound |
| Broadcast | `f_00580210` | a message to 0xffffffff goes out once per local address: the sender is bound to that address (port 0) and sends to 255.255.255.255:3105, then it is shut down, closed and opened again with both options |
| Unicast | `f_005804c0` | `sendto` the message's address and port (the `sockaddr` at 0xa32458) |
| Receive | `f_0057fc00` | each receiver is tested with `select` (fd_set at 0xa32480, 0x57fba9), then `recvfrom` of at most 0x804 bytes. A message asking for it gets a 2-byte acknowledgement, sent to the sender's address at port 3105 |

A datagram is a 4-byte header and the payload:

| Bits | Meaning |
|---|---|
| 0 | the receiver acknowledges it |
| 1 | an acknowledgement of the message in bits 2-11 |
| 2-11 | the message's number, for acknowledgements and resends |
| 12-21 | the payload's size after decompression (0x589250); 0: not compressed |
| 22-31 | the payload's size |

Messages that are not acknowledged are sent again ("Msg %d with ID %d
resent to IP %s for #%d times!").

### Sync checks

The game's random generator keeps its state at `[0xa326c0]+0x2c`
(`x = x * 0x6c078965 + 1`, a call counter at +0x30); the update is
inlined wherever the game draws a number. `f_004c54a0` sends two checks
as events, on the network tick that `f_0057a2d0` returns:

| Check | Sent | Value | Compared |
|---|---|---|---|
| random | low byte of the tick 0x80 (0x4c5920) | the upper 16 bits of the next random number | event 0xfa3 at 0x4c9bd7 |
| update | low byte of the tick 0 (0x4c59db) | the CRC in 0x62c980 | event 0xfa6 at 0x4c9e03 |

`CMapObjectMgr::LogicUpdate` computes that CRC with 0x58a740 over the
objects it updated and a table of 32 entries (0x47650f to 0x476603).
The handler checks only players flagged at +0x1c in the player table
(0x7d19c0, 0x30 bytes each; the local player's index is in 0x7d2080).
It keeps the first value it gets (+0x10 random, +0x18 update); a
different one logs "DESYNC: Game not synchronized anymore (random check
failed)!" or "(update check failed)!" and shows `GUI_WARN_DESYNC`.

The C runtime's `rand` is seeded per computer (`srand(timeGetTime())`,
0x58288b) and used outside the game's generator: random sound effects
(0x413fb0, `CSoundManager::PlaySoundFX` 0x4f3680, 0x429f69 and 0x42a046
in 0x429e00, 0x42a3c0, 0x458ce0) and the repeat count of an animation
(0x42a0b2 in 0x429e00). Whether that count reaches the simulation is
open, and so is the call in 0x41380a.

### The LAN screens

Multiplayer, then LAN (the two computers on the right) opens a screen
with User Name, Search host, an IP field, the list of games found and
Create. Create leads to Map Settings, its right gem to Game Settings,
the lobby, which shows the host's address as Host Name. What the IP
field does is not read yet.

### Sync trace

`GameRun::Run` (`f_004e5030`, no arguments) is one tick of the
simulation: the tick is at `[0xa326c0]+0`. It runs Logic, AI, Tiling,
Script, Animal, Sound, EcoSector, Minimap and Statistic, in that order,
and writes the random generator's seed and count before each into a
ring: "==> GameRun::Run(): tick %u, seed 0x%08x, counter %u", then
"--> Logic::Update(): ..." and so on, up to "--> End of CGameRun::Run()".
`CMapObjectMgr::LogicUpdate` adds its four CRCs and a line for each
object it updates. Two rings, pointed to by 0x65d588 (0x7b93f8) and
0x65d58c (0x7c5408): an index (negative: off), then 2048 entries of
0x18 bytes from +8, a format string and five dwords. `f_0041edd0`
(`this` the ring) hands out the next entry. In a LAN game the ring at
0x7b93f8 also gets "INetworkEngine::SendNetMessage(): msg %d, owner
%d, ..." with the sending player's number; the one at 0x7c5408 stayed
empty in a two-minute game. On a desync the handler passes both rings
to 0x4f0720 (0x4c9c6a, 0x4c9c7c).

### Internet games

The Multiplayer screen's Internet button calls ShowHtml (0x4ed430) with
`http://www.bluebyte.net/settlers4/lobby/browser_check.asp` (not a
string of `S4_Main.exe`), Blue Byte's web lobby, which is gone.
Main menu command 5 (`f_004d4aa0`) reads `netgame.ini`, the description
of an internet game that the Game Channel left for the game ("Error (I0)
reading internet game description file!"). Its format is not read yet.
`S4_BBGCClient.dll`, the Game Channel client, imports `WS2_32.dll` by
ordinal, 20 functions for TCP (`connect`, `listen`, `accept`, `send`,
`recv`, `ioctlsocket` among them), and starts its own thread.

## Threads

The game modules themselves start no threads; `S4_BBGCClient.dll` (the
long-gone Blue Byte Game Channel client, Winsock) does. `mss32.dll` and
`binkw32.dll` create threads and use mutexes and events (see Sound
start). Single-player therefore needs threads only inside the
middleware.

## Data files

Sizes are for this copy. None of these formats is decoded yet; magic
values are the first bytes of the file.

| Path | Files | Size | First bytes | What |
|---|---|---|---|---|
| `gfx.lib` | 1 | 22.8 MB | `00 88 6e 76 ...` | graphics archive (format unknown) |
| `game.lib` | 1 | 1.5 MB | | game data archive (format unknown) |
| `Gfx/*.gfx` | 31 | 268 MB | `03 80 00 00` | sprite sets |
| `Gfx/*.gil`, `*.dil`, `*.jil`, `*.pil`, `*.sil`, `*.pi2`, `*.pi4` | | small | `03 80 00 00` | index files into the `.gfx` sets |
| `Gfx/*.p24..p26`, `*.p44..p46`, `*.pa5`, `*.pa6` | | | `01 80` / `03 80` | palettes or palette variants (5 and 6 bit suffixes match 555 and 565) |
| `Gfx/2.gh5`, `2.gh6`, `2.gl5`, `2.gl6` | 4 | | `00 80 00 00` | landscape textures, high and low detail, 555 and 565 |
| `Snd/0.snd` + `Snd/0.sil` | 2 | 10.9 MB | `02 80 00 00` | sound effects and their index |
| `Snd/*.mp3`, `Snd/Campaign/` | 81 | 137 MB | MPEG audio | music |
| `Video/*.bik` | 11 | 123 MB | `BIKi` | Bink videos |
| `Map/**/*.map` | 257 | 149 MB | | maps (Campaign, Multiplayer, Singleplayer, Tutorial, User) |
| `Map/**/*.edm` | 1 | | | editor map |
| `Config/*.cfg` | 3 | | text | `GameSettings.cfg`, `MiscData1.cfg`, `Video.cfg`; text with `[SECTION] { key = value }` blocks |
| `Save/` | | | | save games (empty in this copy) |
| `Logo/Current/*.png` | 18 | | PNG | player logo images |

The file name suffix pattern `...5` / `...6` (555 and 565) recurs for
graphics, which matches the game choosing its data by the pixel format of
the DirectDraw surface.

## Hot code

Where the time goes, from `--profile` runs of the TinyCC build
(docs/tests/performance.md, The hot list); the configs list these and
the rest of the hot functions under `"hot"`:

- Videos: `binkw32.dll` 0x30023dc0 alone takes 66 % while one plays.
- GPU path in a game: GfxEngine 0x18c0b5c0 and 0x18c11bb0, S4_Main
  0x426d90.
- Software renderer: GfxEngine 0x18c17350, 0x18c1d060 and 0x18c2f639,
  which runs on by jumping into 0x18c2f695 and 0x18c2fde9.
- Sound: Miles' mixer thread 0x211015b0, its stream thread 0x2111c5d0,
  `mp3dec.asi`'s synthesis window 0x26f07916.

## Open questions

- Does the GOG `S4_Main.exe` still check for a CD, and where?
- Which DirectDraw interfaces and surface formats does the software path
  actually use (DirectDraw 1, or `IDirectDraw7` through `QueryInterface`)?
- `SoundEngine` imports `DSOUND` ordinal 2 (`DirectSoundEnumerateA`).
  No run so far calls it; when?
- Typed text (`WM_CHAR`) reaches the game in code page 1252 only; in
  Polish, Czech and Hungarian it would need 1250.
- Korean, Chinese, Hebrew, Japanese and Thai need their fonts, code pages
  (and right to left for Hebrew) before they can be offered.
- Formats of `gfx.lib`, `game.lib`, `.gfx`/index files, `.snd`, `.map`.
- Do loose files in `Config\`, `GameData\`, `Menu\` and `Script\` override
  the copies in `game.lib`?
