---
name: decision-wheel-zoom
description: the wheel zooms at once with the game's own steps; no own levels, no spreading over frames, no own anchor; wheel_zoom only lets parts of a notch zoom (pinch)
metadata:
  type: project
---

The wheel zooms as the game does: 5 of its steps a notch, at once, around its own zoom point. `wheel_zoom` only adds parts of a notch (a step per 24 of the delta), which a pinch on Android sends, one step per 4 pixels of finger distance as the both-buttons drag. The desktop runtime keeps whole notches because the game's lists scroll a line per wheel message.

**Why:** the owner rejected six fixed levels around the pointer (choppy), a glide between them (2026-12-12) and the game's steps spread over frames (trails behind, 2026-12-15). They want the game's own behaviour, nothing invented, and chose "every wheel event zooms at once". Pinch does not press both buttons, because over the side panel that clicks the button under the fingers.

**How to apply:** no own levels, glide or anchor math without asking first.
