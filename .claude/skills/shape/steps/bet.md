# Betting table

The user decides. This lays out the bet; it never makes it.

1. Gather the candidates: pitches in `docs/pitches/` and the tracker's pitch
   items, plus any bug the user flags as critical. Unshaped ideas need
   shaping first.
2. One row per pitch: the problem in a sentence, appetite, open rabbit holes,
   what it unblocks, and the cost of not doing it this cycle.
3. Flag pitches that aren't ready: no appetite, open rabbit holes, or a
   solution vaguer than a breadboard.
4. Show the table and ask the user to bet. Fill the cycle to capacity, no
   further. One person usually bets on one big batch or a few small ones.
5. Record the bet with `/tracker-sync`: the pitch, cycle dates, and the
   **circuit breaker** (not shipped by the end of the appetite means it stops
   and goes back to shaping).
6. Don't queue the pitches that lost. There is no backlog; good ideas come
   back.
7. Hand off: the pitch is the input to `/to-spec`.
