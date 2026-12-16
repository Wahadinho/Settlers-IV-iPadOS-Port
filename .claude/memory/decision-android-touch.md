---
name: decision-android-touch
description: Android touch: tap then touch-and-drag draws a selection frame (issue 17); a one-finger drag on the GUI holds the left button, on the map the right one
metadata:
  type: project
---

For issue 17 the owner chose (2026-12-16) the gesture the reporter asked for: tap, then touch again within 300 ms and drag draws a selection frame with the left button. Long press and drag was offered and not taken; hold and release stays the right click. Two taps stay two clicks. The owner also chose that a one-finger drag starting on the GUI (side panel, game windows, menus) holds the left button, so sliders, the minimap and the panel's bar can be dragged; on the map it still scrolls with the right button. A vibration at the 450 ms right click was offered and not chosen.

**How to apply:** keep these gestures; ask before adding vibration, a long-press frame or on-screen buttons. Related: [[decision-android-keyboard]], [[decision-wheel-zoom]].
