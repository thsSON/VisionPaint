---
name: commit-message-format
description: "MyPaint repo commit messages must use Korean \"feat:/fix:\" prefix style like M1~M3"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 13305254-c4d1-4a2b-9a69-bfed55502548
  modified: 2026-12-10T06:03:21.311Z
---

Commit messages in the MyPaint assignment repo must follow the M1~M3 style: `feat: ...` / `fix: ...` / `docs: ...` with a Korean description (e.g. `feat: M3-d 텍스트 도구, 추가 도형, 도형 스타일`). Do not use English messages like "M5-a: band-parallel processing...".

**Why:** The user asked for consistency with the earlier commits (raised 2026-12-10 after M4/M5 commits were written in English).
**How to apply:** Every commit in this repo; keep the Co-Authored-By trailer.

Also: only change what was requested — the user flagged that an unrequested side change (keyboard zoom switched to 1.1x along with wheel zoom) had to be reverted. See [[scope-discipline]].
