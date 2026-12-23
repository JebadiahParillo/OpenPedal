# ai-workflow rules

Copied by ai-workflow's `vendor-skills`. Don't edit; re-run it to update.

- **No time estimates.** Don't say how long anything will take, in hours,
  days or weeks: not in plans, pitches, specs, replies or PRs. Size work in
  scopes (small batch up to 3, big up to 8) and sessions (2 per scope). Real
  lead times (parts, PCB fab, a booked bench) are dependencies with a date.
- **Usage is the budget.** Read `/usage` at the start and end of a scope
  and record the share of the weekly limit it used when you checkpoint or
  open the PR. Stop at a usage cap and say where you stopped.
- **Model by step.** Opus (or `opusplan`) shapes, specs and chases hard
  bugs; Sonnet builds and reviews; Haiku fetches and runs checklists. A scope
  labelled `local-ok` may be built by a local model instead (`/run-scope`).
- **One thing at a time.** If the person keeps a priority list (Now, Next,
  Parked), work only on Now items and ask before starting anything else.
