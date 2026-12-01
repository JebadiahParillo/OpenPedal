# MVP in scopes

Start from the bet pitch and `docs/architecture.md`. Same rules as the
big-feature track's build step; this page adds what's different for a new
app.

1. **Spec** with `/to-spec` from the pitch (Opus · high): user stories for
   the one job, the done check, the no-gos as out of scope.
2. **Scopes** with `/to-tickets`. Each scope is a slice a user could see,
   built on the skeleton, not a layer ("accounts", not "database"). Order:
   riskiest first, usually the outside service the app depends on.
3. **Build** one scope per fresh thread or session: `/implement`, or `/tdd`
   when the seam is unclear. Sonnet for routine scopes. Commit per scope
   with the tracker ID. Independent scopes can run in parallel threads.
4. **Each scope ends** with `scripts/check` green, the reviewer pass, its
   docs and flow charts updated (`/ship`'s docs step), and the change
   deployed to staging.
5. **Weekly** `/shape hill`. A scope that hasn't moved in a week is a
   rabbit hole: cut it or reshape it. At the appetite, the circuit breaker
   applies; whatever is done is what ships.
6. **Use it yourself** on staging before ship: run the success measure from
   the brief by hand. File what breaks through `/bug-hunt`.

Next: `/workflow-audit`, fix what it reports missing, then `/ship` and
`/harden retro`.
