---
name: ship
description: Gate before pushing, opening a PR or releasing. Checks the branch, the full check, secrets, weakened tests, docs and flow charts that no longer match, CI and manual public steps.
disable-model-invocation: true
model: haiku
effort: low
---

# Ship

Run on Haiku. Every check is a command whose output shows only failures.
Report a pass/fail table; stop at the first failure that blocks shipping.

- [ ] Working tree clean; commits reference the tracker item.
- [ ] No unmerged branch holds ADRs or docs this work depends on
      (`git branch --no-merged main`, then grep those for `docs/adr`).
- [ ] `scripts/check` (full) passes; show its summary line.
- [ ] No secrets in `git diff main...HEAD` (keys, tokens, `.env` contents).
- [ ] No test deleted, skipped or weakened without a reason in the PR.
- [ ] Docs and Mermaid flow charts match the change: follow
      `${CLAUDE_SKILL_DIR}/steps/docs.md` if user-facing behaviour, options,
      outputs or a flow changed. The PR says what changed or "no change
      needed".
- [ ] Hardware: the bench check result is on the PR (`/hardware`).
- [ ] CI is green on the PR; `main` has branch protection.
- [ ] Release assets come from CI, not a local build.
- [ ] Tracker items are linked to the PR; they close only after merge.
- [ ] Public steps (deploys, releases, posts, publishes, ordering parts) are
      listed for the user to approve. Never run them without that approval.
