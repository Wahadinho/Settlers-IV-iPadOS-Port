---
name: project-overview
description: What ReSettlered IV is, and the owner's standing decisions with their reasons
metadata:
  type: project
---

A static recompiler for Die Siedler IV Gold (GOG): the game's PE modules
(`S4_Main.exe`, its own DLLs, the shipped Miles, Bink and VC6 runtime
DLLs) are translated to C and linked with a native runtime for Win32,
DirectX and the platform. Its method and layout follow ReSettlered II
(`../ReSettlered`). The state is in the repo: `README.md`,
`docs/roadmap.md`, `docs/architecture.md`, `docs/launcher.md`,
`docs/graphics.md`.

The owner's standing decisions:

- Recompiler in C with Capstone, one Makefile. Miles, Bink, MSVCRT,
  MSVCP60 and MSVCIRT are translated like the game; only the OS DLLs are
  native.
- Android follows ReSettlered II in `../ts2ge-recomp`. Ship separate
  arm64 and x86_64 APKs so each device downloads just its own compiler.
- Multiplayer (2026-12-13): LAN between ReSettlered IV players on any
  system first, playing against the original game later; for the
  internet only VPN hints in the docs, joining by IP a later patch, no
  relay server (none to run, `PRIVACY.md` stays as it is); the voice
  chat's microphone after a stable LAN game.
- ReSettlered II is the model for patches and their behaviour. What the
  game needs on a modern screen (`modern_display`, `no_render_mix`) is no
  patch and has no switch: switched off, the game broke on a modern
  screen.
- The graphics card through SDL_GPU is the default (target 120 to 144 fps
  at modern sizes, which the software renderer cannot reach), with the
  software path as the fallback.
- No compiler runs while the game is played. The launcher's visible step
  builds the measured hot functions with the compiler in the package (a
  minute is fine); TinyCC compiles the rest. The hot list is measured,
  never guessed.
- The launcher looks like the game's own menus; its pages go back with
  the game's gems, not a Back button (the owner stressed this). The
  Patches page is written on the game's parchment, since the moss made it
  unreadable.
- Inside the game only the ReSettlered IV button above Exit, leading to
  Settings that apply at once and Patches.
- The menus (800x600) are scaled into the chosen size rather than shown
  1:1 in the middle.
- The game's language is the copy's own unless the player chooses another
  in the launcher, as a setting apart from the launcher's language. Claude
  translates new in-game words into every language of the game.
- Linux packages are named after `uname -m` (`linux-aarch64`).
- The Intel macOS package stays (2026-12-11): with no Intel bottles left
  in Homebrew, the owner chose the runner image's `llvm@18` over dropping
  Intel or compiling LLVM in the CI. Ask again when that stops working.
- License GPL 3 or later.

**How to apply:** follow ReSettlered II's patterns where the platform
allows; ask product questions as multiple choice with a recommendation.
Technical choices: [[technical-decisions]].
