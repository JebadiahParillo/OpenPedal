# PCB design

1. Keep the schematic, layout and library in the repo (KiCad files are text
   and diff well). Footprints and symbols come from a datasheet you've
   checked, with the part number noted.
2. Put ERC and DRC in `scripts/check` (for KiCad: `kicad-cli sch erc` and
   `kicad-cli pcb drc`, failing on errors) so Claude can run them.
3. Check against the fab's limits (trace, space, drill, annular ring) before
   ordering. `/verify-reality` on every part's stock, footprint and rating.
4. Ask Claude to review the netlist for the classic misses: power and ground
   on every IC, decoupling near pins, pull-ups on buses and reset, connector
   pinouts against the mating part, test points on key nets.
5. Export fab outputs (Gerbers, drill, BOM, placement) with a script, not by
   hand, so the files match the commit.
6. Ordering is a manual step the user approves.
7. Bench check on arrival: continuity and shorts on power rails before power,
   then a current-limited first power-up, then each block in turn.
