---
name: shape
description: Shape Up for big features, used only when the work isn't settled yet. Plain /shape writes a pitch; "/shape bet" sets its budget; "/shape hill" shows progress per scope.
disable-model-invocation: true
model: opus
effort: high
---

# Shape

Three modes. Read only the page for the mode asked for.

- `/shape` (no argument): shape an idea or a big bug into a pitch. Steps
  below.
- `/shape bet`: the betting table. Read `${CLAUDE_SKILL_DIR}/steps/bet.md`.
- `/shape hill`: a hill chart of the bet's scopes. Read
  `${CLAUDE_SKILL_DIR}/steps/hill.md`.

## Shape only if

Shaping is for work whose *what* isn't settled. Shape when **any** of these
is true:

1. You can't yet write the problem in one sentence and the check that
   proves it's done.
2. There are two or more real ways to do it, and the choice changes cost,
   what users see, or hardware.
3. An unknown could blow the budget: an outside API, a part, a library or
   code nobody here has touched.
4. Someone besides the builder has to agree before work starts (a
   teammate, a customer, money).

Otherwise **skip it**: the problem is concrete, the approach is obvious,
and the risks are known. Go straight to the spec (`/to-spec`, or "interview
me until you can write the spec"), and put the budget and circuit breaker
from below at the top of the spec. Say "Shaping skipped: <which rule>" in
the spec or the tracker item, so `/workflow-audit` reports it as skipped,
not missing.

## Budget, not dates

Shape Up's appetite is a fixed limit that forces cuts. With Claude doing the
building, calendar time is mostly waiting on people, so the limit is set in
what actually runs out:

- **Scopes:** small batch up to 3, big batch up to 8. A scope is a slice a
  user or a test can see, built and merged in one session or thread.
- **Sessions per scope:** 2. A scope still uphill after its second session
  is stuck.
- **Usage, if it matters:** a share of the plan's limit or a dollar cap,
  read from `/usage`.
- **Real-world lead times** stay as dates, but as dependencies, not the
  budget: parts, PCB fab, print queue, a device or bench you have to book.

The **circuit breaker** is a concrete check plus a trip condition: "done
means <the test, build or on-device result>; stop and reshape if the scope
count passes the budget, a scope is stuck, or the usage cap is spent."
The plan is a **sequence** of scopes, riskiest first, not a timeline.

## Shaping a pitch

Work at the right altitude: concrete enough to bet on, rough enough to leave
room for the builder. No wireframes, no task lists.

1. **Problem.** One specific story of what's broken or missing today, from a
   real user or ticket. Not a solution in disguise.
2. **Budget.** Small batch (up to 3 scopes) or big batch (up to 8), from
   "Budget, not dates" above. A fixed limit, not an estimate. Default to
   the smaller one, and name the done check the circuit breaker uses.
3. **Elements.** Rough out the solution:
   - Flows: a **breadboard** in text (places, the affordances in each,
     arrows for connections).
   - Layout or physical form: a **fat-marker sketch**. Ask the user to attach
     one, then `/visual-refine` at shaping fidelity.
   - Firmware or hardware: a block diagram of parts and signals.
   Explore two or three alternatives before settling.
4. **Rabbit holes.** List every unknown or risk that could blow the
   budget. Patch it with a decision, cut it, or mark it as a spike. Check
   doubtful claims now (`/verify-reality`, `/prototype`).
5. **No-gos.** What this deliberately won't do.
6. **Write the pitch** from `${CLAUDE_SKILL_DIR}/templates/pitch.md` to
   `docs/pitches/<slug>.md` (or a Claude Doc if the team works in docs), with
   the visuals beside it, and post it with `/tracker-sync`.
7. Shaping ends at the pitch. If this pitch is the only candidate and the
   user is the one who decides, ask them in the same session to accept its
   budget, write the `## Bet` section of the pitch, and skip `/shape bet`.
   Otherwise the bet is decided with `/shape bet`.
