"""The thread test piece: one labelled stub per candidate knockout thread.

Each stub is a hex flange (turn it by hand or with a 27 mm spanner) carrying a
short male thread, with the thread's name engraved on the tip. Try each stub
in the Pedal Housing's side knockout; the one that runs in smoothly is the
knockout's thread.
"""

import os
from dataclasses import dataclass

import FreeCAD as App
import Part

from .labels import make_engraving_tool
from .shapes import export_part_files, hex_prism
from .threads import THREADS, make_external_thread, tip_face_diameter

V = App.Vector

# Order on the build plate, largest first.
TEST_THREAD_KEYS = ("1/2NPT", "M20x1.5", "PG13.5", "PG11")


@dataclass(frozen=True)
class TestPieceParams:
    thread_length: float = 9.0  # mm; about 6 turns, more than a knockout wall
    clearance: float = 0.3  # diametral print allowance, mm
    flange_across_flats: float = 27.0  # mm
    flange_thickness: float = 4.0  # mm
    label_depth: float = 0.6  # mm; 0 leaves the stub unlabelled
    spacing: float = 34.0  # mm between stub centres on the plate


def build_stub(spec, params=TestPieceParams()):
    """Return one test stub as a closed Part.Solid, flange down on z=0."""
    t = params.flange_thickness
    flange = hex_prism(params.flange_across_flats, t)
    embed = 0.5  # sink the thread into the flange so the fuse has real overlap
    thread = make_external_thread(spec, params.thread_length + embed, params.clearance)
    thread.translate(V(0, 0, t - embed))
    stub = flange.fuse(thread).removeSplitter()

    if params.label_depth > 0:
        face_d = tip_face_diameter(spec, params.clearance)
        tool = make_engraving_tool(
            spec.label,
            max_width=0.66 * face_d,
            max_height=0.6 * face_d,
            depth=params.label_depth,
        )
        tool.translate(V(0, 0, t + params.thread_length))
        stub = stub.cut(tool)

    if len(stub.Solids) != 1:
        raise RuntimeError(f"{spec.key}: stub is {len(stub.Solids)} solids")
    return stub.Solids[0]


def build_test_piece(params=TestPieceParams()):
    """Return {thread key: stub solid}, laid out in a row along X."""
    stubs = {}
    for i, key in enumerate(TEST_THREAD_KEYS):
        stub = build_stub(THREADS[key], params)
        stub.translate(V(i * params.spacing, 0, 0))
        stubs[key] = stub
    return stubs


def export_test_piece(stubs, out_dir):
    """Write the whole plate and each stub as STEP, STL and 3MF. Returns the paths."""
    os.makedirs(out_dir, exist_ok=True)
    paths = []
    plate = Part.makeCompound(list(stubs.values()))
    paths += export_part_files(plate, os.path.join(out_dir, "thread-test-piece"))
    for key, stub in stubs.items():
        name = "thread-test-" + THREADS[key].slug
        paths += export_part_files(stub, os.path.join(out_dir, name))
    return paths

