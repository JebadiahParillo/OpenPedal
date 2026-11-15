"""Smoke test: build and export the thread test piece headless.

Run:
    freecadcmd hardware/tests/smoke_test_thread_test_piece.py

Exits non-zero on failure.
"""

import math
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

from pedalcad.thread_test_piece import (  # noqa: E402
    TEST_THREAD_KEYS,
    TestPieceParams,
    build_stub,
)
from pedalcad.threads import THREADS, make_external_thread  # noqa: E402

PARAMS = TestPieceParams()


def assert_closed_solid(case, shape, what):
    case.assertTrue(shape.isValid(), f"{what}: invalid shape")
    case.assertEqual(len(shape.Solids), 1, f"{what}: not exactly one solid")
    case.assertTrue(all(s.isClosed() for s in shape.Shells), f"{what}: open shell")
    case.assertGreater(shape.Volume, 0, f"{what}: no volume")


def tooth_centres(thread, spec, length, theta):
    """Z of each tooth crossing the pitch line at angle theta, clear of the ends."""
    c, s = math.cos(theta), math.sin(theta)

    def pitch_point(z):
        r = (spec.major_diameter + spec.minor_diameter - 2 * PARAMS.clearance) / 4
        r += spec.taper / 2 * (length - z)
        return App.Vector(r * c, r * s, z)

    probe = Part.makeLine(pitch_point(0), pitch_point(length))
    centres = sorted(e.CenterOfMass.z for e in thread.common(probe).Edges)
    return [z for z in centres if spec.pitch < z < length - 2 * spec.pitch]


class ThreadTestPiece(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # Run the real script headless, exactly as a builder would.
        cls.out = tempfile.mkdtemp(prefix="thread-test-piece-")
        script = os.path.join(HARDWARE, "make_thread_test_piece.py")
        subprocess.run(
            [sys.executable, script, "--", "--out", cls.out],
            check=True,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        cls.paths = {os.path.join(cls.out, name) for name in os.listdir(cls.out)}
        cls.stubs = {}
        for key in TEST_THREAD_KEYS:
            step = os.path.join(cls.out, "thread-test-" + THREADS[key].slug + ".step")
            cls.stubs[key] = Part.read(step) if os.path.isfile(step) else None

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.out, ignore_errors=True)

    def test_one_stub_per_candidate_thread(self):
        missing = [key for key, stub in self.stubs.items() if stub is None]
        self.assertEqual(missing, [])

    def test_every_stub_is_a_valid_closed_solid(self):
        for key, stub in self.stubs.items():
            with self.subTest(key):
                assert_closed_solid(self, stub, key)

    def test_thread_crests_reach_the_specified_diameter(self):
        for key, stub in self.stubs.items():
            spec = THREADS[key]
            with self.subTest(key):
                bb = stub.BoundBox
                t, length = PARAMS.flange_thickness, PARAMS.thread_length
                slab = Part.makeBox(100, 100, length, App.Vector(-50 + bb.Center.x, -50, t))
                crest_d = stub.common(slab).optimalBoundingBox().YLength
                widest = spec.major_diameter + spec.taper * length
                self.assertAlmostEqual(crest_d, widest - PARAMS.clearance, delta=0.15)
                self.assertAlmostEqual(bb.ZLength, t + length, places=3)

    def test_threads_are_right_handed_at_the_specified_pitch(self):
        length = 15.0  # long enough for several whole teeth clear of the ends
        for key in TEST_THREAD_KEYS:
            spec = THREADS[key]
            thread = make_external_thread(spec, length, PARAMS.clearance)
            with self.subTest(key):
                at_0 = tooth_centres(thread, spec, length, 0.0)
                at_90 = tooth_centres(thread, spec, length, math.pi / 2)
                gaps = [b - a for a, b in zip(at_0, at_0[1:])]
                self.assertGreaterEqual(len(gaps), 3)
                for gap in gaps:
                    self.assertAlmostEqual(gap, spec.pitch, delta=0.03)
                # Right-handed: a quarter turn anticlockwise advances +P/4.
                shift = (at_90[0] - at_0[0]) % spec.pitch
                self.assertAlmostEqual(shift, spec.pitch / 4, delta=0.03)

    def test_every_stub_is_labelled(self):
        unlabelled = TestPieceParams(label_depth=0)
        for key, stub in self.stubs.items():
            with self.subTest(key):
                blank = build_stub(THREADS[key], unlabelled)
                self.assertLess(stub.Volume, blank.Volume - 1.0, f"{key}: no engraving")

    def test_step_stl_and_3mf_files_are_written_and_readable(self):
        stems = ["thread-test-piece"] + [
            "thread-test-" + THREADS[k].slug for k in TEST_THREAD_KEYS
        ]
        expected = {
            os.path.join(self.out, stem + ext)
            for stem in stems for ext in (".step", ".stl", ".3mf")
        }
        self.assertEqual(self.paths, expected)
        for path in self.paths:
            with self.subTest(os.path.basename(path)):
                self.assertGreater(os.path.getsize(path), 0)
                if path.endswith(".step"):
                    shape = Part.read(path)
                    plate = os.path.basename(path).startswith("thread-test-piece")
                    solids = len(TEST_THREAD_KEYS) if plate else 1
                    self.assertEqual(len(shape.Solids), solids)
                    for s in shape.Solids:
                        assert_closed_solid(self, s, path)
                else:
                    mesh = Mesh.Mesh(path)
                    self.assertGreater(mesh.CountFacets, 0)
                    self.assertTrue(mesh.isSolid(), "mesh is not watertight")
                    self.assertFalse(mesh.hasNonManifolds(), "mesh has non-manifolds")


# freecadcmd runs this file as a module, not as __main__.
_result = unittest.TextTestRunner(stream=sys.stdout, verbosity=2).run(
    unittest.defaultTestLoader.loadTestsFromTestCase(ThreadTestPiece)
)
sys.stdout.flush()
raise SystemExit(0 if _result.wasSuccessful() else 1)
