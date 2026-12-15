---
name: decision-side-panel
description: side panel on short screens: panel_scroll (off by default) scrolls below the minimap with a bar in the issue mockup's style; whole_panel shows only whole boxes; the grown small-view box is gone
metadata:
  type: project
---

For issue 14 the owner chose (2026-12-15): when the side panel does not fit, `whole_panel` (on by default) opens only the boxes that fit whole, as the original does at 800x600 and 1024x768, and the GUI keeps the chosen size (not a smaller panel, no second column). Above the panel's end at line 1024 the map goes on under and below it, as in the History Edition (`map_under_panel`, on by default; the owner rejected redrawing the whole landscape every frame for it, about 40 % of the frame rate). The box with the small view no longer grows to the screen's bottom: its code was removed rather than kept as a switch.

Later the same day, after the issue's author asked for a scrollbar, the owner chose `panel_scroll`: all boxes open and everything below the minimap scrolls, by a bar beside the panel and the wheel over it. It is **off by default**, and off it must behave exactly as before the scroller (surface classes, view cut, events). The bar should look like the issue author's mockup (stone, gold frame, dark groove, gold pyramid buttons, an engraved gold capsule as the thumb), as a best effort, not a copy.

**How to apply:** do not bring back the grown box or a panel scale of its own without asking; keep every panel_scroll change behind its switch. Related: [[decision-ui-scale]].
