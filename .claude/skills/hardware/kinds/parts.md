# Printed, machined and cut parts

1. Measure the real parts and record each number's source (datasheet,
   listing, calipers). Real boards may have rounded corners where a drawing
   shows chamfers, so design fits that don't depend on corner shape.
2. Model parametrically (OpenSCAD, CadQuery, FreeCAD, Onshape, Fusion). Every
   dimension is a named parameter; defaults follow the parts actually linked.
3. Write a fit and clearance check that runs every documented option in one
   script call and prints only failures. Put it in `scripts/check`.
4. Print or cut the smallest test piece first (threads, snap fits, a corner)
   before the full part.
5. Open a "first print feedback" item. Turn each piece of feedback into a
   parameter or a fit check, then regenerate.
6. Export files headless in CI or `scripts/check` (STL, STEP, 3MF); smoke-test
   that they open and aren't empty.
7. Bench check: a photo of the part fitted, and the measurements that matter.
