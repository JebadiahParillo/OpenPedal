# Docs and flow charts

Docs change in the same PR as the work they describe. Every track runs this
page at its docs step, and `/ship` runs it again as a gate.

## What a repo keeps current

- **README.md**: what it is, how to install or run it, how to run
  `scripts/check`, and a link to `docs/`.
- **docs/**: how it works, with **Mermaid flow charts** in ```` ```mermaid ````
  blocks (GitHub renders them; no tool to install). At least one chart of
  the main flow (what the user does, or a request's path through the parts)
  and, when there is more than one part, one of the parts and their arrows.
  Keep a chart under about 15 nodes; split a bigger one. For examples,
  see ai-workflow's own
  [flow charts](https://github.com/JebadiahParillo/ai-workflow/blob/main/docs/flowcharts.md).
- **CLAUDE.md**: the commands.

## Steps

1. From the diff, list what changed for users: defaults, option names, file
   names, commands, steps, outputs.
2. List what changed in how it works: a new or renamed step, part, state or
   branch in a flow. Find the charts that show it
   (`grep -rln '```mermaid' README.md docs/`) and update them. A new flow
   with no chart gets one; a repo with no chart at all gets the main-flow
   chart now.
3. Grep the docs and CLAUDE.md for each item from step 1. Read only the
   matching lines with a little context.
4. Fix each mismatch in place. Never edit generated output.
5. If a command in CLAUDE.md or the README changed, run the new one to
   confirm it works.
6. Run the docs build strictly, if there is one, showing only warnings, and
   check links if the build doesn't. Check each changed chart renders: the
   docs build if it renders Mermaid, otherwise the file's view on GitHub.
7. Nothing to change? Say "Docs: no change needed" and why in the PR.
