# Small feature

About the size of a bug fix: one area of the code, existing behaviour
unchanged. One session, one branch, one PR. No shaping.

**Model:** `opusplan` at medium effort: Opus while you plan (`Shift+Tab` to
plan mode), Sonnet once it builds. Sonnet alone if the change is obvious.
**Local:** a scope labelled `local-ok` can be built by a local model with
`/run-scope` (see [Local model](https://jebadiahparillo.github.io/ai-workflow/docs/local-model/)).
**Tokens:** one session, no subagents, no Shape Up paperwork.

1. **Write it down (5 lines).** In the tracker item or the PR description:
   the problem, what done looks like, and the one check that proves it (a
   test, a build, a script). If you can't name the check, it isn't small:
   switch to the big-feature track.
2. **Branch** named for the item (`feat/<id>-<slug>`).
3. **Test first.** Write the failing test at the highest seam that shows the
   behaviour, run it, see it fail. `/tdd` if the seam isn't obvious.
4. **Build** the simplest change that turns it green. Steer early: watch the
   first minute, `Esc` when it drifts, `/clear` after two failed corrections.
5. **Check.** Run `scripts/check` and paste the summary line. The Stop hook
   runs the quick check anyway.
6. **Review** by something that didn't write it: the read-only `reviewer`
   agent ("report gaps that affect correctness, skip style"). Verify each
   finding before fixing it.
7. **Docs.** If users or a flow see the change, update the README,
   `docs/` and the Mermaid flow chart that shows it, in this PR (`/ship`'s
   docs step says how). Nothing to change? Say so in the PR.
8. **Ship** with `/ship` (it checks the docs again).
9. If anything went wrong twice, `/harden` it. No retro needed.
10. **AI brain (optional).** If one tracks this project, offer a
    `checkpoint` once the PR is open or merged.

**Escalate** to [big-feature.md](big-feature.md) if, at step 4, the change
touches more than one area, changes how something existing works, or is
still uphill after two sessions.
