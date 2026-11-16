"""Smoke test: generate the Holder headless for every thread, both styles, the
optional nut and a few batteries.

Run:
    freecadcmd hardware/tests/smoke_test_holder.py

For each variant it runs the real make_holder.py script, checks the files it
writes, then rebuilds the Holder in place and checks that the Controller and
battery fit, the USB-C, LEDs and reset button are reachable, the wire bore is
clear, and the Holder fits the reference Pedal Housing (pedal+model.FCStd).

Exits non-zero on failure.
"""

import os
import shutil
import subprocess
import sys
import tempfile
import unittest

HARDWARE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, HARDWARE)

import FreeCAD as App  # noqa: E402
import Mesh  # noqa: E402
import Part  # noqa: E402

from pedalcad import xiao  # noqa: E402
from pedalcad.holder import (  # noqa: E402
    TABLE_MARGIN,
    HolderParams,
    battery_envelope,
    build_assembled,
    clearance_warnings,
    controller_envelope,
    controller_placement,
    controller_point,
    holder_to_housing,
    layout,
    part_file_stems,
    part_names,
)
from pedalcad.housing import (  # noqa: E402
    HOLE_DIAMETER,
    HUB_DEPTH,
    HUB_OUTER_FACE_Y,
    KNOCKOUT_CENTRE,
    KNOCKOUT_HEIGHT,
)
from pedalcad.threads import DEFAULT_THREAD_KEY, THREADS  # noqa: E402

V = App.Vector
EPS = 1e-3  # mm^3: anything bigger is a real collision

# Every thread with the default 402030 battery, then other batteries
# (thickness, width, length) with the default thread.
VARIANTS = {"default": HolderParams()}
for key in THREADS:
    if key != DEFAULT_THREAD_KEY:
        VARIANTS["thread " + key] = HolderParams(thread_key=key)
for size in [(3.0, 12.0, 30.0), (5.0, 20.0, 30.0), (4.0, 22.0, 40.0)]:
    t, w, length = size
    VARIANTS["battery %gx%gx%g" % size] = HolderParams(
        battery_thickness=t, battery_width=w, battery_length=length
    )
VARIANTS["nut"] = HolderParams(nut=True)
VARIANTS["round"] = HolderParams(style="round")
VARIANTS["round, thread M20x1.5, battery 7x20x30"] = HolderParams(
    style="round", thread_key="M20x1.5", battery_thickness=7.0, battery_length=30.0)
VARIANTS["round with nut"] = HolderParams(style="round", nut=True)


def script_args(p):
    return [
        "--thread", p.thread_key, "--style", p.style,
        "--battery", str(p.battery_thickness), str(p.battery_width), str(p.battery_length),
    ] + (["--nut"] if p.nut else [])


def assert_closed_solid(case, shape, what):
    case.assertTrue(shape.isValid(), f"{what}: invalid shape")
    case.assertEqual(len(shape.Solids), 1, f"{what}: not exactly one solid")
    case.assertTrue(all(s.isClosed() for s in shape.Shells), f"{what}: open shell")
    case.assertGreater(shape.Volume, 0, f"{what}: no volume")


def overlap(a, b):
    return a.common(b).Volume


class Holder(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # Run the real script headless for every variant, all at once.
        cls.tmp = tempfile.mkdtemp(prefix="holder-")
        script = os.path.join(HARDWARE, "make_holder.py")
        cls.out, procs = {}, {}
        for i, (name, p) in enumerate(VARIANTS.items()):
            out = os.path.join(cls.tmp, str(i))
            cls.out[name] = out
            procs[name] = subprocess.Popen(
                [sys.executable, script, "--", "--out", out] + script_args(p),
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
            )
        cls.stdout = {name: proc.communicate()[0] for name, proc in procs.items()}
        cls.returncode = {name: proc.returncode for name, proc in procs.items()}

        doc = App.openDocument(os.path.join(HARDWARE, "pedal+model.FCStd"))
        cls.housing = doc.getObject("Body").Shape.copy()
        App.closeDocument(doc.Name)

        cls.assembled = {name: build_assembled(p) for name, p in VARIANTS.items()}

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp, ignore_errors=True)

    # --- The script and its files -------------------------------------------

    def test_script_runs_without_warnings(self):
        for name, _ in VARIANTS.items():
            with self.subTest(name):
                self.assertEqual(self.returncode[name], 0, self.stdout[name][-3000:])
                self.assertNotIn("WARNING", self.stdout[name])

    def test_step_stl_and_3mf_files_are_written_and_are_closed_solids(self):
        for name, p in VARIANTS.items():
            with self.subTest(name):
                out = self.out[name]
                stems = part_file_stems(p)
                expected = {stems[part] + ext for part in part_names(p)
                            for ext in (".step", ".stl", ".3mf")}
                self.assertEqual(set(os.listdir(out)), expected)
                for file in sorted(expected):
                    path = os.path.join(out, file)
                    self.assertGreater(os.path.getsize(path), 0, file)
                    if file.endswith(".step"):
                        assert_closed_solid(self, Part.read(path), file)
                    else:
                        mesh = Mesh.Mesh(path)
                        self.assertGreater(mesh.CountFacets, 0, file)
                        self.assertTrue(mesh.isSolid(), f"{file}: mesh is not watertight")
                        self.assertFalse(mesh.hasNonManifolds(), f"{file}: non-manifold mesh")

    def test_parts_lie_on_the_print_bed(self):
        for name, p in VARIANTS.items():
            with self.subTest(name):
                for stem in (part_file_stems(p)[part] for part in part_names(p)):
                    shape = Part.read(os.path.join(self.out[name], stem + ".step"))
                    self.assertAlmostEqual(shape.BoundBox.ZMin, 0.0, places=3, msg=stem)

    def test_shank_crests_reach_the_thread_diameter(self):
        for name, p in VARIANTS.items():
            with self.subTest(name):
                spec, lay = p.thread, layout(p)
                holder = self.assembled[name]["holder"]
                # Look at the thread away from its tip chamfer.
                z0, z1 = lay.z_thread + 1, lay.z_tip - 3
                slab = Part.makeBox(60, 60, z1 - z0, V(-30, -30, z0))
                crest_d = holder.common(slab).optimalBoundingBox().XLength
                widest = spec.major_diameter + spec.taper * (lay.z_tip - z0)
                self.assertAlmostEqual(crest_d, widest - p.thread_clearance, delta=0.15)

    def test_the_nut_clears_the_shank_root(self):
        for name, p in VARIANTS.items():
            if not p.nut:
                continue
            with self.subTest(name):
                spec, lay = p.thread, layout(p)
                root_r = (spec.minor_diameter - p.thread_clearance) / 2
                root_r += spec.taper / 2 * lay.thread_length  # widest point, for NPT
                core = Part.makeCylinder(root_r, 200, V(0, 0, -100))
                self.assertLess(overlap(self.assembled[name]["nut"], core), EPS)

    # --- Fit of the Controller and the battery ------------------------------

    def test_controller_and_battery_fit(self):
        for name, p in VARIANTS.items():
            with self.subTest(name):
                parts = self.assembled[name]
                controller, battery = controller_envelope(p), battery_envelope(p)
                for what, other in (("Controller", controller), ("battery", battery)):
                    for part, shape in parts.items():
                        self.assertLess(overlap(shape, other), EPS, f"{what} vs {part}")
                self.assertLess(overlap(controller, battery), EPS, "Controller vs battery")
                for part, shape in parts.items():
                    if part != "holder":
                        self.assertLess(overlap(parts["holder"], shape), EPS, "Holder vs " + part)

    def test_controller_with_rounded_corners_seats_against_the_stops(self):
        # Real boards have rounded corners; the stops must bear on the straight
        # end edge, not the corners, so a rounded board seats fully.
        for name, p in VARIANTS.items():
            with self.subTest(name):
                for radius in (0.5, 1.0, 1.9):
                    board = Part.makeBox(xiao.PCB_LENGTH, xiao.PCB_WIDTH,
                                         xiao.PCB_THICKNESS + xiao.COMPONENT_HEIGHT,
                                         V(0, -xiao.PCB_WIDTH / 2, 0))
                    upright = [e for e in board.Edges
                               if abs(e.Vertexes[0].Point.z - e.Vertexes[1].Point.z) > 1e-6]
                    board = board.makeFillet(radius, upright)
                    board.Placement = controller_placement(p)
                    holder = self.assembled[name]["holder"]
                    self.assertLess(overlap(holder, board), EPS, f"corner radius {radius}")
                    board.translate(V(0, 0, p.fit * 2))
                    self.assertGreater(overlap(holder, board), EPS,
                                       f"corner radius {radius}: nothing stops it")

    def test_lid_or_cap_hooks_sit_in_the_body_groove(self):
        # Each clip's hook reaches inside the body's outer face (into its
        # groove), so it snaps on, yet touches nothing.
        for name, p in VARIANTS.items():
            with self.subTest(name):
                lay, parts = layout(p), self.assembled[name]
                if p.round:
                    r = lay.body_radius
                    skin = Part.makeCylinder(r, 400, V(0, 0, -200)).cut(
                        Part.makeCylinder(r - 0.3, 400, V(0, 0, -200)))
                    closure = parts["cap"]
                else:
                    w2 = lay.cradle_width / 2
                    skin = Part.makeBox(2 * w2, 200, 400, V(-w2, lay.y_body, -200)).cut(
                        Part.makeBox(2 * w2 - 0.6, 200, 400, V(-w2 + 0.3, lay.y_body, -200)))
                    closure = parts["lid"]
                self.assertGreater(overlap(closure, skin), 0.05)

    def test_foam_pad_on_the_battery_holds_the_controller_up(self):
        # The gap between battery and Controller is the foam pad's thickness,
        # give or take the fit, so the pad presses the Controller up.
        for name, p in VARIANTS.items():
            with self.subTest(name):
                lay = layout(p)
                gap = lay.controller_origin.y - (lay.battery_origin.y + p.battery_thickness)
                self.assertGreaterEqual(gap, p.under_controller_gap - 1e-6)
                self.assertLessEqual(gap, p.under_controller_gap + 2 * p.fit + 1e-6)

    def test_controller_cannot_slide_away_from_the_usb_opening(self):
        # Pushed a little further in than the fit allows, the Controller meets the stops.
        for name, p in VARIANTS.items():
            with self.subTest(name):
                env = controller_envelope(p)
                env.translate(V(0, 0, p.fit * 2))
                self.assertGreater(overlap(self.assembled[name]["holder"], env), EPS)

    def test_usb_c_is_reachable(self):
        for name, p in VARIANTS.items():
            with self.subTest(name):
                lay, parts = layout(p), self.assembled[name]
                face = lay.usb_centre
                # The receptacle's face isn't recessed behind the end wall...
                self.assertLessEqual(face.z, 1e-6)
                # ...so a cable's plug and overmould (12.5 x 7 mm) meet nothing.
                plug = Part.makeBox(12.5, 7.0, 25.0, V(face.x - 6.25, face.y - 3.5, face.z - 25.0))
                for part, shape in parts.items():
                    self.assertLess(overlap(shape, plug), EPS, part)

    def test_leds_and_reset_button_are_visible_from_above(self):
        for name, p in VARIANTS.items():
            with self.subTest(name):
                lay, holder = layout(p), self.assembled[name]["holder"]
                probes = [(led, xiao.LED_HEIGHT, 1.0) for led in xiao.LEDS]
                probes.append((xiao.RESET_BUTTON, xiao.RESET_HEIGHT, 0.8))  # a paperclip
                for (bx, by), h, d in probes:
                    top = controller_point(p, bx, by, xiao.PCB_THICKNESS + h)
                    probe = Part.makeCylinder(d / 2, lay.y_top + 5 - top.y, top, V(0, 1, 0))
                    self.assertLess(overlap(holder, probe), EPS, f"hole at {bx}, {by}")

    def test_wire_bore_is_clear_into_the_cradle(self):
        for name, p in VARIANTS.items():
            with self.subTest(name):
                lay, holder = layout(p), self.assembled[name]["holder"]
                z0 = lay.z_cavity_end - 3  # 3 mm into the cradle
                wires = Part.makeCylinder(p.wire_hole_diameter / 2 - 0.1, lay.z_tip + 1 - z0,
                                          V(0, lay.wire_hole_y, z0))
                self.assertLess(overlap(holder, wires), EPS)
                self.assertLess(overlap(battery_envelope(p), wires), EPS)
                self.assertLess(overlap(controller_envelope(p), wires), EPS)

    # --- Fit in the reference Pedal Housing ---------------------------------

    def placed(self, name, p):
        """The assembled parts, by name, placed in the reference housing."""
        pl = holder_to_housing(p)
        placed = {}
        for part, shape in self.assembled[name].items():
            placed[part] = shape.copy()
            placed[part].transformShape(pl.toMatrix())
        return placed

    def test_nothing_but_the_shank_enters_the_housing(self):
        c = KNOCKOUT_CENTRE
        # The knockout's hub, from its outer face to the wall's inner face.
        hub_bore = Part.makeCylinder(10.6, HUB_DEPTH, V(c.x, HUB_OUTER_FACE_Y, c.z), V(0, 1, 0))
        for name, p in VARIANTS.items():
            with self.subTest(name):
                for shape in self.placed(name, p).values():
                    clash = shape.common(self.housing).cut(hub_bore)
                    self.assertLess(clash.Volume, EPS)

    def test_shank_fills_the_hub_but_stays_out_of_the_housing(self):
        inner_face_y = HUB_OUTER_FACE_Y + HUB_DEPTH
        for name, p in VARIANTS.items():
            with self.subTest(name):
                holder = self.placed(name, p)["holder"]
                # Installed, the Holder sits within half a turn of nominal.
                half_turn = p.thread.pitch / 2
                tip_y = holder.optimalBoundingBox().YMax
                self.assertLessEqual(tip_y + half_turn, inner_face_y + 1e-3)
                # The crests bite into the modelled hub along nearly all the
                # thread that goes in (less the lead-in chamfer, and the turn
                # given up to stand upright). The model's hole is a plain 19.5 mm hole, so
                # a smaller thread (PG11) can't bite into it.
                if p.thread.major_diameter - p.thread_clearance <= HOLE_DIAMETER:
                    continue
                bite = holder.common(self.housing)
                self.assertGreater(bite.Volume, 1.0)
                bb = bite.optimalBoundingBox()
                self.assertAlmostEqual(bb.YMin, HUB_OUTER_FACE_Y, delta=0.05)
                engaged = min(HUB_DEPTH, p.thread_length)
                self.assertGreaterEqual(bb.YLength + half_turn, engaged - p.thread.pitch - 1.0)

    def test_holder_turns_clear_of_the_table(self):
        reach = Part.makeCylinder(KNOCKOUT_HEIGHT - TABLE_MARGIN, 400, V(0, 0, -200))
        for name, p in VARIANTS.items():
            with self.subTest(name):
                for part, shape in self.assembled[name].items():
                    self.assertLess(shape.cut(reach).Volume, EPS, part)
                self.assertEqual(clearance_warnings(p), [])

    def test_installed_upright_with_leds_on_top_and_antenna_outside(self):
        for name, p in VARIANTS.items():
            with self.subTest(name):
                pl = holder_to_housing(p)
                led = pl.multVec(controller_point(p, *xiao.LEDS[0], xiao.PCB_THICKNESS))
                self.assertGreater(led.z, KNOCKOUT_CENTRE.z)
                for x in xiao.ANTENNA_X:
                    antenna = pl.multVec(controller_point(p, x, 0))
                    # Well outside the metal: clear of the hub's face by over 2 cm.
                    self.assertLess(antenna.y, HUB_OUTER_FACE_Y - 20)

    def test_oversized_parts_are_flagged(self):
        big = HolderParams(battery_thickness=4, battery_width=30, battery_length=35)
        self.assertTrue(clearance_warnings(big))
        self.assertTrue(clearance_warnings(HolderParams(nut=True, nut_across_flats=32)))
        self.assertTrue(clearance_warnings(HolderParams(style="round", battery_width=30)))
        self.assertEqual(clearance_warnings(HolderParams(nut_across_flats=32)), [])  # no nut


def _main():
    result = unittest.TextTestRunner(stream=sys.stdout, verbosity=2).run(
        unittest.defaultTestLoader.loadTestsFromTestCase(Holder)
    )
    sys.stdout.flush()
    return result.wasSuccessful()


# freecadcmd runs this file as a module, not as __main__.
raise SystemExit(0 if _main() else 1)
