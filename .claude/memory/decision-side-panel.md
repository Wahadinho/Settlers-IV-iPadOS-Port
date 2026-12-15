---
name: decision-side-panel
description: side panel shows only whole boxes, the map goes on under and below it; the grown small-view box was dropped
metadata:
  type: project
---

For issue 14 the owner chose (2026-12-15): when the side panel does not fit, it opens only the boxes that fit whole, as the original does at 800x600 and 1024x768, and the GUI keeps the chosen size (not a smaller panel, no scrollbar, no second column). Above the panel's end at line 1024 the map goes on under and below it, as in the History Edition. The box with the small view no longer grows to the screen's bottom: the owner did not want it any more, and its code was removed rather than kept as a switch. Both are switches on the Patches page. `whole_panel` is on by default; `map_under_panel` is off by default (2026-12-15) until scrolling no longer smears a band below the panel, because redrawing the whole landscape every frame cost about 40 % of the frame rate and was rejected.

**How to apply:** do not bring back the grown box or a panel scale of its own without asking. Related: [[decision-ui-scale]].
