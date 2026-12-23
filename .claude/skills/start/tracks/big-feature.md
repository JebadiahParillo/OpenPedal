# Big feature

A structural change, or a new capability that changes how things work today.
Follows Basecamp's [Shape Up](https://basecamp.com/shapeup): shape, bet,
build, cool-down, with the budget in scopes and sessions, not weeks. Each
step ends in a file, so the next step starts in a
**fresh session** (or a new project thread) from that file, not from chat.

| Step | Do | Model · effort | Ends with |
| ---- | -- | -------------- | --------- |
| 1 Shape (if needed) | `/shape` (with `/visual-refine` for sketches, `/grill-with-docs` to stress it). Skip by `/shape`'s "Shape only if" rule | Opus · high | Pitch in `docs/pitches/` and the tracker, or "Shaping skipped" in the spec |
| 2 Bet (if several candidates) | `/shape bet`; one candidate: accept the budget in the shaping session | Opus · medium | `## Bet` in the pitch: budget, sequence, circuit breaker |
| 3 Spec | `/to-spec`; agree the **done check** and the test seam | Opus · high | Spec with out-of-scope list, GLOSSARY.md and ADRs merged |
| 4 Check facts | `/verify-reality` | Haiku subagent · low | "Verified on" table in the spec |
| 5 Build | `/to-tickets` (label each scope `ready` once its done check is written, `local-ok` if a local model can build it), then `/run-scope` per scope; `/shape hill` after each scope | Opus writes the failing test, Sonnet or the local model builds | Green suite and evidence per scope |
| 6 Review | `reviewer` agent or Matt's `code-review` skill; `/ultrareview` if risky | Opus · medium | Verified findings fixed test-first |
| 7 Docs | Update README, `docs/` and the Mermaid flow charts the change touches (`/ship`'s docs step) | Sonnet · low | Docs and charts match, in the same PR |
| 8 Ship | `/workflow-audit`, then `/ship` | Haiku · low | Audit clean, released to users, tracker items closed |
| 9 Cool-down | `/harden retro`, bugs through `/bug-hunt`, then shape the next one | Sonnet · low | Harness and workflow updated |

## Rules that matter

- **Shape only when it's unsettled.** Skip shaping when the problem,
  approach and risks are already clear (`/shape`'s "Shape only if" rule);
  start at the spec and put the budget at its top.
- **Budget first.** Decide how many scopes it's worth (and a usage cap if
  it matters) before the solution; the solution has to fit. When the
  circuit breaker trips (over budget, a scope stuck after two sessions),
  it goes back to shaping, not into an extension. No dates: plan a
  sequence, riskiest first.
- **Done check before code.** Name the test, build or script that turns
  green, and one that tells the right behaviour from a plausible wrong one.
- **One piece first.** Build one thin slice end to end as the first scope,
  then re-map the scopes; real scopes are found by building.
- **Riskiest scope first.** Push unknowns over the hill early.
- **Fresh session per scope.** Commit per scope with the tracker ID.
  Never delete, skip or weaken a test to get green.
- **Evidence.** The command and its output, not "all tests pass".
- **Docs ship with the code.** A change to how it works updates its flow
  chart in the same PR, not "later".
- **AI brain (optional).** If one tracks this project, offer a
  `checkpoint` as each step's thread ends, so the next thread can resume
  from the brain and the step's file ([Using an AI brain](https://jebadiahparillo.github.io/ai-workflow/docs/ai-brain/)).
- **Stop at the baseline.** Compare with what users have today, not the
  ideal. Cut nice-to-haves.

## Parallel and unattended work

- Independent scopes can run in parallel: one worktree each (`claude -w
  name`), or one project thread each. Never two agents on the same files.
- Before anything runs while you're away (`/goal`, `/loop`, `/schedule`, a
  cloud session), run `/unattended-run`.
