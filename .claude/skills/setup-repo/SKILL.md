---
name: setup-repo
description: One-time setup of a repo for this workflow. Writes a short CLAUDE.md, scripts/check, safety rules, a Stop hook, a reviewer agent and the tracker config, then proves they work.
disable-model-invocation: true
model: sonnet
effort: medium
---

# Setup repo

Templates are in `${CLAUDE_SKILL_DIR}/templates/`. Copy, then fill in for this
repo. Never overwrite an existing file without showing the diff first. Ask
the questions in step 1 in one message; do the rest without stopping.

1. **Ask once:** which tracker (GitHub Issues, YouTrack, Basecamp, other) and
   project; does the repo include hardware (parts, PCB, firmware, device
   app); is it used from Windows.
2. **Baseline.** Find how the repo builds, tests, lints and typechecks (CI
   config, package scripts, Makefile, CMake, PlatformIO). Run the tests once.
   If they're red, stop and report: a Stop hook on a red baseline blocks
   every turn.
3. **`scripts/check`** from `templates/check.sh`: `QUICK` holds the fast steps
   (typecheck, lint, unit tests), `FULL` everything CI runs. Quiet on success.
   Make it executable and run it both ways. On Windows repos, add
   `.gitattributes` with `* text=auto eol=lf`.
4. **CLAUDE.md** from `templates/CLAUDE.md`, or prune the existing one. Only
   what Claude can't find by reading the repo: commands, misleading code,
   decisions made elsewhere. Under 100 lines. Per-directory rules go in
   `.claude/rules/<name>.md` with `paths:`.
5. **`.claude/settings.json`**: merge `templates/settings.json` (deny rules for
   secrets, `ask` for push, the Stop hook). Add a `PostToolUse` formatter
   hook for the repo's formatter (matcher `Edit|Write`).
6. **Reviewer:** copy `templates/reviewer.md` to `.claude/agents/reviewer.md`.
7. **Hardware:** add the build, flash and test commands and reserved
   resources to CLAUDE.md, ERC/DRC or fit checks to `scripts/check`, and put
   flashing and ordering behind `ask`. See `/hardware`.
8. **Tracker:** run `/tracker-sync` to write `.claude/tracker.md` and confirm
   it can read one item. Least access the work needs.
9. **Commit the skills into the repo** so every session has them, including
   Claude project threads and cloud sessions, which don't load plugins. Run
   `${CLAUDE_SKILL_DIR}/scripts/vendor-skills` from the repo root. It copies
   the latest ai-workflow skills and the Matt Pocock skills the tracks use
   into `.claude/skills/`, with his licence and a `VENDORED.md` list. Then
   run `/setup-matt-pocock-skills` if this repo hasn't had it.
10. **Prove it:** ask for a change that breaks the check and confirm the Stop
    hook sends Claude back; ask Claude to read `.env` and confirm it's
    denied. Run `/doctor`.
11. Commit on a branch as "Setup: …" and list what was added. If the user
    works in a Claude project, point them to `docs/projects.md` in the
    ai-workflow repo.

Re-run steps 4, 5 and 10 after a model upgrade. To update the committed
skills after an ai-workflow release, re-run `vendor-skills` and commit.
