---
name: decision-android-data-folder
description: Android keeps saves, settings and the log in a shared folder the player chooses, written directly with all files access; game/ and gen/ stay private
metadata:
  type: project
---

The owner chose (2026-12-15): on Android the player picks a data folder at the first start (`Documents/ReSettlered4` suggested), the old app data moves there once, and the runtime then writes there with plain paths under All files access (`MANAGE_EXTERNAL_STORAGE`). Players without root must reach saves and logs. A document tree from Android's picker with a private working copy mirrored on every write was built first and rejected as needless complexity. `game/` and `gen/` were offered as copies in the folder and declined: shared storage cannot run code and other apps could change it, so they stay in private storage. "Keep in the app" with a warning is the owner's idea for players who refuse the access, and the fallback should Android ever drop All files access.

**How to apply:** do not bring back mirroring or copies of `game/`/`gen/` in the shared folder without asking. Details in docs/android.md, Data folder.
