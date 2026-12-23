# New application

A whole new app, tool or service from an idea, with no repo yet (or an
empty one). Six phases. Each ends in a file, so the next phase can start in
a **fresh session or a new project thread** from that file, not from chat.
Small MVPs may run phases back to back; see "Fast path" below.

| Phase | Do | Model · effort | Ends with |
| ----- | -- | -------------- | --------- |
| 0 Bootstrap | Empty repo, skills committed (see below) | Sonnet · low | Repo with `.claude/skills/` |
| 1 Idea | `/new-app` (with `/grilling` to stress it) | Opus · high | `docs/brief.md` |
| 2 Shape (if needed) | `/shape` on the MVP by its "Shape only if" rule; otherwise the brief's budget and breaker are the bet | Opus · high | Pitch with a `## Bet` section, or "Shaping skipped" in the brief |
| 3 Architecture | `/new-app architecture`, `/verify-reality` | Opus · high | `docs/architecture.md` with a Mermaid chart of the parts, first ADRs, GLOSSARY.md |
| 4 Repo setup | `/new-app repo`, then `/setup-repo` | Sonnet · medium | Walking skeleton deployed, `scripts/check` and CI green, README and `docs/` with flow charts |
| 5 MVP in scopes | `/new-app mvp`: `/to-spec`, `/to-tickets`, then `/run-scope` per scope, docs per scope | Opus plans, Sonnet or the local model builds | Every MVP scope merged with evidence and its docs |
| 6 Ship | `/workflow-audit`, `/ship`, first users, `/harden retro` | Haiku · low, Sonnet for the retro | Audit clean, docs complete, live for real users; next work uses the other tracks |

## Bootstrap (phase 0)

Skills load from the repo, so the repo comes first, even if it's empty.

1. Create an empty GitHub repo (with a README so it has a `main`).
2. In a Claude project, add it in Project settings. Add `ai-workflow` too
   if this project's threads should fetch the skills from it.
3. Commit the skills: run ai-workflow's
   `skills/setup-repo/scripts/vendor-skills <repo>` (it fetches the latest
   from GitHub), commit on a branch, merge. From then on every thread has
   `/start` and `/new-app`.

Full `/setup-repo` waits for phase 4, when there is code to check.

## Fast path

Use it when the brief's MVP is **software only, one job, up to 3 scopes,
and has no open rabbit holes**. Then:

- Skip phase 2: the brief's budget and circuit breaker are the bet.
- Run phases 3 to 5 in **one** thread or session, back to back. Each phase
  still writes its file (`docs/architecture.md`, the skeleton PR, one PR
  per scope), so `/workflow-audit` can check them; only the thread changes
  are dropped.
- Start a fresh thread anyway if the context gets long or a scope is
  stuck.

`/new-app` and `/shape` are user-run: when a phase needs one, ask the user
to type it in a fresh thread or session rather than running its steps here.

## Rules that matter

- **Budget in scopes, not weeks.** The brief sets how many scopes the MVP
  is worth and the done check (for example "runs on my phone"). Real-world
  lead times (a device, parts, an account approval) are listed as
  dependencies with dates.
- **Smallest useful app first.** The MVP is the one job from the brief,
  for one kind of user, done end to end. Everything else is a no-go until
  it ships.
- **Boring stack.** Pick what you (and Claude) know best and what the
  hosting supports. A new framework is a rabbit hole unless it is the point.
- **Walking skeleton before features.** One trivial request through every
  layer, deployed, with CI, before the first real scope.
- **Outside facts checked.** APIs, prices, rate limits, licences and terms
  go through `/verify-reality` before they shape the architecture.
- **Money, accounts and public steps** (deploys, paid services, real trades
  or payments, app-store posts) are listed for the user to approve; never
  run them unasked. Use sandbox or demo accounts until ship.
- **Docs ship with the code.** From phase 4 on, every PR updates the
  README, `docs/` and the Mermaid flow charts it changes (`/ship`'s docs
  step). Phase 6 doesn't start until a newcomer could run the app from the
  README and follow its main flow from a chart.
- **Audit between phases.** Phases run in separate threads, so nothing
  remembers a skipped step. `/workflow-audit` lists each phase's evidence
  as done, missing or not yet due; run it when a phase starts and before
  ship.
- **AI brain (optional).** If you keep one, start tracking the app once
  the brief is merged, and offer a `checkpoint` as each phase's thread
  ends ([Using an AI brain](https://jebadiahparillo.github.io/ai-workflow/docs/ai-brain/)).
- **After ship,** this track is done. New work is a small feature, a big
  feature or a bug.

Hardware involved? Also run `/hardware` from phase 3 on.
