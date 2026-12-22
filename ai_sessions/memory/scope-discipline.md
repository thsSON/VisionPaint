---
name: scope-discipline
description: "User reviews diffs closely; don't extend a requested change to related features unasked"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 13305254-c4d1-4a2b-9a69-bfed55502548
  modified: 2026-12-10T06:03:24.206Z
---

When the user asks to change one behavior (e.g. Ctrl+wheel zoom to 1.1x), do not also change sibling behaviors (keyboard/menu zoom) without asking.

**Why:** In f9ddbab ZoomIn/ZoomOut were switched to 1.1x too; the user caught it in review and called it an unrequested change.
**How to apply:** If a related change seems sensible, mention it as a suggestion instead of doing it. See [[commit-message-format]].
