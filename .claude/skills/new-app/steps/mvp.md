# MVP in scopes

Start from the bet pitch (or the brief, if shaping was skipped) and
`docs/architecture.md`. Same rules as the
big-feature track's build step; this page adds what's different for a new
app.

1. **Spec** with `/to-spec` from the pitch (Opus · high): user stories for
   the one job, the done check, the no-gos as out of scope.
2. **Scopes** with `/to-tickets`. Each scope is a slice a user could see,
   built on the skeleton, not a layer ("accounts", not "database"). Order:
   riskiest first, usually the outside service the app depends on.
3. **Build** one scope per fresh thread or session with `/run-scope`: it
   writes the failing test, builds on Sonnet or a local model (`local-ok`
   scopes), and stops at an open PR. Commit per scope with the tracker ID.
   One scope at a time, so the person can follow along; the next starts
   when its PR is merged or a routine picks it up.
4. **Each scope ends** with `scripts/check` green, the reviewer pass, its
   docs and flow charts updated (`/ship`'s docs step), and the change
   deployed to staging.
5. **After each scope**, `/shape hill` (skip it for 3 scopes or fewer; the
   PR list is enough). A scope still uphill after two sessions is a rabbit
   hole: cut it or reshape it. When the budget is spent or the breaker
   trips, whatever is done is what ships.
6. **Use it yourself** on staging before ship: run the success measure from
   the brief by hand. File what breaks through `/bug-hunt`.

Next: `/workflow-audit`, fix what it reports missing, then `/ship` and
`/harden retro`.
