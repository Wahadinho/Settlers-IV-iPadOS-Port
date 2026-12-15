---
name: decision-android-keyboard
description: Android's screen keyboard opens by itself for the game's focused text field and the picture moves up above it; no on-screen keyboard button
metadata:
  type: project
---

On Android the screen keyboard follows the game's own text field focus: it opens when a field gets the focus, closes when the field loses it (Enter, a tap elsewhere), and the frame is drawn higher so the field stays above the keyboard. The three-finger toggle stays as a fallback.

**Why:** the owner could not type a save's name on phone and tablet (2026-12-15). Offered an on-screen keyboard button or only advertising the gesture, they chose the automatic keyboard and the moved picture.

**How to apply:** no keyboard button or other overlay on the picture without asking; keep text input off on Android while no field has the focus.
