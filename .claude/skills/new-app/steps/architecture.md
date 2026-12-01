# Architecture

Start from `docs/brief.md` and the bet pitch. Opus at high effort. Fill
`${CLAUDE_SKILL_DIR}/templates/architecture.md` into `docs/architecture.md`.
Design for the MVP pitch, not for the five-year version.

1. **Parts.** Five boxes or fewer: client, server or worker, storage,
   outside services. Say what each owns, and draw them as a Mermaid
   flowchart. One process beats many for an MVP.
2. **Stack.** Two options per part at most, judged on: you know it, it is
   well documented, the host supports it, it has a test runner. Pick the
   boring one unless the brief says otherwise. Record rejected options.
3. **Data.** The handful of things stored, their fields, and where.
   Domain words go in `GLOSSARY.md` (`/domain-modeling`).
4. **Outside services.** Every API, library licence, price, rate limit and
   terms-of-service rule the design leans on goes through `/verify-reality`
   now. Note a sandbox or demo mode for each; build against it.
5. **Seams.** For each part, the highest place a test can plug in. Name the
   one command that will prove the walking skeleton end to end.
6. **Secrets and risk.** Which keys, stored where (environment or a secret
   store, never the repo), and what a bug could cost. Anything that spends
   money or acts on an account gets a hard limit in code and a manual
   approval step.
7. **Deploy.** Where it runs, how CI deploys, how to roll back. Free or
   cheapest tier that fits the success measure.
8. **Decisions.** Each hard-to-reverse choice (stack, storage, host) gets an
   ADR in `docs/adr/` (`/domain-modeling`). Use `/codebase-design` for module
   boundaries if the MVP has more than one.
9. `/grill-with-docs` on the result, then commit on a branch and open a PR.

Next: `/new-app repo` in a fresh thread.
