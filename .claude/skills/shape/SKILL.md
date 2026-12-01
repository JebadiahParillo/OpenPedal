---
name: shape
description: Shape Up for big features. Plain /shape writes a pitch; "/shape bet" picks what to build next; "/shape hill" shows progress per scope.
disable-model-invocation: true
---

# Shape

Three modes. Read only the page for the mode asked for.

- `/shape` (no argument): shape an idea or a big bug into a pitch. Steps
  below.
- `/shape bet`: the betting table. Read `${CLAUDE_SKILL_DIR}/steps/bet.md`.
- `/shape hill`: a hill chart of the bet's scopes. Read
  `${CLAUDE_SKILL_DIR}/steps/hill.md`.

## Shaping a pitch

Work at the right altitude: concrete enough to bet on, rough enough to leave
room for the builder. No wireframes, no task lists.

1. **Problem.** One specific story of what's broken or missing today, from a
   real user or ticket. Not a solution in disguise.
2. **Appetite.** How much time this is worth: a small batch (days to two
   weeks) or a big batch (a full cycle). A fixed limit, not an estimate.
   Default to the smaller one.
3. **Elements.** Rough out the solution:
   - Flows: a **breadboard** in text (places, the affordances in each,
     arrows for connections).
   - Layout or physical form: a **fat-marker sketch**. Ask the user to attach
     one, then `/visual-refine` at shaping fidelity.
   - Firmware or hardware: a block diagram of parts and signals.
   Explore two or three alternatives before settling.
4. **Rabbit holes.** List every unknown or risk that could blow the
   appetite. Patch it with a decision, cut it, or mark it as a spike. Check
   doubtful claims now (`/verify-reality`, `/prototype`).
5. **No-gos.** What this deliberately won't do.
6. **Write the pitch** from `${CLAUDE_SKILL_DIR}/templates/pitch.md` to
   `docs/pitches/<slug>.md` (or a Claude Doc if the team works in docs), with
   the visuals beside it, and post it with `/tracker-sync`.
7. Shaping ends at the pitch. Whether to build it is decided with
   `/shape bet`.
