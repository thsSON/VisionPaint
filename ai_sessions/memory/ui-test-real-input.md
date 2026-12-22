---
name: ui-test-real-input
description: "Before real mouse/keyboard input in UI tests, verify MyPaint is foreground and owns the target point"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 13305254-c4d1-4a2b-9a69-bfed55502548
  modified: 2026-12-10T07:13:02.868Z
---

The user works on the same machine while UI tests run. Real input (mouse_event/SendKeys) once landed in another window because MyPaint was behind/minimized.

**Why:** Stray clicks/keys in the user's other apps; the user also minimizes MyPaint test windows that pop up.
**How to apply:** Prefer SendMessage/PostMessage + PrintWindow. When real input is unavoidable (tooltips, popup menus), launch a fresh instance, check GetForegroundWindow == app and WindowFromPoint belongs to the app's pid before every click/key, abort otherwise, and close the instance afterwards. Restore minimized windows with SW_SHOWNOACTIVATE and re-minimize when done.
