---
name: start
description: Start any new piece of work. Picks the track (small feature, big feature, bug or new application) and whether hardware is involved, then loads only that track's steps.
---

# Start

1. If the user hasn't said, ask both questions in one message:
   - **What is it?** Small feature (about the size of a bug fix: one area,
     no change to how existing things work), big feature (a structural
     change or a new capability that changes current behaviour), a bug,
     or a new application (a whole new app from an idea, no code yet).
   - **Software only, or hardware too?** Hardware means a printed or
     machined part, a PCB, or firmware on a board.
   When unsure between small and big, pick small and say so; it escalates
   to big if it outgrows one session or one area.
2. Read only the matching page:
   - Small feature: `${CLAUDE_SKILL_DIR}/tracks/small-feature.md`
   - Big feature: `${CLAUDE_SKILL_DIR}/tracks/big-feature.md`
   - Bug: run `/bug-hunt` (its steps are in that skill).
   - New application: `${CLAUDE_SKILL_DIR}/tracks/new-app.md`
3. If hardware is involved, also run `/hardware` for the kind of hardware
   (it loads one page per kind).
4. If the repo has no `scripts/check` or `.claude/settings.json`, say so and
   offer `/setup-repo` first. Don't run it without the user's OK. (New
   application: skip this; its phase 4 runs `/setup-repo`.)
5. **AI brain (optional).** If this session also has an AI brain repo
   checked out with a state page for this project, offer in one line to
   `resume <project>` from it first. No brain: skip this. See
   [Using an AI brain](https://jebadiahparillo.github.io/ai-workflow/docs/ai-brain/).
6. Tell the user the track you picked in one line, then follow its steps.
   Don't read the other tracks.
