# Repo setup and walking skeleton

Start from `docs/architecture.md`. Sonnet at medium effort.

1. **Scaffold** with the stack's official generator or template (for
   example `npm create vite`, `uv init`, `cargo new`), not by hand. Commit
   it untouched first, so later diffs show only your changes.
2. **Walking skeleton.** One trivial path through every part in the
   architecture: the UI or CLI calls the server, which reads and writes
   storage and calls each outside service in sandbox mode. Cover it with
   one end-to-end test at the seam the architecture named.
3. **Secrets.** `.env.example` with every key name and no values;
   `.env` in `.gitignore`. Real keys go in the host's or GitHub's secret
   store.
4. **CI** runs the tests on every PR. Add a deploy job for a preview or
   staging environment, run by hand or on merge to `main`.
5. **`/setup-repo`** now that there's code: `scripts/check`, CLAUDE.md,
   safety rules, the Stop hook, the reviewer and the tracker. Skills are
   already committed from phase 0; it updates them.
6. **README and docs.** README: what the app is, how to run it locally,
   how to run `scripts/check`, where staging is. `docs/`: the parts chart
   from `docs/architecture.md` and a Mermaid flow chart of the skeleton's
   path (the one request through every part). Later scopes extend these.
7. **Deploy the skeleton** to staging, with the user's OK, and open it. The
   track's real work starts only when this works.
8. Open a PR "Walking skeleton". In a Claude project, also update the
   project instructions (the template in `docs/projects.md`).

Next: `/new-app mvp` in a fresh thread.
