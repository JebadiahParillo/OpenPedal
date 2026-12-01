# New application: what each phase leaves

Phases and their skills are in `/start`'s new-app track. Each line is one
check. Paths are the defaults; accept an equivalent the project's CLAUDE.md
or architecture names instead, and say so in the evidence.

## 0 Bootstrap
- `.claude/skills/` holds `start` and `new-app`, with `VENDORED.md`.

## 1 Idea
- `docs/brief.md` exists with no template placeholders (`<...>`) left.
- It names one kind of user, one job, a measurable success sign, the MVP
  appetite and non-goals.
- A tracker item links to it, if `.claude/tracker.md` exists.

## 2 Shape and bet
- A pitch in `docs/pitches/` with appetite, solution (breadboard or sketch),
  rabbit holes and no-gos.
- The bet is recorded (tracker comment or the pitch): cycle dates and a
  circuit breaker.

## 3 Architecture
- `docs/architecture.md` with a Mermaid chart of the parts, a stack table
  with rejected options, data, outside services, seams and the done check,
  secrets and risk, deploy.
- Its "Verified on" date and table are filled (`/verify-reality`).
- At least one ADR in `docs/adr/` for a hard-to-reverse choice.
- `GLOSSARY.md` (or the older `CONTEXT.md`) with the domain words.

## 4 Repo setup
- `scripts/check` exists; `CLAUDE.md` names it.
- `.claude/settings.json` has a Stop hook; a reviewer agent exists.
- CI runs on PRs, and its latest run on `main` passed
  (`gh api repos/{owner}/{repo}/actions/runs?branch=main&per_page=1`).
- `.env.example` lists the key names, `.env` is in `.gitignore` (if the app
  has secrets).
- A merged "walking skeleton" PR, with an end-to-end test of one path
  through every part.
- README says what it is, how to run it, how to run `scripts/check`.
- `docs/` has a Mermaid flow chart of the main flow and the parts chart.
- Staging is named somewhere (README or architecture) and was deployed.

## 5 MVP in scopes
- A spec (from `/to-spec`) with user stories, the done check and an
  out-of-scope list.
- One tracker item per scope; each closed one links a merged PR.
- Each scope PR shows `scripts/check` output and a review, and says what it
  changed in the docs or "no change needed".
- Weekly hill updates if the cycle is over a week (`docs/bets/*/scopes*.json`
  or tracker comments).
- Open scopes past the circuit-breaker date: report them as missing.

## 6 Ship
- README and `docs/` describe what shipped: every flow a user can take has
  a chart, and no chart shows a removed step.
- A release, tag or production deploy, approved by the user.
- The brief's success measure was checked against real use (tracker comment
  or a note).
- A retro (`/harden retro`) is recorded, and its guards landed as PRs.
