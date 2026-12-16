---
name: feedback-testing
description: keep own testing short; the owner tests features on their machines and reports back
metadata:
  type: feedback
---

Build, and check a new feature once (one run, one screenshot) so nothing is plainly broken; then hand it over. The owner tests the rest on their machines and reports back.

**Why:** the owner stopped a long test series (the launcher updater, 2026-12-07): test less, they test it themselves and report.

**How to apply:** no long matrices of headless runs unless a change is risky (memory writes, surfaces) or the owner asks; say in a line what was tested. No "verify on a device" items in docs/roadmap.md and no test to-do lists in the report: built and working counts as done, the owner reports what breaks (2026-12-16). Related: [[feedback-window-tests]].
