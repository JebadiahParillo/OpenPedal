# Big feature: what each step leaves

Steps and their skills are in `/start`'s big-feature track. Audit one pitch
at a time.

## 1 Shape
- The pitch in `docs/pitches/` with problem, appetite, solution, rabbit
  holes and no-gos; a tracker item links to it.

## 2 Bet
- Cycle dates and a circuit breaker recorded (tracker comment or the pitch).

## 3 Spec
- A spec with an out-of-scope list, a named done check, and the test seam.
- New domain words in `GLOSSARY.md` (or `CONTEXT.md`); ADRs for
  hard-to-reverse choices, merged.

## 4 Check facts
- A "Verified on" table in the spec, or a note that it leans on no outside
  facts.

## 5 Build
- One tracker item per scope; each closed one links a merged PR whose
  description shows `scripts/check` output.
- Hill updates weekly if the cycle is over a week.

## 6 Review
- Each scope PR has a review (reviewer agent, `code-review` or a person),
  and its verified findings are fixed or answered.

## 7 Docs
- README, `docs/` and the Mermaid flow charts match the change; each PR says
  what changed in the docs or "no change needed".

## 8 Ship
- Released or merged to users; tracker items closed after merge.
- Nothing past the circuit-breaker date is still open.

## 9 Cool-down
- A retro recorded; its guards landed as PRs or tracker items.
