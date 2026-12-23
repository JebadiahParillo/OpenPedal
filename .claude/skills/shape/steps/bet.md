# Betting table

The user decides. This lays out the bet; it never makes it. With only one
candidate pitch and one decider, skip the table: the user accepts the
pitch's budget and you write its `## Bet` section (see `/shape` step 7).

1. Gather the candidates: pitches in `docs/pitches/` and the tracker's pitch
   items, plus any bug the user flags as critical. Unshaped ideas need
   shaping first.
2. One row per pitch: the problem in a sentence, budget (scopes), open
   rabbit holes, what it unblocks, and the cost of not doing it next.
3. Flag pitches that aren't ready: no budget, no done check, open rabbit
   holes, or a solution vaguer than a breadboard.
4. Show the table and ask the user to bet. Bet only on what you'll start
   now; one person usually takes one big batch or a few small ones.
5. Record the bet in the pitch's `## Bet` section: the decision, the budget,
   the circuit breaker (its done check and trip conditions), any spikes,
   and real-world lead times. Also post it with `/tracker-sync` if a
   tracker is set up; on the new-app track it isn't until phase 4, so the
   pitch is the record.
6. Don't queue the pitches that lost. There is no backlog; good ideas come
   back.
7. Hand off to the track's next step: big feature → `/to-spec` (step 3);
   new application → `/new-app architecture` (phase 3). Say which.
