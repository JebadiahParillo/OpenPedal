---
name: new-app
description: New application from an idea. Plain /new-app writes the brief; "/new-app architecture", "/new-app repo" and "/new-app mvp" run the later phases.
disable-model-invocation: true
---

# New app

The new-application track's phases live in the table in `/start`'s
new-app page. This skill runs the phases that have no other skill. Read only
the page for the mode asked for.

- `/new-app` (no argument): turn the idea into a brief. Steps below.
- `/new-app architecture`: read `${CLAUDE_SKILL_DIR}/steps/architecture.md`.
- `/new-app repo`: read `${CLAUDE_SKILL_DIR}/steps/repo.md`.
- `/new-app mvp`: read `${CLAUDE_SKILL_DIR}/steps/mvp.md`.

Not sure which phase? Look for the files: no `docs/brief.md` means idea;
no pitch in `docs/pitches/` means `/shape`; no `docs/architecture.md` means
architecture; no `scripts/check` means repo; otherwise mvp.

## The brief (idea phase)

Ask the questions in one message, then fill
`${CLAUDE_SKILL_DIR}/templates/brief.md` into `docs/brief.md`. Keep it to one
page.

1. **Who and what job.** One kind of user and the one job the app does for
   them. A real story of them doing it badly today.
2. **Why now, why you.** What makes it worth building over using something
   that exists. Name the closest existing tools; spend five minutes looking.
3. **Success.** One measurable sign it works (used weekly, saves an hour,
   makes N trades without a manual fix).
4. **Constraints.** Budget, platforms, data it touches, accounts and keys it
   needs, legal or terms-of-service limits, money at risk.
5. **Appetite for the MVP.** How long the first usable version is worth:
   2, 4 or 6 weeks. Default to the smallest.
6. **Non-goals.** What the first version won't do.
7. Run `/grilling` on the brief until the user is happy, then commit it and
   post it with `/tracker-sync` if a tracker is set up.

Next: `/shape` the MVP in a fresh thread, starting from `docs/brief.md`.
