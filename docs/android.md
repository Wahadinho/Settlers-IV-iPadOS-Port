# Android

The [quick start](../README.md#android-experimental) covers installation
and first launch. The app runs in landscape on Android 10 or later.
See the [roadmap](roadmap.md#android-experimental) for open device tests.

## Controls

| In the game | Action |
|---|---|
| Tap | Left click |
| Hold for at least 450 ms and release | Right click |
| Drag with one finger on the map | Scroll the map with the right mouse button |
| Tap, then touch again within 300 ms and drag | Draw a selection frame with the left button, as with a mouse; two taps stay two clicks |
| Drag on the side panel, a game window or in the menus | Drag with the left button: sliders, the minimap, the side panel's scroll bar |
| Pinch or spread two fingers | Zoom in the game's own steps, one for every 4 pixels the fingers' distance changes, as dragging with both buttons; with **Fine wheel zoom** off, a wheel notch for every 18 % |
| Tap a text field (save name, player name, chat) | Open the keyboard; tap the field again if it was closed |
| Enter on the keyboard | Take the text (the save name saves) and close the keyboard |
| Touch with a third finger | Show or hide the keyboard anywhere |
| Android Back | Escape; with the keyboard open, close it |

While the keyboard is open, the picture moves up until the field sits
above it, on Android 11 and later. The game reports its focused field
through `patches/s4/textfield.c`; the activity reports the keyboard's
height. The game starts with a larger interface, limited by the screen size.
The launcher and game share a process. Quitting the game closes the app.
Reopen it to return to the launcher or apply settings that need a restart.

## Screen

The game fills the screen beside a camera cutout, with a black strip
over the cutout. The sizes in the game's graphics panel all have the
screen's shape, from its own size down to 600 lines: a smaller one shows
the map larger and draws fewer pixels. Fullscreen, borderless and window
are left out. How it works: [graphics.md](graphics.md#on-android).

## Import and storage

- **GOG installer…** opens the Android file picker. Select the complete
  offline installer for The Settlers IV Gold 2.50.1516. The app copies
  it to its cache, unpacks it and removes the temporary installer.
- **Game folder…** opens the folder picker. Choose the folder above
  `Exe/`. The app copies the game files and skips saves and logs.
- Both paths use `game.new/` in private storage. The launcher checks
  the new copy during translation before replacing `game/`. It can
  restore `game.previous/` if the swap was interrupted.
- The original files stay untouched. Allow space for both the temporary
  copy and the game copy in private storage. Clearing app data removes
  the game copy and its translation, not the data folder.

## Data folder

Saves, settings, the game's own files (`Save/`, `Config/`, `Log/`,
`GFX/`, `Logo/`) and the log go into a folder the player chooses at the
first start, so a file manager or a computer over USB reaches them
([what is where](../README.md#where-your-saves-logs-and-settings-are)).
The game copy, its translation and the compiler's headers (`game/`,
`gen/`, `tcc/`) stay in private storage: shared storage is mounted
without execute rights, and any app with file access could change code
there.

| On the page | What happens |
|---|---|
| **Use this folder** | takes the folder shown, `Documents/ReSettlered4` unless one was chosen before |
| **Other folder…** | Android's folder picker; a folder on the device's own storage |
| **Keep in the app…** | a warning (no file manager reaches the data, uninstalling deletes it), then everything stays in private storage |
| **Tools**, **Change data folder…** | opens the same page later |

- Writing to the folder with plain paths needs **All files access**
  (`MANAGE_EXTERNAL_STORAGE`), on Android 10 the storage permission
  with `requestLegacyExternalStorage`. The launcher opens Android's page
  for it; kept in the app, nothing is asked.
- A folder is taken if it is empty or holds `resettlered4.log` or
  `settings.ini` from an earlier use, so a reinstalled app finds its data
  again in the same folder.
- Choosing moves what the old place holds into the new one: private
  storage at the first start, the previous folder later. A file the new
  folder has already stays, and so does its old copy. The running log
  moves along, an emptied old folder is removed.
- The choice is kept in `data-folder.txt` in private storage. When the
  folder can no longer be written (access withdrawn, card removed), the
  launcher shows the page again and the folder's files stay where they
  are.
- The launcher never takes the game folder from `settings.ini` on
  Android, since that file may be in shared storage.

## On-device compilation

Each APK carries SDL3, the runtime, the recompiler, TinyCC, clang and
lld for one ABI. No game files are needed to build an APK.

1. `ResettleredActivity` copies headers, patches and configs from the
   APK to `tcc/` when the build stamp changes.
2. Android installs the executables as `librecomp.so`, `libclang.so`
   and `liblld.so` in the native library directory. The launcher starts
   each with `posix_spawn`. The recompiler writes C to `gen/`.
3. Up to four clang workers compile the hot functions. lld links them
   against `libmain.so` and the launcher makes `gen/hot/hot.so`
   read-only. TinyCC compiles the remaining code at game start.

## Build on Linux

Install a C compiler, Make, Git, Python 3, curl, tar, binutils, zstd and
JDK 21. Set `JAVA_HOME` and `ANDROID_HOME` to the JDK and Android SDK
directories. With the SDK command-line tools installed, run from the
repository root.

```sh
"$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager" \
    "platforms;android-37.0" "build-tools;36.0.0" "ndk;30.0.16248370" "cmake;4.1.2"
tools/android.sh
```

- The default builds both debug APKs. Use `tools/android.sh arm64-v8a`
  or `tools/android.sh x86_64` for one device. Use
  `BUILD_TYPE=release tools/android.sh` for both release APKs.
- `make android-assets` prepares the files shared with the desktop
  launcher. The script downloads SDL3 and uses its Gradle wrapper.
  `tools/android-clang.py` caches Termux packages under
  `build/android/clang-cache/` and checks their SHA-256 hashes against
  the package index.
- `tools/check-android.py` checks each APK's ABI, native tools and assets.
  Find the files in `build/android/gradle/app/outputs/apk/<type>/`.

For a test device, substitute its serial from `adb devices` and its ABI.

```sh
adb -s SERIAL install -r build/android/gradle/app/outputs/apk/debug/app-x86_64-debug.apk
adb -s SERIAL logcat -s ReSettlered4
```

## Signing and updates

| ABI | From Gradle | In a release or the nightly |
|---|---|---|
| arm64-v8a | `app-arm64-v8a-release.apk` | `ReSettlered4-VERSION-android-arm64.apk` |
| x86_64 | `app-x86_64-release.apk` | `ReSettlered4-VERSION-android-x86_64.apk` |

- The CI builds each release APK in its own job (`android arm64`,
  `android x86_64`) for every push to main (the nightly) and every tag,
  with the version as `VERSION` and the run number as `VERSION_CODE`. Local builds default to the git revision and code 1.
- Gradle's downloads are cached between runs (`~/.gradle`). When Maven
  Central still answers 429 (too many requests from the runners), the job
  waits a minute and builds again, at most three times.
- Both use the app ID `io.github.fthomys.resettlered4`. Android installs
  an update only with the key of the version before, so every published
  APK carries one key: the CI decodes the secret `ANDROID_KEYSTORE`
  (base64 of a JKS, alias `resettlered`) with `ANDROID_KEYSTORE_PASSWORD`,
  and a push without the secret fails rather than publish another key.
- Locally, set `S4R_KEYSTORE` to the absolute path of that JKS and
  `S4R_KEYSTORE_PASSWORD` to its password, the same for store and key.
  Without them both build types use the machine's debug key, which cannot
  update a CI build: uninstall it first; a data folder outside the app
  stays.
- Builds without `VERSION` skip update checks.
