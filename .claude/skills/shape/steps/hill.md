# Hill chart

Progress is how solved each scope is, not how many tasks are left. Update
it when a scope merges or a session ends uphill, not on a calendar.

1. Read the scopes from `docs/bets/<bet>/scopes.json` (create it from the
   tracker's scope list if missing).
2. For each scope, propose a position from 0 to 100 with one line of
   evidence: open unknowns put it uphill (under 50); "approach known, all
   work visible" is the top (50); downhill is execution; 100 is merged. A
   scope is past the top only if building or a spike proved it.
3. **The person doing the work sets the final positions.** Show the proposal
   and let them move dots.
4. Save the old file as `scopes-<date>.json`, write the new one, and render:
   `python3 ${CLAUDE_SKILL_DIR}/scripts/hill_chart.py scopes.json hill.svg --previous scopes-<last>.json`
5. Act on warnings: STUCK means spike it or ask what's unknown; BACKSLID
   means split or re-shape; MIXED means split so parts move independently.
6. Once half the budgeted scopes are merged, any scope still uphill means
   scope hammering or the circuit breaker now. A scope uphill after two
   sessions is STUCK whatever the chart says.
7. Post the SVG and one line per moved scope with `/tracker-sync`.
