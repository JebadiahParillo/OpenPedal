"""Command-line helpers for scripts run with freecadcmd."""

import sys


def script_argv(argv=None):
    """The script's own arguments: everything after `--`.

    freecadcmd parses every option itself, except those after `--`. (Its
    `--pass` takes only one argument, so `--pass` followed by a single
    option and value still works, but nothing more.)
    """
    argv = sys.argv if argv is None else argv
    markers = [i for i, arg in enumerate(argv) if arg in ("--", "--pass")]
    return argv[markers[0] + 1:] if markers else []
