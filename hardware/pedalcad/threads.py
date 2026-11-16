"""Thread profiles and external-thread geometry for the Holder.

The Pedal Housing's side knockout thread is unconfirmed, so this module knows
the four candidates (1/2" NPT, M20x1.5, PG13.5, PG11). The thread test piece
prints one stub of each; the parametric Holder picks one by key.

Every solid this module makes sits on the Z axis with its base at z = 0 and
its tip at z = length. The tip has a 45 degree lead-in chamfer. For a tapered
thread (NPT) the tip is the small end, as on a real pipe.

`clearance` is a diametral allowance for 3D printing. Positive values shrink a
male thread. For a female thread (the Holder's locking nut), the intent is to
cut a solid made with a negative clearance, which enlarges it.
"""

import math
from dataclasses import dataclass

import FreeCAD as App
import Part

V = App.Vector

@dataclass(frozen=True)
class ThreadSpec:
    """One thread form. Diameters are for the external (male) thread.

    For a tapered thread, the diameters are at the small end (the tip).
    """

    key: str  # stable identifier, e.g. "M20x1.5"
    slug: str  # file-name safe form of the key
    name: str  # human-readable name
    label: tuple  # lines engraved on the test stub
    major_diameter: float  # mm
    minor_diameter: float  # mm, root of the male thread
    pitch: float  # mm
    flank_angle: float  # included angle, degrees
    taper: float = 0.0  # change in diameter per mm of length (1/16 for NPT)

    @property
    def depth(self):
        """Radial thread depth in mm."""
        return (self.major_diameter - self.minor_diameter) / 2.0


_NPT_PITCH = 25.4 / 14  # 14 TPI
_NPT_HEIGHT = 0.8 * _NPT_PITCH  # truncated thread height
_NPT_E0 = 0.75843 * 25.4  # E0: pitch diameter at the small end (ASME B1.20.1)

# The Holder's thread: the reference Pedal Housing's knockout is 1/2" NPT,
# found with the thread test piece.
DEFAULT_THREAD_KEY = "1/2NPT"

THREADS = {
    spec.key: spec
    for spec in (
        ThreadSpec(
            key="1/2NPT",
            slug="half-inch-npt",
            name='1/2" NPT (14 TPI, tapered 1:16)',
            label=("1/2", "NPT"),
            major_diameter=_NPT_E0 + _NPT_HEIGHT,
            minor_diameter=_NPT_E0 - _NPT_HEIGHT,
            pitch=_NPT_PITCH,
            flank_angle=60.0,
            taper=1.0 / 16.0,
        ),
        ThreadSpec(
            key="M20x1.5",
            slug="m20x1.5",
            name="M20x1.5 (ISO metric fine)",
            label=("M20", "x1.5"),
            major_diameter=20.0,
            minor_diameter=20.0 - 1.22687 * 1.5,  # ISO 724 d3
            pitch=1.5,
            flank_angle=60.0,
        ),
        ThreadSpec(
            key="PG13.5",
            slug="pg13.5",
            name="PG13.5 (DIN 40430)",
            label=("PG", "13.5"),
            major_diameter=20.4,
            minor_diameter=19.06,
            pitch=1.41,
            flank_angle=80.0,
        ),
        ThreadSpec(
            key="PG11",
            slug="pg11",
            name="PG11 (DIN 40430)",
            label=("PG11",),
            major_diameter=18.6,
            minor_diameter=17.26,
            pitch=1.41,
            flank_angle=80.0,
        ),
    )
}


# The lead-in chamfer starts this far (radially) below the root, so the tip's
# flat end face is a clean circle.
_LEAD_IN_INSET = 0.1


def tip_face_diameter(spec, clearance=0.0):
    """Diameter of the flat end face at the thread's tip."""
    return spec.minor_diameter - clearance - 2 * _LEAD_IN_INSET


def make_external_thread(spec, length, clearance=0.0):
    """Return a closed Part.Solid of a male thread, base at z=0, tip at z=length."""
    if length <= 2 * spec.pitch:
        raise ValueError("thread length must exceed two pitches")
    radius = _radius_function(spec, length, clearance)

    # The threaded surface is a height field r(theta, z), so it is built as one
    # periodic B-spline surface with flat end caps. No helical sweep and no
    # booleans, which OpenCASCADE handles poorly for threads.
    n_theta = _THETA_SAMPLES
    n_z = max(4, int(math.ceil(length / _Z_STEP)) + 1)
    poles = []
    for i in range(n_theta):
        theta = 2 * math.pi * i / n_theta
        c, s = math.cos(theta), math.sin(theta)
        row = []
        for j in range(n_z):
            z = length * j / (n_z - 1)
            r = radius(theta, z)
            row.append(V(r * c, r * s, z))
        poles.append(row)

    surface = Part.BSplineSurface()
    surface.buildFromPolesMultsKnots(
        poles,
        [1] * (n_theta + 1),  # U: periodic, uniform
        [4] + [1] * (n_z - 4) + [4],  # V: clamped cubic
        list(range(n_theta + 1)),
        list(range(n_z - 2)),
        True,
        False,
        3,
        3,
    )
    side = surface.toShape()
    caps = [Part.Face(Part.Wire([e])) for e in side.Edges if not e.isSeam(side)]
    if len(caps) != 2:
        raise RuntimeError(f"{spec.key}: expected two end caps, got {len(caps)}")
    shell = Part.Shell([side] + caps)
    shell.fix(1e-7, 1e-7, 1e-7)  # make face orientations consistent
    solid = Part.Solid(shell)
    if solid.Volume < 0:  # consistent but pointing inward
        solid.reverse()
    if not solid.isValid() or solid.Volume <= 0:
        raise RuntimeError(f"{spec.key}: thread solid construction failed")
    return solid


# Sampling of the height field. 0.05 mm in z resolves the crest and root flats
# of the metric and PG threads (>= 0.18 mm); NPT's 0.07 mm crest flat comes out
# slightly rounded, far below what a printer reproduces. 144 steps around keeps
# the circle within 2 um.
_Z_STEP = 0.05
_THETA_SAMPLES = 144


def _radius_function(spec, length, clearance):
    """r(theta, z) of a right-handed thread, with a 45 degree lead-in at the tip."""
    half = math.radians(spec.flank_angle / 2.0)
    flank_run = spec.depth * math.tan(half)  # axial run of one flank
    flats = spec.pitch - 2 * flank_run
    if flats <= 0:
        raise ValueError(f"{spec.key}: flanks overlap; check depth and angle")
    w_crest = flats / 2.0
    w_root = w_crest + 2 * flank_run
    r_maj = (spec.major_diameter - clearance) / 2.0
    r_min = (spec.minor_diameter - clearance) / 2.0
    k = spec.taper / 2.0  # radius change per mm
    p = spec.pitch

    def profile(phase):
        """Radius over one pitch, tooth centred on phase 0."""
        a = abs((phase + p / 2) % p - p / 2)
        if a <= w_crest / 2:
            return r_maj
        if a >= w_root / 2:
            return r_min
        return r_maj - (a - w_crest / 2) / (w_root / 2 - w_crest / 2) * spec.depth

    def radius(theta, z):
        # A right-handed thread advances +z as theta increases.
        r = profile(z - p * theta / (2 * math.pi)) + k * (length - z)
        lead_in = (r_min - _LEAD_IN_INSET) + (length - z)
        return min(r, lead_in)

    return radius
