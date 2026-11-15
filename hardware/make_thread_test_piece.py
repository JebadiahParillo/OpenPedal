"""Generate the thread test piece's STEP, STL and 3MF files.

Run headless:
    freecadcmd hardware/make_thread_test_piece.py
    freecadcmd hardware/make_thread_test_piece.py -- --out DIR --clearance 0.4

Output goes to hardware/out/ by default.
"""

import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from pedalcad.cli import script_argv  # noqa: E402
from pedalcad.thread_test_piece import (  # noqa: E402
    TestPieceParams,
    build_test_piece,
    export_test_piece,
)


def main(argv):
    parser = argparse.ArgumentParser(prog="make_thread_test_piece.py")
    parser.add_argument("--out", type=os.path.normpath, default=os.path.join(HERE, "out"))
    parser.add_argument(
        "--clearance",
        type=float,
        default=TestPieceParams.clearance,
        help="diametral print allowance in mm (default %(default)s)",
    )
    args = parser.parse_args(argv)

    params = TestPieceParams(clearance=args.clearance)
    for path in export_test_piece(build_test_piece(params), args.out):
        print("wrote", path)
    sys.stdout.flush()


# freecadcmd runs this file as a module named after it, not as __main__.
main(script_argv())
