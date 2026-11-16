"""Generate the Holder's STEP, STL and 3MF files: the Holder and its lid or cap.

Run headless:
    freecadcmd hardware/make_holder.py
    freecadcmd hardware/make_holder.py -- --style round
    freecadcmd hardware/make_holder.py -- --thread PG13.5 --battery 5 20 30 --nut

Output goes to hardware/out/ by default. Every field of HolderParams is an
option (`--thread-length 9`, and so on); run with `-- --help` to list
them. hardware/README.md explains them.
"""

import argparse
import dataclasses
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from pedalcad.cli import script_argv  # noqa: E402
from pedalcad.holder import (  # noqa: E402
    STYLES,
    HolderParams,
    build_holder,
    clearance_warnings,
    export_holder,
)
from pedalcad.threads import THREADS  # noqa: E402

BATTERY_FIELDS = ("battery_thickness", "battery_width", "battery_length")
SPECIAL_FIELDS = ("thread_key", "style", "nut") + BATTERY_FIELDS


def parse_params(argv):
    """Return (HolderParams, output folder) from the script's arguments."""
    defaults = HolderParams()
    parser = argparse.ArgumentParser(prog="make_holder.py")
    parser.add_argument("--out", type=os.path.normpath, default=os.path.join(HERE, "out"))
    parser.add_argument("--thread", dest="thread_key", choices=sorted(THREADS),
                        default=defaults.thread_key, help="knockout thread (default %(default)s)")
    parser.add_argument("--style", choices=STYLES, default=defaults.style,
                        help="box cradle with a lid, or round body with an end cap "
                             "(default %(default)s)")
    parser.add_argument("--nut", action="store_true",
                        help="add a locking nut, and lengthen the shank by its thickness")
    parser.add_argument(
        "--battery", type=float, nargs=3, metavar=("THICK", "WIDE", "LONG"),
        default=[getattr(defaults, f) for f in BATTERY_FIELDS],
        help="LiPo size in mm, protection board included (default 4 20 32)",
    )
    for field in dataclasses.fields(HolderParams):
        if field.name in SPECIAL_FIELDS:
            continue
        parser.add_argument("--" + field.name.replace("_", "-"), dest=field.name, type=float,
                            default=field.default, help="mm (default %(default)s)")
    try:
        args = vars(parser.parse_args(argv))
    finally:
        sys.stdout.flush()  # freecadcmd drops unflushed output when --help exits
    out = args.pop("out")
    args.update(zip(BATTERY_FIELDS, args.pop("battery")))
    return HolderParams(**args), out


def main(argv):
    params, out = parse_params(argv)
    for warning in clearance_warnings(params):
        print("WARNING:", warning)
    for path in export_holder(build_holder(params), out, params):
        print("wrote", path)
    sys.stdout.flush()


# freecadcmd runs this file as a module named after it, not as __main__.
main(script_argv())
