# Big feature

A structural change, or a new capability that changes how things work today.
Follows Basecamp's [Shape Up](https://basecamp.com/shapeup): shape, bet,
build, cool-down. Each step ends in a file, so the next step starts in a
**fresh session** (or a new project thread) from that file, not from chat.

| Step | Do | Model · effort | Ends with |
| ---- | -- | -------------- | --------- |
| 1 Shape | `/shape` (with `/visual-refine` for sketches, `/grill-with-docs` to stress it) | Opus · high | Pitch in `docs/pitches/` and the tracker |
| 2 Bet | `/shape bet` | Opus · medium | A bet with dates and a circuit breaker |
| 3 Spec | `/to-spec`; agree the **done check** and the test seam | Opus · high | Spec with out-of-scope list, GLOSSARY.md and ADRs merged |
| 4 Check facts | `/verify-reality` | Haiku subagent · low | "Verified on" table in the spec |
| 5 Build | `/to-tickets`, then per scope `/implement` or `/tdd`; `/shape hill` weekly | Opus · medium (Sonnet for routine scopes) | Green suite and evidence per scope |
| 6 Review | `reviewer` agent or Matt's `code-review` skill; `/ultrareview` if risky | Opus · medium | Verified findings fixed test-first |
| 7 Docs | Update README, `docs/` and the Mermaid flow charts the change touches (`/ship`'s docs step) | Sonnet · low | Docs and charts match, in the same PR |
| 8 Ship | `/workflow-audit`, then `/ship` | Haiku · low | Audit clean, released to users, tracker items closed |
| 9 Cool-down | `/harden retro`, bugs through `/bug-hunt`, then shape the next one | Sonnet · low | Harness and workflow updated |

## Rules that matter

- **Appetite first.** Decide how much time it's worth before the solution;
  the solution has to fit. If it isn't shipped by then, the circuit breaker
  stops it and it goes back to shaping, not into an extension.
- **Done check before code.** Name the test, build or script that turns
  green, and one that tells the right behaviour from a plausible wrong one.
- **One piece first.** Build one thin slice end to end in the first days,
  then re-map the scopes; real scopes are found by building.
- **Riskiest scope first.** Push unknowns over the hill early.
- **Fresh session per scope.** Commit per scope with the tracker ID.
  Never delete, skip or weaken a test to get green.
- **Evidence.** The command and its output, not "all tests pass".
- **Docs ship with the code.** A change to how it works updates its flow
  chart in the same PR, not "later".
- **Stop at the baseline.** Compare with what users have today, not the
  ideal. Cut nice-to-haves.

## Parallel and unattended work

- Independent scopes can run in parallel: one worktree each (`claude -w
  name`), or one project thread each. Never two agents on the same files.
- Before anything runs while you're away (`/goal`, `/loop`, `/schedule`, a
  cloud session), run `/unattended-run`.
