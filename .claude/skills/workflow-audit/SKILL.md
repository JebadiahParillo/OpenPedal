---
name: workflow-audit
description: Check a repo against its ai-workflow track. Lists each phase's end file or evidence as done, missing or not yet due. Read-only.
disable-model-invocation: true
model: haiku
effort: low
---

# Workflow audit

The multi-phase tracks run each phase in its own thread or session, so no
one session sees whether an earlier phase was skipped. This audit looks for
the evidence each phase leaves behind. Sonnet at low effort.

**Read-only.** It reads files, git history and the tracker. It never fixes,
commits, comments or closes anything; it reports and the user decides.

1. **Pick the track.** From the argument (`/workflow-audit new-app`,
   `/workflow-audit big-feature <pitch slug>`), otherwise from the files:
   `docs/brief.md` means new-app; a pitch in `docs/pitches/` without a
   brief means big-feature (ask which pitch if there are several). Small
   features and bugs are one PR each and `/ship` already gates them; say so
   and stop.
2. **Read only that page:** `${CLAUDE_SKILL_DIR}/checks/new-app.md` or
   `${CLAUDE_SKILL_DIR}/checks/big-feature.md`.
3. **Fetch main first** (`git fetch origin main`) and audit `origin/main`:
   work on an unmerged branch isn't done. Note open PRs that would close a
   gap. Read the tracker through `.claude/tracker.md` (`/tracker-sync`).
4. **Find the current phase:** the latest phase with any evidence. Earlier
   phases are judged in full; later ones are "not yet due", never
   "missing". The project's own records (a state page, the pitch's bet, the
   tracker) can say a phase was skipped on purpose; report that as
   "skipped (reason)", with where it's written.
5. **Check each line** of the page with a command (`ls`, `grep`, `git log`,
   `gh api`). Don't run the test suite or deploy; read CI results instead.
6. **Report** one table, then the gaps:

   | Phase | Check | Status | Evidence |
   | ----- | ----- | ------ | -------- |
   | 1 Idea | Brief has a success measure | done | `docs/brief.md:12` |

   Status is one of: done, missing, partial, skipped (reason), not yet due,
   can't tell (say what access is missing). Evidence is a path and line, a
   link, or the command and its output in a few words.

   Then **Gaps, in order:** each missing or partial item with the step or
   command that closes it (for example "phase 3: no ADRs; run
   `/domain-modeling` on the stack choice"). End with one line: the phase
   the project is in and whether it's ready for the next one.
7. Offer, don't do: post the gaps to the tracker with `/tracker-sync` only
   if the user says so.
