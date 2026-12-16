---
name: decision-android-display
description: on Android the graphics panel offers only screen-filling sizes, leaves fullscreen/borderless/window out, and the picture stays beside a camera cutout
metadata:
  type: project
---

The owner chose (2026-12-16), after reporting that one Apply on Android left bars and no way back to full screen: the panel's sizes on Android are the screen's own and smaller ones of its shape down to 600 lines (pixel labels, not percent), a size saved before becomes the row of the nearest height, the display mode rows are hidden, and the picture keeps a black strip over a camera cutout instead of drawing under it.

Not chosen: percent labels, no size choice at all, the interface size in place of the display mode, greyed-out radios, a 720-line default (the screen's own size stays the default).

**How to apply:** no 4:3 sizes or display modes on Android, and no drawing under the cutout, without asking. Details in docs/graphics.md, On Android. Related: [[decision-ui-scale]].
