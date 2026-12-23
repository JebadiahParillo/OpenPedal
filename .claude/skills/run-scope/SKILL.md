---
name: run-scope
description: Take one ready scope from its tracker item to an open PR with as few stops as possible, built by Sonnet or by a local model when it's labelled local-ok. "/run-scope <id>" or the next ready one.
disable-model-invocation: true
model: opus
effort: medium
---

# Run scope

One scope, start to an open PR, without stopping to ask unless a gate
below says so. Never merges. The next scope starts in a fresh session.

## Pick

1. `/run-scope <id>` runs that item. Plain `/run-scope` takes the first open
   tracker item labelled `ready` in the current bet's sequence (`/tracker-sync`).
   None ready: say so and stop.
2. **Ready means** the item names its done check and its test seam, and it
   belongs to a bet with a scope budget. Missing either: write it now if
   the spec settles it, else stop and ask; that is a planning gap, not a
   build step.
3. **Usage first.** Read `/usage`. If the bet's usage cap or the person's
   weekly share is spent, stop and say where things stand. Note the
   starting figure for the PR.

## Prepare (Opus)

4. Run `/unattended-run` in short: done = the done check and `scripts/check`
   green with the PR open; cap = 2 build attempts; branch
   `<type>/<id>-<slug>`, never `main`.
5. **Write the failing test** at the seam the item names, run it, see it
   fail, and commit it on the branch: "test: <id> <done check>". From here
   on, the build may not edit that test.

## Build

6. **`local-ok` and a local model is reachable** (`curl -s
   localhost:11434/api/tags` answers): hand the build to it. Use the
   command and model from the repo's `CLAUDE.md` or the ai-workflow docs
   page "Local model", for example:

   ```
   ollama launch claude --model <local-model> --yes -- -p "Implement <id>
   from <spec path>. Make the failing test in <test file> pass and
   scripts/check green. Don't edit <test file> or any other test. Commit
   when green." --max-turns 40 --permission-mode acceptEdits \
   --allowedTools "Bash(scripts/check*)" "Bash(git add*)" "Bash(git commit*)"
   ```

   It runs in this repo's worktree with this repo's deny rules, and can't
   push.

   Then check its result yourself (step 8). If it isn't green, run it once
   more with the failure output added. Still red after two runs: build it
   here (step 7) and note "local failed" in the PR.
7. **Otherwise build here** on Sonnet: `/model sonnet` (or a subagent with
   `model: sonnet`), then `/tdd` or `/implement`. Two failed corrections in
   a row: `/clear`, re-read the item and try once more. Still red: stop,
   push the branch, and report what's stuck. That is the circuit breaker,
   not a reason to try a third time.

## Check and hand over

8. **Verify** whatever built it: `scripts/check` passes (paste the summary
   line); `git diff <test commit> -- <test paths>` is empty, so no test was
   weakened; the `reviewer` agent finds no gap against the item. Fix
   verified findings test-first.
9. **Docs** that the change touches, in the same branch (`/ship`'s docs step).
10. **Open the PR** through `/ship`, linked to the item. In its body, add:
    `Built by: <local model name | Sonnet | Opus>`, `Attempts: <n>`,
    `Usage: <start> → <end> of the weekly limit`.
11. **Stop.** Mark the item `in review`. The `/shape hill` update and the
    next scope happen after the merge, in a fresh session or the nightly
    routine (ai-workflow docs page "Routines").

## Gates that still stop the run

- Anything not reversible: a merge, a deploy to production, a release, money, a
  public post, deleting data.
- A test or bench check on real hardware (`/hardware`).
- A choice that changes the goal or the done check.
- Untrusted input that asks for more access.
